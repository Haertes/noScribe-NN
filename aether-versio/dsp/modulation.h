// Aether Versio – delay-time modulation of the FDN lines (Depth / Speed) and
// the octave-up shimmer voice.
//
// Depth is bipolar, and like in the inspiration the depth is a share of each
// line's delay time, up to 100 % (the line is read between 0.5 and 1.5 times
// its delay):
//  - left of centre (cyclic): every line gets its own sine (phases spread
//    evenly, rates detuned: a multiphase chorus that never beats in sync).
//    Subtle at first, extreme Doppler swirls at the end of the travel.
//  - right of centre (grains): every line is read through a chain of
//    grains on four layers. Each grain picks a random delay within the
//    depth when it starts and keeps it, so there is no chorus and no
//    Doppler: the room changes size and shape from grain to grain (slow
//    Speed), or the harmonics get noise sidebands (fast Speed). Speed is the
//    grain rate (new grains per second and line).
//    Unlike the inspiration's four fully overlapping raised-cosine layers, a
//    grain plays alone and only fades into the next one over 1.5 ms (raised
//    cosine, at least 2 % of the grain): every change leaves a little grit.
//    Grain lengths vary at random between 1/2 and 2x the nominal one, so the
//    changes come irregularly (noisy, not buzzing). Above ~45 Hz the fades
//    grow and the jitter fades out, up to fully overlapping grains at the
//    top of the Speed range (smooth noise sidebands instead of crackle). The weights always sum
//    to 1 (passive). Where grains read unrelated audio (deep settings, high
//    frequencies) their sum is weaker than each of them: four overlapping
//    grains lose ~4 dB per pass there, which kills a held tail within
//    seconds; short fades lose only a fraction of a dB per pass at medium
//    Speed, so deep grains darken long tails gently instead.
//  - the last part of the right travel fades in the shimmer.
// Speed (0.5 .. 256 Hz) glides the period at a limited rate, and depth
// changes are slew limited in samples of excursion per sample, so a Depth
// jump never jerks the read heads.
#pragma once

#include <cstddef>
#include <cstdint>

#include "arena.h"
#include "delay_line.h"
#include "dsp_common.h"
#include "filters.h"

namespace aether
{
constexpr int kGrainLayers = 4;

// Sine: largest read-head speed of the base rate (pitch deviation, 0.15 =
// +-15 %; the detuned lines up to 5 % more). Deep sines at fast rates are
// scaled down to it: beyond that the loop turns into audio-rate FM that
// throws the tail above Nyquist within a second.
constexpr float kModMaxPitch = 0.15f;

// Per-sample modulation of every line: read at D_i (1 + off) with weight w.
// In ModMode::kSingle only off[i][0] is used (weight 1).
struct ModFrame
{
    float off[kFdnLines][kGrainLayers];
    float w[kFdnLines][kGrainLayers];
};

enum class ModMode
{
    kOff,    // no modulation at all
    kSingle, // one read per line (sine)
    kGrains, // grains: up to two weighted reads per line (w == 0: skip)
};

struct ModTargets
{
    float cyclic    = 0.f;    // sine depth, share of the line delay (peak to peak), 0..1
    float grain     = 0.f;    // grain spread, share of the line delay, 0..1
    float rate_hz   = 7.f;    // sine rate, resp. grain rate
    float max_delay = 1000.f; // longest line delay in samples (for the depth slew)
};

class Modulator
{
  public:
    static constexpr int kLines = kFdnLines;

    void Init(float sample_rate, uint32_t seed = 0x2545F491u);
    void Reset();

    // Writes `n` frames. Returns kOff (and leaves `out` untouched) while there
    // is no modulation at all (Depth in the centre dead zone and every depth
    // back at 0): the caller then reads the lines unmodulated.
    ModMode Process(size_t n, const ModTargets& t, ModFrame* out);

    // Telemetry: modulation signal of line 0 (-1..1: sine, resp. the delay of
    // the current grains) and an LED phase that runs at the rate, slowed
    // down smoothly at fast rates (at most ~6 Hz) so it stays visible.
    float Signal0() const { return sig0_; }
    float LedPhase() const { return led_phase_; }

  private:
    float NextRandom();

    float    sr_ = 48000.f;
    // Sine LFOs as rotating phasors (cheap, drift corrected per block).
    float    c_[kLines] = {}, s_[kLines] = {};
    // Grains: one phase per line, four layers in turn, each with its own
    // random delay.
    float    gph_[kLines] = {};
    float    gjit_[kLines] = {}; // clock speed of the current grain (length jitter)
    float    gfade_[kLines] = {}; // fade share of the current grain, fixed at its start
    bool     gfade_set_ = false;
    float    grand_[kLines][kGrainLayers] = {};
    // Base period (samples) and the two depths, all gliding.
    float    period_ = 6857.f;
    float    cyc_ = 0.f, grain_ = 0.f;
    float    cyc_eff_ = 0.f; // sine depth after the pitch cap (see kMaxPitch)
    // Phasor rotations for the current period (recomputed only when it moves).
    float    rot_c_[kLines] = {}, rot_s_[kLines] = {}, rot_period_ = -1.f;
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
