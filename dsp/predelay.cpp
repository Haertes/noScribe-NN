#include "predelay.h"

#include <cmath>

#include "dsp_common.h"

namespace aether
{
namespace
{
constexpr float kRevFadeSec = 0.02f; // reverse on/off crossfade
}

bool PreDelay::Init(Arena& arena, float sample_rate)
{
    for(auto& line : line_)
    {
        float* mem = arena.Allocate(kSize);
        if(mem == nullptr)
            return false;
        line.Init(mem, kSize);
    }
    fade_inc_ = 1.f / (kRevFadeSec * sample_rate);
    Reset();
    return true;
}

void PreDelay::Reset()
{
    first_    = true;
    rev_mix_  = 0.f;
    heads_on_ = false;
    heads_[0] = Head{};
    heads_[1] = Head{};
}

void PreDelay::StartSegment(Head& h, uint32_t len, uint32_t k)
{
    h.len         = len;
    h.k           = k;
    const float w = kPi / static_cast<float>(len);
    h.rc          = std::cos(w);
    h.rs          = std::sin(w);
    const float a = w * static_cast<float>(k);
    h.c           = std::cos(a);
    h.s           = std::sin(a);
}

void PreDelay::StartHeads(uint32_t len)
{
    StartSegment(heads_[0], len, 0);
    StartSegment(heads_[1], len, len / 2u);
    heads_on_ = true;
}

// Length of head B's next segment: up to the next middle of head A's segment
// (where A's window peaks), so that the two windows stay complementary. Too
// short a remainder skips to the middle after that.
uint32_t PreDelay::HeadBLength() const
{
    const Head&    a    = heads_[0];
    const uint32_t half = a.len / 2u;
    uint32_t       m1, m2;
    if(a.k < half)
    {
        m1 = half - a.k;
        m2 = (a.len - a.k) + rev_len_ / 2u;
    }
    else
    {
        m1 = (a.len - a.k) + rev_len_ / 2u;
        m2 = m1 + rev_len_;
    }
    uint32_t len = m1 >= rev_len_ / 4u ? m1 : m2;
    if(len < kRevMin / 2u)
        len = kRevMin / 2u;
    if(len > kRevMax)
        len = kRevMax;
    return len;
}

void PreDelay::Process(float* l, float* r, size_t n, float delay, bool reverse, float reverse_len)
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

    const float rl = reverse_len < static_cast<float>(kRevMin)
                         ? static_cast<float>(kRevMin)
                         : (reverse_len > static_cast<float>(kRevMax) ? static_cast<float>(kRevMax)
                                                                      : reverse_len);
    rev_len_ = static_cast<uint32_t>(rl + 0.5f);

    // Crossfade position at the start and end of this block; equal-power
    // gains ramped linearly in between (the fade spans several blocks).
    const float nf      = static_cast<float>(n);
    const float m0      = rev_mix_;
    const float target  = reverse ? 1.f : 0.f;
    const float max_d   = fade_inc_ * nf;
    const float m1      = m0 + Clamp(target - m0, -max_d, max_d);
    const bool  use_fwd = m0 < 1.f || m1 < 1.f;
    const bool  use_rev = m0 > 0.f || m1 > 0.f;
    if(use_rev && !heads_on_)
        StartHeads(rev_len_);
    const float gf0 = std::cos(0.5f * kPi * m0), gf1 = std::cos(0.5f * kPi * m1);
    const float gr0 = std::sin(0.5f * kPi * m0), gr1 = std::sin(0.5f * kPi * m1);
    const float gf_step = (gf1 - gf0) / nf, gr_step = (gr1 - gr0) / nf;
    float       gf = gf0, gr = gr0;

    const float step = (delay - delay_) / nf;
    float       d    = delay_;
    for(size_t s = 0; s < n; s++)
    {
        d += step;
        gf += gf_step;
        gr += gr_step;
        line_[0].Write(l[s]);
        line_[1].Write(r[s]);
        float out_l = 0.f, out_r = 0.f;
        if(use_fwd)
        {
            // Read after the write: delay d returns the input of d samples ago.
            out_l = gf * line_[0].ReadLagrange6(d);
            out_r = gf * line_[1].ReadLagrange6(d);
        }
        if(use_rev)
        {
            float yl = 0.f, yr = 0.f;
            for(int h = 0; h < 2; h++)
            {
                Head&          hd = heads_[h];
                const uint32_t dd = 1u + 2u * hd.k; // 1 = newest sample
                yl += hd.s * line_[0].ReadInt(dd);
                yr += hd.s * line_[1].ReadInt(dd);
                const float c = hd.c * hd.rc - hd.s * hd.rs;
                hd.s          = hd.s * hd.rc + hd.c * hd.rs;
                hd.c          = c;
                if(++hd.k >= hd.len)
                {
                    if(h == 0)
                        StartSegment(hd, rev_len_, 0);
                    else
                        StartSegment(hd, HeadBLength(), 0);
                }
            }
            out_l += gr * yl;
            out_r += gr * yr;
        }
        l[s] = out_l;
        r[s] = out_r;
    }
    delay_   = delay;
    rev_mix_ = m1;
    if(heads_on_)
    {
        if(m1 <= 0.f)
        {
            heads_on_ = false;
        }
        else
        {
            for(auto& hd : heads_)
            {
                const float g = 1.5f - 0.5f * (hd.c * hd.c + hd.s * hd.s);
                hd.c *= g;
                hd.s *= g;
            }
        }
    }
}
} // namespace aether
