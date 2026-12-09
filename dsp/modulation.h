// Aether Versio – delay-time modulation of the 8 loops (Depth / Speed) and
// the octave-up shimmer voice.
//
// Depth is bipolar: left of centre every loop gets its own sine LFO (phases
// spread evenly, rates detuned: a multiphase chorus that never beats in
// sync), right of centre every loop wanders randomly (smooth random targets,
// ergodic), and the last part of the right travel fades in the shimmer.
// The excursion is set from a pitch deviation, not a time: A = PD / (2 pi f)
// per sample, so slow and fast speeds bend pitch comparably. A is capped to a
// share of each loop's delay so tiny rooms stay intact.
//
// Speed (0.5 .. 256 Hz, from the knob) glides the LFO period at a limited
// rate (the excursion is proportional to the period, so it then changes at a
// constant, small rate), and depth changes are slew limited in excursion per
// sample: neither ever produces a pitch swoop larger than the modulation
// itself.
#pragma once

#include <cstddef>
#include <cstdint>

#include "arena.h"
#include "delay_line.h"
#include "filters.h"

namespace aether
{
struct ModTargets
{
    float cyclic_pd   = 0.f; // peak pitch deviation of the sine LFOs (ratio)
    float random_pd   = 0.f; // peak pitch deviation of the random motion
    float rate_hz     = 7.f;
    float cap[8]      = {};  // largest excursion per loop (samples)
};

class Modulator
{
  public:
    static constexpr int kLines = 8;

    void Init(float sample_rate, uint32_t seed = 0x2545F491u);
    void Reset();

    // Writes `n` per-sample delay offsets (samples) for every loop.
    // Returns false (and leaves `out` untouched) while there is no modulation
    // at all (Depth in the centre dead zone and every excursion back at 0):
    // the caller then reads the lines unmodulated and saves the work.
    bool Process(size_t n, const ModTargets& t, float (*out)[kLines]);

    // Telemetry: modulation signal of loop 0 (-1..1) and an LED phase that
    // runs at the LFO rate, slowed down smoothly at fast rates (at most
    // ~6 Hz) so it stays visible.
    float Signal0() const { return sig0_; }
    float LedPhase() const { return led_phase_; }

  private:
    float NextRandom();

    float    sr_ = 48000.f;
    // Sine LFOs as rotating phasors (cheap, drift corrected per block).
    float    c_[kLines] = {}, s_[kLines] = {};
    // Smooth random: segment from prev to next, smoothstep shaped.
    float    prev_[kLines] = {}, next_[kLines] = {}, ph_[kLines] = {};
    // Base LFO period (samples) and pitch deviations, all gliding.
    float    period_ = 6857.f;
    float    pd_cyc_ = 0.f, pd_rnd_ = 0.f;
    // Phasor rotations for the current period (recomputed only when it moves).
    float    rot_c_[kLines] = {}, rot_s_[kLines] = {}, rot_period_ = -1.f;
    // Excursions (samples) at the end of the last block.
    float    amp_cyc_[kLines] = {}, amp_rnd_[kLines] = {};
    uint32_t rng_       = 1u;
    float    sig0_      = 0.f;
    float    led_phase_ = 0.f;
    bool     first_     = true;
};

// Octave-up pitch shifter: two read heads sweep through a short buffer at
// double speed, crossfaded with complementary Hann windows (gains sum to 1).
// Fed from the tail and mixed back into the loop input, every pass climbs
// another octave: the classic shimmer cascade. The input is band-limited
// (high-pass 150 Hz, two low-pass poles at 5 kHz) before the shift: the cascade
// fades out above ~8 kHz instead of piling up hiss, and almost nothing above
// a quarter of the sample rate is left to fold back (reading at double speed
// would alias it). A gentle low-pass after the shift smooths the
// interpolation images.
class Shimmer
{
  public:
    static constexpr size_t   kSize   = 8192;
    static constexpr uint32_t kWindow = 4096; // samples per head sweep (85 ms)

    static constexpr size_t MemoryFloats() { return 2 * (kSize + 8); }

    bool Init(Arena& arena, float sample_rate);
    void Reset();

    // Takes the tail (l, r), returns the shifted voice in place. With
    // `active` false only the buffer is kept current (cheap), so switching
    // the shimmer on never reads stale or missing history.
    void Process(float& l, float& r, bool active = true);

  private:
    void Advance();

    DelayLine    line_[2];
    DampingShelf pre_[2][2];
    DampingShelf lp_[2];
    float        hp_[2]     = {};
    float        pre_coeff_ = 0.f;
    float        lp_coeff_  = 0.f;
    float        hp_coeff_  = 0.f;
    uint32_t     count_    = 0;   // position in the head sweep, 0..kWindow-1
    float        wc_ = 1.f, ws_ = 0.f, wrot_c_ = 1.f, wrot_s_ = 0.f;
};
} // namespace aether
