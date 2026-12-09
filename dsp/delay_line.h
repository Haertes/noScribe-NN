// Aether Versio – circular delay line with fractional reads.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace aether
{
class DelayLine
{
  public:
    // `size` must be a power of two; `buffer` must hold `size` floats.
    void Init(float* buffer, size_t size)
    {
        buf_  = buffer;
        mask_ = static_cast<uint32_t>(size - 1u);
        w_    = 0;
    }

    size_t Size() const { return static_cast<size_t>(mask_) + 1u; }

    void Write(float x)
    {
        buf_[w_] = x;
        w_       = (w_ + 1u) & mask_;
    }

    // Sample written `d` samples ago (d >= 1: 1 = most recent write).
    float ReadInt(uint32_t d) const { return buf_[(w_ - d) & mask_]; }

    // 4-point, 3rd-order Hermite (Catmull-Rom) interpolation.
    // `delay` counts samples back from the next write position, so a read
    // followed by a write of the same sample gives a loop of exactly `delay`
    // samples. Valid for 2 <= delay <= Size() - 2.
    float ReadHermite(float delay) const
    {
        const float    fl   = std::floor(delay);
        const uint32_t di   = static_cast<uint32_t>(fl);
        const float    t    = 1.f - (delay - fl); // position between x0 and x1
        const uint32_t i    = w_ - di - 1u;
        const float    xm1  = buf_[(i - 1u) & mask_];
        const float    x0   = buf_[i & mask_];
        const float    x1   = buf_[(i + 1u) & mask_];
        const float    x2   = buf_[(i + 2u) & mask_];
        const float    c1   = 0.5f * (x1 - xm1);
        const float    c2   = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
        const float    c3   = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    // 6-point Lagrange interpolation (5th order). |H| <= 1 like Hermite, but
    // about 3x less high-frequency loss (10 kHz: -0.17 dB vs -0.53 dB per
    // read in the worst case). Valid for 3 <= delay <= Size() - 3.
    float ReadLagrange6(float delay) const
    {
        const float    fl = std::floor(delay);
        const uint32_t di = static_cast<uint32_t>(fl);
        const float    t  = 1.f - (delay - fl);
        const uint32_t i  = w_ - di - 1u;
        // Taps at offsets -2..3 around x0 = buf[i].
        const float d0 = t + 2.f, d1 = t + 1.f, d2 = t, d3 = t - 1.f, d4 = t - 2.f,
                    d5 = t - 3.f;
        const float p01 = d0 * d1, p012 = p01 * d2, p0123 = p012 * d3;
        const float s45 = d4 * d5, s345 = d3 * s45, s2345 = d2 * s345;
        const float c0  = d1 * s2345 * (-1.f / 120.f);
        const float c1  = d0 * s2345 * (1.f / 24.f);
        const float c2  = p01 * s345 * (-1.f / 12.f);
        const float c3  = p012 * s45 * (1.f / 12.f);
        const float c4  = p0123 * d5 * (-1.f / 24.f);
        const float c5  = p0123 * d4 * (1.f / 120.f);
        return c0 * buf_[(i - 2u) & mask_] + c1 * buf_[(i - 1u) & mask_]
               + c2 * buf_[i & mask_] + c3 * buf_[(i + 1u) & mask_]
               + c4 * buf_[(i + 2u) & mask_] + c5 * buf_[(i + 3u) & mask_];
    }

    // Linear interpolation (used for comparison measurements only).
    float ReadLinear(float delay) const
    {
        const float    fl = std::floor(delay);
        const uint32_t di = static_cast<uint32_t>(fl);
        const float    f  = delay - fl;
        const float    a  = buf_[(w_ - di) & mask_];
        const float    b  = buf_[(w_ - di - 1u) & mask_];
        return a + (b - a) * f;
    }

  private:
    float*   buf_  = nullptr;
    uint32_t mask_ = 0;
    uint32_t w_    = 0;
};
} // namespace aether
