#include "fdn.h"

#include <cmath>

namespace aether
{
namespace
{
// Loop scaling ("loop units"): the saturator ceiling is 1.0.
constexpr float kInputGain   = 0.5f;  // full-scale input -> ~0.2 per line
constexpr float kAgcRms      = 0.3f;  // default per-line RMS where the AGC starts
constexpr float kAgcAttackMs = 10.f;
constexpr float kAgcRelMs    = 300.f;
constexpr float kCurveFadeSec = 0.03f; // character switch crossfade
constexpr float kMomentSec    = 0.05f; // smoothing of the warmth statistics
constexpr float kDcHz        = 1.f; // 250 Hz loses < 0.0001 dB per pass
// Glide damping: while Size shrinks, every mode in the loop is pushed up in
// frequency (coordinated Doppler); a per-line lowpass that is only active
// while shrinking absorbs content before it folds back above Nyquist.
// Coefficient 1.0 = exact bypass (static or growing Size).
constexpr float kGlideLpMinCoeff = 0.35f; // ~3.4 kHz one-pole at full speed

// Input injection vectors (unit length, mutually orthogonal; mono input
// L = R and side signals L = -R still reach every line).
constexpr float kInL[Fdn::kLines] = {-0.631453f, -0.414345f, 0.392164f,  -0.199606f,
                                      0.200317f,  -0.142942f, -0.199799f, -0.368064f};
constexpr float kInR[Fdn::kLines] = {-0.372903f, 0.156624f,  -0.134061f, 0.356482f,
                                      -0.567828f, 0.415317f,  -0.429355f, -0.109990f};

// In-loop allpass gains alternate in sign: the group-delay ripple of +g and
// -g allpasses is mirrored, so the loops do not share resonance patterns.
constexpr float kApSign[Fdn::kLines] = {1.f, -1.f, 1.f, -1.f, 1.f, -1.f, 1.f, -1.f};

// Output tap sign patterns (orthogonal -> decorrelated, wide stereo tail).
// Every side hears both halves of the network: the halves exchange only part
// of their energy per pass, and in bloom one half can hold more energy than
// the other; hearing both keeps held and blooming drones centred.
constexpr float kTap = 0.35355339f; // 1 / sqrt(8)
constexpr float kOutL[Fdn::kLines] = {kTap, -kTap, kTap,  kTap, -kTap, kTap,  -kTap, -kTap};
constexpr float kOutR[Fdn::kLines] = {kTap, kTap,  -kTap, kTap, kTap,  -kTap, -kTap, -kTap};

// Feedback matrix times 2: an (unnormalised) Hadamard4 on each half, then a
// reflection [c s; s -c] between loop j and j + 4. Orthogonal (after the
// caller's factor 1/2) for c^2 + s^2 = 1; c = s = 1/sqrt(2) is Hadamard8.
// Between two settings (c, s) is interpolated linearly, so c^2 + s^2 <= 1:
// passive, never gain.
inline void MixLoops(float* x, float c, float s)
{
    for(int h = 1; h < 4; h <<= 1)
    {
        for(int i = 0; i < Fdn::kLines; i += 2 * h)
        {
            for(int j = i; j < i + h; j++)
            {
                const float a = x[j];
                const float b = x[j + h];
                x[j]          = a + b;
                x[j + h]      = a - b;
            }
        }
    }
    for(int j = 0; j < 4; j++)
    {
        const float a = x[j];
        const float b = x[j + 4];
        x[j]          = c * a + s * b;
        x[j + 4]      = s * a - c * b;
    }
}
} // namespace

const float Fdn::kRatios[Fdn::kLines] = {0.597535f, 0.713604f, 0.784277f, 0.878319f,
                                         0.963101f, 1.220277f, 1.349049f, 1.493838f};
const float Fdn::kApShare[Fdn::kLines] = {0.1682f, 0.0911f, 0.1346f, 0.1168f,
                                          0.1446f, 0.1293f, 0.1499f, 0.1405f};

bool Fdn::Init(Arena& arena, float sample_rate)
{
    for(int i = 0; i < kLines; i++)
    {
        float* mem = arena.Allocate(kLineSize);
        float* ap  = arena.Allocate(kApSize);
        if(mem == nullptr || ap == nullptr)
            return false;
        lines_[i].Init(mem, kLineSize);
        aps_[i].Init(ap, kApSize);
        dc_[i].Init(kDcHz, sample_rate);
    }
    if(!shimmer_.Init(arena, sample_rate))
        return false;
    sr_        = sample_rate;
    curve_inc_ = 1.f / (kCurveFadeSec * sample_rate);
    agc_.Init(sample_rate, kAgcAttackMs, kAgcRelMs, kAgcRms);
    ResetState();
    return true;
}

void Fdn::ResetState()
{
    for(int i = 0; i < kLines; i++)
    {
        dc_[i].Reset();
        shelf_[i].Reset();
        g_lo_[i]     = 0.f;
        g_hi_[i]     = 0.f;
        glide_lp_[i] = 0.f;
        m2_[i]       = 0.f;
        m4_[i]       = 0.f;
    }
    agc_.Reset();
    shimmer_.Reset();
    shimmer_gain_ = 0.f;
    for(auto& s : sat_)
        s.Reset();
    curve_mix_ = 1.f;
    agc_min_     = 1.f;
    first_block_ = true;
}

void Fdn::SetLoopHighpass(float hz)
{
    for(auto& dc : dc_)
        dc.Init(hz < kDcHz ? kDcHz : hz, sr_);
}

float Fdn::LoopRms() const
{
    return std::sqrt(agc_.Envelope());
}

void Fdn::Process(const float*      in_l,
                  const float*      in_r,
                  float*            wet_l,
                  float*            wet_r,
                  size_t            n,
                  const FdnTargets& t,
                  const float (*mod)[kLines])
{
    if(n == 0)
        return;

    // Shelf gains for the end of this block (per loop: its total length).
    float lo_end[kLines], hi_end[kLines];
    for(int i = 0; i < kLines; i++)
    {
        const float len = kRatios[i] * t.mean_length;
        lo_end[i]       = std::pow(10.f, t.db_lo * len * 0.05f);
        hi_end[i]       = std::pow(10.f, t.db_hi * len * 0.05f);
    }
    const float coeff_end = OnePoleTptCoeff(t.damp_hz, sr_);
    const float cpl       = Clamp(t.coupling, 0.f, 0.5f);
    const float cpl_c_end = std::sqrt(1.f - cpl);
    const float cpl_s_end = std::sqrt(cpl);
    if(first_block_)
    {
        mean_len_   = t.mean_length;
        damp_coeff_ = coeff_end;
        ap_gain_    = t.ap_gain;
        cpl_c_      = cpl_c_end;
        cpl_s_      = cpl_s_end;
        shimmer_gain_ = t.shimmer;
        curve_from_ = curve_to_ = t.curve;
        curve_mix_  = 1.f;
        for(int i = 0; i < kLines; i++)
        {
            g_lo_[i] = lo_end[i];
            g_hi_[i] = hi_end[i];
        }
        first_block_ = false;
    }

    const float inv_n      = 1.f / static_cast<float>(n);
    const float len_step   = (t.mean_length - mean_len_) * inv_n;
    const float coeff_step = (coeff_end - damp_coeff_) * inv_n;
    const float ap_step    = (t.ap_gain - ap_gain_) * inv_n;
    const float cc_step    = (cpl_c_end - cpl_c_) * inv_n;
    const float cs_step    = (cpl_s_end - cpl_s_) * inv_n;
    const float sh_step    = (t.shimmer - shimmer_gain_) * inv_n;
    const bool  shimmer_on = t.shimmer > 0.f || shimmer_gain_ > 0.f;

    // Character switch: the saturator curve glides from where it is now
    // (also from the middle of an earlier glide) to the new one.
    if(t.curve != curve_to_)
    {
        curve_from_ = LerpCurve(curve_from_, curve_to_, curve_mix_);
        curve_to_   = t.curve;
        curve_mix_  = 0.f;
    }
    // Warmth polynomial per loop for this block, from the curve where it is
    // now and the loop's smoothed signal moments.
    Warmth warmth[kLines];
    {
        const SatCurve blk
            = curve_mix_ < 1.f ? LerpCurve(curve_from_, curve_to_, curve_mix_) : curve_to_;
        for(int i = 0; i < kLines; i++)
            warmth[i] = MakeWarmth(blk, m2_[i], m4_[i]);
    }
    float s2[kLines] = {}, s4[kLines] = {};
    // The 2x oversampler delays the loop by ~3 samples; the lines are read
    // that much earlier so every loop keeps its length.
    const float os_delay = oversampling_ ? kOversamplingDelay : 0.f;

    // Shrink speed of the longest line, normalised to the slew limit.
    const float shrink  = Clamp(-len_step * kRatios[kLines - 1] / (0.5f), 0.f, 1.f);
    const float glide_a = 1.f - (1.f - kGlideLpMinCoeff) * shrink;

    float line_share[kLines], ap_share[kLines], lo_step[kLines], hi_step[kLines];
    float g_lo[kLines], g_hi[kLines];
    for(int i = 0; i < kLines; i++)
    {
        line_share[i] = kRatios[i] * (1.f - kApShare[i]);
        ap_share[i]   = kRatios[i] * kApShare[i];
        lo_step[i]    = (lo_end[i] - g_lo_[i]) * inv_n;
        hi_step[i]    = (hi_end[i] - g_hi_[i]) * inv_n;
        g_lo[i]       = g_lo_[i];
        g_hi[i]       = g_hi_[i];
    }

    float len     = mean_len_;
    float coeff   = damp_coeff_;
    float ap_gain = ap_gain_;
    float cpl_c   = cpl_c_;
    float cpl_s   = cpl_s_;
    float sh_gain = shimmer_gain_;
    float agc_min = 1.f;

    for(size_t s = 0; s < n; s++)
    {
        len += len_step;
        coeff += coeff_step;
        ap_gain += ap_step;
        cpl_c += cc_step;
        cpl_s += cs_step;
        sh_gain += sh_step;

        float rd[kLines];
        if(mod != nullptr)
        {
            // The modulator caps its excursion well inside every line; the
            // floor only guards the interpolator's valid range.
            for(int i = 0; i < kLines; i++)
            {
                const float di = line_share[i] * len + mod[s][i] - os_delay;
                rd[i]          = di > 3.f ? di : 3.f;
            }
        }
        else
        {
            for(int i = 0; i < kLines; i++)
            {
                const float di = line_share[i] * len - os_delay;
                rd[i]          = di > 3.f ? di : 3.f;
            }
        }

        float y[kLines];
        if(interp_ == Interp::kLagrange6)
        {
            for(int i = 0; i < kLines; i++)
                y[i] = lines_[i].ReadLagrange6(rd[i]);
        }
        else
        {
            for(int i = 0; i < kLines; i++)
                y[i] = lines_[i].ReadHermite(rd[i]);
        }

        float wl = 0.f, wr = 0.f, power = 0.f;
        for(int i = 0; i < kLines; i++)
        {
            wl += kOutL[i] * y[i];
            wr += kOutR[i] * y[i];
            power += y[i] * y[i];
        }
        wet_l[s] = wl;
        wet_r[s] = wr;

        const float agc = agc_.Process(power * (1.f / kLines));
        agc_min         = agc < agc_min ? agc : agc_min;

        float z[kLines];
        SatCurve curve = curve_to_;
        if(curve_mix_ < 1.f)
        {
            curve_mix_ = curve_mix_ + curve_inc_ < 1.f ? curve_mix_ + curve_inc_ : 1.f;
            curve      = LerpCurve(curve_from_, curve_to_, curve_mix_);
        }
        for(int i = 0; i < kLines; i++)
        {
            g_lo[i] += lo_step[i];
            g_hi[i] += hi_step[i];
            glide_lp_[i] += glide_a * (y[i] - glide_lp_[i]);
            const float u  = agc * shelf_[i].Process(glide_lp_[i], coeff, g_lo[i], g_hi[i]);
            const float u2 = u * u;
            s2[i] += u2;
            s4[i] += u2 * u2;
            const float v = oversampling_ ? sat_[i].Process(u, curve, warmth[i])
                                          : Saturate(Warm(u, warmth[i]), curve);
            // DC blocker behind the saturator: the asymmetric Warm/Drive
            // curves create DC on every pass, which must not reach the lines
            // (and from there the output).
            z[i] = dc_[i].Process(v);
        }

        MixLoops(z, cpl_c, cpl_s);

        float xl = kInputGain * in_l[s];
        float xr = kInputGain * in_r[s];
        {
            // Octave-up copy of the tail, fed back like a second input.
            float sl = wl, sr = wr;
            shimmer_.Process(sl, sr, shimmer_on);
            if(shimmer_on)
            {
                xl += sh_gain * sl;
                xr += sh_gain * sr;
            }
        }
        for(int i = 0; i < kLines; i++)
        {
            const float v = 0.5f * z[i] + kInL[i] * xl + kInR[i] * xr;
            lines_[i].Write(aps_[i].Process(v, ap_share[i] * len, kApSign[i] * ap_gain));
        }
    }

    mean_len_   = t.mean_length;
    damp_coeff_ = coeff_end;
    ap_gain_    = t.ap_gain;
    cpl_c_      = cpl_c_end;
    cpl_s_      = cpl_s_end;
    shimmer_gain_ = t.shimmer;
    {
        const float a = 1.f - std::exp(-static_cast<float>(n) / (kMomentSec * sr_));
        for(int i = 0; i < kLines; i++)
        {
            m2_[i] += a * (s2[i] * inv_n - m2_[i]);
            m4_[i] += a * (s4[i] * inv_n - m4_[i]);
        }
    }
    for(int i = 0; i < kLines; i++)
    {
        g_lo_[i] = lo_end[i];
        g_hi_[i] = hi_end[i];
    }
    agc_min_ = agc_min;
}
} // namespace aether
