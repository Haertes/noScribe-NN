// Aether Versio – pre-delay of the wet path (7..500 ms) and reverse playback.
//
// Reverse plays the pre-delay buffer backwards in segments of 42..500 ms,
// like the inspiration: each segment is played back nearly as it is, with
// only a slight overlap at the boundaries to avoid clicking. A read head
// runs backwards through the buffer; relative to the write position its
// delay grows by exactly 2 samples per sample (the writer moves forward, the
// head backward), so every read is an integer read: no interpolation. Shortly
// before a segment ends, the next head starts at the newest audio and the
// two crossfade (equal power, 1/8 of the segment, 4..12 ms).
// A new segment length is taken only when a segment starts, so knob and CV
// changes never click. Switching reverse on/off crossfades (equal power,
// 20 ms) between the forward pre-delay and the reversed signal.
// A Jump() (the Pre-Delay switch) crossfades the forward read from the old
// delay to the new one (equal power, 30 ms) instead of gliding through the
// delays in between.
#pragma once

#include <cstddef>
#include <cstdint>

#include "arena.h"
#include "delay_line.h"

namespace aether
{
class PreDelay
{
  public:
    static constexpr size_t kSize = 65536; // 1.36 s at 48 kHz

    static constexpr size_t MemoryFloats() { return 2 * (kSize + 8); }

    bool Init(Arena& arena, float sample_rate);
    void Reset();

    // In place on l, r. `delay` (samples, >= 3) is this block's target,
    // ramped per sample from the previous block's value. `reverse_len`
    // (samples) is the reverse segment length, clamped to kRevMin..kRevMax.
    void Process(float* l, float* r, size_t n, float delay, bool reverse = false,
                 float reverse_len = 0.f);

    // The next Process() call jumps to its `delay` with a crossfade instead
    // of a ramp. Jumping() is true until that crossfade has finished.
    void Jump() { jump_pending_ = true; }
    bool Jumping() const { return jump_pending_ || jump_pos_ < 1.f; }

    // Telemetry: 0 = forward, 1 = reverse (crossfade position) and the
    // phase of head A within its segment (0..1).
    float ReverseMix() const { return rev_mix_; }
    float ReversePhase() const
    {
        return heads_[0].len > 0u ? static_cast<float>(heads_[0].k) / static_cast<float>(heads_[0].len)
                                  : 0.f;
    }

    static constexpr uint32_t kRevMin = 2016;  // 42 ms at 48 kHz (the knob curve starts at 100 ms)
    static constexpr uint32_t kRevMax = 24000; // 500 ms

  private:
    struct Head
    {
        uint32_t k       = 0; // position in the segment
        uint32_t len     = 0; // segment length
        uint32_t overlap = 0; // crossfade into the next segment (samples)
    };
    void StartSegment(Head& h);

    DelayLine line_[2];
    Head      heads_[2];          // [0] playing, [1] fading in during an overlap
    bool      fading_  = false;   // overlap in progress
    float     xc_ = 1.f, xs_ = 0.f, xrc_ = 1.f, xrs_ = 0.f; // overlap gain phasor
    float     sr_       = 48000.f;
    float     delay_    = 0.f;
    float     rev_mix_  = 0.f;
    float     fade_inc_ = 0.f;
    float     jump_from_    = 0.f;  // old delay during a jump crossfade
    float     jump_pos_     = 1.f;  // 0..1, 1 = no jump in progress
    float     jump_inc_     = 0.f;
    bool      jump_pending_ = false;
    uint32_t  rev_len_  = kRevMax; // target, taken at segment starts
    bool      heads_on_ = false;
    bool      first_    = true;
};
} // namespace aether
