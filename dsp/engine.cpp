#include "engine.h"

#include <cmath>

#include "param_map.h"

namespace aether
{
namespace
{
constexpr float  kInputDcHz    = 4.f;
constexpr float  kMixSmoothHz   = 20.f;
constexpr float  kTiltSmoothHz   = 10.f;
// Diffusion follows Absorb more slowly than the damping: a jump of the
// in-loop allpass gains rings (they are only lossless while constant).
constexpr float  kDiffusionSmoothHz = 20.f;
constexpr float  kDepthSmoothHz  = 10.f;
constexpr float  kSpeedSmoothHz  = 5.f;
constexpr float  kFadeInSec     = 0.05f;
constexpr size_t kClearChunk    = 8192; // floats per block while recovering

// T60 telemetry above the damping corner is reported at this frequency.
constexpr float kT60HfHz = 4000.f;

inline float OutputStage(float x)
{
    return SoftKneeCeiling(x, params::kOutKnee, params::kOutCeiling);
}
} // namespace

bool Engine::Init(float sample_rate, float* memory, size_t memory_floats)
{
    sr_ = sample_rate;
    arena_.Init(memory, memory_floats);
    if(!fdn_.Init(arena_, sample_rate) || !predelay_.Init(arena_, sample_rate) || !diffuser_.Init(arena_)
       || !er_.Init(arena_, sample_rate))
        return false;
    size_smooth_.Init(params::kSizeRestHz, params::kFastCvHz, params::kSizeSens);
    predelay_smooth_.Init(params::kSizeRestHz, params::kFastCvHz, params::kSizeSens);
    decay_smooth_.Init(params::kLevelRestHz, params::kFastCvHz, params::kLevelSens);
    absorb_smooth_.Init(params::kLevelRestHz, params::kFastCvHz, params::kLevelSens);
    size_glide_.Init(params::kSizeMaxSlew, params::kSizeAccelTime * sample_rate,
                     params::kSizeGlideTau * sample_rate,
                     params::SizeToMeanLength(0.f, sample_rate),
                     params::SizeToMeanLength(1.f, sample_rate));
    predelay_glide_.Init(params::kPreDelayMaxSlew, params::kPreDelayAccelTime * sample_rate,
                         params::kPreDelayGlideTau * sample_rate,
                         params::PreDelaySamples(0.f, sample_rate),
                         params::PreDelaySamples(1.f, sample_rate));
    for(auto& dc : in_dc_)
    {
        dc.Init(kInputDcHz, sample_rate);
        dc.Reset();
    }
    for(auto& t : tilt_)
        t.Reset();
    mod_.Init(sample_rate);
    in_lp_coeff_ = OnePoleTptCoeff(params::kInputBandwidthHz, sample_rate);
    in_lp_[0] = in_lp_[1] = 0.f;
    limiter_.Init(sample_rate, params::kLimThreshold, params::kLimAttackMs, params::kLimReleaseMs);
    limiter_.Reset();
    leveler_.Init(sample_rate, params::kLevThresholdDb, params::kLevRatio, params::kLevKneeDb,
                  params::kLevDetectMs, params::kLevAttackMs, params::kLevReleaseMs);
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
        size_med_.Reset(c.size);
        predelay_med_.Reset(c.predelay);
        decay_med_.Reset(c.decay);
        absorb_med_.Reset(c.absorb);
        size_smooth_.Reset(c.size);
        predelay_smooth_.Reset(c.predelay);
        size_glide_.Reset(params::SizeToMeanLength(c.size, sr_));
        predelay_glide_.Reset(params::PreDelaySamples(c.predelay, sr_));
        predelay_held_ = c.predelay;
        decay_smooth_.Reset(c.decay);
        mix_smooth_.Reset(c.mix);
        absorb_smooth_.Reset(c.absorb);
        diffusion_smooth_.Reset(params::Diffusion(c.absorb));
        tilt_smooth_.Reset(c.tilt);
        depth_smooth_.Reset(c.depth);
        speed_smooth_.Reset(c.speed);
        const auto tg = params::TiltToGains(params::TiltAmount(c.tilt), sr_);
        tilt_lo_ramp_.Reset(tg.low_minus1);
        tilt_hi_ramp_.Reset(tg.high_minus1);
        tilt_clo_ramp_.Reset(OnePoleTptCoeff(tg.low_hz, sr_));
        tilt_chi_ramp_.Reset(OnePoleTptCoeff(tg.high_hz, sr_));
        mean_len_ = size_glide_.Value();
        float dg, wg;
        params::EqualPowerMix(c.mix, dg, wg);
        const float db = params::LoopDbPerSample(c.decay, mean_len_, sr_);
        dry_ramp_.Reset(dg);
        wet_ramp_.Reset(wg * params::WetNormGain(db, mean_len_, sr_));
        er_ramp_.Reset(wg * params::kErGain);
        first_ = false;
    }

