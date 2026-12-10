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
// Two stages per (oversampled) sample, both odd-symmetric, so the loop gains
// odd harmonics, mainly the 3rd (the inspiration saturates with a polynomial
// based on the 3rd-degree Chebyshev polynomial, before the feedback matrix):
//  1. Warmth: f(x) = a1 x - c3 x^3, always on. a1 = 1 + c3 k with
//     k = E[x^4] / E[x^2] of this loop's signal: the part of the cubic that
//     correlates with x is cancelled, so the loop gain (decay, held level)
//     stays exactly as set; what remains is the 3rd harmonic and
//     intermodulation, rising with the square of the level. Outside the two
//     turning points the curve stays flat (monotone, C1).
//  2. A bounded curve: exactly linear below a knee, then the cubic soft clip
//     up to a ceiling <= 1 with zero slope (C2 at the knee, see CubicKnee).
// The decimating halfband can ring past the ceiling on hard-clipped, very
// bright input, but never beyond the sum of its impulse responses
// (kOversampledPeakBound): the loop stays bounded for every loop gain
// (Decay goes up to 1.25 per pass).
//   Soft : knee 0.6, ceiling 1 – a backstop; the loop AGC does the work.
//   Warm : lower knee and ceiling – rounder, denser drones.
//   Drive: the whole curve is the cubic soft clip with a low ceiling – the
//          saturator, not the AGC, sets the level of loud tails and drones.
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
    float knee = 0.6f; // linear up to here ...
    float ceil = 1.f;  // ... then the cubic soft clip up to this ceiling
    float c3   = 0.f;  // warmth (level-neutral cubic)

    bool operator!=(const SatCurve& o) const
    {
        return knee != o.knee || ceil != o.ceil || c3 != o.c3;
    }
};

// Curve between a (t = 0) and b (t = 1), parameter by parameter. Knee stays
// below ceiling (both ends satisfy it), so every step is a valid curve: a
// mode switch glides the curve instead of mixing two outputs.
inline SatCurve LerpCurve(const SatCurve& a, const SatCurve& b, float t)
{
    return {a.knee + t * (b.knee - a.knee), a.ceil + t * (b.ceil - a.ceil), a.c3 + t * (b.c3 - a.c3)};
}

// Largest c3 * E[x^2] of the warmth polynomial (see MakeWarmth).
constexpr float kWarmMaxC3M2 = 1.f / 16.f;

// Warmth polynomial of one loop for one block (see above).
struct Warmth
{
    float a1 = 1.f, c3 = 0.f;
    float lim = 1e30f; // turning point (the curve is flat beyond +-lim)
};

// Builds the polynomial from the curve's coefficient and the loop's signal
// moments m2 = E[x^2], m4 = E[x^4].
inline Warmth MakeWarmth(const SatCurve& c, float m2, float m4)
{
    Warmth w;
    const float k = m2 > 1e-12f ? m4 / m2 : 0.f;
    w.c3          = c.c3 > 1e-6f ? c.c3 : 1e-6f;
    // Loud loops: the coefficient shrinks so the turning point stays beyond
    // ~2.5 sigma (Gaussian, a sine is never clipped); flat-topped samples
    // would cost loop gain.
    if(w.c3 * m2 > kWarmMaxC3M2)
        w.c3 = kWarmMaxC3M2 / m2;
    w.a1          = 1.f + w.c3 * k;
    // f'(x) = a1 - 3 c3 x^2 = 0
    w.lim = std::sqrt(w.a1 / (3.f * w.c3));
    return w;
}

inline float Warm(float x, const Warmth& w)
{
    x = x < -w.lim ? -w.lim : (x > w.lim ? w.lim : x);
    return x * (w.a1 - w.c3 * x * x);
}

inline float Saturate(float x, const SatCurve& c)
{
    const float a = std::fabs(x);
    return a <= c.knee ? x : c.ceil * CubicKnee(x / c.ceil, c.knee / c.ceil);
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
