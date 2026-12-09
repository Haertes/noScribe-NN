#include "modulation.h"

#include <cmath>

namespace aether
{
namespace
{
// Per-loop rate factors (+-5 %): the LFOs drift against each other.
constexpr float kDetune[Modulator::kLines] = {1.000f, 0.957f, 1.043f, 0.971f,
                                              1.029f, 0.949f, 1.012f, 1.053f};
// Largest change of an excursion per sample caused by Depth: a fast Depth
// move glides instead of jerking every read head at once (0.01 = 1 % pitch).
constexpr float kAmpSlew = 0.01f;
// Largest change of the LFO period per sample when Speed jumps (CV). The
// excursion follows the period, so it changes by at most
// PD * kPeriodSlew / (2 pi) per sample (sine) or PD * kPeriodSlew / 3
// (random): about a third resp. two thirds of the modulation itself.
constexpr float kPeriodSlew = 2.f;
// The phasor rotations are recomputed when the period has moved by more
// than this share (0.2 % rate error is inaudible; saves the trig calls
// while the knob only jitters).
constexpr float kRotTolerance = 0.002f;
// LED: rate f is shown as f / (1 + f / kLedMaxHz): true at slow rates,
// approaching kLedMaxHz at fast ones.
constexpr float kLedMaxHz = 6.f;
// Shimmer band limits (see modulation.h).
constexpr float kHpHz     = 150.f;
constexpr float kPreLpHz  = 5000.f;
constexpr float kPostLpHz = 8000.f;

inline float Smoothstep(float x)
{
    return x * x * (3.f - 2.f * x);
}
} // namespace

void Modulator::Init(float sample_rate, uint32_t seed)
{
    sr_  = sample_rate;
    rng_ = seed != 0u ? seed : 1u;
    Reset();
}

void Modulator::Reset()
{
    for(int i = 0; i < kLines; i++)
    {
        const float ph = kTwoPi * static_cast<float>(i) / kLines;
        c_[i]          = std::cos(ph);
        s_[i]          = std::sin(ph);
        prev_[i]       = NextRandom();
        next_[i]       = NextRandom();
        ph_[i]         = static_cast<float>(i) / kLines;
        amp_cyc_[i]    = 0.f;
        amp_rnd_[i]    = 0.f;
    }
    pd_cyc_     = 0.f;
    pd_rnd_     = 0.f;
    rot_period_ = -1.f;
    sig0_      = 0.f;
    led_phase_ = 0.f;
    first_     = true;
}

float Modulator::NextRandom()
{
    // xorshift32 -> uniform in [-1, 1)
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ >> 8) * (2.f / 16777216.f) - 1.f;
}

bool Modulator::Process(size_t n, const ModTargets& t, float (*out)[kLines])
{
    if(n == 0)
        return false;
    const float nf    = static_cast<float>(n);
    const float inv_n = 1.f / nf;

    const float rate        = t.rate_hz > 0.01f ? t.rate_hz : 0.01f;
    const float period_tgt  = sr_ / rate;
    const float pd_cyc_tgt  = t.cyclic_pd > 0.f ? t.cyclic_pd : 0.f;
    const float pd_rnd_tgt  = t.random_pd > 0.f ? t.random_pd : 0.f;
    if(first_)
    {
        period_ = period_tgt;
        pd_cyc_ = pd_cyc_tgt;
        pd_rnd_ = pd_rnd_tgt;
    }
    else
    {
        const float dp = kPeriodSlew * nf;
        period_ += Clamp(period_tgt - period_, -dp, dp);
        // Depth: limit the excursion change (A = PD * P / k) to kAmpSlew.
        const float dc = kAmpSlew * nf * kTwoPi / period_;
        const float dr = kAmpSlew * nf * 3.f / period_;
        pd_cyc_ += Clamp(pd_cyc_tgt - pd_cyc_, -dc, dc);
        pd_rnd_ += Clamp(pd_rnd_tgt - pd_rnd_, -dr, dr);
    }

    const float f_led = sr_ / period_;
    auto        advance_led = [&]() {
        led_phase_ += f_led / (1.f + f_led / kLedMaxHz) * nf / sr_;
        led_phase_ -= std::floor(led_phase_);
    };
    if(!first_ && pd_cyc_ <= 0.f && pd_rnd_ <= 0.f)
    {
        bool idle = true;
        for(int i = 0; i < kLines; i++)
            idle = idle && amp_cyc_[i] <= 0.f && amp_rnd_[i] <= 0.f;
        if(idle)
        {
            // Nothing to do: the phases pause, the excursions are all 0.
            sig0_ = 0.f;
            advance_led();
            return false;
        }
    }

    if(std::fabs(period_ - rot_period_) > kRotTolerance * period_)
    {
        for(int i = 0; i < kLines; i++)
        {
            const float w = kTwoPi * kDetune[i] / period_;
            rot_c_[i]     = std::cos(w);
            rot_s_[i]     = std::sin(w);
        }
        rot_period_ = period_;
    }
    const float* rc = rot_c_;
    const float* rs = rot_s_;

    float rstep[kLines];
    float cyc0[kLines], cyc_inc[kLines], rnd0[kLines], rnd_inc[kLines];
    for(int i = 0; i < kLines; i++)
    {
        // Per-line period; a sine of amplitude A moves at most 2 pi A / P
        // samples per sample, a smoothstep segment between random targets
        // (span up to 2 A) at most 3 A / P.
        const float p = period_ / kDetune[i];
        rstep[i]      = 1.f / p;

        // The cap only changes with Size (bounded speed). The block starts
        // at the last block's excursion (within the last cap) and ramps to
        // one within this block's cap; the loop length ramps linearly too,
        // so the excursion stays within the cap at every sample.
        const float cap   = t.cap[i] > 0.f ? t.cap[i] : 0.f;
        float       a_cyc = pd_cyc_ * p * (1.f / kTwoPi);
        float       a_rnd = pd_rnd_ * p * (1.f / 3.f);
        a_cyc             = a_cyc < cap ? a_cyc : cap;
        a_rnd             = a_rnd < cap ? a_rnd : cap;
        if(first_)
        {
            amp_cyc_[i] = a_cyc;
            amp_rnd_[i] = a_rnd;
        }
        cyc0[i]     = amp_cyc_[i];
        rnd0[i]     = amp_rnd_[i];
        cyc_inc[i]  = (a_cyc - cyc0[i]) * inv_n;
        rnd_inc[i]  = (a_rnd - rnd0[i]) * inv_n;
        amp_cyc_[i] = a_cyc;
        amp_rnd_[i] = a_rnd;
    }
    first_ = false;

    for(size_t s = 0; s < n; s++)
    {
        for(int i = 0; i < kLines; i++)
        {
            const float c = c_[i] * rc[i] - s_[i] * rs[i];
            s_[i]         = s_[i] * rc[i] + c_[i] * rs[i];
            c_[i]         = c;

            ph_[i] += rstep[i];
            if(ph_[i] >= 1.f)
            {
                ph_[i] -= 1.f;
                prev_[i] = next_[i];
                next_[i] = NextRandom();
            }
            const float rnd = prev_[i] + (next_[i] - prev_[i]) * Smoothstep(ph_[i]);

            cyc0[i] += cyc_inc[i];
            rnd0[i] += rnd_inc[i];
            out[s][i] = cyc0[i] * s_[i] + rnd0[i] * rnd;
        }
    }

    // Keep the phasors on the unit circle (first-order 1/sqrt correction).
    for(int i = 0; i < kLines; i++)
    {
        const float g = 1.5f - 0.5f * (c_[i] * c_[i] + s_[i] * s_[i]);
        c_[i] *= g;
        s_[i] *= g;
    }

    const float a0 = amp_cyc_[0] + amp_rnd_[0];
    sig0_          = a0 > 1e-6f ? Clamp(out[n - 1][0] / a0, -1.f, 1.f) : 0.f;
    advance_led();
    return true;
}