    // ---- control path (block rate) ----
    // Outlier rejection, then smoothing that opens up while a control moves
    // (Size, Pre-Delay, Decay and Absorb follow CV up to a few hundred Hz).
    // Pre-Delay: a step (switch flip) crossfades to the new delay at once
    // instead of gliding; while that crossfade runs, the next step waits.
    if(std::fabs(c.predelay - predelay_held_) > params::kPreDelayJump)
    {
        if(!predelay_.Jumping())
        {
            predelay_held_ = c.predelay;
            predelay_med_.Reset(c.predelay);
            predelay_smooth_.Reset(c.predelay);
            predelay_glide_.Reset(params::PreDelaySamples(c.predelay, sr_));
            predelay_.Jump();
        }
    }
    else
    {
        predelay_held_ = c.predelay;
    }
    const float size     = size_smooth_.Process(size_med_.Process(c.size), dt);
    const float predelay = predelay_smooth_.Process(predelay_med_.Process(predelay_held_), dt);
    const float decay    = decay_smooth_.Process(decay_med_.Process(c.decay), dt);
    const float absorb   = absorb_smooth_.Process(absorb_med_.Process(c.absorb), dt);
    const float mix   = mix_smooth_.Process(c.mix, OnePoleCoeff(kMixSmoothHz, dt));
    const float tilt = tilt_smooth_.Process(c.tilt, OnePoleCoeff(kTiltSmoothHz, dt));
    const float depth = depth_smooth_.Process(c.depth, OnePoleCoeff(kDepthSmoothHz, dt));
    const float speed = speed_smooth_.Process(c.speed, OnePoleCoeff(kSpeedSmoothHz, dt));

    // Size and Pre-Delay glide: velocity- and acceleration-limited (see
    // param_map.h), so the pitch bends smoothly instead of jumping.
    mean_len_            = size_glide_.Process(params::SizeToMeanLength(size, sr_), n);
    const float pre_len  = predelay_glide_.Process(params::PreDelaySamples(predelay, sr_), n);

    const float db        = params::LoopDbPerSample(decay, mean_len_, sr_);
    const float diffusion
        = diffusion_smooth_.Process(params::Diffusion(absorb), OnePoleCoeff(kDiffusionSmoothHz, dt));
    const float damping   = params::Damping(absorb);
    FdnTargets  ft;
    ft.mean_length = mean_len_;
    ft.db          = db;
    ft.damp_pole   = params::DampPole(damping, sr_);
    ft.ap_gain     = params::kLoopApGainMax * diffusion;

