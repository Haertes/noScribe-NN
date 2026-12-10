#include "modulation.h"

#include <cmath>

namespace aether
{
namespace
{
// Per-line rate factors: the sines drift against each other (+-5 %), the
// grain clocks a little less (+-3 %).
constexpr float kDetune[8]      = {1.000f, 0.957f, 1.043f, 0.971f,
                                   1.029f, 0.949f, 1.012f, 1.053f};
constexpr float kGrainDetune[8] = {1.000f, 0.971f, 1.029f, 0.988f,
                                   1.012f, 0.977f, 1.023f, 0.994f};
// Largest change of an excursion per sample caused by Depth, in samples of
// the longest line: a fast Depth move glides instead of jerking every read
// head at once (0.05 = 5 % pitch at most).
constexpr float kAmpSlew = 0.05f;
// Largest change of the period per sample when Speed jumps (CV).
constexpr float kPeriodSlew = 2.f;
// The phasor rotations are recomputed when the period has moved by more
// than this share (0.2 % rate error is inaudible; saves the trig calls
// while the knob only jitters).
constexpr float kRotTolerance = 0.002f;
// Grain crossfade time: short, so every grain change leaves a little grit
// (rough, like the inspiration's fast grains) without a hard click, and the
// loop rarely sums two grains (their sum loses power where they are
// unrelated). Slow grains fade over at least 2 % of the grain (a smooth
// change of the room).
constexpr float kGrainFadeSec = 0.0015f;
// Grain lengths vary at random between 1/2 and 2x (2^(+-kGrainJitter)): the
// grain changes come irregularly, so the grit sounds noisy, not buzzing.
constexpr float kGrainJitter = 1.f;
// Fast grains get smoother: above kGrainSmoothFromHz the fade grows towards
// the whole grain and the length jitter fades out, reaching full overlap at
// the top of the Speed range. With 1.5 ms fades and random lengths up there,
// several hundred changes per second turned a tone into broadband crackle
// (listening test: "broken"); full overlap leaves the smooth noise sidebands
// the inspiration describes for fast grains. The blend follows the cube of
// the octave position, so the roughness still rises steadily with Speed.
constexpr float kGrainSmoothFromHz = 45.f;
constexpr float kGrainSmoothToHz   = 256.f;
// LED: rate f is shown as f / (1 + f / kLedMaxHz): true at slow rates,
// approaching kLedMaxHz at fast ones.
constexpr float kLedMaxHz = 6.f;
// Shimmer band limits (see modulation.h).
constexpr float kHpHz     = 150.f;
constexpr float kPreLpHz  = 5000.f;
constexpr float kPostLpHz = 8000.f;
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
        // Grain clocks staggered by a quarter of the grain spacing per line.
        gph_[i] = static_cast<float>(i) / (4.f * kLines);
        gjit_[i] = 1.f;
        gfade_[i] = 0.f;
        for(int k = 0; k < kGrainLayers; k++)
            grand_[i][k] = 0.5f * NextRandom();
    }
    cyc_        = 0.f;
    cyc_eff_    = 0.f;
    grain_      = 0.f;
    rot_period_ = -1.f;
    sig0_       = 0.f;
    led_phase_  = 0.f;
    first_      = true;
    gfade_set_  = false;
}

float Modulator::NextRandom()
{
    // xorshift32 -> uniform in [-1, 1)
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ >> 8) * (2.f / 16777216.f) - 1.f;
}

