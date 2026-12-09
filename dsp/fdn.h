// Aether Versio – 8-line feedback delay network (the reverb tail).
//
// Per sample:
//   y_i = line_i.read(ratio_i * L_mean)          Hermite-interpolated
//   wet = sum c_i * y_i                          orthogonal L/R tap patterns
//   z_i = SoftKnee(AGC * g_i * DcBlock(y_i))     bounded, |z_i| <= 1
//   v   = Hadamard8(z) / sqrt(8)                 orthonormal, lossless
//   line_i.write(v_i + b_i * input)
// Because the saturator output is bounded and the matrix is orthonormal, the
// loop energy stays bounded for every loop gain, including bloom (g > 1).
#pragma once

#include <cstddef>

#include "arena.h"
#include "delay_line.h"
#include "loop_dynamics.h"

namespace aether
{
class Fdn
{
  public:
    static constexpr int    kLines    = 8;
    static constexpr size_t kLineSize = 32768; // 683 ms per line at 48 kHz

    static constexpr size_t MemoryFloats() { return kLines * kLineSize + 64; }

    // Line lengths relative to the mean length (arithmetic mean = 1). Spread
    // 1:2.5, chosen by a search that penalises near-simple ratios between any
    // two lines and coinciding two-pass echo times.
    static const float kRatios[kLines];

    enum class Interp
    {
        kHermite,   // 4-point, cheapest
        kLagrange6, // 6-point, ~3x less HF loss per pass
    };

    bool Init(Arena& arena, float sample_rate);

    void SetInterpolation(Interp mode) { interp_ = mode; }

    // Per-line RMS at which the loop AGC starts to pull the gain back.
    void SetAgcThreshold(float rms) { agc_.SetThreshold(rms); }

    // Corner of the in-loop DC blocker (min 1 Hz). Raised in bloom so that
    // infrasonic content does not grow along with the audible drone.
    void SetLoopHighpass(float hz);

    // Clears filter and AGC states (the delay memory is cleared via Arena).
    void ResetState();

    // Processes one control block. `mean_length` (samples) and
    // `db_per_sample` are this block's targets; both are ramped per sample
    // from the previous block's values.
    void Process(const float* in_l,
                 const float* in_r,
                 float*       wet_l,
                 float*       wet_r,
                 size_t       n,
                 float        mean_length,
                 float        db_per_sample);

    // Telemetry
    float AgcGainMin() const { return agc_min_; }
    float LoopRms() const;
    float MeanLength() const { return mean_len_; }

  private:
    DelayLine lines_[kLines];
    DcBlocker dc_[kLines];
    LoopAgc   agc_;
    float     gain_[kLines]     = {};
    float     glide_lp_[kLines] = {};
    float     sr_               = 48000.f;
    float     mean_len_     = 0.f;
    float     agc_min_      = 1.f;
    bool      first_block_  = true;
    Interp    interp_       = Interp::kLagrange6;
};
} // namespace aether
