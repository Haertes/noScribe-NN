// Aether Versio – building blocks that keep the feedback loop safe:
// DC blocker, bounded soft saturator and the loop-energy AGC.
#pragma once

#include <cmath>

#include "dsp_common.h"

namespace aether
{
// First-order DC blocker (highpass). A very low corner keeps the bass of long
// tails: at 4 Hz the extra loss at 40 Hz is ~0.004 dB per pass.
// The (1 + r) / 2 factor normalises the gain to exactly 1 at Nyquist; the
// textbook form peaks slightly above 1 at high frequencies, which inside a
// loop with gain 1 (hold) makes the top end grow without bound.
class DcBlocker
{
  public:
    void Init(float corner_hz, float sample_rate)
    {
        r_ = 1.f - kTwoPi * corner_hz / sample_rate;
        g_ = 0.5f * (1.f + r_);
    }
    void  Reset() { x1_ = y1_ = 0.f; }
    float Process(float x)
    {
        const float y = g_ * (x - x1_) + r_ * y1_;
        x1_           = x;
        y1_           = y;
        return y;
    }

  private:
    float r_  = 0.9995f;
    float g_  = 0.99975f;
    float x1_ = 0.f;
    float y1_ = 0.f;
};

// Identity below `knee`, then a quadratic knee that meets the ceiling 1.0 with
// zero slope at |x| = 2 - knee (C1-continuous). |output| <= 1 for every input,
// which bounds the energy of the feedback loop whatever the loop gain is.
inline float SoftKnee(float x, float knee)
{
    const float a = std::fabs(x);
    if(a <= knee)
        return x;
    float y = 1.f;
    if(a < 2.f - knee)
    {
        const float u = a - knee;
        y             = a - u * u / (4.f * (1.f - knee));
    }
    return x < 0.f ? -y : y;
}

// Identity below `knee`, then the cubic soft clip u - 4 u^3 / (27 (1 - knee)^2)
// (u = |x| - knee) up to the ceiling 1.0, reached with zero slope at
// |x| = knee + 1.5 (1 - knee); flat beyond. The join at the knee is C2
// (no curvature step), and a sine driven into the cubic part gains mainly a
// 3rd harmonic. With knee 0 it is the classic cubic soft clip
// x - 4 x^3 / 27. |output| <= 1 for every input.
inline float CubicKnee(float x, float knee)
{
    const float a = std::fabs(x);
    if(a <= knee)
        return x;
    const float w = 1.f - knee;
    const float u = a - knee;
    float       y = 1.f;
    if(u < 1.5f * w)
        y = knee + u - u * u * u * (4.f / 27.f) / (w * w);
    return x < 0.f ? -y : y;
}

// Same curve with an arbitrary ceiling.
inline float SoftKneeCeiling(float x, float knee, float ceiling)
{
    return ceiling * SoftKnee(x / ceiling, knee / ceiling);
}

// Automatic gain control on the loop energy (mean power per line). It acts
// like a feedback compressor inside the loop: when infinite decay or bloom
// (loop gain > 1) drives the energy above the threshold the gain is pulled
// back smoothly, without adding harmonics. The saturator behind it is only a
// backstop for fast transients.
class LoopAgc
{
  public:
    void Init(float sample_rate, float attack_ms, float release_ms, float thr_rms)
    {
        att_  = 1.f - std::exp(-1.f / (0.001f * attack_ms * sample_rate));
        rel_  = 1.f - std::exp(-1.f / (0.001f * release_ms * sample_rate));
        thr2_ = thr_rms * thr_rms;
    }

    void Reset() { env_ = 0.f; }

    void SetThreshold(float thr_rms) { thr2_ = thr_rms * thr_rms; }

    // `power`: mean squared line output of this sample. Returns the gain.
    float Process(float power)
    {
        const float c = power > env_ ? att_ : rel_;
        env_ += c * (power - env_);
        return env_ > thr2_ ? std::sqrt(thr2_ / env_) : 1.f;
    }

    float Envelope() const { return env_; }

