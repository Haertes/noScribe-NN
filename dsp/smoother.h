// Aether Versio – parameter smoothing.
//
// Controls arrive once per audio block (the hardware scans the ADC per block).
// They are smoothed at block rate and then ramped linearly per sample inside
// the block, so no parameter ever steps.
#pragma once

#include <cmath>
#include <cstddef>

#include "dsp_common.h"

namespace aether
{
// Coefficient of a one-pole lowpass with cutoff `hz` updated every `dt` s.
inline float OnePoleCoeff(float hz, float dt)
{
    return 1.f - std::exp(-kTwoPi * hz * dt);
}

class OnePole
{
  public:
    void  Reset(float v) { s_ = v; }
    float Process(float x, float coeff)
    {
        s_ += coeff * (x - s_);
        return s_;
    }
    float Value() const { return s_; }

  private:
    float s_ = 0.f;
};

// Two cascaded one-poles whose cutoff rises with the difference between the
// stages: at rest the cutoff is `base_hz` (suppresses ADC noise that would
// otherwise be heard as pitch wobble on Size / Pre-Delay), during fast moves
// it opens up to `max_hz` so sweeps and CV still track quickly.
class DynamicSmoother
{
  public:
    void Init(float base_hz, float max_hz, float sensitivity_hz_per_unit)
    {
        base_hz_ = base_hz;
        max_hz_  = max_hz;
        sens_    = sensitivity_hz_per_unit;
    }

    void Reset(float v) { s1_ = s2_ = v; }

    float Process(float x, float dt)
    {
        const float band = std::fabs(s1_ - s2_);
        const float hz   = std::fmin(max_hz_, base_hz_ + sens_ * band);
        const float c    = OnePoleCoeff(hz, dt);
        s1_ += c * (x - s1_);
        s2_ += c * (s1_ - s2_);
        return s2_;
    }

    float Value() const { return s2_; }

  private:
    float base_hz_ = 1.f;
    float max_hz_  = 150.f;
    float sens_    = 15000.f;
    float s1_      = 0.f;
    float s2_      = 0.f;
};

// Per-sample linear ramp from the previous block's value to the new one.
class Ramp
{
  public:
    void Reset(float v) { cur_ = target_ = v; inc_ = 0.f; }

    void Start(float target, size_t samples)
    {
        cur_    = target_;
        target_ = target;
        inc_    = samples > 0 ? (target_ - cur_) / static_cast<float>(samples)
                              : 0.f;
    }

    // Call once per sample; returns the next value (reaches target on the
    // last sample of the block).
    float Next()
    {
        cur_ += inc_;
        return cur_;
    }

    float Target() const { return target_; }

  private:
    float cur_    = 0.f;
    float target_ = 0.f;
    float inc_    = 0.f;
};

// Maps a pot/CV value so the outer `margin` of travel lands exactly on 0 / 1.
inline float SnapEnds(float v, float margin = 0.015f)
{
    return Clamp((v - margin) / (1.f - 2.f * margin), 0.f, 1.f);
}
} // namespace aether
