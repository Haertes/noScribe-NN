// Example settings from the inspiration's manual, translated to Aether's
// controls (clock positions -> 0..1, see docs/research.md). They double as
// test cases. Parameters that are not implemented yet are already set so the
// presets stay valid as the firmware grows.
#pragma once

#include <string>
#include <vector>

#include "engine.h"
#include "param_map.h"

namespace harness
{
struct Preset
{
    std::string      name;
    std::string      description;
    aether::Controls c;
    // Target T60 range with all stages implemented (s). 0 = not checked.
    float t60_min = 0.f;
    float t60_max = 0.f;
};

// Speed knob positions for the three rates the former speed switch had
// (0.5 / 7 / 45 Hz) and a few more.
constexpr float kSpeedSlow = 0.0f;   // 0.5 Hz, fully CCW
constexpr float kSpeedMed  = 0.423f; // ~7 Hz, just before 12:00
constexpr float kSpeedMid  = 0.5f;   // ~11 Hz, 12:00
constexpr float kSpeedFast = 0.721f; // ~45 Hz, 2:00
// Mix (Blend knob) positions used by the presets.
constexpr float kMixLow  = 0.35f;
constexpr float kMixHigh = 0.65f;
constexpr float kMixWet  = 1.0f;
// Pre-Delay switch steps (BND / LRP / JMP): 10 / 50 / 250 ms.
inline const float kPreShort = aether::params::PreDelayFromSwitch(0);
inline const float kPreMed   = aether::params::PreDelayFromSwitch(1);
inline const float kPreLong  = aether::params::PreDelayFromSwitch(2);

inline aether::Controls MakeControls(float mix,
                                     float size,
                                     float decay,
                                     float predelay,
                                     float absorb,
                                     float tilt,
                                     float depth,
                                     float speed     = kSpeedSlow,
                                     bool  reverse   = false,
                                     int   character = 0)
{
    aether::Controls c;
    c.mix      = mix;
    c.size     = size;
    c.decay    = decay;
    c.predelay = predelay;
    c.absorb   = absorb;
    c.tilt     = tilt;
    c.depth    = depth;
    c.speed    = speed;
    c.reverse  = reverse;
    c.character = character;
    return c;
}

inline std::vector<Preset> AllPresets()
{
    //                         mix   size  decay pre (switch) absorb tilt depth speed rev
    return {
        {"coffin", "tiny box, short and dense", MakeControls(kMixLow, 0.0f, 0.2f, kPreShort, 0.2f, 0.5f, 0.5f), 0.15f, 0.25f},
        {"coffin_dark", "tiny box, fully damped", MakeControls(kMixLow, 0.0f, 0.2f, kPreShort, 0.7f, 0.5f, 0.5f), 0.f, 0.f},
        {"room", "medium room", MakeControls(kMixLow, 0.5f, 0.5f, kPreMed, 0.7f, 0.5f, 0.5f), 1.3f, 1.8f},
        {"plate", "bright plate-like", MakeControls(kMixLow, 0.6f, 0.6f, kPreShort, 0.3f, 0.5f, 0.5f), 2.9f, 4.0f},
        {"hall", "concert hall", MakeControls(kMixHigh, 0.8f, 0.6f, kPreMed, 0.4f, 0.5f, 0.6f, kSpeedMed), 4.6f, 6.3f},
        {"ambient", "large ambient space", MakeControls(kMixHigh, 0.9f, 0.7f, kPreMed, 0.4f, 0.5f, 0.75f, kSpeedMed), 10.5f, 14.5f},
        {"ambient_fast", "ambient, fast modulation", MakeControls(kMixHigh, 0.9f, 0.7f, kPreMed, 0.4f, 0.5f, 0.75f, kSpeedFast), 10.5f, 14.5f},
        {"shimmer", "large space with shimmer", MakeControls(kMixHigh, 0.9f, 0.7f, kPreMed, 0.4f, 0.5f, 1.0f, kSpeedMed), 0.f, 0.f},
        {"reverse", "reversed pre-delay, no tail", MakeControls(kMixWet, 0.0f, 0.0f, kPreLong, 0.0f, 0.5f, 0.5f, kSpeedSlow, true), 0.f, 0.f},
        {"heaven", "everything fully CW: endless bloom", MakeControls(kMixHigh, 1.0f, 1.0f, kPreLong, 0.0f, 0.5f, 0.5f), 0.f, 0.f},
        // Patch ideas from the README manual (techno / ambient).
        //                                                     mix   size  decay pre   absorb tilt  depth speed rev  char
        {"techno_room", "kick-friendly room behind the beat", MakeControls(kMixLow, 0.45f, 0.45f, kPreMed, 0.75f, 0.65f, 0.5f, kSpeedMed), 0.f, 0.f},
        {"techno_metal", "metallic box with drive", MakeControls(kMixLow, 0.08f, 0.62f, kPreShort, 0.0f, 0.55f, 0.5f, kSpeedMed, false, 2), 0.f, 0.f},
        {"techno_dub", "dark dub plate, slow drift", MakeControls(kMixLow, 0.6f, 0.78f, kPreLong, 0.55f, 0.4f, 0.62f, 0.15f, false, 1), 0.f, 0.f},
        {"techno_holdpad", "chord stab frozen into a pad", MakeControls(kMixLow, 0.85f, 0.91f, kPreMed, 0.6f, 0.6f, 0.35f, 0.25f), 0.f, 0.f},
        {"techno_reverse", "reverse throw into a room", MakeControls(kMixHigh, 0.55f, 0.6f, kPreMed, 0.4f, 0.55f, 0.5f, kSpeedMed, true), 0.f, 0.f},
        {"ambient_endless", "endless drifting surface", MakeControls(kMixHigh, 0.9f, 0.91f, kPreMed, 0.5f, 0.5f, 0.78f, 0.2f), 0.f, 0.f},
        {"ambient_shimmer", "shimmer cloud", MakeControls(kMixHigh, 0.92f, 0.85f, kPreMed, 0.4f, 0.55f, 1.0f, 0.3f), 0.f, 0.f},
        {"ambient_chorus", "chorused hall for pads", MakeControls(kMixHigh, 0.8f, 0.72f, kPreMed, 0.45f, 0.5f, 0.2f, 0.12f), 0.f, 0.f},
        {"ambient_swells", "reverse swells into a hall", MakeControls(kMixHigh, 0.8f, 0.7f, kPreLong, 0.35f, 0.5f, 0.7f, kSpeedMed, true), 0.f, 0.f},
        {"ambient_bloom", "warm bloom drone", MakeControls(kMixHigh, 0.75f, 1.0f, kPreShort, 0.55f, 0.45f, 0.3f, 0.1f, false, 1), 0.f, 0.f},
    };
}
} // namespace harness