bool Shimmer::Init(Arena& arena, float sample_rate)
{
    for(auto& line : line_)
    {
        float* mem = arena.Allocate(kSize);
        if(mem == nullptr)
            return false;
        line.Init(mem, kSize);
    }
    pre_coeff_ = OnePoleTptCoeff(kPreLpHz, sample_rate);
    lp_coeff_  = OnePoleTptCoeff(kPostLpHz, sample_rate);
    hp_coeff_  = 1.f - std::exp(-kTwoPi * kHpHz / sample_rate);
    wrot_c_   = std::cos(kTwoPi / static_cast<float>(kWindow));
    wrot_s_   = std::sin(kTwoPi / static_cast<float>(kWindow));
    Reset();
    return true;
}

void Shimmer::Reset()
{
    for(int c = 0; c < 2; c++)
    {
        pre_[c][0].Reset();
        pre_[c][1].Reset();
        lp_[c].Reset();
        hp_[c] = 0.f;
    }
    count_ = 0;
    wc_    = 1.f;
    ws_    = 0.f;
}

void Shimmer::Process(float& l, float& r, bool active)
{
    float io[2] = {l, r};
    for(int c = 0; c < 2; c++)
    {
        hp_[c] += hp_coeff_ * (io[c] - hp_[c]);
        float x = io[c] - hp_[c];
        x       = pre_[c][0].Process(x, pre_coeff_, 1.f, 0.f);
        x       = pre_[c][1].Process(x, pre_coeff_, 1.f, 0.f);
        line_[c].Write(x);
    }
    if(!active)
    {
        Advance();
        return;
    }
    // Head A sweeps its delay from W+3 down to 3 (read speed 2 = one octave
    // up), head B half a sweep later. Each head jumps back where its window
    // is zero: gA = (1 - cos 2 pi p) / 2, gB = (1 + cos 2 pi p) / 2.
    const uint32_t half = kWindow / 2u;
    const uint32_t cb   = count_ < half ? count_ + half : count_ - half;
    const float    da   = 3.f + static_cast<float>(kWindow - count_);
    const float    db   = 3.f + static_cast<float>(kWindow - cb);
    const float ga = 0.5f - 0.5f * wc_;
    const float gb = 0.5f + 0.5f * wc_;
    for(int c = 0; c < 2; c++)
    {
        const float y = ga * line_[c].ReadHermite(da) + gb * line_[c].ReadHermite(db);
        io[c]         = lp_[c].Process(y, lp_coeff_, 1.f, 0.f);
    }
    l = io[0];
    r = io[1];
    Advance();
}

void Shimmer::Advance()
{
    if(++count_ >= kWindow)
    {
        count_ = 0;
        wc_    = 1.f;
        ws_ = 0.f;
    }
    else
    {
        const float c = wc_ * wrot_c_ - ws_ * wrot_s_;
        ws_           = ws_ * wrot_c_ + wc_ * wrot_s_;
        wc_           = c;
    }
}
} // namespace aether
