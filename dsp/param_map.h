// Aether Versio – control curves. All musically relevant constants live here
// so that listening tests can tune them in one place.
//
// Knob positions are normalised 0..1 (clock positions: fully CCW = 0,
// 9:00 = 0.2, 12:00 = 0.5, 3:00 = 0.8, fully CW = 1).
#pragma once

#include <cmath>

#include "dsp_common.h"

namespace aether
{
namespace params
{
// ---------------------------------------------------------------- Size ----
// Mean FDN line length, exponential over a 1:150 range: ~1.5 ms ("coffin",
// a few cubic feet) to ~230 ms ("heavens", echoes spaced like a cathedral's).
// Every line, allpass and tap scales with this one value, so turning Size
// glides all pitches together.
constexpr float kSizeMinMs = 1.5f;
constexpr float kSizeMaxMs = 230.f;
constexpr float kSizeRef   = 0.5f; // size at which Decay has its nominal T60

inline float SizeToMeanLength(float size, float sample_rate)
{
    return kSizeMinMs * 0.001f * sample_rate
           * std::pow(kSizeMaxMs / kSizeMinMs, Clamp(size, 0.f, 1.f));
}

// Largest change of the mean line length per sample. The longest line moves
// at most ~0.5 samples/sample, i.e. Size sweeps bend pitch by at most about
// +-7 semitones instead of jumping (no clicks), however fast the knob or CV.
constexpr float kSizeMaxSlew = 0.33f;
// The length follows the smoothed knob like a mass on a spring: it accelerates
// to full slew within kSizeAccelTime and approaches the target with time
// constant kSizeGlideTau. The read speed (= pitch) therefore never jumps,
// it bends smoothly, even for square-wave CV.
constexpr float kSizeAccelTime = 0.015f; // s from rest to full slew
constexpr float kSizeGlideTau  = 0.03f;  // s

// ----------------------------------------------------------- Pre-Delay ----
// Exponential 7..500 ms (12:00 = ~59 ms), independent of Size. Delays the
// whole wet path (early reflections and tail), never the dry signal.
// Changes glide like Size: a fast move bends the pitch of what is in the
// buffer (up to -1 octave / +7 semitones), it never clicks.
constexpr float kPreDelayMinMs     = 7.f;
constexpr float kPreDelayMaxMs     = 500.f;
constexpr float kPreDelayMaxSlew   = 0.5f;   // samples per sample
constexpr float kPreDelayAccelTime = 0.015f; // s from rest to full slew
constexpr float kPreDelayGlideTau  = 0.03f;  // s

inline float PreDelaySamples(float predelay, float sample_rate)
{
    return kPreDelayMinMs * 0.001f * sample_rate
           * std::pow(kPreDelayMaxMs / kPreDelayMinMs, Clamp(predelay, 0.f, 1.f));
}

// ------------------------------------------------------------- Reverse ----
// With Reverse on, the Pre-Delay knob sets the length of the reversed
// segments instead: exponential 42..500 ms (12:00 = ~145 ms). The reversed
// audio replaces the pre-delayed signal at the input of the reverb.
constexpr float kReverseMinMs = 42.f;
constexpr float kReverseMaxMs = 500.f;

inline float ReverseSamples(float predelay, float sample_rate)
{
    return kReverseMinMs * 0.001f * sample_rate
           * std::pow(kReverseMaxMs / kReverseMinMs, Clamp(predelay, 0.f, 1.f));
}

// --------------------------------------------------------------- Decay ----
// Below the plateau Decay sets a decay rate r (dB/s) at the reference size:
//   r(k) = kRateSlow * x^kRateSlowExp + kRateFast * x^kRateFastExp,
//   x = 1 - k / kPlateauStart
// The fast term makes Decay = 0 nearly dry-of-tail; the slow term carries the
// musical range and reaches 0 (infinite) continuously at the plateau.
// T60 grows with room size: T60 ~ (L_mean / L_ref)^kSizeBeta.
constexpr float kPlateauStart = 0.88f; // loop gain exactly 1.0 from here ...
constexpr float kPlateauEnd   = 0.94f; // ... to here (hold / infinite)
constexpr float kBloomGain    = 1.2f;  // loop gain per mean pass at fully CW
constexpr float kRateSlow     = 100.f;
constexpr float kRateSlowExp  = 1.3f;
constexpr float kRateFast     = 1500.f;
constexpr float kRateFastExp  = 16.f;
constexpr float kSizeBeta     = 0.5f;

// Decay rate at the reference size in dB/s (> 0), 0 on plateau and above.
inline float DecayRateRef(float decay)
{
    if(decay >= kPlateauStart)
        return 0.f;
    const float x = 1.f - Clamp(decay, 0.f, 1.f) / kPlateauStart;
    return kRateSlow * std::pow(x, kRateSlowExp)
           + kRateFast * std::pow(x, kRateFastExp);
}

// Loop gain per mean-length pass in the bloom zone (1.0 .. kBloomGain).
inline float BloomGain(float decay)
{
    if(decay <= kPlateauEnd)
        return 1.f;
    const float u = Clamp((decay - kPlateauEnd) / (1.f - kPlateauEnd), 0.f, 1.f);
    return 1.f + (kBloomGain - 1.f) * u * u;
}

// Loop gain expressed in dB per sample of delay. A line of length L gets the
// gain 10^(LoopDbPerSample * L / 20), so all lines decay at the same rate
// (no colouration from unequal line losses).
inline float LoopDbPerSample(float decay, float mean_length, float sample_rate)
{
    if(decay < kPlateauStart)
    {
        const float l_ref = SizeToMeanLength(kSizeRef, sample_rate);
        const float r
            = DecayRateRef(decay) * std::pow(l_ref / mean_length, kSizeBeta);
        return -r / sample_rate;
    }
    if(decay <= kPlateauEnd)
        return 0.f;
    return 20.f * std::log10(BloomGain(decay)) / mean_length;
}

// In-loop highpass corner: 1 Hz normally (keeps held bass from leaking away),
// rising to 30 Hz at full bloom so infrasonic content cannot grow.
inline float LoopHighpassHz(float decay)
{
    if(decay <= kPlateauEnd)
        return 1.f;
    const float u = Clamp((decay - kPlateauEnd) / (1.f - kPlateauEnd), 0.f, 1.f);
    return 1.f + 29.f * u;
}

// Nominal T60 in seconds (infinite on the plateau / in bloom).
inline float NominalT60(float decay, float mean_length, float sample_rate)
{
    const float db = LoopDbPerSample(decay, mean_length, sample_rate);
    if(db >= 0.f)
        return INFINITY;
    return 60.f / (-db * sample_rate);
}

// -------------------------------------------------------------- Absorb ----
// One knob, two stages (like the inspiration):
//   0 .. kDiffusionEnd : diffusion rises from none to full, no damping
//   kDiffusionEnd .. 1 : full diffusion, damping rises: the damping corner
//                        falls, high frequencies decay much faster than lows,
//                        and the low-frequency T60 itself shortens.
// The HF decay also gets an absolute floor rate, so even held or blooming
// drones darken when Absorb is up.
// Even fully left the tail is not hi-fi: above ~7 kHz it decays faster
// (kDampHfRatioBase) and held drones lose their top slowly (kDampHfFloorBase),
// which also keeps the harmonics of the loop saturation from piling up.
constexpr float kDiffusionEnd    = 0.3f;   // 10:00 on the knob
constexpr float kLoopApGainMax   = 0.5f;   // in-loop allpass at full diffusion (higher
                                           // gains make narrow bands ring, see fdn.h)
constexpr float kInputApGainMax  = 0.7f;   // input diffuser at full diffusion
constexpr float kDampCornerMaxHz = 7000.f;
constexpr float kDampCornerMinHz = 1000.f;
constexpr float kDampHfRatioBase = 0.6f;   // T60_hf / T60_lf with no damping
constexpr float kDampHfRatioMin  = 0.07f;  // T60_hf / T60_lf at full Absorb
constexpr float kDampLfFactorMin = 0.75f;  // T60_lf multiplier at full Absorb (the
                                           // shelf's gentle slope shortens lows further)
constexpr float kDampHfFloorBase = 0.5f;   // dB/s extra HF decay with no damping
constexpr float kDampHfFloorRate = 24.f;   // dB/s extra HF decay at full Absorb
constexpr float kErHfRatioExp    = 0.5f;   // early reflections are damped more gently

// Diffusion amount 0..1.
inline float Diffusion(float absorb)
{
    return Clamp(absorb / kDiffusionEnd, 0.f, 1.f);
}

// Grain: the 8 loops form two networks of 4 that exchange only part of their
// energy per pass (a rotation between the halves instead of the last
// Hadamard stage). Fewer, more audible echoes build up per pass than in a
// fully mixed 8-line network: grainier and more "room-like", less glassy.
// The exchanged share rises with diffusion (Absorb 0 .. 10:00); 0.5 would be
// the fully mixed network.
constexpr float kCouplingMin = 0.06f; // energy share exchanged per pass, Absorb 0
constexpr float kCouplingMax = 0.2f;  // ... from full diffusion on

inline float Coupling(float diffusion)
{
    return kCouplingMin + (kCouplingMax - kCouplingMin) * Clamp(diffusion, 0.f, 1.f);
}

// Bandwidth of the reverb input (one pole): the tail is fed a slightly
// rounded signal, like a vintage digital reverb. The dry path is untouched.
constexpr float kInputBandwidthHz = 10000.f;

// Damping amount 0..1.
inline float Damping(float absorb)
{
    return Clamp((absorb - kDiffusionEnd) / (1.f - kDiffusionEnd), 0.f, 1.f);
}

inline float DampCornerHz(float damping)
{
    return kDampCornerMaxHz * std::pow(kDampCornerMinHz / kDampCornerMaxHz, damping);
}

inline float DampHfRatio(float damping)
{
    return kDampHfRatioBase * std::pow(kDampHfRatioMin / kDampHfRatioBase, damping);
}

inline float DampLfFactor(float damping)
{
    return 1.f - (1.f - kDampLfFactorMin) * damping;
}

// Loop decay below and above the damping corner, in dB per sample of delay
// (see LoopDbPerSample). A line of length L gets the shelf gains
// 10^(lo * L / 20) and 10^(hi * L / 20), so every line decays at the same
// rate in each band (no colouration from unequal line losses).
struct LoopDecay
{
    float lo;
    float hi;
};

inline LoopDecay LoopDecayRates(float decay, float absorb, float mean_length, float sample_rate)
{
    const float u  = Damping(absorb);
    float       lo = LoopDbPerSample(decay, mean_length, sample_rate);
    float       hi = lo;
    if(lo < 0.f)
    {
        lo /= DampLfFactor(u);
        hi = lo / DampHfRatio(u);
    }
    hi -= (kDampHfFloorBase + (kDampHfFloorRate - kDampHfFloorBase) * u * u) / sample_rate;
    return {lo, hi};
}

// T60 (s) for a decay rate in dB per sample; infinite for rate >= 0.
inline float T60FromDbPerSample(float db_per_sample, float sample_rate)
{
    if(db_per_sample >= 0.f)
        return INFINITY;
    return 60.f / (-db_per_sample * sample_rate);
}

// ---------------------------------------------------------- Wet level ----
// A longer or smaller room stores more energy and would get much louder.
// Part of that growth is compensated (kWetNormExp = 0 none, 0.5 full) so the
// tail stays balanced against the dry signal without sounding "normalised".
constexpr float kWetGain      = 3.4f;
constexpr float kWetNormExp   = 0.3f;
constexpr float kWetNormMaxT60 = 30.f; // plateau / bloom count as 30 s
// Early reflections are not stored energy, so they bypass the normalisation.
constexpr float kErGain = 0.5f;

// `db_per_sample`: the low-band loop decay (LoopDecayRates().lo).
inline float WetNormGain(float db_per_sample, float mean_length, float sample_rate)
{
    float       db     = db_per_sample;
    const float db_cap = -60.f / (kWetNormMaxT60 * sample_rate);
    if(db > db_cap)
        db = db_cap;
    const float g2      = std::pow(10.f, db * mean_length / 10.f); // g^2
    const float storage = 1.f / (1.f - g2);
    return kWetGain * std::pow(storage, -kWetNormExp);
}

// The loop AGC threshold follows the wet gain so that a held or blooming
// drone settles at about kWetMaxRms at the output, whatever the room size
// (and never above kLoopMaxRms inside the loop, below the saturator knee).
constexpr float kWetMaxRms  = 0.25f; // ~ -12 dBFS RMS
constexpr float kLoopMaxRms = 0.3f;

inline float LoopAgcThreshold(float wet_norm_gain)
{
    const float t = kWetMaxRms / (wet_norm_gain > 1e-3f ? wet_norm_gain : 1e-3f);
    return t < kLoopMaxRms ? t : kLoopMaxRms;
}

// ---------------------------------------------------------------- Tilt ----
// Bipolar, on the wet signal only, last stage before the mix. Centre (with a
// small dead zone) is an exact bypass; right = brighter (treble up, bass
// down), left = darker. The two first-order shelves pivot around ~900 Hz.
// Make-up gain removes most of the level change a pink (music-like) spectrum
// gets from the shelves (+12.9 dB fully right, +8.1 dB fully left; fitted
// below), a little less on the dark side where the ear is less sensitive.
constexpr float kTiltDeadZone  = 0.02f;
constexpr float kTiltLowHz     = 300.f;
constexpr float kTiltHighHz    = 2500.f;
constexpr float kTiltBassDb    = 12.f;  // at the extremes
constexpr float kTiltTrebleDb  = 18.f;
constexpr float kTiltCompBright = 0.8f; // share of the pink-noise gain removed
constexpr float kTiltCompDark   = 0.72f;

// -1 (fully left) .. 0 (centre) .. +1 (fully right).
inline float TiltAmount(float tilt)
{
    const float c = Clamp(tilt, 0.f, 1.f) - 0.5f;
    const float a = std::fabs(c) - kTiltDeadZone;
    if(a <= 0.f)
        return 0.f;
    const float t = a / (0.5f - kTiltDeadZone);
    return c < 0.f ? -t : t;
}

struct TiltGains
{
    float low_minus1;
    float high_minus1;
    float makeup;
};

inline TiltGains TiltToGains(float amount)
{
    const float bass   = -kTiltBassDb * amount;
    const float treble = kTiltTrebleDb * amount;
    const float a      = std::fabs(amount);
    const float comp   = amount > 0.f ? -kTiltCompBright * (7.6f * a * a + 5.3f * a)
                                      : -kTiltCompDark * (4.9f * a * a + 3.2f * a);
    return {std::pow(10.f, bass / 20.f) - 1.f, std::pow(10.f, treble / 20.f) - 1.f,
            std::pow(10.f, comp / 20.f)};
}

// ------------------------------------------------------- Depth / Speed ----
// Depth is bipolar around 12:00 (dead zone = exactly no modulation):
//   left : cyclic  – one sine LFO per loop, phases spread, rates detuned
//   right: random  – smooth random motion per loop (ergodic), reaching full
//          at kShimmerStart; beyond that the octave shimmer fades in
//          (knob ~0.91 .. 1).
// The modulation amounts follow a square law (fine control near the centre);
// the shimmer rises linearly so its short zone is evenly playable. The depth is a
// peak pitch deviation, so all speeds bend pitch comparably; the
// excursion in samples is PD * sr / (2 pi f) and capped at kModCapShare of
// each loop's delay.
constexpr float kModDeadZone   = 0.03f;
constexpr float kModPdCyclic   = 0.010f; // +-17 cents at fully CCW
constexpr float kModPdRandom   = 0.016f; // +-27 cents peak at kShimmerStart
constexpr float kShimmerStart  = 0.8f;   // share of the right travel
constexpr float kShimmerGain   = 0.32f;  // shimmer feedback into the loop at fully CW
constexpr float kModCapShare   = 0.3f;
// Speed knob: exponential 0.5 .. 256 Hz (9 octaves; 12:00 = ~11 Hz,
// 10:00 = ~3.3 Hz, 2:00 = ~39 Hz). Fast rates smooth the tail, slow ones
// let it drift and chorus.
constexpr float kModRateMinHz = 0.5f;
constexpr float kModRateMaxHz = 256.f;

struct ModAmounts
{
    float cyclic;  // 0..1
    float random;  // 0..1
    float shimmer; // 0..1
};

inline ModAmounts DepthToAmounts(float depth)
{
    const float c = Clamp(depth, 0.f, 1.f) - 0.5f;
    const float a = (std::fabs(c) - kModDeadZone) / (0.5f - kModDeadZone);
    if(a <= 0.f)
        return {0.f, 0.f, 0.f};
    if(c < 0.f)
        return {a * a, 0.f, 0.f};
    const float r  = Clamp(a / kShimmerStart, 0.f, 1.f);
    const float sh = Clamp((a - kShimmerStart) / (1.f - kShimmerStart), 0.f, 1.f);
    return {0.f, r * r, sh};
}

inline float ModRateHz(float speed)
{
    return kModRateMinHz * std::pow(kModRateMaxHz / kModRateMinHz, Clamp(speed, 0.f, 1.f));
}

// Knob position for a rate (inverse of ModRateHz), for presets and docs.
inline float SpeedForRate(float hz)
{
    return Clamp(std::log(hz / kModRateMinHz) / std::log(kModRateMaxHz / kModRateMinHz), 0.f, 1.f);
}

// ----------------------------------------------------------- Character ----
// Saturation of the loop (switch LIM/DST/SHM = Soft/Warm/Drive), see
// character.h. Values in loop units (saturator ceiling 1.0; the loop AGC
// holds the per-line RMS at <= 0.3).
// Every pass first goes through a level-neutral polynomial (cubic c3: odd
// harmonics, rounder peaks; quadratic c2: even harmonics), always on, like
// the inspiration's polynomial saturator before its matrix. Its linear part
// is compensated from the signal statistics, so it never changes the decay
// or a held drone's level: it only adds harmonics, more the louder the tail.
// Then a bounded curve: linear up to the knee, a quadratic knee to the
// ceiling (positive side, negative side).
//   Soft : gentle warmth on loud tails; the AGC levels the loop. On the
//          hold plateau the polynomial fades out: in a held loop even a tiny
//          nonlinearity lets the loudest modes win over thousands of passes
//          (small rooms: hundreds per second), so the hold would sink.
//          Soft holds exactly; Warm and Drive let held drones evolve.
//   Warm : stronger, asymmetric (negative peaks round off first): even
//          harmonics on loud tails, held drones and bloom.
//   Drive: low knees and ceilings: loud tails and drones are shaped by the
//          saturator; the AGC threshold sits higher so it lets it work.
struct CharacterCurve
{
    float knee_pos, ceil_pos, knee_neg, ceil_neg;
    float c3, c2;        // level-neutral polynomial (cubic, quadratic)
    float agc_scale;     // loop AGC threshold multiplier
    float hold_warmth;   // share of the polynomial kept on the hold plateau
};
constexpr CharacterCurve kCharacter[3] = {
    {0.6f, 1.0f, 0.6f, 1.0f, 0.22f, 0.04f, 1.0f, 0.f},    // Soft
    {0.35f, 0.85f, 0.22f, 0.6f, 0.35f, 0.18f, 1.0f, 0.3f}, // Warm
    {0.12f, 0.5f, 0.1f, 0.42f, 0.5f, 0.1f, 1.6f, 0.5f},    // Drive
};

// 1 on the hold plateau, 0 well below it and in full bloom, with short
// ramps (0.85..0.88 and 0.94..0.97) so the polynomial never switches.
inline float HoldWeight(float decay)
{
    const float up   = Clamp((decay - (kPlateauStart - 0.03f)) / 0.03f, 0.f, 1.f);
    const float down = Clamp((decay - kPlateauEnd) / 0.03f, 0.f, 1.f);
    return up * (1.f - down);
}

inline const CharacterCurve& Character(int c)
{
    return kCharacter[c < 0 ? 0 : (c > 2 ? 2 : c)];
}

// ----------------------------------------------------------------- Mix ----
// Mix sits on the three-way switch (BND/LRP/JMP): a little, a lot, wet only
// (for a send/return or reverse-only use). Equal-power law; a switch change
// glides over ~20 ms.
constexpr float kMixSteps[3] = {0.35f, 0.65f, 1.0f};

inline float MixFromSwitch(int position)
{
    return kMixSteps[position < 0 ? 0 : (position > 2 ? 2 : position)];
}

inline void EqualPowerMix(float mix, float& dry_gain, float& wet_gain)
{
    const float m = Clamp(mix, 0.f, 1.f) * (0.5f * kPi);
    dry_gain      = std::cos(m);
    wet_gain      = std::sin(m);
}

// ------------------------------------------------------- Output stage ----
// Stereo-linked limiter from -2 dBFS, then a soft ceiling at -0.5 dBFS whose
// knee (-1.4 dBFS) sits above the limiter threshold: it only shapes the
// first millisecond of a sudden peak, steady loud signals stay clean.
constexpr float kLimThreshold = 0.794f; // -2 dBFS
constexpr float kLimAttackMs  = 1.f;
constexpr float kLimReleaseMs = 150.f;
constexpr float kOutCeiling   = 0.944f; // -0.5 dBFS
constexpr float kOutKnee      = 0.85f;  // -1.4 dBFS
} // namespace params
} // namespace aether
