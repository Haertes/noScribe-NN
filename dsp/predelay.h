// Aether Versio – pre-delay of the wet path (7..500 ms) and reverse playback.
//
// Reverse plays the pre-delay buffer backwards in segments of 42..500 ms.
// Two read heads run backwards through the buffer, half a segment apart.
// Relative to the write position a head's delay grows by exactly 2 samples
// per sample (the writer moves forward, the head backward), so every read is
// an integer read: no interpolation. Each head jumps back to the newest
// audio where its window is zero. The windows are sin(pi * phase): the two
// heads read unrelated parts of the input, so equal-power windows keep the
// loudness constant (sin^2 would dip 3 dB at every crossover).
// A new segment length is taken only at a head's jump, never mid-segment,
// and head B re-aligns itself to the middle of head A's segment, so knob and
// CV changes never click. Switching reverse on/off crossfades (equal power,
// 20 ms) between the forward pre-delay and the reversed signal.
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

    // Telemetry: 0 = forward, 1 = reverse (crossfade position) and the
    // phase of head A within its segment (0..1).
    float ReverseMix() const { return rev_mix_; }
    float ReversePhase() const
    {
        return heads_[0].len > 0u ? static_cast<float>(heads_[0].k) / static_cast<float>(heads_[0].len)
                                  : 0.f;
    }

    static constexpr uint32_t kRevMin = 2016;  // 42 ms at 48 kHz
    static constexpr uint32_t kRevMax = 24000; // 500 ms

  private:
    struct Head
    {
        uint32_t k   = 0; // position in the segment
        uint32_t len = 0; // segment length
        float    c = 1.f, s = 0.f, rc = 1.f, rs = 0.f; // window phasor
    };
    void StartSegment(Head& h, uint32_t len, uint32_t k);
    void StartHeads(uint32_t len);
    uint32_t HeadBLength() const;

    DelayLine line_[2];
    Head      heads_[2];
    float     delay_    = 0.f;
    float     rev_mix_  = 0.f;
    float     fade_inc_ = 0.f;
    uint32_t  rev_len_  = kRevMax; // target, taken at segment starts
    bool      heads_on_ = false;
    bool      first_    = true;
};
} // namespace aether