ModMode Modulator::Process(size_t n, const ModTargets& t, ModFrame* out)
{
    if(n == 0)
        return ModMode::kOff;
    const float nf    = static_cast<float>(n);
    const float inv_n = 1.f / nf;

    const float rate       = t.rate_hz > 0.01f ? t.rate_hz : 0.01f;
    const float period_tgt = sr_ / rate;
    const float cyc_tgt    = Clamp(t.cyclic, 0.f, 1.f);
    const float grain_tgt  = Clamp(t.grain, 0.f, 1.f);
    const float cyc0 = cyc_eff_, grain0 = grain_;
    if(first_)
    {
        period_ = period_tgt;
        cyc_    = cyc_tgt;
        grain_  = grain_tgt;
    }
    else
    {
        const float dp = kPeriodSlew * nf;
        period_ += Clamp(period_tgt - period_, -dp, dp);
        // Excursion = 0.5 * depth * delay (sine) resp. up to that (grains).
        const float dd = 2.f * kAmpSlew * nf / (t.max_delay > 1.f ? t.max_delay : 1.f);
        cyc_ += Clamp(cyc_tgt - cyc_, -dd, dd);
        grain_ += Clamp(grain_tgt - grain_, -dd, dd);
    }
    {
        // Peak speed of a sine: 0.5 * depth * delay * 2 pi / period, capped
        // for the period as it is now (it glides after a Speed jump).
        const float cap = 2.f * kModMaxPitch * period_ / (kTwoPi * (t.max_delay > 1.f ? t.max_delay : 1.f));
        cyc_eff_        = cyc_ < cap ? cyc_ : cap;
    }
    const float cyc_start   = first_ ? cyc_eff_ : cyc0;
    const float grain_start = first_ ? grain_ : grain0;
    first_                  = false;

    const float f_led       = sr_ / period_;
    auto        advance_led = [&]() {
        led_phase_ += f_led / (1.f + f_led / kLedMaxHz) * nf / sr_;
        led_phase_ -= std::floor(led_phase_);
    };
    const bool grains = grain_ > 0.f || grain_start > 0.f;
    if(!grains && cyc_eff_ <= 0.f && cyc_start <= 0.f)
    {
        // Nothing to do: the phases pause, all excursions are 0.
        sig0_ = 0.f;
        advance_led();
        return ModMode::kOff;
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

    // Sine depth ramps over the block (peak = half the peak-to-peak share).
    float       cyc      = 0.5f * cyc_start;
    const float cyc_step = 0.5f * (cyc_eff_ - cyc_start) * inv_n;

    if(!grains)
    {
        for(size_t s = 0; s < n; s++)
        {
            cyc += cyc_step;
            for(int i = 0; i < kLines; i++)
            {
                const float c = c_[i] * rot_c_[i] - s_[i] * rot_s_[i];
                s_[i]         = s_[i] * rot_c_[i] + c_[i] * rot_s_[i];
                c_[i]         = c;
                out[s].off[i][0] = cyc * s_[i];
            }
        }
        sig0_ = s_[0];
    }
    else
    {
        // Grain clock: one phase per line, a full cycle spans four grains
        // (layers 0..3 in turn). A grain plays alone for most of its quarter
        // and fades into the next one at the end (raised-cosine shape,
        // smoothstep). A layer takes its new random delay when the grain
        // before it starts, long after it went silent; each new grain also
        // draws its own length (clock speed gjit_).
        float ginc[kLines];
        for(int i = 0; i < kLines; i++)
            ginc[i] = 0.25f * kGrainDetune[i] / period_;
        // Fade length as a share of a grain of nominal length, growing to
        // the whole grain at fast rates (see kGrainSmoothFromHz); the length
        // jitter shrinks alike.
        const float rate_now = sr_ / period_;
        float       smooth   = Clamp(std::log(rate_now * (1.f / kGrainSmoothFromHz))
                                       * (1.f / std::log(kGrainSmoothToHz / kGrainSmoothFromHz)),
                                   0.f, 1.f);
        smooth                = smooth * smooth * smooth;
        const float fade_base = kGrainFadeSec * rate_now;
        const float fade0     = fade_base < 1.f ? fade_base + (1.f - fade_base) * smooth : fade_base;
        const float jitter    = kGrainJitter * 0.6931472f * (1.f - smooth);
        // Each grain keeps the fade it started with: a Speed jump never
        // changes the weights in the middle of a grain.
        if(!gfade_set_)
        {
            for(int i = 0; i < kLines; i++)
                gfade_[i] = fade0;
            gfade_set_ = true;
        }
        float       spread      = grain_start;
        const float spread_step = (grain_ - grain_start) * inv_n;
        for(size_t s = 0; s < n; s++)
        {
            cyc += cyc_step;
            spread += spread_step;
            ModFrame& f = out[s];
            for(int i = 0; i < kLines; i++)
            {
                float cy = 0.f;
                if(cyc != 0.f)
                {
                    const float c = c_[i] * rot_c_[i] - s_[i] * rot_s_[i];
                    s_[i]         = s_[i] * rot_c_[i] + c_[i] * rot_s_[i];
                    c_[i]         = c;
                    cy            = cyc * s_[i];
                }
                const float prev = gph_[i];
                float       ph   = prev + ginc[i] * gjit_[i];
                if(ph >= 1.f)
                    ph -= 1.f;
                const float q4 = 4.f * ph;
                const int   q  = static_cast<int>(q4) & 3;
                if(q != (static_cast<int>(4.f * prev) & 3))
                {
                    grand_[i][(q + 1) & 3] = 0.5f * NextRandom();
                    gjit_[i]  = std::exp(jitter * NextRandom()); // 2^(+-jitter)
                    gfade_[i] = fade0;
                }
                gph_[i] = ph;

                // A shorter grain (faster clock) fades over a larger share.
                const float fade = Clamp(gfade_[i] * gjit_[i], 0.02f, 1.f);
                const float u    = q4 - static_cast<float>(q);
                float       x    = (u - (1.f - fade)) / fade;
                x             = x > 0.f ? x : 0.f;
                const float wn = x * x * (3.f - 2.f * x);
                for(int k = 0; k < kGrainLayers; k++)
                    f.w[i][k] = 0.f;
                f.w[i][q]           = 1.f - wn;
                f.w[i][(q + 1) & 3] = wn;
                for(int k = 0; k < kGrainLayers; k++)
                    f.off[i][k] = cy + spread * grand_[i][k];
            }
        }
        const ModFrame& last = out[n - 1];
        float           pos  = 0.f;
        for(int k = 0; k < kGrainLayers; k++)
            pos += last.w[0][k] * grand_[0][k];
        sig0_ = Clamp(2.f * pos, -1.f, 1.f);
    }

    // Keep the phasors on the unit circle (first-order 1/sqrt correction).
    for(int i = 0; i < kLines; i++)
    {
        const float g = 1.5f - 0.5f * (c_[i] * c_[i] + s_[i] * s_[i]);
        c_[i] *= g;
        s_[i] *= g;
    }

    advance_led();
    return grains ? ModMode::kGrains : ModMode::kSingle;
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
