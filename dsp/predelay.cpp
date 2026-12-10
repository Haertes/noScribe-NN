#include "predelay.h"

#include <cmath>

#include "dsp_common.h"

namespace aether
{
namespace
{
constexpr float kRevFadeSec    = 0.02f;  // reverse on/off crossfade
constexpr float kJumpFadeSec   = 0.03f;  // Pre-Delay switch crossfade
constexpr float kOverlapShare  = 0.125f; // segment share of the boundary overlap
constexpr float kOverlapMinSec = 0.004f;
constexpr float kOverlapMaxSec = 0.012f;
} // namespace

bool PreDelay::Init(Arena& arena, float sample_rate)
{
    for(auto& line : line_)
    {
        float* mem = arena.Allocate(kSize);
        if(mem == nullptr)
            return false;
        line.Init(mem, kSize);
    }
    sr_       = sample_rate;
    fade_inc_ = 1.f / (kRevFadeSec * sample_rate);
    jump_inc_ = 1.f / (kJumpFadeSec * sample_rate);
    Reset();
    return true;
}

void PreDelay::Reset()
{
    first_    = true;
    rev_mix_  = 0.f;
    heads_on_ = false;
    fading_   = false;
    heads_[0] = Head{};
    heads_[1] = Head{};
    jump_pos_     = 1.f;
    jump_pending_ = false;
}

void PreDelay::StartSegment(Head& h)
{
    h.k               = 0;
    h.len             = rev_len_;
    const float x     = Clamp(kOverlapShare * static_cast<float>(h.len), kOverlapMinSec * sr_,
                              kOverlapMaxSec * sr_);
    uint32_t    ov    = static_cast<uint32_t>(x + 0.5f);
    const uint32_t mx = h.len / 2u;
    h.overlap         = ov < mx ? ov : mx;
    if(h.overlap < 1u)
        h.overlap = 1u;
}

void PreDelay::Process(float* l, float* r, size_t n, float delay, bool reverse, float reverse_len)
{
    if(n == 0)
        return;
    const float hi = static_cast<float>(kSize) - 8.f;
    delay          = delay < 3.f ? 3.f : (delay > hi ? hi : delay);
    if(first_)
    {
        delay_        = delay;
        first_        = false;
        jump_pending_ = false;
    }
    if(jump_pending_)
    {
        // The old read stays where it is and fades out, the new one starts
        // at the target.
        jump_from_    = delay_;
        delay_        = delay;
        jump_pos_     = 0.f;
        jump_pending_ = false;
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
    {
        StartSegment(heads_[0]);
        fading_   = false;
        heads_on_ = true;
    }
    const float gf0 = std::cos(0.5f * kPi * m0), gf1 = std::cos(0.5f * kPi * m1);
    const float gr0 = std::sin(0.5f * kPi * m0), gr1 = std::sin(0.5f * kPi * m1);
    const float gf_step = (gf1 - gf0) / nf, gr_step = (gr1 - gr0) / nf;
    float       gf = gf0, gr = gr0;

    const float step = (delay - delay_) / nf;
    float       d    = delay_;
    // Jump crossfade, equal power, gains ramped linearly within the block.
    const bool jumping = jump_pos_ < 1.f;
    float      j1 = 1.f, gn = 1.f, go = 0.f, gn_step = 0.f, go_step = 0.f;
    if(jumping)
    {
        j1      = Clamp(jump_pos_ + jump_inc_ * nf, 0.f, 1.f);
        gn      = std::sin(0.5f * kPi * jump_pos_);
        go      = std::cos(0.5f * kPi * jump_pos_);
        gn_step = (std::sin(0.5f * kPi * j1) - gn) / nf;
        go_step = (std::cos(0.5f * kPi * j1) - go) / nf;
    }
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
            float yl = line_[0].ReadLagrange6(d);
            float yr = line_[1].ReadLagrange6(d);
            if(jumping)
            {
                gn += gn_step;
                go += go_step;
                yl = gn * yl + go * line_[0].ReadLagrange6(jump_from_);
                yr = gn * yr + go * line_[1].ReadLagrange6(jump_from_);
            }
            out_l = gf * yl;
            out_r = gf * yr;
        }
        if(use_rev)
        {
            Head& a = heads_[0];
            if(!fading_ && a.k + a.overlap >= a.len)
            {
                // The next segment starts at the newest audio and fades in
                // while this one plays out.
                StartSegment(heads_[1]);
                const float w = 0.5f * kPi / static_cast<float>(a.overlap);
                xrc_          = std::cos(w);
                xrs_          = std::sin(w);
                xc_           = 1.f;
                xs_           = 0.f;
                fading_       = true;
            }
            const uint32_t da = 1u + 2u * a.k; // 1 = newest sample
            float          yl = line_[0].ReadInt(da);
            float          yr = line_[1].ReadInt(da);
            if(fading_)
            {
                Head&          b  = heads_[1];
                const uint32_t db = 1u + 2u * b.k;
                yl                = xc_ * yl + xs_ * line_[0].ReadInt(db);
                yr                = xc_ * yr + xs_ * line_[1].ReadInt(db);
                const float c     = xc_ * xrc_ - xs_ * xrs_;
                xs_               = xs_ * xrc_ + xc_ * xrs_;
                xc_               = c;
                b.k++;
            }
            if(++a.k >= a.len)
            {
                if(fading_)
                {
                    heads_[0] = heads_[1];
                    fading_   = false;
                }
                else
                {
                    StartSegment(a);
                }
            }
            out_l += gr * yl;
            out_r += gr * yr;
        }
        l[s] = out_l;
        r[s] = out_r;
    }
    delay_   = delay;
    jump_pos_ = j1;
    rev_mix_ = m1;
    if(heads_on_ && m1 <= 0.f)
        heads_on_ = false;
}
} // namespace aether
