#include "fdn.h"

#include <cmath>

namespace aether
{
namespace
{
// Loop scaling ("loop units"): the saturator ceiling is 1.0.
constexpr float kInputGain   = 0.5f;  // full-scale input -> ~0.2 per line
constexpr float kAgcRms      = 0.3f;  // default per-line RMS where the AGC starts
constexpr float kAgcAttackMs = 10.f;
constexpr float kAgcRelMs    = 300.f;
constexpr float kLoopKnee    = 0.6f;  // saturator is linear below this
constexpr float kDcHz        = 1.f; // 250 Hz loses < 0.0001 dB per pass
// Glide damping: while Size shrinks, every mode in the loop is pushed up in
// frequency (coordinated Doppler); a per-line lowpass that is only active
// while shrinking absorbs content before it folds back above Nyquist.
// Coefficient 1.0 = exact bypass (static or growing Size).
constexpr float kGlideLpMinCoeff = 0.35f; // ~3.4 kHz one-pole at full speed
constexpr float kInvSqrt8    = 0.35355339f;

// Input injection vectors (unit length, mutually orthogonal; mono input
// L = R and side signals L = -R still reach every line).
constexpr float kInL[Fdn::kLines] = {-0.631453f, -0.414345f, 0.392164f,  -0.199606f,
                                      0.200317f,  -0.142942f, -0.199799f, -0.368064f};
constexpr float kInR[Fdn::kLines] = {-0.372903f, 0.156624f,  -0.134061f, 0.356482f,
                                      -0.567828f, 0.415317f,  -0.429355f, -0.109990f};

// Output tap sign patterns (orthogonal -> decorrelated, wide stereo tail).
constexpr float kOutL[Fdn::kLines] = {kInvSqrt8, -kInvSqrt8, kInvSqrt8,  kInvSqrt8,
                                       -kInvSqrt8, kInvSqrt8, -kInvSqrt8, -kInvSqrt8};
constexpr float kOutR[Fdn::kLines] = {kInvSqrt8, kInvSqrt8,  -kInvSqrt8, kInvSqrt8,
                                       kInvSqrt8, -kInvSqrt8, -kInvSqrt8, -kInvSqrt8};

inline void Hadamard8(float* x)
{
    for(int h = 1; h < Fdn::kLines; h <<= 1)
    {
        for(int i = 0; i < Fdn::kLines; i += 2 * h)
        {
            for(int j = i; j < i + h; j++)
            {
                const float a = x[j];
                const float b = x[j + h];
                x[j]          = a + b;
                x[j + h]      = a - b;
            }
        }
    }
}
} // namespace

const float Fdn::kRatios[Fdn::kLines] = {0.597535f, 0.713604f, 0.784277f, 0.878319f,
                                         0.963101f, 1.220277f, 1.349049f, 1.493838f};

bool Fdn::Init(Arena& arena, float sample_rate)
{
    for(int i = 0; i < kLines; i++)
    {
        float* mem = arena.Allocate(kLineSize);
        if(mem == nullptr)
            return false;
        lines_[i].Init(mem, kLineSize);
        dc_[i].Init(kDcHz, sample_rate);
    }
    sr_ = sample_rate;
    agc_.Init(sample_rate, kAgcAttackMs, kAgcRelMs, kAgcRms);
    ResetState();
    return true;
}

void Fdn::ResetState()
{
    for(int i = 0; i < kLines; i++)
    {
        dc_[i].Reset();
        gain_[i]     = 0.f;
        glide_lp_[i] = 0.f;
    }
    agc_.Reset();
    agc_min_     = 1.f;
    first_block_ = true;
}

void Fdn::SetLoopHighpass(float hz)
{
    for(auto& dc : dc_)
        dc.Init(hz < kDcHz ? kDcHz : hz, sr_);
}

float Fdn::LoopRms() const
{
    return std::sqrt(agc_.Envelope());
}

void Fdn::Process(const float* in_l,
                  const float* in_r,
                  float*       wet_l,
                  float*       wet_r,
                  size_t       n,
                  float        mean_length,
                  float        db_per_sample)
{
    if(n == 0)
        return;

    // Target gains for the end of this block.
    float g_end[kLines];
    for(int i = 0; i < kLines; i++)
    {
        const float len = kRatios[i] * mean_length;
        g_end[i]        = std::pow(10.f, db_per_sample * len * 0.05f);
    }
    if(first_block_)
    {
        mean_len_ = mean_length;
        for(int i = 0; i < kLines; i++)
            gain_[i] = g_end[i];
        first_block_ = false;
    }

    const float inv_n    = 1.f / static_cast<float>(n);
    const float len_step = (mean_length - mean_len_) * inv_n;

    // Shrink speed of the longest line, normalised to the slew limit.
    const float shrink   = Clamp(-len_step * kRatios[kLines - 1] / (0.5f), 0.f, 1.f);
    const float glide_a  = 1.f - (1.f - kGlideLpMinCoeff) * shrink;
    float       g_step[kLines];
    for(int i = 0; i < kLines; i++)
        g_step[i] = (g_end[i] - gain_[i]) * inv_n;

    float len = mean_len_;
    float g[kLines];
    for(int i = 0; i < kLines; i++)
        g[i] = gain_[i];

    float agc_min = 1.f;

    for(size_t s = 0; s < n; s++)
    {
        len += len_step;

        float y[kLines];
        if(interp_ == Interp::kLagrange6)
        {
            for(int i = 0; i < kLines; i++)
                y[i] = lines_[i].ReadLagrange6(kRatios[i] * len);
        }
        else
        {
            for(int i = 0; i < kLines; i++)
                y[i] = lines_[i].ReadHermite(kRatios[i] * len);
        }

        float wl = 0.f, wr = 0.f, power = 0.f;
        for(int i = 0; i < kLines; i++)
        {
            wl += kOutL[i] * y[i];
            wr += kOutR[i] * y[i];
            power += y[i] * y[i];
        }
        wet_l[s] = wl;
        wet_r[s] = wr;

        const float agc = agc_.Process(power * (1.f / kLines));
        agc_min         = agc < agc_min ? agc : agc_min;

        float z[kLines];
        for(int i = 0; i < kLines; i++)
        {
            g[i] += g_step[i];
            glide_lp_[i] += glide_a * (y[i] - glide_lp_[i]);
            z[i] = SoftKnee(dc_[i].Process(glide_lp_[i]) * g[i] * agc, kLoopKnee);
        }

        Hadamard8(z);

        const float xl = kInputGain * in_l[s];
        const float xr = kInputGain * in_r[s];
        for(int i = 0; i < kLines; i++)
            lines_[i].Write(kInvSqrt8 * z[i] + kInL[i] * xl + kInR[i] * xr);
    }

    mean_len_ = mean_length;
    for(int i = 0; i < kLines; i++)
        gain_[i] = g_end[i];
    agc_min_ = agc_min;
}
} // namespace aether
