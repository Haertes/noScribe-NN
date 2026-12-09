// Aether Versio – small LED helpers shared by the firmwares.
// Pure functions, no hardware access: the caller passes the result to
// DaisyVersio::SetLed(). Note that libDaisy's Led::Set() applies a cubic
// curve (gamma) to the value, so a linear 0..1 ramp looks roughly linear.
#pragma once

#include <cmath>

namespace aether
{
struct Rgb
{
    float r, g, b;
};

constexpr Rgb kOff{0.f, 0.f, 0.f};
constexpr Rgb kWhite{1.f, 1.f, 1.f};
constexpr Rgb kRed{1.f, 0.f, 0.f};
constexpr Rgb kGreen{0.f, 1.f, 0.f};
constexpr Rgb kBlue{0.f, 0.f, 1.f};
constexpr Rgb kYellow{1.f, 0.8f, 0.f};
constexpr Rgb kOrange{1.f, 0.35f, 0.f};
constexpr Rgb kMagenta{1.f, 0.f, 1.f};
constexpr Rgb kCyan{0.f, 1.f, 1.f};
constexpr Rgb kAmber{1.f, 0.55f, 0.f};

inline Rgb Scale(Rgb c, float k)
{
    return {c.r * k, c.g * k, c.b * k};
}

inline float Clamp01(float x)
{
    return x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
}

// Peak level meter: linear peak (1.0 = 0 dBFS) -> colour.
//  below -48 dBFS: off
//  -48 ... -18 dBFS: green, brightness ramps up
//  -18 ...  -6 dBFS: yellow
//   -6 ...  -1 dBFS: orange
//   >= -1 dBFS     : red (clip warning)
inline Rgb LevelColor(float peak)
{
    if(!(peak > 0.f))
        return kOff;
    const float db = 20.f * std::log10(peak);
    if(db < -48.f)
        return kOff;
    if(db < -18.f)
        return Scale(kGreen, 0.25f + 0.75f * (db + 48.f) / 30.f);
    if(db < -6.f)
        return kYellow;
    if(db < -1.f)
        return kOrange;
    return kRed;
}

// Modulation LED: colour by kind (sine LFOs blue, random motion amber,
// blending to white as the shimmer comes in), brightness by depth and by the
// modulation itself. `led_phase` already runs slower at fast rates; the
// random motion is shown directly unless it is too fast to see.
//   kind: 0 off, 1 sine, 2 random, 3 random + shimmer
inline Rgb ModulationColor(int kind, float amount, float shimmer, float signal, float led_phase,
                           float rate_hz)
{
    const bool fast = rate_hz > 4.f;
    if(kind == 0)
        return kOff;
    const float depth = 0.3f + 0.7f * std::sqrt(Clamp01(amount));
    float       wave;
    if(kind == 1 || fast)
        wave = 0.5f - 0.5f * std::cos(6.2831853f * led_phase);
    else
        wave = 0.5f + 0.5f * signal;
    const float k = depth * (0.15f + 0.85f * Clamp01(wave));
    if(kind == 1)
        return Scale(kBlue, k);
    const float w = Clamp01(shimmer);
    const Rgb   c{kAmber.r + (1.f - kAmber.r) * w, kAmber.g + (1.f - kAmber.g) * w,
                kAmber.b + (1.f - kAmber.b) * w};
    return Scale(c, k);
}

// Reverse LED: magenta while reversed (fading with the on/off crossfade),
// brightness falls like a sawtooth over each reversed segment, so the
// segment length (Pre-Delay knob) can be seen.
inline Rgb ReverseColor(float mix, float phase)
{
    const float m = Clamp01(mix);
    if(m <= 0.f)
        return kOff;
    return Scale(kMagenta, m * (0.2f + 0.8f * (1.f - Clamp01(phase))));
}

// Character mode, shown on the two level LEDs for a moment after the switch
// moves: Clean white, Warm amber, Drive red (steady, unlike the flickering
// limiter warning).
inline Rgb CharacterColor(int character)
{
    switch(character)
    {
        case 1: return kAmber;
        case 2: return kRed;
        default: return Scale(kWhite, 0.8f);
    }
}

// Four-LED bar graph for a value 0..1 (e.g. CPU load). LED i covers the range
// [i/4, (i+1)/4). Colour: green below 50 %, yellow below 75 %, red above.
inline Rgb BarSegment(float value, int led_index)
{
    const float lo   = 0.25f * static_cast<float>(led_index);
    const float fill = Clamp01((value - lo) * 4.f);
    if(fill <= 0.f)
        return kOff;
    const Rgb c = value < 0.5f ? kGreen : (value < 0.75f ? kYellow : kRed);
    return Scale(c, 0.15f + 0.85f * fill);
}
} // namespace aether
