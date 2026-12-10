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

// A value that follows its target like a mass on a spring: the rate of
// change is limited to `max_slew` units per sample, it reaches full speed
// within `accel_samples` and approaches the target with time constant
// `tau_samples`. Used for delay times (units = samples): the read speed, and
// with it the pitch, bends smoothly however the knob or CV jumps.
class SlewGlide
{
  public:
    void Init(float max_slew, float accel_samples, float tau_samples, float lo, float hi)
    {
        max_slew_ = max_slew;
        accel_    = max_slew / accel_samples;
        inv_tau_  = 1.f / tau_samples;
        lo_       = lo;
        hi_       = hi;
    }

    void Reset(float v)
    {
        x_ = Clamp(v, lo_, hi_);
        v_ = 0.f;
    }

    // Advances by `n` samples towards `target`; returns the new value.
    float Process(float target, size_t n)
    {
        const float nf    = static_cast<float>(n);
        const float v_des = Clamp((target - x_) * inv_tau_, -max_slew_, max_slew_);
        const float dv    = accel_ * nf;
        v_ += Clamp(v_des - v_, -dv, dv);
        const float before = target - x_;
        x_ += v_ * nf;
        if(before * (target - x_) < 0.f)
        {
            // A block longer than the time constant would overshoot: land.
            x_ = target;
            v_ = 0.f;
        }
        if(x_ < lo_ || x_ > hi_)
        {
            x_ = Clamp(x_, lo_, hi_);
            v_ = 0.f;
        }
        return x_;
    }

    float Value() const { return x_; }
    float Velocity() const { return v_; }

  private:
    float max_slew_ = 0.33f;
    float accel_    = 0.001f;
    float inv_tau_  = 0.001f;
    float lo_       = 0.f;
    float hi_       = 1.f;
    float x_        = 0.f;
    float v_        = 0.f;
};

// Median of the last three values: a single outlier (ADC spike) is dropped,
// a real step passes one reading later.
class Median3
{
  public:
    void Reset(float v) { a_ = b_ = v; }

    float Process(float x)
    {
        const float lo = a_ < b_ ? a_ : b_;
        const float hi = a_ < b_ ? b_ : a_;
        a_             = b_;
        b_             = x;
        return x < lo ? lo : (x > hi ? hi : x);
    }

  private:
    float a_ = 0.f, b_ = 0.f;
};

// Maps a pot/CV value so the outer `margin` of travel lands exactly on 0 / 1.
inline float SnapEnds(float v, float margin = 0.015f)
{
    return Clamp((v - margin) / (1.f - 2.f * margin), 0.f, 1.f);
}
} // namespace aether
