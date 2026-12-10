#include "fdn.h"

#include <cmath>

namespace aether
{
namespace
{
// Loop scaling ("loop units"): the saturator ceiling is 1.0.
constexpr float kAgcRms      = 0.3f;  // default per-line RMS where the AGC starts
constexpr float kAgcAttackMs = 10.f;
constexpr float kAgcRelMs    = 300.f;
constexpr float kCurveFadeSec = 0.03f; // character switch crossfade
constexpr float kMomentSec    = 0.05f; // smoothing of the warmth statistics
constexpr float kDcHz        = 1.f; // 250 Hz loses < 0.0001 dB per pass
// Glide damping: while Size shrinks, every mode in the loop is pushed up in
// frequency (coordinated Doppler); the line lowpass closes while shrinking
// fast so content is absorbed before it folds back above Nyquist.
constexpr float kGlidePoleMax = 0.65f; // ~3.4 kHz one-pole at full speed
constexpr float kGlideSlew    = 0.5f;  // shrink speed (samples/sample) for the full pole
// Grain fades: split frequency (times 1 / spread in s) above which the
// fade gets its power back. The two reads are fully unrelated from ~1 / spread;
// a lower split also lifts partly related mids (a held tail would grow at
// fast Speed), a higher one leaves more of the loss: 0.6 balances both.
constexpr float kFadeSplit = 0.6f;
// The length arrives as a ramp per block, so its speed (= pitch) would step
// at every block edge; a one-pole per sample makes the speed continuous
// (lag 16 samples).
constexpr float kLenSmooth = 1.f / 16.f;
// Whole-sample snapping: a fractional read loses a little treble, and how
// much depends on the fraction, so each loop would lose its own amount per
// pass. In a long tail or on hold the least damped modes then outlive the
// rest and stand out as single high tones. Every static loop and allpass
// delay therefore drifts to the nearest whole sample (all reads then share
// the same fraction, 1 - the oversampler's 0.19 samples, and lose the same).
// The drift is at most kSnapRate samples per second: a pitch change of
// < 0.2 cent, far below hearing, and it never fights a Size glide.
constexpr float kSnapRate = 4.f;

// Offset (|o| <= 1) that puts `d + o` on a whole sample, as close to the
// current offset as possible.
inline float SnapTarget(float d, float o)
{
    float r = std::round(d + o) - d;
    if(r > 1.f || r < -1.f)
        r = std::round(d) - d;
    return r;
}

#if AETHER_FDN_LINES == 4
// Chosen for the zero-diagonal mix below by measuring how far the loudest
// mode of the late tail stands above its neighbours (small and medium rooms,
// all Absorb settings), among the best sets the one that keeps a held,
// deeply modulated tail about as steady as before. The old set (0.679, 0.884,
// 1.149, 1.289) with the Hadamard mix let single low-mid modes stand out by
// up to 16 dB.
constexpr float kRatioTable[4]  = {0.687785f, 0.817668f, 1.163180f, 1.331368f};
constexpr float kApShareTable[4] = {0.1531f, 0.1247f, 0.1389f, 0.1163f};
constexpr float kApMaxMsTable[4] = {14.3f, 12.1f, 10.9f, 9.2f};
// Input injection vectors (unit length, mutually orthogonal; mono input
// L = R and side signals L = -R still reach every line).
constexpr float kInL[4] = {-0.278644f, -0.271845f, -0.63236f, 0.66976f};
constexpr float kInR[4] = {0.658543f, -0.656098f, 0.264143f, 0.25707f};
// Output tap sign patterns (orthogonal -> decorrelated, wide stereo tail).
constexpr float kOutL[4] = {0.5f, -0.5f, 0.5f, 0.5f};
constexpr float kOutR[4] = {0.5f, 0.5f, -0.5f, 0.5f};
#else
constexpr float kRatioTable[8]  = {0.597535f, 0.713604f, 0.784277f, 0.878319f,
                                   0.963101f, 1.220277f, 1.349049f, 1.493838f};
constexpr float kApShareTable[8] = {0.1682f, 0.0911f, 0.1346f, 0.1168f,
                                    0.1446f, 0.1293f, 0.1499f, 0.1405f};
constexpr float kApMaxMsTable[8] = {14.3f, 13.3f, 12.1f, 11.3f, 10.9f, 10.3f, 9.7f, 9.2f};
constexpr float kInL[8] = {-0.631453f, -0.414345f, 0.392164f,  -0.199606f,
                           0.200317f,  -0.142942f, -0.199799f, -0.368064f};
constexpr float kInR[8] = {-0.372903f, 0.156624f,  -0.134061f, 0.356482f,
                           -0.567828f, 0.415317f,  -0.429355f, -0.109990f};
constexpr float kTap8    = 0.35355339f; // 1 / sqrt(8)
constexpr float kOutL[8] = {kTap8, -kTap8, kTap8,  kTap8, -kTap8, kTap8,  -kTap8, -kTap8};
constexpr float kOutR[8] = {kTap8, kTap8,  -kTap8, kTap8, kTap8,  -kTap8, -kTap8, -kTap8};
#endif

// In-loop allpass gains alternate in sign: the group-delay ripple of +g and
// -g allpasses is mirrored, so the loops do not share resonance patterns.
constexpr float ApSign(int i)
{
    return (i & 1) ? -1.f : 1.f;
}

// Full-scale input -> ~0.2 per line, whatever the number of lines.
constexpr float kInputGain = AETHER_FDN_LINES == 4 ? 0.35355339f : 0.5f;
// Normalisation of the unnormalised mix (4 lines: 1 / sqrt(3), 8: 1 / sqrt(8)).
constexpr float kMixNorm = AETHER_FDN_LINES == 4 ? 0.57735027f : 0.35355339f;

#if AETHER_FDN_LINES == 4
// Four lines: an orthogonal matrix with a zero diagonal (a conference matrix,
// times 1 / sqrt(3)), so no line feeds back into itself. With the Hadamard
// matrix every line returned half of itself on each pass: four strong comb
// filters, whose low modes rang out as single tones in small and medium
// rooms. Here every pass moves the sound on to the three other lines.
//   [ 0  1  1  1 ]
//   [ 1  0 -1  1 ]
//   [ 1  1  0 -1 ]
//   [ 1 -1  1  0 ]
inline void MixLoops(float* x)
{
    const float a = x[0], b = x[1], c = x[2], d = x[3];
    x[0]          = b + c + d;
    x[1]          = a - c + d;
    x[2]          = a + b - d;
    x[3]          = a - b + c;
}
#else
// Eight lines: unnormalised fast Walsh-Hadamard transform (the diagonal is
// only 1 / sqrt(8) here).
inline void MixLoops(float* x)
{
    for(int h = 1; h < Fdn::kLines; h <<= 1)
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
}
#endif
} // namespace

const float Fdn::kRatios[Fdn::kLines]  = {
#if AETHER_FDN_LINES == 4
    kRatioTable[0], kRatioTable[1], kRatioTable[2], kRatioTable[3]
#else
    kRatioTable[0], kRatioTable[1], kRatioTable[2], kRatioTable[3],
    kRatioTable[4], kRatioTable[5], kRatioTable[6], kRatioTable[7]
#endif
};
const float Fdn::kApShare[Fdn::kLines] = {
#if AETHER_FDN_LINES == 4
    kApShareTable[0], kApShareTable[1], kApShareTable[2], kApShareTable[3]
#else
    kApShareTable[0], kApShareTable[1], kApShareTable[2], kApShareTable[3],
    kApShareTable[4], kApShareTable[5], kApShareTable[6], kApShareTable[7]
#endif
};
const float Fdn::kApMaxMs[Fdn::kLines] = {
#if AETHER_FDN_LINES == 4
    kApMaxMsTable[0], kApMaxMsTable[1], kApMaxMsTable[2], kApMaxMsTable[3]
#else
    kApMaxMsTable[0], kApMaxMsTable[1], kApMaxMsTable[2], kApMaxMsTable[3],
    kApMaxMsTable[4], kApMaxMsTable[5], kApMaxMsTable[6], kApMaxMsTable[7]
#endif
};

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
        ap_max_[i] = kApMaxMs[i] * 0.001f * sample_rate;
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
        lp_[i]    = 0.f;
        fade_lp_[i] = 0.f;
        snap_[i]    = 0.f;
        snap_ap_[i] = 0.f;
        m2_[i] = 0.f;
        m4_[i] = 0.f;
    }
    agc_.Reset();
    shimmer_.Reset();
    shimmer_gain_ = 0.f;
    for(auto& s : sat_)
        s.Reset();
    curve_mix_   = 1.f;
    agc_min_     = 1.f;
    first_block_ = true;
    first_fade_  = true;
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

