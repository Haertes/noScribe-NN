// Aether Versio – loop saturation with 2x oversampling (Soft / Warm / Drive).
//
// Every loop passes its signal through a bounded saturator once per pass.
// The saturator runs at twice the sample rate: a polyphase IIR halfband
// (two allpass chains, 6 coefficients, own minimax design: passband to
// 20 kHz, > 95 dB stopband from 28 kHz at 96 kHz) interpolates, the curve is
// applied to both samples, and the same halfband decimates. Harmonics the
// curve creates above 24 kHz are removed instead of folding back into the
// audio band, where inside a feedback loop they would recirculate.
//
// Two stages per (oversampled) sample:
//  1. Warmth: f(x) = a1 x + c2 x^2 - c3 x^3 - off, always on. a1 = 1 + c3 k
//     with k = E[x^4] / E[x^2] of this loop's signal, off = c2 E[x^2]: the
//     part of the polynomial that correlates with x is cancelled, so the loop
//     gain (decay, held level) stays exactly as set; what remains are
//     harmonics and intermodulation, rising with the square of the level.
//     Outside the two turning points the curve stays flat (monotone, C1).
//  2. A bounded curve, exactly linear below a knee, approaching a ceiling
//     <= 1 with zero slope (C1).
// The decimating halfband can ring past the ceiling on hard-clipped, very
// bright input, but never beyond the sum of its impulse responses
// (kOversampledPeakBound): the loop stays bounded.
//   Soft : knee 0.6, ceiling 1 – a backstop; the loop AGC does the work.
//   Warm : earlier, asymmetric knees – even harmonics, rounder peaks.
//   Drive: low knees and a low ceiling – the saturator, not the AGC, sets
//          the level of loud tails and drones: dense harmonics, growl.
#pragma once

#include <cmath>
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
    float c3 = 0.f; // warmth: cubic (> 0 rounds peaks) ...
    float c2 = 0.f; // ... and quadratic (even harmonics) coefficient

    bool operator!=(const SatCurve& o) const
    {
        return knee_pos != o.knee_pos || ceil_pos != o.ceil_pos || knee_neg != o.knee_neg
               || ceil_neg != o.ceil_neg || c3 != o.c3 || c2 != o.c2;
    }
};

// Curve between a (t = 0) and b (t = 1), parameter by parameter. Knee stays
// below ceiling (both ends satisfy it), so every step is a valid curve: a
// mode switch glides the curve instead of mixing two outputs.
inline SatCurve LerpCurve(const SatCurve& a, const SatCurve& b, float t)
{
    return {a.knee_pos + t * (b.knee_pos - a.knee_pos), a.ceil_pos + t * (b.ceil_pos - a.ceil_pos),
            a.knee_neg + t * (b.knee_neg - a.knee_neg), a.ceil_neg + t * (b.ceil_neg - a.ceil_neg),
            a.c3 + t * (b.c3 - a.c3),                   a.c2 + t * (b.c2 - a.c2)};
}

// Warmth polynomial of one loop for one block (see above).
struct Warmth
{
    float a1 = 1.f, c2 = 0.f, c3 = 0.f, off = 0.f;
    float lo = -1e30f, hi = 1e30f; // turning points (the curve is flat outside)
};

// Builds the polynomial from the curve's coefficients and the loop's signal
// moments m2 = E[x^2], m4 = E[x^4].
inline Warmth MakeWarmth(const SatCurve& c, float m2, float m4)
{
    Warmth w;
    const float k = m2 > 1e-12f ? m4 / m2 : 0.f;
    w.c3          = c.c3 > 1e-6f ? c.c3 : 1e-6f;
    w.c2          = c.c2;
    w.a1          = 1.f + w.c3 * k;
    w.off         = c.c2 * m2;
    // f'(x) = a1 + 2 c2 x - 3 c3 x^2 = 0
    const float d = std::sqrt(w.c2 * w.c2 + 3.f * w.c3 * w.a1);
    w.lo          = (w.c2 - d) / (3.f * w.c3);
    w.hi          = (w.c2 + d) / (3.f * w.c3);
    return w;
}

inline float Warm(float x, const Warmth& w)
{
    x = x < w.lo ? w.lo : (x > w.hi ? w.hi : x);
    return x * (w.a1 + x * (w.c2 - w.c3 * x)) - w.off;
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

    float Process(float x, const SatCurve& c, const Warmth& w)
    {
        // Interpolate: y[2n] = A0(x), y[2n+1] = A1(x).
        const float se = Saturate(Warm(up0_.Process(x, kHalfbandA0), w), c);
        const float so = Saturate(Warm(up1_.Process(x, kHalfbandA1), w), c);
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
