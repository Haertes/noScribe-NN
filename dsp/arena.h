// Aether Versio – static memory arena.
//
// All audio buffers are carved out of one caller-provided float block at
// Init time (SDRAM on the hardware, a single heap block on the desktop).
// Nothing is ever freed; there is no allocation after initialisation.
#pragma once

#include <cstddef>
#include <cstring>

namespace aether
{
class Arena
{
  public:
    void Init(float* memory, size_t capacity_floats)
    {
        base_     = memory;
        capacity_ = capacity_floats;
        used_     = 0;
    }

    // Returns nullptr if the arena is exhausted. Allocations are aligned to
    // 8 floats (32 bytes, one Cortex-M7 cache line).
    float* Allocate(size_t count)
    {
        const size_t start = (used_ + 7u) & ~static_cast<size_t>(7u);
        if(base_ == nullptr || start + count > capacity_)
            return nullptr;
        used_ = start + count;
        return base_ + start;
    }

    // Zeroes part of the used region; lets a fault handler clear the buffers
    // over several audio blocks instead of stalling one interrupt.
    // Returns the number of floats cleared (0 once `from` reaches the end).
    size_t ClearChunk(size_t from, size_t max_count)
    {
        if(from >= used_)
            return 0;
        const size_t n = (used_ - from) < max_count ? (used_ - from) : max_count;
        std::memset(base_ + from, 0, n * sizeof(float));
        return n;
    }

    void ClearAll()
    {
        if(base_ != nullptr)
            std::memset(base_, 0, used_ * sizeof(float));
    }

    size_t UsedFloats() const { return used_; }
    size_t CapacityFloats() const { return capacity_; }

  private:
    float* base_     = nullptr;
    size_t capacity_ = 0;
    size_t used_     = 0;
};
} // namespace aether
