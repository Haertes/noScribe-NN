// Aether Versio – small filters used by Absorb: Schroeder allpass with a
// fractional (gliding) delay, and the per-line damping shelf.
#pragma once

#include <cmath>
#include <cstddef>

#include "delay_line.h"
#include "dsp_common.h"

namespace aether
{
// Schroeder allpass  H(z) = (z^-M - g) / (1 - g z^-M), lossless for |g| < 1.
// The delay M is fractional so it can glide with Size (6-point Lagrange,
// |H_interp| <= 1, so the inner loop stays stable for |g| < 1).
// With g = 0 it is a plain delay of M samples: the timing does not change
// when the diffusion amount changes, only the smearing does.
class Allpass
{
  public:
    void Init(float* buffer, size_t size) { line_.Init(buffer, size); }

    size_t Size() const { return line_.Size(); }

    // `delay` must be within 3 .. Size() - 3.
    float Process(float x, float delay, float g)
    {
        const float s = line_.ReadLagrange6(delay);
        const float v = x + g * s;
        line_.Write(v);
        return s - g * v;
    }

  private:
    DelayLine line_;
};

// Coefficient G = t / (1 + t), t = tan(pi fc / fs), of a zero-delay-feedback
// one-pole (exact bilinear response, gain 0 at Nyquist).
inline float OnePoleTptCoeff(float corner_hz, float sample_rate)
{
    const float fc = Clamp(corner_hz, 1.f, 0.45f * sample_rate);
    const float t  = std::tan(kPi * fc / sample_rate);
    return t / (1.f + t);
}

// First-order damping shelf: gain `g_lo` below the corner, `g_hi` above
// (exactly at DC and Nyquist, monotonic in between, so |H| <= max(g_lo, g_hi)).
//   out = g_hi * x + (g_lo - g_hi) * lowpass(x)
class DampingShelf
{
  public:
    void Reset() { s_ = 0.f; }

    float Process(float x, float coeff, float g_lo, float g_hi)
    {
        const float v  = (x - s_) * coeff;
        const float lp = v + s_;
        s_             = lp + v;
        return g_hi * x + (g_lo - g_hi) * lp;
    }

  private:
    float s_ = 0.f;
};
} // namespace aether
