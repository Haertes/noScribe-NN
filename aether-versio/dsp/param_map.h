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

// Size follows CV fast, like the inspiration (up to ~500 Hz): a slow move
// glides every pitch in the tail together (coordinated Doppler), a fast jump
// sweeps the whole room within a few milliseconds – a percussive,
// cymbal-like burst – and audio-rate CV gives FM. The mean line length
// follows the smoothed knob like a light mass on a spring: it accelerates to
// full slew within kSizeAccelTime and approaches the target with time
// constant kSizeGlideTau. Its velocity (= pitch) never steps, so even a
// square wave bends instead of clicking. kSizeMaxSlew (samples per sample)
// bounds the sweep: reads may run backwards during a jump (that is the burst).
constexpr float kSizeMaxSlew   = 8.f;
constexpr float kSizeAccelTime = 0.002f; // s from rest to full slew
constexpr float kSizeGlideTau  = 0.002f; // s

// ----------------------------------------------------------- Pre-Delay ----
// Exponential 7..500 ms (12:00 = ~59 ms), independent of Size. Delays the
// whole wet path (early reflections and tail), never the dry signal.
// On the module Pre-Delay sits on the three-way switch (BND/LRP/JMP):
// short, medium, long (kPreDelayStepMs). A step of the control by more than
// kPreDelayJump within one block (a switch flip) crossfades from the old
// delay to the new one (30 ms, see predelay.h). Smaller changes (a CV, the
// engine's own tests) glide like Size: a fast move bends the pitch of what
// is in the buffer (up to -1 octave / +7 semitones), it never clicks.
constexpr float kPreDelayMinMs     = 7.f;
constexpr float kPreDelayMaxMs     = 500.f;
constexpr float kPreDelayMaxSlew   = 4.f;    // samples per sample
constexpr float kPreDelayAccelTime = 0.003f; // s from rest to full slew
constexpr float kPreDelayGlideTau  = 0.003f; // s

// ------------------------------------------------------- Control speed ----
// Size, Pre-Delay, Decay and Absorb follow CV up to a few hundred Hz. Every
// control value first passes a median of the last three readings (rejects
// single outliers of the ADC), then two cascaded one-poles whose corner
// rises with the speed of the change: at rest they smooth hard (converter
// noise on Size or Pre-Delay would be heard as pitch wobble), while a
// moving control opens them up to kFastCvHz.
constexpr float kFastCvHz       = 400.f;
constexpr float kSizeRestHz     = 1.f;    // Size / Pre-Delay at rest
constexpr float kSizeSens       = 15000.f; // Hz per unit of difference
constexpr float kLevelRestHz    = 10.f;   // Decay / Absorb at rest
constexpr float kLevelSens      = 4000.f;

inline float PreDelaySamples(float predelay, float sample_rate)
{
    return kPreDelayMinMs * 0.001f * sample_rate
           * std::pow(kPreDelayMaxMs / kPreDelayMinMs, Clamp(predelay, 0.f, 1.f));
}

constexpr float kPreDelayStepMs[3] = {10.f, 50.f, 250.f};
constexpr float kPreDelayJump      = 0.1f; // share of the control range per block

// Control value (0..1 on the curve above) for a switch position 0 / 1 / 2.
inline float PreDelayFromSwitch(int position)
{
    const float ms = kPreDelayStepMs[position < 0 ? 0 : (position > 2 ? 2 : position)];
    return std::log(ms / kPreDelayMinMs) / std::log(kPreDelayMaxMs / kPreDelayMinMs);
}

// ------------------------------------------------------------- Reverse ----
// With Reverse on, the Pre-Delay setting sets the length of the reversed
// segments instead: exponential 100..500 ms on the same control (switch:
// 114 / 210 / 385 ms). The inspiration starts at 42 ms; with only three
// steps the short one would stutter (52 ms pieces), so the curve starts
// higher. The reversed audio replaces the pre-delayed signal at the input
// of the reverb.
constexpr float kReverseMinMs = 100.f;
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
constexpr float kBloomGain    = 1.25f; // loop gain per pass at fully CW (like the inspiration)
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

// Loop gain expressed in dB per sample of delay. The FDN turns it into one
// gain per pass that is the same for every line (like the inspiration), for
// the line length that makes the whole network decay at this rate.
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
//   kDiffusionEnd .. 1 : full diffusion, damping rises
// Damping is a first-order lowpass in every line, the same for all lines
// (like the inspiration). It works per pass, so it eats more of a long tail
// than of a short one: the greater Decay, the more dramatic Absorb – up to
// held drones that keep their bass and lose their top. Fully left the
// lowpass is an exact bypass; its corner then falls from ~16 kHz to
// kDampMinHz (12:00 = ~4 kHz).
constexpr float kDiffusionEnd    = 0.3f;   // 10:00 on the knob
// In-loop allpass at full diffusion. The inspiration goes to 0.8; with four
// lines that rings in small rooms (single modes outlive their neighbours by
// 1.7x), 0.6 keeps the density build-up and rings like the former 8 lines.
constexpr float kLoopApGainMax   = 0.6f;
constexpr float kInputApGainMax  = 0.7f;   // input diffuser at full diffusion
constexpr float kDiffuserMaxMeanMs = 120.f; // input diffuser stops growing here
                                            // (longest stage ~14 ms, fused with the sound)