  private:
    float att_  = 0.002f;
    float rel_  = 0.0001f;
    float thr2_ = 0.09f;
    float env_  = 0.f;
};
// Stereo-linked output limiter: peak envelope (instant attack, exponential
// release) of max(|L|, |R|), gain = threshold / envelope above the threshold,
// the gain itself falling within ~1 ms. Linked, so the stereo image never
// shifts. Overshoots during the attack are caught by the soft ceiling after
// it.
class OutputLimiter
{
  public:
    void Init(float sample_rate, float threshold, float attack_ms, float release_ms)
    {
        thr_ = threshold;
        att_ = 1.f - std::exp(-1.f / (0.001f * attack_ms * sample_rate));
        rel_ = std::exp(-1.f / (0.001f * release_ms * sample_rate));
    }

    void Reset()
    {
        env_  = 0.f;
        gain_ = 1.f;
    }

    void Process(float& l, float& r)
    {
        const float pk = std::fmax(std::fabs(l), std::fabs(r));
        env_           = pk > env_ ? pk : env_ * rel_;
        const float target = env_ > thr_ ? thr_ / env_ : 1.f;
        gain_              = target < gain_ ? gain_ + att_ * (target - gain_) : target;
        l *= gain_;
        r *= gain_;
    }

    float Gain() const { return gain_; }

  private:
    float thr_  = 0.79f;
    float att_  = 0.02f;
    float rel_  = 0.9998f;
    float env_  = 0.f;
    float gain_ = 1.f;
};
// Slow leveller on the wet signal (after Tilt, before the mix). Long tails
// fed again and again, held or blooming drones and a full Tilt boost can sit
// 10 dB above the dry signal; above the threshold (soft knee) the wet level
// rises only by 1 / ratio. Normal tails stay below it and are not touched.
// Outside the loop, so the loop saturation (Warm, Drive) is unchanged.
// The detector runs per sample; the gain is computed once per block and
// ramped (no log per sample).
class WetLeveler
{
  public:
    void Init(float sample_rate, float threshold_db, float ratio, float knee_db, float detect_ms,
              float attack_ms, float release_ms)
    {
        sr_      = sample_rate;
        thr_db_  = threshold_db;
        slope_   = 1.f - 1.f / ratio;
        knee_db_ = knee_db;
        det_     = 1.f - std::exp(-1.f / (0.001f * detect_ms * sample_rate));
        att_ms_  = attack_ms;
        rel_ms_  = release_ms;
        Reset();
    }

    void Reset()
    {
        env_  = 0.f;
        gain_ = 1.f;
        step_ = 0.f;
        g_s_  = 1.f;
    }

    // Once per block of n samples, before Process().
    void BeginBlock(size_t n)
    {
        const float lvl  = 4.3429448f * std::log(env_ + 1e-12f); // 10 log10
        const float over = lvl - thr_db_;
        float       gr   = 0.f; // gain reduction in dB
        if(over >= 0.5f * knee_db_)
            gr = slope_ * over;
        else if(over > -0.5f * knee_db_)
        {
            const float k = over + 0.5f * knee_db_;
            gr            = slope_ * k * k / (2.f * knee_db_);
        }
        const float target = std::pow(10.f, -0.05f * gr);
        const float ms     = target < g_s_ ? att_ms_ : rel_ms_;
        const float a      = 1.f - std::exp(-static_cast<float>(n) / (0.001f * ms * sr_));
        g_s_ += a * (target - g_s_);
        step_ = (g_s_ - gain_) / static_cast<float>(n > 0 ? n : 1);
    }

    void Process(float& l, float& r)
    {
        env_ += det_ * (0.5f * (l * l + r * r) - env_);
        gain_ += step_;
        l *= gain_;
        r *= gain_;
    }

    float Gain() const { return g_s_; }

  private:
    float sr_      = 48000.f;
    float thr_db_  = -20.f;
    float slope_   = 0.667f;
    float knee_db_ = 6.f;
    float det_     = 0.001f;
    float att_ms_  = 200.f;
    float rel_ms_  = 2000.f;
    float env_     = 0.f;
    float gain_    = 1.f; // per-sample ramp
    float step_    = 0.f;
    float g_s_     = 1.f; // block target (smoothed)
};
} // namespace aether