float Fdn::LineDelay(int i, float mean_length) const
{
    const float total = kRatios[i] * mean_length;
    const float ap    = std::fmin(kApShare[i] * total, ap_max_[i]);
    return total - ap;
}

void Fdn::Process(const float*      in_l,
                  const float*      in_r,
                  float*            wet_l,
                  float*            wet_r,
                  size_t            n,
                  const FdnTargets& t,
                  const ModFrame*   mod,
                  ModMode           mode)
{
    if(n == 0)
        return;
    if(mod == nullptr)
        mode = ModMode::kOff;

    // Gain per line, scaled with its length: every loop loses the same per
    // second, so all modes of the network decay alike (with one gain for all
    // lines, modes living mostly in the longest line ring on). `t.db` is per
    // sample, so the mean loop has the nominal decay. The lowpass is the same
    // for every line, like the inspiration's (scaling it too made no
    // audible difference and cost bass on a damped hold).
    const float pole_end = Clamp(t.damp_pole, 0.f, 0.999f);
    float       gain_end[kLines], snap_end[kLines], snap_ap_end[kLines];
    // The 2x oversampler delays the loop by ~3 samples; the lines are read
    // that much earlier so every loop keeps its length.
    const float os_delay = oversampling_ ? kOversamplingDelay : 0.f;
    for(int i = 0; i < kLines; i++)
    {
        gain_end[i]  = std::pow(10.f, t.db * t.mean_length * kRatios[i] * 0.05f);
        const float total = kRatios[i] * t.mean_length;
        const float ap    = std::fmin(kApShare[i] * total, ap_max_[i]);
        snap_end[i]       = SnapTarget(total - ap - os_delay, first_block_ ? 0.f : snap_[i]);
        snap_ap_end[i]    = SnapTarget(ap, first_block_ ? 0.f : snap_ap_[i]);
    }
    if(first_block_)
    {
        mean_len_     = t.mean_length;
        len_s_        = t.mean_length;
        pole_         = pole_end;
        for(int i = 0; i < kLines; i++)
        {
            gain_[i]    = gain_end[i];
            snap_[i]    = snap_end[i];
            snap_ap_[i] = snap_ap_end[i];
        }
        ap_gain_      = t.ap_gain;
        shimmer_gain_ = t.shimmer;
        curve_from_ = curve_to_ = t.curve;
        curve_mix_  = 1.f;
        first_block_ = false;
    }

    const float inv_n     = 1.f / static_cast<float>(n);
    const float len_step  = (t.mean_length - mean_len_) * inv_n;
    const float snap_max  = kSnapRate * static_cast<float>(n) / sr_;
    const float pole_step = (pole_end - pole_) * inv_n;
    float gain_step[kLines], snap_step[kLines], snap_ap_step[kLines];
    for(int i = 0; i < kLines; i++)
    {
        gain_step[i]    = (gain_end[i] - gain_[i]) * inv_n;
        snap_step[i]    = Clamp(snap_end[i] - snap_[i], -snap_max, snap_max) * inv_n;
        snap_ap_step[i] = Clamp(snap_ap_end[i] - snap_ap_[i], -snap_max, snap_max) * inv_n;
    }
    const float ap_step   = (t.ap_gain - ap_gain_) * inv_n;
    const float sh_step   = (t.shimmer - shimmer_gain_) * inv_n;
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
    // Grain fades: where two grains overlap, the parts of the line that the
    // two reads see as unrelated (above ~0.45 / (spread * delay)) would lose
    // power (a^2 + b^2 < 1); that band gets 1 / sqrt(a^2 + b^2), the related
    // lows keep the plain crossfade (a + b = 1). Outside the fades a or b is
    // 0 and the read passes untouched.
    float fade_c[kLines], fade_c_step[kLines];
    for(int i = 0; i < kLines; i++)
    {
        const float span = (t.grain > 1e-6f ? t.grain : 1e-6f) * LineDelay(i, t.mean_length) / sr_;
        const float c    = 1.f - std::exp(-kTwoPi * Clamp(kFadeSplit / span, 20.f, 0.45f * sr_) / sr_);
        if(first_fade_)
            fade_c_[i] = c;
        fade_c[i]      = fade_c_[i];
        fade_c_step[i] = (c - fade_c[i]) * inv_n;
        fade_c_[i]     = c;
    }
    first_fade_ = false;
    const float rd_max   = static_cast<float>(kLineSize) - 4.f;

    // Shrink speed of the longest line: closes the line lowpass (see above).
    const float shrink     = Clamp(-len_step * kRatios[kLines - 1] / kGlideSlew, 0.f, 1.f);
    const float glide_pole = kGlidePoleMax * shrink;

    float len     = mean_len_;
    float pole    = pole_;
    float ap_gain = ap_gain_;
    float sh_gain = shimmer_gain_;
    float agc_min = 1.f;

    for(size_t s = 0; s < n; s++)
    {
        len += len_step;
        len_s_ += kLenSmooth * (len - len_s_);
        pole += pole_step;
        ap_gain += ap_step;
        sh_gain += sh_step;

        // Allpass and line delays (the allpass share is capped in ms).
        float ap_len[kLines], line_len[kLines];
        for(int i = 0; i < kLines; i++)
        {
            gain_[i] += gain_step[i];
            snap_[i] += snap_step[i];
            snap_ap_[i] += snap_ap_step[i];
            const float total  = kRatios[i] * len_s_;
            const float ap_raw = std::fmin(kApShare[i] * total, ap_max_[i]);
            ap_len[i]          = ap_raw + snap_ap_[i];
            line_len[i]        = total - ap_raw + snap_[i];
        }

        float y[kLines];
        if(mode == ModMode::kGrains)
        {
            const ModFrame& m = mod[s];
            for(int i = 0; i < kLines; i++)
            {
                // At most two grains are audible at a time (see modulation.h).
                float acc = 0.f, w2 = 0.f;
                for(int k = 0; k < kGrainLayers; k++)
                {
                    const float w = m.w[i][k];
                    if(w == 0.f)
                        continue;
                    float d = line_len[i] * (1.f + m.off[i][k]) - os_delay;
                    d       = d < 3.f ? 3.f : (d > rd_max ? rd_max : d);
                    acc += w * Read(i, d);
                    w2 += w * w;
                }
                fade_c[i] += fade_c_step[i];
                fade_lp_[i] += fade_c[i] * (acc - fade_lp_[i]);
                // w2 >= 0.5 (two weights summing to 1): gain <= sqrt(2).
                y[i] = w2 < 0.9999f ? acc + (1.f / std::sqrt(w2) - 1.f) * (acc - fade_lp_[i]) : acc;
            }
        }
        else if(mode == ModMode::kSingle)
        {
            const ModFrame& m = mod[s];
            for(int i = 0; i < kLines; i++)
            {
                float d = line_len[i] * (1.f + m.off[i][0]) - os_delay;
                d       = d < 3.f ? 3.f : (d > rd_max ? rd_max : d);
                y[i]    = Read(i, d);
                fade_lp_[i] = y[i]; // ready for the first grain fade
            }
        }
        else
        {
            for(int i = 0; i < kLines; i++)
            {
                const float d = line_len[i] - os_delay;
                y[i]          = Read(i, d > 3.f ? d : 3.f);
                fade_lp_[i]   = y[i];
            }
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
        const float p = pole > glide_pole ? pole : glide_pole;
        for(int i = 0; i < kLines; i++)
        {
            lp_[i] += (1.f - p) * (y[i] - lp_[i]);
            const float u  = agc * gain_[i] * lp_[i];
            const float u2 = u * u;
            s2[i] += u2;
            s4[i] += u2 * u2;
            const float v = oversampling_ ? sat_[i].Process(u, curve, warmth[i])
                                          : Saturate(Warm(u, warmth[i]), curve);
            z[i] = dc_[i].Process(v);
        }

        MixLoops(z);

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
            const float v = kMixNorm * z[i] + kInL[i] * xl + kInR[i] * xr;
            const float d = ap_len[i] > 3.f ? ap_len[i] : 3.f;
            lines_[i].Write(aps_[i].Process(v, d, ApSign(i) * ap_gain));
        }
    }

    mean_len_     = t.mean_length;
    for(int i = 0; i < kLines; i++)
    {
        gain_[i] = gain_end[i]; // exact block-end values (no drift)
    }
    pole_         = pole_end;
    ap_gain_      = t.ap_gain;
    shimmer_gain_ = t.shimmer;
    {
        const float a = 1.f - std::exp(-static_cast<float>(n) / (kMomentSec * sr_));
        for(int i = 0; i < kLines; i++)
        {
            m2_[i] += a * (s2[i] * inv_n - m2_[i]);
            m4_[i] += a * (s4[i] * inv_n - m4_[i]);
        }
    }
    agc_min_ = agc_min;
}
} // namespace aether