constexpr float kDampMaxHz       = 16000.f;
constexpr float kDampMinHz       = 1200.f;
constexpr float kErHfDamp        = 0.7f;   // early reflections: HF cut at full damping

// Diffusion amount 0..1.
inline float Diffusion(float absorb)
{
    return Clamp(absorb / kDiffusionEnd, 0.f, 1.f);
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
    return kDampMaxHz * std::pow(kDampMinHz / kDampMaxHz, Clamp(damping, 0.f, 1.f));
}

// Pole p of the line lowpass y = (1 - p) x + p y[-1]: p = exp(-2 pi fc / fs),
// shifted so that damping 0 is exactly p = 0 (no filter at all).
inline float DampPole(float damping, float sample_rate)
{
    const float u     = Clamp(damping, 0.f, 1.f);
    const float p_max = std::exp(-kTwoPi * kDampMaxHz / sample_rate);
    const float p     = std::exp(-kTwoPi * DampCornerHz(u) / sample_rate) - p_max * (1.f - u);
    return p > 0.f ? p : 0.f;
}

// Magnitude of that lowpass at `hz` (for telemetry and tests).
inline float DampGainAt(float pole, float hz, float sample_rate)
{
    const float w  = kTwoPi * hz / sample_rate;
    const float re = 1.f - pole * std::cos(w);
    const float im = pole * std::sin(w);
    return (1.f - pole) / std::sqrt(re * re + im * im);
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

// `db_per_sample`: the loop decay (LoopDbPerSample).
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
// down), left = darker. Two first-order shelves, ranges like the
// inspiration: bass +-12 dB, treble +-24 dB, no loudness compensation
// (fully right is much louder; the output limiter catches the peaks).
// Each shelf reaches half its gain (in dB) at a fixed frequency, whether it
// boosts or cuts: the split moves with the gain (f_mid / sqrt(G) for the
// low shelf, f_mid * sqrt(G) for the high one), so a cut is as wide as a
// boost and +24 dB of treble do not lift the mids by 15 dB.
constexpr float kTiltDeadZone  = 0.02f;
constexpr float kTiltLowHz     = 250.f;  // half-gain frequency of the low shelf
constexpr float kTiltHighHz    = 2500.f; // ... and of the high shelf
constexpr float kTiltBassDb    = 12.f;  // at the extremes
constexpr float kTiltTrebleDb  = 24.f;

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
    float low_hz;  // split frequencies of the two shelves
    float high_hz;
};

inline TiltGains TiltToGains(float amount, float sample_rate = 48000.f)
{
    const float bass   = -kTiltBassDb * amount;
    const float treble = kTiltTrebleDb * amount;
    const float g_lo   = std::pow(10.f, bass / 20.f);
    const float g_hi   = std::pow(10.f, treble / 20.f);
    const float hi_hz  = kTiltHighHz * std::sqrt(g_hi);
    return {g_lo - 1.f, g_hi - 1.f, kTiltLowHz / std::sqrt(g_lo),
            hi_hz < 0.45f * sample_rate ? hi_hz : 0.45f * sample_rate};
}

// ------------------------------------------------------- Depth / Speed ----
// Depth is bipolar around 12:00 (dead zone = exactly no modulation):
//   left : cyclic – one sine per line, phases spread, rates detuned
//          (multiphase chorus up to extreme Doppler swirls)
//   right: grains – every line is read through four overlapping
//          raised-cosine grains, each at its own random, fixed delay time
//          (no chorus, no Doppler: the room changes size from grain to
//          grain). Full at kShimmerStart; beyond that the octave shimmer
//          fades in (knob ~0.91 .. 1).
// Like the inspiration, depth is a share of each line's delay time, up to
// 100 %: the line is read anywhere between 0.5 and 1.5 times its delay.
// The share rises exponentially (ModFraction): the first half of each side
// stays subtle (a few cents of chorus at medium Speed and Size), the last
// part goes wild. Speed is the sine rate, resp. the grain rate (new grains
// per second and line).
constexpr float kModDeadZone   = 0.03f;
constexpr float kModFracMin    = 0.001f; // sets the curve: frac(a) = a k (1/k)^a
constexpr float kShimmerStart  = 0.8f;   // share of the right travel
constexpr float kShimmerGain   = 0.32f;  // shimmer feedback into the loop at fully CW
// Speed knob: exponential 0.5 .. 256 Hz (9 octaves; 12:00 = ~11 Hz,
// 10:00 = ~3.3 Hz, 2:00 = ~39 Hz).
constexpr float kModRateMinHz = 0.5f;
constexpr float kModRateMaxHz = 256.f;

struct ModAmounts
{
    float cyclic;  // 0..1
    float grain;   // 0..1
    float shimmer; // 0..1
};

