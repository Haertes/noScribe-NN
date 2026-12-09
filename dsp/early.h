// Aether Versio – the part of the reverb before the tail: the input diffuser
// (smears the attack so the loop is fed a dense signal) and the early
// reflections (a multi-tap delay that fills the time before the first loop
// pass). Both scale with Size, so a Size sweep glides them with the tail.
#pragma once

#include <cstddef>

#include "arena.h"
#include "delay_line.h"
#include "filters.h"

namespace aether
{
// Two chains (L, R) of four allpasses each. Lengths are fractions of the
// mean loop length (sum ~0.26 of it), slightly different per channel.
class InputDiffuser
{
  public:
    static constexpr int    kStages = 4;
    static constexpr size_t kApSize = 2048; // longest stage ~843 samples

    static constexpr size_t MemoryFloats() { return 2 * kStages * (kApSize + 8); }

    bool Init(Arena& arena);
    void Reset() { first_ = true; }

    // In place. `mean_length` and `gain` are this block's targets, ramped
    // per sample from the previous block.
    void Process(float* l, float* r, size_t n, float mean_length, float gain);

  private:
    Allpass ap_[2][kStages];
    float   len_   = 0.f;
    float   gain_  = 0.f;
    bool    first_ = true;
};

// Six taps per output channel from a stereo delay of the diffused input.
// Tap times are fractions of the mean loop length (0.02 .. 0.5), gains fall
// with time and alternate in sign; every output also hears the opposite
// input, so a hard-panned source still excites both sides of the room.
// A gentle damping shelf follows Absorb.
class EarlyReflections
{
  public:
    static constexpr int    kTaps = 6;
    static constexpr size_t kSize = 4096; // longest tap ~3550 samples

    static constexpr size_t MemoryFloats() { return 2 * (kSize + 8); }

    bool Init(Arena& arena, float sample_rate);
    void Reset();

    void Process(const float* in_l,
                 const float* in_r,
                 float*       out_l,
                 float*       out_r,
                 size_t       n,
                 float        mean_length,
                 float        damp_hz,
                 float        hf_gain);

  private:
    DelayLine    line_[2];
    DampingShelf shelf_[2];
    float        sr_    = 48000.f;
    float        len_   = 0.f;
    float        coeff_ = 0.f;
    float        hf_    = 1.f;
    bool         first_ = true;
};
} // namespace aether
