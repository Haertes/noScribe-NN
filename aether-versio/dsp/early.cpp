#include "early.h"

namespace aether
{
namespace
{
// Diffuser stage lengths relative to the mean loop length.
constexpr float kDiffLen[2][InputDiffuser::kStages] = {
    {0.0313f, 0.0471f, 0.0727f, 0.1093f},
    {0.0337f, 0.0509f, 0.0683f, 0.1171f},
};

struct Tap
{
    float time; // relative to the mean loop length
    int   src;  // 0 = left input, 1 = right input
    float gain;
};

// Sum of squared gains ~1 per output.
constexpr Tap kTapsL[EarlyReflections::kTaps] = {
    {0.023f, 0, 0.55f}, {0.071f, 1, -0.48f}, {0.137f, 0, 0.42f},
    {0.229f, 1, -0.36f}, {0.347f, 0, 0.30f}, {0.493f, 1, -0.24f},
};
constexpr Tap kTapsR[EarlyReflections::kTaps] = {
    {0.031f, 1, 0.55f}, {0.083f, 0, -0.48f}, {0.151f, 1, 0.42f},
    {0.211f, 0, -0.36f}, {0.379f, 1, 0.30f}, {0.457f, 0, -0.24f},
};

inline float MaxF(float a, float b)
{
    return a > b ? a : b;
}
} // namespace

bool InputDiffuser::Init(Arena& arena)
{
    for(auto& chain : ap_)
    {
        for(auto& ap : chain)
        {
            float* mem = arena.Allocate(kApSize);
            if(mem == nullptr)
                return false;
            ap.Init(mem, kApSize);
        }
    }
    first_ = true;
    return true;
}

void InputDiffuser::Process(float* l, float* r, size_t n, float mean_length, float gain)
{
    if(n == 0)
        return;
    if(first_)
    {
        len_   = mean_length;
        gain_  = gain;
        first_ = false;
    }
    const float inv_n    = 1.f / static_cast<float>(n);
    const float len_step = (mean_length - len_) * inv_n;
    const float g_step   = (gain - gain_) * inv_n;
    float       len      = len_;
    float       g        = gain_;
    for(size_t s = 0; s < n; s++)
    {
        len += len_step;
        g += g_step;
        float xl = l[s], xr = r[s];
        for(int k = 0; k < kStages; k++)
        {
            xl = ap_[0][k].Process(xl, MaxF(3.f, kDiffLen[0][k] * len), g);
            xr = ap_[1][k].Process(xr, MaxF(3.f, kDiffLen[1][k] * len), g);
        }
        l[s] = xl;
        r[s] = xr;
    }
    len_  = mean_length;
    gain_ = gain;
}

bool EarlyReflections::Init(Arena& arena, float sample_rate)
{
    for(auto& line : line_)
    {
        float* mem = arena.Allocate(kSize);
        if(mem == nullptr)
            return false;
        line.Init(mem, kSize);
    }
    sr_ = sample_rate;
    Reset();
    return true;
}

void EarlyReflections::Reset()
{
    for(auto& sh : shelf_)
        sh.Reset();
    first_ = true;
}

void EarlyReflections::Process(const float* in_l,
                               const float* in_r,
                               float*       out_l,
                               float*       out_r,
                               size_t       n,
                               float        mean_length,
                               float        damp_hz,
                               float        hf_gain)
{
    if(n == 0)
        return;
    const float coeff_end = OnePoleTptCoeff(damp_hz, sr_);
    if(first_)
    {
        len_   = mean_length;
        coeff_ = coeff_end;
        hf_    = hf_gain;
        first_ = false;
    }
    const float inv_n      = 1.f / static_cast<float>(n);
    const float len_step   = (mean_length - len_) * inv_n;
    const float coeff_step = (coeff_end - coeff_) * inv_n;
    const float hf_step    = (hf_gain - hf_) * inv_n;
    float       len = len_, coeff = coeff_, hf = hf_;
    for(size_t s = 0; s < n; s++)
    {
        len += len_step;
        coeff += coeff_step;
        hf += hf_step;
        line_[0].Write(in_l[s]);
        line_[1].Write(in_r[s]);
        // Read after the write: delay d returns the input of d samples ago.
        float l = 0.f, r = 0.f;
        for(int k = 0; k < kTaps; k++)
        {
            l += kTapsL[k].gain * line_[kTapsL[k].src].ReadHermite(MaxF(2.f, kTapsL[k].time * len));
            r += kTapsR[k].gain * line_[kTapsR[k].src].ReadHermite(MaxF(2.f, kTapsR[k].time * len));
        }
        out_l[s] = shelf_[0].Process(l, coeff, 1.f, hf);
        out_r[s] = shelf_[1].Process(r, coeff, 1.f, hf);
    }
    len_   = mean_length;
    coeff_ = coeff_end;
    hf_    = hf_gain;
}
} // namespace aether
