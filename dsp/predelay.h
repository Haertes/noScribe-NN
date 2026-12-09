// Aether Versio – pre-delay of the wet path (7..500 ms). The buffer is long
// enough to also serve the reverse playback of step 7.
#pragma once

#include <cstddef>

#include "arena.h"
#include "delay_line.h"

namespace aether
{
class PreDelay
{
  public:
    static constexpr size_t kSize = 65536; // 1.36 s at 48 kHz

    static constexpr size_t MemoryFloats() { return 2 * (kSize + 8); }

    bool Init(Arena& arena);
    void Reset() { first_ = true; }

    // In place on l, r. `delay` (samples, >= 3) is this block's target,
    // ramped per sample from the previous block's value.
    void Process(float* l, float* r, size_t n, float delay);

  private:
    DelayLine line_[2];
    float     delay_ = 0.f;
    bool      first_ = true;
};
} // namespace aether
