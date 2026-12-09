// Aether Versio – 8-line feedback delay network (the reverb tail).
//
// Each of the 8 loops has the total length T_i = ratio_i * L_mean, split into
// a delay line (1 - a_i) T_i and a Schroeder allpass a_i T_i (diffusion; a
// plain delay when the diffusion gain is 0, so Absorb never shifts timing).
//
// Per sample:
//   y_i = line_i.read((1 - a_i) T_i)              interpolated
//   wet = sum c_i * y_i                           orthogonal L/R tap patterns
//   z_i = DcBlock(Sat(Warm(AGC * Shelf_i(y_i))))  bounded, 2x oversampled
//   v   = Mix(z)                                  orthonormal, lossless:
//         Hadamard4 / 2 within loops 0-3 and 4-7, then a rotation between
//         the halves that exchanges only part of the energy (grain)
//   line_i.write(Allpass_i(v_i + b_i * input))    lossless
// The line reads are modulated per sample (Depth/Speed, see modulation.h),
// and an octave-up shimmer voice fed from the tail can be mixed into the
// loop input (the cascade climbs one octave per pass).
// Shelf_i has the gain g_lo,i below the damping corner and g_hi,i above, both
// derived from the per-sample decay rates, so all loops decay alike (Jot).
// Because the saturator output is bounded and everything after it is
// lossless, the loop energy stays bounded for every loop gain, including
// bloom (g > 1).
#pragma once

#include <cstddef>

#include "arena.h"
#include "character.h"
#include "delay_line.h"
#include "filters.h"
#include "loop_dynamics.h"
#include "modulation.h"

namespace aether
{
// Targets for one control block; all are ramped per sample from the previous
// block's values.
struct FdnTargets
{
    float mean_length = 720.f; // samples
    float db_lo       = 0.f;   // loop decay below the damping corner, dB/sample
    float db_hi       = 0.f;   // ... above the corner
    float damp_hz     = 10000.f;
    float ap_gain     = 0.f;   // in-loop allpass gain (diffusion), 0..<1
    float coupling    = 0.5f;  // energy share exchanged between the halves, 0..0.5
    float shimmer     = 0.f;   // shimmer feedback gain, 0 = off
    SatCurve curve    = {0.6f, 1.f, 0.6f, 1.f}; // loop saturator (character)
};

class Fdn
{
  public:
    static constexpr int    kLines    = 8;
    static constexpr size_t kLineSize = 32768; // 683 ms per line at 48 kHz
    static constexpr size_t kApSize   = 4096;  // longest allpass ~2480 samples

    static constexpr size_t MemoryFloats()
    {
        return kLines * (kLineSize + kApSize) + 2 * kLines * 8 + Shimmer::MemoryFloats();
    }

    // Loop lengths relative to the mean length (arithmetic mean = 1). Spread
    // 1:2.5, chosen by a search that penalises near-simple ratios between any
    // two lines and coinciding two-pass echo times.
    static const float kRatios[kLines];
    // Share of each loop taken by its allpass (searched so that no two of the
    // 16 delays are close to a simple ratio). Kept small: an allpass stretches
    // the time per pass at its resonances while the loss per pass stays, so
    // a large share makes single narrow bands ring longer (metallic).
    static const float kApShare[kLines];

    enum class Interp
    {
        kHermite,   // 4-point, cheapest
        kLagrange6, // 6-point, ~3x less HF loss per pass
    };

    bool Init(Arena& arena, float sample_rate);

    void SetInterpolation(Interp mode) { interp_ = mode; }

    // Test hook: run the saturator at the base rate instead of 2x.
    void SetOversampling(bool on) { oversampling_ = on; }

    // Per-line RMS at which the loop AGC starts to pull the gain back.
    void SetAgcThreshold(float rms) { agc_.SetThreshold(rms); }

    // Corner of the in-loop DC blocker (min 1 Hz). Raised in bloom so that
    // infrasonic content does not grow along with the audible drone.
    void SetLoopHighpass(float hz);

    // Clears filter and AGC states (the delay memory is cleared via Arena).
    void ResetState();

    // `mod`: per-sample read offsets (samples) per loop, or nullptr.
    void Process(const float*      in_l,
                 const float*      in_r,
                 float*            wet_l,
                 float*            wet_r,
                 size_t            n,
                 const FdnTargets& targets,
                 const float (*mod)[kLines] = nullptr);

    // Telemetry
    float AgcGainMin() const { return agc_min_; }
    float LoopRms() const;
    float MeanLength() const { return mean_len_; }

  private:
    DelayLine    lines_[kLines];
    Allpass      aps_[kLines];
    DcBlocker    dc_[kLines];
    DampingShelf shelf_[kLines];
    LoopAgc      agc_;
    Shimmer      shimmer_;
    OversampledSaturator sat_[kLines];
    SatCurve     curve_from_ = {0.6f, 1.f, 0.6f, 1.f};
    SatCurve     curve_to_   = {0.6f, 1.f, 0.6f, 1.f};
    float        curve_mix_  = 1.f; // 0 = curve_from_, 1 = curve_to_
    float        curve_inc_  = 0.f;
    bool         oversampling_ = true;
    float        g_lo_[kLines]     = {};
    float        g_hi_[kLines]     = {};
    float        glide_lp_[kLines] = {};
    float        sr_               = 48000.f;
    float        mean_len_         = 0.f;
    float        damp_coeff_       = 0.f;
    float        ap_gain_          = 0.f;
    float        cpl_c_            = 0.70710678f; // rotation between the halves
    float        cpl_s_            = 0.70710678f;
    float        m2_[kLines]       = {};  // signal moments per loop (warmth)
    float        m4_[kLines]       = {};
    float        shimmer_gain_     = 0.f;
    float        agc_min_          = 1.f;
    bool         first_block_      = true;
    // Hermite: a little more HF loss per pass and a slightly rough top under
    // modulation (less hi-fi, by choice); Lagrange6 for comparison.
    Interp       interp_           = Interp::kHermite;
};
} // namespace aether
