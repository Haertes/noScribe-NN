#include "predelay.h"

namespace aether
{
bool PreDelay::Init(Arena& arena)
{
    for(auto& line : line_)
    {
        float* mem = arena.Allocate(kSize);
        if(mem == nullptr)
            return false;
        line.Init(mem, kSize);
    }
    first_ = true;
    return true;
}

void PreDelay::Process(float* l, float* r, size_t n, float delay)
{
    if(n == 0)
        return;
    const float hi = static_cast<float>(kSize) - 8.f;
    delay          = delay < 3.f ? 3.f : (delay > hi ? hi : delay);
    if(first_)
    {
        delay_ = delay;
        first_ = false;
    }
    const float step = (delay - delay_) / static_cast<float>(n);
    float       d    = delay_;
    for(size_t s = 0; s < n; s++)
    {
        d += step;
        line_[0].Write(l[s]);
        line_[1].Write(r[s]);
        // Read after the write: delay d returns the input of d samples ago.
        l[s] = line_[0].ReadLagrange6(d);
        r[s] = line_[1].ReadLagrange6(d);
    }
    delay_ = delay;
}
} // namespace aether