    // Modulation: depth as a share of each line's delay.
    const auto ma = params::DepthToAmounts(depth);
    ModTargets mt;
    mt.cyclic    = params::ModFraction(ma.cyclic);
    mt.grain     = params::ModFraction(ma.grain);
    mt.rate_hz   = params::ModRateHz(speed);
    mt.max_delay = fdn_.LineDelay(Fdn::kLines - 1, mean_len_);
    ft.shimmer = params::kShimmerGain * ma.shimmer;
    ft.grain   = mt.grain;
    const auto& ch = params::Character(c.character);
    {
        // On the hold plateau the loop stays (nearly) linear, so a held
        // chord keeps its notes (see kCharacter).
        const float hw = params::HoldWeight(decay);
        ft.curve       = {ch.knee + hw * (ch.hold_knee - ch.knee), ch.ceil + hw * (ch.hold_ceil - ch.ceil),
                          (1.f - hw) * ch.c3};
        // Near the hold plateau and in bloom the loop lowpass never opens
        // fully with Warm or Drive (see CharacterCurve::lp_floor); quieter,
        // decaying tails stay exactly like Soft.
        ft.damp_pole = std::fmax(ft.damp_pole, ch.lp_floor * params::LosslessWeight(decay));
    }
    tele_.character = c.character < 0 ? 0 : (c.character > 2 ? 2 : c.character);
    tele_.mod_kind   = ma.shimmer > 0.f ? 3 : (ma.grain > 0.f ? 2 : (ma.cyclic > 0.f ? 1 : 0));
    tele_.mod_amount = ma.cyclic > ma.grain ? ma.cyclic : ma.grain;
    tele_.shimmer    = ma.shimmer;
    tele_.mod_rate_hz = mt.rate_hz;
    fdn_.SetLoopHighpass(params::LoopHighpassHz(decay));

    float dry_g, wet_g;
    params::EqualPowerMix(mix, dry_g, wet_g);
    const float norm = params::WetNormGain(db, mean_len_, sr_);
    fdn_.SetAgcThreshold(params::LoopAgcThreshold(norm) * ch.agc_scale);

    tele_.t60 = params::T60FromDbPerSample(db, sr_);
    {
        // The line lowpass costs the same per pass at every decay setting.
        const float hf  = params::DampGainAt(ft.damp_pole, kT60HfHz, sr_);
        tele_.t60_hf    = params::T60FromDbPerSample(db + 20.f * std::log10(hf) / mean_len_, sr_);
    }
    tele_.recovering = clearing_;

    dry_ramp_.Start(dry_g, n);
    {
        const auto tg = params::TiltToGains(params::TiltAmount(tilt), sr_);
        tilt_lo_ramp_.Start(tg.low_minus1, n);
        tilt_hi_ramp_.Start(tg.high_minus1, n);
        tilt_clo_ramp_.Start(OnePoleTptCoeff(tg.low_hz, sr_), n);
        tilt_chi_ramp_.Start(OnePoleTptCoeff(tg.high_hz, sr_), n);
    }
    float lim_min = 1.f;

    // ---- fault recovery: dry only while the delay memory is cleared ----
    if(clearing_)
    {
        const size_t cleared = arena_.ClearChunk(clear_pos_, kClearChunk);
        clear_pos_ += cleared;
        if(cleared == 0)
        {
            fdn_.ResetState();
            predelay_.Reset();
            diffuser_.Reset();
            er_.Reset();
            mod_.Reset();
            for(auto& t : tilt_)
                t.Reset();
            for(auto& dc : in_dc_)
                dc.Reset();
            in_lp_[0] = in_lp_[1] = 0.f;
            clearing_ = false;
            fade_     = 0.f;
            wet_ramp_.Reset(0.f);
            er_ramp_.Reset(0.f);
            leveler_.Reset();
        }
        float pk_l = 0.f, pk_r = 0.f;
        for(size_t s = 0; s < n; s++)
        {
            const float dg = dry_ramp_.Next();
            const float xl = IsFinite(in_l[s]) ? in_l[s] : 0.f;
            const float xr = IsFinite(in_r[s]) ? in_r[s] : 0.f;
            float l = dg * xl, r = dg * xr;
            tilt_lo_ramp_.Next();
            tilt_hi_ramp_.Next();
            tilt_clo_ramp_.Next();
            tilt_chi_ramp_.Next();
            limiter_.Process(l, r);
            lim_min  = std::fmin(lim_min, limiter_.Gain());
            out_l[s] = OutputStage(l);
            out_r[s] = OutputStage(r);
            pk_l     = std::fmax(pk_l, std::fabs(out_l[s]));
            pk_r     = std::fmax(pk_r, std::fabs(out_r[s]));
        }
        tele_.out_peak[0]  = pk_l;
        tele_.out_peak[1]  = pk_r;
        tele_.limiter_gain = lim_min;
        return;
    }