inline ModAmounts DepthToAmounts(float depth)
{
    const float c = Clamp(depth, 0.f, 1.f) - 0.5f;
    const float a = (std::fabs(c) - kModDeadZone) / (0.5f - kModDeadZone);
    if(a <= 0.f)
        return {0.f, 0.f, 0.f};
    if(c < 0.f)
        return {a, 0.f, 0.f};
    const float r  = Clamp(a / kShimmerStart, 0.f, 1.f);
    const float sh = Clamp((a - kShimmerStart) / (1.f - kShimmerStart), 0.f, 1.f);
    return {0.f, r, sh};
}

// Modulation depth as a share of the line delay (peak to peak), 0..1.
inline float ModFraction(float amount)
{
    const float a = Clamp(amount, 0.f, 1.f);
    return a * kModFracMin * std::pow(1.f / kModFracMin, a);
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
// holds the per-line RMS at <= 0.3). Symmetric, so mainly odd harmonics
// (3rd), like the inspiration's Chebyshev-based saturation.
// Every pass first goes through a level-neutral cubic (always on): its
// linear part is compensated from the signal statistics, so it never
// changes the decay or a held drone's level: it only adds harmonics, more the
// louder the tail. Then a bounded curve: linear up to the knee, the cubic
// soft clip up to the ceiling.
//   Soft : gentle warmth on loud tails; the AGC levels the loop.
//   Warm : stronger cubic, lower knee and ceiling: rounder, denser drones.
//   Drive: low knee and ceiling: loud tails and drones are shaped by the
//          saturator; the AGC threshold sits higher so it lets it work.
// On the hold plateau the cubic fades out in every mode and Drive's bounded
// curve opens to Warm's. Any saturation that keeps a lossless loop at its
// level favours the loudest mode: it compresses each mode by its own level
// (cubic: 3/4 A_i^2) but by the others' twice as much (3/2 A_j^2), and the
// level it keeps goes back to all modes alike. Over the thousands of passes
// of a hold (small rooms: over a hundred per second) that adds up until one
// sine holds the whole drone: with the cubic kept on hold, Warm and Drive
// holds of a chord ended at 78..100 % in one tone within 5..30 s, even when
// it only counted per second. Without it a held chord keeps its notes
// (as with Soft), and Drive's low knee no longer lets the hold sink by
// 5..10 dB towards it. Decaying tails and bloom keep the full curve.
struct CharacterCurve
{
    float knee, ceil;           // bounded curve
    float c3;                   // level-neutral cubic
    float agc_scale;            // loop AGC threshold multiplier
    float hold_knee, hold_ceil; // bounded curve on the hold plateau
    // Least loop lowpass pole on hold and in bloom. Like in the inspiration,
    // the lowpass balances the harmonics the curve adds; with Absorb fully
    // left it would be off, and a held or blooming drone would pile up its
    // harmonics instead of absorbing them. 0.01 loses < 0.2 dB per pass at
    // the very top: the drone darkens slowly instead.
    float lp_floor;
};
constexpr CharacterCurve kCharacter[3] = {
    {0.6f, 1.0f, 0.7f, 1.0f, 0.6f, 1.0f, 0.f},      // Soft
    {0.35f, 0.8f, 2.2f, 1.0f, 0.35f, 0.8f, 0.01f},  // Warm
    {0.06f, 0.4f, 4.0f, 1.6f, 0.35f, 0.8f, 0.01f},  // Drive
};

// 1 on the hold plateau, 0 well below it and in full bloom, with short
// ramps (0.85..0.88 and 0.94..0.97) so the polynomial never switches.
inline float HoldWeight(float decay)
{
    const float up   = Clamp((decay - (kPlateauStart - 0.03f)) / 0.03f, 0.f, 1.f);
    const float down = Clamp((decay - kPlateauEnd) / 0.03f, 0.f, 1.f);
    return up * (1.f - down);
}

// 0 below the hold plateau, 1 from its start on (hold and bloom), with the
// same short ramp (0.85..0.88) as HoldWeight.
inline float LosslessWeight(float decay)
{
    return Clamp((decay - (kPlateauStart - 0.03f)) / 0.03f, 0.f, 1.f);
}

inline const CharacterCurve& Character(int c)
{
    return kCharacter[c < 0 ? 0 : (c > 2 ? 2 : c)];
}

// ----------------------------------------------------------------- Mix ----
// Mix sits on the Blend knob: dry only (left) to wet only (right), equal-power
// law, smoothed at ~20 Hz.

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
// Wet leveller (WetLeveler): loud tails, drones and Tilt boosts are held
// near the threshold; ordinary tails stay below it.
constexpr float kLevThresholdDb = -20.f; // wet RMS at the output
constexpr float kLevRatio       = 3.f;
constexpr float kLevKneeDb      = 6.f;
constexpr float kLevDetectMs    = 100.f;
constexpr float kLevAttackMs    = 200.f;
constexpr float kLevReleaseMs   = 2000.f;
constexpr float kLimThreshold = 0.794f; // -2 dBFS
constexpr float kLimAttackMs  = 1.f;
constexpr float kLimReleaseMs = 150.f;
constexpr float kOutCeiling   = 0.944f; // -0.5 dBFS
constexpr float kOutKnee      = 0.85f;  // -1.4 dBFS
} // namespace params
} // namespace aether
