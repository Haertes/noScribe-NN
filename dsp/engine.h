// Aether Versio – the complete reverb, hardware independent.
//
// The firmware and the desktop tools both drive exactly this class. Call
// Process() once per audio block with the current control values; controls
// are smoothed and ramped internally, so they may jump arbitrarily.
#pragma once

#include <cstddef>
#include <cstdint>

#include "arena.h"
#include "early.h"
#include "fdn.h"
#include "predelay.h"
#include "loop_dynamics.h"
#include "modulation.h"
#include "smoother.h"

namespace aether
{
// Normalised control values 0..1 (after pot + CV summing on the hardware).
struct Controls
{
    float mix      = 0.5f;
    float size     = 0.5f;
    float decay    = 0.5f;
    float predelay = 0.f;  // 7..500 ms, exponential
    float absorb   = 0.f;  // 0..0.3 diffusion, 0.3..1 damping
    float tilt     = 0.5f; // bipolar, 0.5 = flat
    float depth    = 0.5f; // bipolar, 0.5 = no modulation; left sine, right grains/shimmer
    float speed    = 0.5f; // modulation rate, 0.5..256 Hz exponential (12:00 = ~11 Hz)
    int   character = 0;   // 0 clean, 1 warm, 2 drive (loop saturation)
    bool  reverse   = false; // button latch OR gate: Pre-Delay buffer played backwards
};

struct Telemetry
{
    float    out_peak[2]  = {0.f, 0.f}; // peak of the last block
    float    loop_rms     = 0.f;        // per-line RMS inside the loop
    float    agc_gain     = 1.f;        // < 1 when the loop AGC is working
    float    limiter_gain = 1.f;        // < 1 when the output limiter works (block minimum)
    float    t60          = 0.f;        // nominal T60 at low frequencies (s), INFINITY on hold
    float    t60_hf       = 0.f;        // ... at 4 kHz (line lowpass included)
    int      mod_kind     = 0;          // 0 off, 1 cyclic, 2 grains, 3 grains + shimmer
    float    mod_amount   = 0.f;        // 0..1 (cyclic or grain amount)
    float    shimmer      = 0.f;        // 0..1
    float    mod_signal   = 0.f;        // sine / grain position of line 0, -1..1
    float    mod_led      = 0.f;        // LED phase 0..1 (slowed down at fast rates)
    float    mod_rate_hz  = 11.f;       // modulation rate
    float    reverse      = 0.f;        // 0 forward .. 1 reverse (crossfade position)
    float    reverse_phase = 0.f;       // position in the reverse segment, 0..1
    int      character    = 0;          // 0 clean, 1 warm, 2 drive
    uint32_t faults       = 0;          // number of NaN/Inf recoveries
    bool     recovering   = false;
};

class Engine
{
  public:
    static constexpr size_t kMaxBlock = 128;

    static constexpr size_t MemoryFloats()
    {
        return Fdn::MemoryFloats() + InputDiffuser::MemoryFloats()
               + EarlyReflections::MemoryFloats() + PreDelay::MemoryFloats() + 64;
    }

    // `memory` must hold MemoryFloats() floats and be zeroed by the caller
    // (SDRAM is not cleared by the startup code). Returns false if too small.
    bool Init(float sample_rate, float* memory, size_t memory_floats);

    void Process(const float*    in_l,
                 const float*    in_r,
                 float*          out_l,
                 float*          out_r,
                 size_t          n,
                 const Controls& controls);

    const Telemetry& GetTelemetry() const { return tele_; }

    // Test hook: choose the delay-line interpolation (see Fdn::Interp).
    void SetInterpolation(Fdn::Interp mode) { fdn_.SetInterpolation(mode); }
    // Test hook: bypass the wet leveller (to measure the loop itself).
    void SetLeveler(bool on) { leveler_on_ = on; }

    // Test hook: run the loop saturator without oversampling.
    void SetOversampling(bool on) { fdn_.SetOversampling(on); }

    // Test hook: poison the loop to exercise the NaN recovery path.
    void InjectFaultForTest() { inject_fault_ = true; }

  private:
    void ProcessChunk(const float*    in_l,
                      const float*    in_r,
                      float*          out_l,
                      float*          out_r,
                      size_t          n,
                      const Controls& c);

    float sr_ = 48000.f;
    Arena arena_;
    Fdn              fdn_;
    PreDelay         predelay_;
    InputDiffuser    diffuser_;
    EarlyReflections er_;
    Modulator        mod_;

    Median3         size_med_, predelay_med_, decay_med_, absorb_med_;
    DynamicSmoother size_smooth_;
    DynamicSmoother predelay_smooth_;
    DynamicSmoother decay_smooth_;
    DynamicSmoother absorb_smooth_;
    OnePole         diffusion_smooth_;
    SlewGlide       size_glide_;
    SlewGlide       predelay_glide_;
    OnePole         mix_smooth_;
    OnePole         tilt_smooth_;
    OnePole         depth_smooth_;
    OnePole         speed_smooth_;
    Ramp            dry_ramp_;
    Ramp            wet_ramp_;
    Ramp            er_ramp_;
    Ramp            tilt_lo_ramp_;
    Ramp            tilt_hi_ramp_;
    Ramp            tilt_clo_ramp_; // shelf split coefficients
    Ramp            tilt_chi_ramp_;
    TiltEq          tilt_[2];
    OutputLimiter   limiter_;
    WetLeveler      leveler_;
    bool            leveler_on_ = true;
    DcBlocker       in_dc_[2];
    float           in_lp_[2]   = {0.f, 0.f}; // input bandwidth (one pole)
    float           in_lp_coeff_ = 1.f;
    float           mean_len_ = 0.f;
    float           predelay_held_ = 0.f; // Pre-Delay control after jump handling
    bool            first_    = true;

    // Fault recovery: clear the delay memory over several blocks, then fade in.
    bool   clearing_     = false;
    size_t clear_pos_    = 0;
    float  fade_         = 1.f;
    bool   inject_fault_ = false;

    float wet_l_[kMaxBlock];
    float wet_r_[kMaxBlock];
    float fdn_in_l_[kMaxBlock];
    float fdn_in_r_[kMaxBlock];
    float er_l_[kMaxBlock];
    float er_r_[kMaxBlock];
    ModFrame mod_buf_[kMaxBlock];

    Telemetry tele_;
};
} // namespace aether