    float fade_target = fade_;
    if(fade_target < 1.f)
        fade_target = std::fmin(1.f, fade_ + dt / kFadeInSec);
    wet_ramp_.Start(wet_g * norm * fade_target, n);
    er_ramp_.Start(wet_g * params::kErGain * fade_target, n);

    // ---- audio path ----
    for(size_t s = 0; s < n; s++)
    {
        // DC blocker, then the input bandwidth (zero-delay one pole).
        const float xl = in_dc_[0].Process(in_l[s]);
        const float xr = in_dc_[1].Process(in_r[s]);
        const float vl = (xl - in_lp_[0]) * in_lp_coeff_;
        const float vr = (xr - in_lp_[1]) * in_lp_coeff_;
        fdn_in_l_[s]   = vl + in_lp_[0];
        fdn_in_r_[s]   = vr + in_lp_[1];
        in_lp_[0]      = fdn_in_l_[s] + vl;
        in_lp_[1]      = fdn_in_r_[s] + vr;
    }
    if(inject_fault_)
    {
        fdn_in_l_[0]  = NAN;
        inject_fault_ = false;
    }

    predelay_.Process(fdn_in_l_, fdn_in_r_, n, pre_len, c.reverse,
                      params::ReverseSamples(predelay, sr_));
    tele_.reverse       = predelay_.ReverseMix();
    tele_.reverse_phase = predelay_.ReversePhase();
    diffuser_.Process(fdn_in_l_, fdn_in_r_, n,
                      std::fmin(mean_len_, params::kDiffuserMaxMeanMs * 0.001f * sr_),
                      params::kInputApGainMax * diffusion);
    er_.Process(fdn_in_l_, fdn_in_r_, er_l_, er_r_, n, mean_len_, params::DampCornerHz(damping),
                1.f - params::kErHfDamp * damping);
    const ModMode mode = mod_.Process(n, mt, mod_buf_);
    fdn_.Process(fdn_in_l_, fdn_in_r_, wet_l_, wet_r_, n, ft, mod_buf_, mode);
    tele_.mod_signal = mod_.Signal0();
    tele_.mod_led    = mod_.LedPhase();

    float pk_l = 0.f, pk_r = 0.f;
    bool  ok   = IsFinite(fdn_.LoopRms());
    leveler_.BeginBlock(n);
    for(size_t s = 0; s < n; s++)
    {
        const float dg = dry_ramp_.Next();
        const float wg = wet_ramp_.Next();
        const float eg = er_ramp_.Next();
        const float tl = tilt_lo_ramp_.Next();
        const float th = tilt_hi_ramp_.Next();
        const float c_lo = tilt_clo_ramp_.Next();
        const float c_hi = tilt_chi_ramp_.Next();
        float wl = tilt_[0].Process(wg * wet_l_[s] + eg * er_l_[s], c_lo, c_hi, tl, th);
        float wr = tilt_[1].Process(wg * wet_r_[s] + eg * er_r_[s], c_lo, c_hi, tl, th);
        if(leveler_on_)
            leveler_.Process(wl, wr);
        float       ml = dg * in_l[s] + wl;
        float       mr = dg * in_r[s] + wr;
        limiter_.Process(ml, mr);
        lim_min       = std::fmin(lim_min, limiter_.Gain());
        const float l = OutputStage(ml);
        const float r = OutputStage(mr);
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
        limiter_.Reset();
        for(size_t s = 0; s < n; s++)
        {
            const float xl = IsFinite(in_l[s]) ? in_l[s] : 0.f;
            const float xr = IsFinite(in_r[s]) ? in_r[s] : 0.f;
            float l = dry_g * xl, r = dry_g * xr;
            limiter_.Process(l, r);
            out_l[s] = OutputStage(l);
            out_r[s] = OutputStage(r);
        }
        clearing_  = true;
        clear_pos_ = 0;
        fade_      = 0.f;
        wet_ramp_.Reset(0.f);
        er_ramp_.Reset(0.f);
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
    tele_.limiter_gain = lim_min;
}
} // namespace aether
