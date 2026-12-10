// Aether Versio – feedback delay network (the reverb tail), 4 lines like the
// inspiration (8 can be built for comparison, see dsp_common.h).
//
// Each loop has the total length T_i = ratio_i * L_mean, split into a
// Schroeder allpass (diffusion; a plain delay when the diffusion gain is 0,
// so Absorb never shifts timing) and the delay line. The allpasses scale
// with Size but never exceed ~9..14 ms (mutually incommensurate caps): their
// echoes stay fused with the sound instead of being heard.
//
// Per sample:
//   y_i = read line_i at D_i (1 + m)              interpolated; m = modulation
//   wet = sum c_i * y_i                           orthogonal L/R tap patterns
//   z_i = DcBlock(Sat(Warm(AGC * g * LP(y_i))))   bounded, 2x oversampled
//   v   = M z                                     orthonormal, lossless; with
//                                                 4 lines M has a zero diagonal
//                                                 (no line feeds itself)
//   line_i.write(Allpass_i(v_i + b_i * input))    lossless
// g is the decay per pass (exactly 1 on the hold plateau, up to 1.25 in
// bloom for the mean loop), LP a first-order lowpass (Absorb; exact bypass
// with no damping), the same for every line like the inspiration's. Unlike
// the inspiration, g scales with the line's length so every loop loses the
// same per second and no mode outlives the others. Static delays snap to whole
// samples (fdn.cpp, kSnapRate) so interpolation loses the same treble in
// every loop: otherwise single high modes stand out on long tails and hold.
// Because the saturator output is bounded and everything after it is
// lossless, the loop energy stays bounded for every loop gain.
//
// Modulation (modulation.h) moves the read position by a share of the line's
// delay: one read per line for the sine, up to two weighted reads (a grain
// and, during its short crossfade, the next one, each at its own fixed
// delay) for the random mode. The grain weights sum to 1, so the loop stays
// passive; while two grains read unrelated audio their sum is weaker than
// each of them, so grains darken long tails a little (see modulation.h).
// An octave-up shimmer voice fed from the tail can be mixed into the loop
// input.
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
    float db          = 0.f;   // loop decay in dB per sample of delay (> 0: bloom)
    float damp_pole   = 0.f;   // line lowpass pole, 0 = no damping
    float ap_gain     = 0.f;   // in-loop allpass gain (diffusion), 0..<1
    float shimmer     = 0.f;   // shimmer feedback gain, 0 = off
    float grain       = 0.f;   // grain spread, share of the line delay (ModTargets)
    SatCurve curve    = {};    // loop saturator (character)
};

class Fdn
{
  public:
    static constexpr int    kLines    = kFdnLines;
    static constexpr size_t kLineSize = 32768; // 683 ms per line at 48 kHz
    static constexpr size_t kApSize   = 1024;  // longest allpass ~690 samples

    static constexpr size_t MemoryFloats()
    {
        return kLines * (kLineSize + kApSize) + 2 * kLines * 8 + Shimmer::MemoryFloats();
    }

    // Loop lengths relative to the mean length (arithmetic mean = 1), chosen
    // by a search: 4 lines against single modes standing out of the late
    // tail (see fdn.cpp), 8 lines against near-simple ratios and coinciding
    // two-pass echo times.
    static const float kRatios[kLines];
    // Share of each loop taken by its allpass, and the allpass length limit
    // in ms (the share applies until the limit is reached).
    static const float kApShare[kLines];
    static const float kApMaxMs[kLines];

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

    // Delay of line i (without its allpass) for a mean length, in samples.
    float LineDelay(int i, float mean_length) const;

    // `mod`: per-sample read offsets and weights (see ModFrame), `mode` says
    // which of them are in use.
    void Process(const float*      in_l,
                 const float*      in_r,
                 float*            wet_l,
                 float*            wet_r,
                 size_t            n,
                 const FdnTargets& targets,
                 const ModFrame*   mod  = nullptr,
                 ModMode           mode = ModMode::kOff);

    // Telemetry
    float AgcGainMin() const { return agc_min_; }
    float LoopRms() const;
    float MeanLength() const { return mean_len_; }

  private:
    float Read(int i, float delay) const
    {
        return interp_ == Interp::kLagrange6 ? lines_[i].ReadLagrange6(delay)
                                             : lines_[i].ReadHermite(delay);
    }

    DelayLine    lines_[kLines];
    Allpass      aps_[kLines];
    DcBlocker    dc_[kLines];
    LoopAgc      agc_;
    Shimmer      shimmer_;
    OversampledSaturator sat_[kLines];
    SatCurve     curve_from_ = {};
    SatCurve     curve_to_   = {};
    float        curve_mix_  = 1.f; // 0 = curve_from_, 1 = curve_to_
    float        curve_inc_  = 0.f;
    bool         oversampling_ = true;
    float        lp_[kLines]       = {}; // line lowpass states
    float        ap_max_[kLines]   = {}; // allpass length limits (samples)
    float        sr_               = 48000.f;
    float        mean_len_         = 0.f;
    float        len_s_            = 0.f; // per-sample smoothed mean length
    float        fade_lp_[kLines]  = {};  // grain fades: lowpass split of the sum
    float        fade_c_[kLines]   = {};  // ... its coefficient (block start)
    bool         first_fade_       = true;
    float        gain_[kLines]     = {};  // loop gain per pass, per line
    float        pole_             = 0.f; // lowpass pole (all lines)
    float        snap_[kLines]     = {};  // whole-sample offsets of the reads
    float        snap_ap_[kLines]  = {};  // ... and of the allpasses
    float        ap_gain_          = 0.f;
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
