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
// Mean FDN line length, exponential over a 1:100 range: ~1.5 ms ("coffin",
// a few cubic feet) to ~150 ms ("heavens"). Every line, allpass and tap scales
// with this one value, so turning Size glides all pitches together.
constexpr float kSizeMinMs = 1.5f;
constexpr float kSizeMaxMs = 150.f;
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
constexpr float kRateSlow     = 133.f;
constexpr float kRateSlowExp  = 1.3f;
constexpr float kRateFast     = 1500.f;
constexpr float kRateFastExp  = 16.f;
constexpr float kSizeBeta     = 0.4f;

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

// ---------------------------------------------------------- Wet level ----
// A longer or smaller room stores more energy and would get much louder.
// Part of that growth is compensated (kWetNormExp = 0 none, 0.5 full) so the
// tail stays balanced against the dry signal without sounding "normalised".
constexpr float kWetGain      = 3.4f;
constexpr float kWetNormExp   = 0.3f;
constexpr float kWetNormMaxT60 = 30.f; // plateau / bloom count as 30 s

inline float WetNormGain(float decay, float mean_length, float sample_rate)
{
    float db = LoopDbPerSample(decay, mean_length, sample_rate);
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

// ----------------------------------------------------------------- Mix ----
inline void EqualPowerMix(float mix, float& dry_gain, float& wet_gain)
{
    const float m = Clamp(mix, 0.f, 1.f) * (0.5f * kPi);
    dry_gain      = std::cos(m);
    wet_gain      = std::sin(m);
}

// ------------------------------------------------------- Output stage ----
// Soft ceiling at -0.5 dBFS with the knee starting at -3 dBFS.
constexpr float kOutCeiling = 0.944f; // -0.5 dBFS
constexpr float kOutKnee    = 0.708f; // -3 dBFS
} // namespace params
} // namespace aether
