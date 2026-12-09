#include "engine.h"

#include <cmath>

#include "param_map.h"

namespace aether
{
namespace
{
constexpr float  kInputDcHz    = 4.f;
constexpr float  kDecaySmoothHz = 10.f;
constexpr float  kMixSmoothHz   = 20.f;
constexpr float  kFadeInSec     = 0.05f;
constexpr size_t kClearChunk    = 8192; // floats per block while recovering

// Size: ~1 Hz at rest, up to 150 Hz while moving.
constexpr float kSizeSmoothBaseHz = 1.f;
constexpr float kSizeSmoothMaxHz  = 150.f;
constexpr float kSizeSmoothSens   = 15000.f;

inline float OutputStage(float x)
{
    return SoftKneeCeiling(x, params::kOutKnee, params::kOutCeiling);
}
} // namespace

bool Engine::Init(float sample_rate, float* memory, size_t memory_floats)
{
    sr_ = sample_rate;
    arena_.Init(memory, memory_floats);
    if(!fdn_.Init(arena_, sample_rate))
        return false;
    size_smooth_.Init(kSizeSmoothBaseHz, kSizeSmoothMaxHz, kSizeSmoothSens);
    for(auto& dc : in_dc_)
    {
        dc.Init(kInputDcHz, sample_rate);
        dc.Reset();
    }
    first_    = true;
    clearing_ = false;
    fade_     = 1.f;
    tele_     = Telemetry{};
    return true;
}

void Engine::Process(const float*    in_l,
                     const float*    in_r,
                     float*          out_l,
                     float*          out_r,
                     size_t          n,
                     const Controls& controls)
{
    size_t done = 0;
    while(done < n)
    {
        const size_t chunk = (n - done) < kMaxBlock ? (n - done) : kMaxBlock;
        ProcessChunk(in_l + done, in_r + done, out_l + done, out_r + done, chunk,
                     controls);
        done += chunk;
    }
}

void Engine::ProcessChunk(const float*    in_l,
                          const float*    in_r,
                          float*          out_l,
                          float*          out_r,
                          size_t          n,
                          const Controls& c)
{
    const float dt = static_cast<float>(n) / sr_;

    if(first_)
    {
        size_smooth_.Reset(c.size);
        decay_smooth_.Reset(c.decay);
        mix_smooth_.Reset(c.mix);
        mean_len_ = params::SizeToMeanLength(c.size, sr_);
        len_vel_  = 0.f;
        float dg, wg;
        params::EqualPowerMix(c.mix, dg, wg);
        dry_ramp_.Reset(dg);
        wet_ramp_.Reset(wg * params::WetNormGain(c.decay, mean_len_, sr_));
        first_ = false;
    }

    // ---- control path (block rate) ----
    const float size  = size_smooth_.Process(c.size, dt);
    const float decay = decay_smooth_.Process(c.decay, OnePoleCoeff(kDecaySmoothHz, dt));
    const float mix   = mix_smooth_.Process(c.mix, OnePoleCoeff(kMixSmoothHz, dt));

    // Size glide: velocity-limited and acceleration-limited (see param_map.h).
    {
        const float nf     = static_cast<float>(n);
        const float target = params::SizeToMeanLength(size, sr_);
        const float v_des  = Clamp((target - mean_len_) / (params::kSizeGlideTau * sr_),
                                   -params::kSizeMaxSlew, params::kSizeMaxSlew);
        const float dv_max = params::kSizeMaxSlew / (params::kSizeAccelTime * sr_) * nf;
        len_vel_ += Clamp(v_des - len_vel_, -dv_max, dv_max);
        mean_len_ += len_vel_ * nf;
        const float lo = params::SizeToMeanLength(0.f, sr_);
        const float hi = params::SizeToMeanLength(1.f, sr_);
        if(mean_len_ < lo || mean_len_ > hi)
        {
            mean_len_ = Clamp(mean_len_, lo, hi);
            len_vel_  = 0.f;
        }
    }

    const float db_per_sample = params::LoopDbPerSample(decay, mean_len_, sr_);
    fdn_.SetLoopHighpass(params::LoopHighpassHz(decay));

    float dry_g, wet_g;
    params::EqualPowerMix(mix, dry_g, wet_g);
    const float norm = params::WetNormGain(decay, mean_len_, sr_);
    fdn_.SetAgcThreshold(params::LoopAgcThreshold(norm));

    tele_.t60        = params::NominalT60(decay, mean_len_, sr_);
    tele_.recovering = clearing_;

    dry_ramp_.Start(dry_g, n);

    // ---- fault recovery: dry only while the delay memory is cleared ----
    if(clearing_)
    {
        const size_t cleared = arena_.ClearChunk(clear_pos_, kClearChunk);
        clear_pos_ += cleared;
        if(cleared == 0)
        {
            fdn_.ResetState();
            for(auto& dc : in_dc_)
                dc.Reset();
            clearing_ = false;
            fade_     = 0.f;
            wet_ramp_.Reset(0.f);
        }
        float pk_l = 0.f, pk_r = 0.f;
        for(size_t s = 0; s < n; s++)
        {
            const float dg = dry_ramp_.Next();
            const float xl = IsFinite(in_l[s]) ? in_l[s] : 0.f;
            const float xr = IsFinite(in_r[s]) ? in_r[s] : 0.f;
            out_l[s]       = OutputStage(dg * xl);
            out_r[s]       = OutputStage(dg * xr);
            pk_l           = std::fmax(pk_l, std::fabs(out_l[s]));
            pk_r           = std::fmax(pk_r, std::fabs(out_r[s]));
        }
        tele_.out_peak[0] = pk_l;
        tele_.out_peak[1] = pk_r;
        return;
    }

    float fade_target = fade_;
    if(fade_target < 1.f)
        fade_target = std::fmin(1.f, fade_ + dt / kFadeInSec);
    wet_ramp_.Start(wet_g * norm * fade_target, n);

    // ---- audio path ----
    for(size_t s = 0; s < n; s++)
    {
        fdn_in_l_[s] = in_dc_[0].Process(in_l[s]);
        fdn_in_r_[s] = in_dc_[1].Process(in_r[s]);
    }
    if(inject_fault_)
    {
        fdn_in_l_[0]  = NAN;
        inject_fault_ = false;
    }

    fdn_.Process(fdn_in_l_, fdn_in_r_, wet_l_, wet_r_, n, mean_len_, db_per_sample);

    float pk_l = 0.f, pk_r = 0.f;
    bool  ok   = IsFinite(fdn_.LoopRms());
    for(size_t s = 0; s < n; s++)
    {
        const float dg = dry_ramp_.Next();
        const float wg = wet_ramp_.Next();
        const float l  = OutputStage(dg * in_l[s] + wg * wet_l_[s]);
        const float r  = OutputStage(dg * in_r[s] + wg * wet_r_[s]);
        ok             = ok && IsFinite(l) && IsFinite(r);
        out_l[s]       = l;
        out_r[s]       = r;
        pk_l           = std::fmax(pk_l, std::fabs(l));
        pk_r           = std::fmax(pk_r, std::fabs(r));
    }

    if(!ok)
    {
        // Something went non-finite: output the dry signal for this block,
        // then clear all delay memory over the next blocks and fade back in.
        for(size_t s = 0; s < n; s++)
        {
            const float xl = IsFinite(in_l[s]) ? in_l[s] : 0.f;
            const float xr = IsFinite(in_r[s]) ? in_r[s] : 0.f;
            out_l[s]       = OutputStage(dry_g * xl);
            out_r[s]       = OutputStage(dry_g * xr);
        }
        clearing_  = true;
        clear_pos_ = 0;
        fade_      = 0.f;
        wet_ramp_.Reset(0.f);
        tele_.faults++;
        tele_.recovering = true;
        pk_l = pk_r = 0.f;
    }
    else
    {
        fade_ = fade_target;
    }

    tele_.out_peak[0] = pk_l;
    tele_.out_peak[1] = pk_r;
    tele_.loop_rms    = fdn_.LoopRms();
    tele_.agc_gain    = fdn_.AgcGainMin();
}
} // namespace aether
