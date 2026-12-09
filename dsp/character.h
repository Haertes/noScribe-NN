// Aether Versio – loop saturation with 2x oversampling (Clean / Warm / Drive).
//
// Every loop passes its signal through a bounded saturator once per pass.
// The saturator runs at twice the sample rate: a polyphase IIR halfband
// (two allpass chains, 6 coefficients, own minimax design: passband to
// 20 kHz, > 95 dB stopband from 28 kHz at 96 kHz) interpolates, the curve is
// applied to both samples, and the same halfband decimates. Harmonics the
// curve creates above 24 kHz are removed instead of folding back into the
// audio band, where inside a feedback loop they would recirculate.
//
// All curves are exactly linear below a knee (so held drones stay at their
// level, the loop gain is untouched for normal signals) and approach a
// ceiling <= 1 with zero slope (C1). The decimating halfband can ring past
// the ceiling on hard-clipped, very bright input, but never beyond the sum of
// its impulse responses (kOversampledPeakBound): the loop stays bounded.
//   Clean: knee 0.6, ceiling 1 – a backstop; the loop AGC does the work.
//   Warm : earlier, asymmetric knees – even harmonics, rounder peaks.
//   Drive: low knees and a low ceiling – the saturator, not the AGC, sets
//          the level of loud tails and drones: dense harmonics, growl.
#pragma once

#include <cstddef>

#include "dsp_common.h"
#include "loop_dynamics.h"

namespace aether
{
// One section (a + z^-1) / (1 + a z^-1) per coefficient, at the base rate.
class HalfbandPath
{
  public:
    static constexpr int kSections = 3;

    void Reset()
    {
        for(int i = 0; i < kSections; i++)
            x1_[i] = y1_[i] = 0.f;
    }

    float Process(float x, const float* a)
    {
        for(int i = 0; i < kSections; i++)
        {
            const float y = a[i] * (x - y1_[i]) + x1_[i];
            x1_[i]        = x;
            y1_[i]        = y;
            x             = y;
        }
        return x;
    }

  private:
    float x1_[kSections] = {};
    float y1_[kSections] = {};
};

// Coefficients of the two paths (sorted design values, alternating).
extern const float kHalfbandA0[HalfbandPath::kSections];
extern const float kHalfbandA1[HalfbandPath::kSections];
// Group delay of an up/down pair at low frequencies, in base-rate samples.
constexpr float kOversamplingDelay = 3.19f;
// Upper bound of |OversampledSaturator output| for a ceiling of 1: half the
// summed L1 norms of the two decimator paths (a first-order allpass section
// has L1 norm 1 + 2|a|): 0.5 * (4.34 + 7.51).
constexpr float kOversampledPeakBound = 5.93f;

struct SatCurve
{
    float knee_pos, ceil_pos, knee_neg, ceil_neg;

    bool operator!=(const SatCurve& o) const
    {
        return knee_pos != o.knee_pos || ceil_pos != o.ceil_pos || knee_neg != o.knee_neg
               || ceil_neg != o.ceil_neg;
    }
};

// Curve between a (t = 0) and b (t = 1), parameter by parameter. Knee stays
// below ceiling (both ends satisfy it), so every step is a valid curve: a
// mode switch glides the curve instead of mixing two outputs.
inline SatCurve LerpCurve(const SatCurve& a, const SatCurve& b, float t)
{
    return {a.knee_pos + t * (b.knee_pos - a.knee_pos), a.ceil_pos + t * (b.ceil_pos - a.ceil_pos),
            a.knee_neg + t * (b.knee_neg - a.knee_neg), a.ceil_neg + t * (b.ceil_neg - a.ceil_neg)};
}

inline float Saturate(float x, const SatCurve& c)
{
    if(x >= 0.f)
        return x <= c.knee_pos ? x : c.ceil_pos * SoftKnee(x / c.ceil_pos, c.knee_pos / c.ceil_pos);
    return x >= -c.knee_neg ? x : c.ceil_neg * SoftKnee(x / c.ceil_neg, c.knee_neg / c.ceil_neg);
}

// Per-loop oversampled saturator.
class OversampledSaturator
{
  public:
    void Reset()
    {
        up0_.Reset();
        up1_.Reset();
        dn0_.Reset();
        dn1_.Reset();
        odd1_ = 0.f;
    }

    float Process(float x, const SatCurve& c)
    {
        // Interpolate: y[2n] = A0(x), y[2n+1] = A1(x).
        const float se = Saturate(up0_.Process(x, kHalfbandA0), c);
        const float so = Saturate(up1_.Process(x, kHalfbandA1), c);
        // Decimate: y[n] = (A0(u[2n]) + A1(u[2n-1])) / 2.
        const float y = 0.5f * (dn0_.Process(se, kHalfbandA0) + dn1_.Process(odd1_, kHalfbandA1));
        odd1_         = so;
        return y;
    }

  private:
    HalfbandPath up0_, up1_, dn0_, dn1_;
    float        odd1_ = 0.f;
};
} // namespace aether
