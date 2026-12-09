// Example settings from the inspiration's manual, translated to Aether's
// controls (clock positions -> 0..1, see docs/research.md). They double as
// test cases. Parameters that are not implemented yet are already set so the
// presets stay valid as the firmware grows.
#pragma once

#include <string>
#include <vector>

#include "engine.h"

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

inline aether::Controls MakeControls(float mix,
                                     float size,
                                     float decay,
                                     float predelay,
                                     float absorb,
                                     float tilt,
                                     float depth,
                                     int   speed     = 0,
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
    //                         mix   size  decay pre   absorb tilt depth speed rev
    return {
        {"coffin", "tiny box, short and dense", MakeControls(0.5f, 0.0f, 0.2f, 0.0f, 0.2f, 0.5f, 0.5f), 0.2f, 0.3f},
        {"coffin_dark", "tiny box, fully damped", MakeControls(0.5f, 0.0f, 0.2f, 0.0f, 0.7f, 0.5f, 0.5f), 0.f, 0.f},
        {"room", "medium room", MakeControls(0.45f, 0.5f, 0.5f, 0.5f, 0.7f, 0.5f, 0.5f), 1.0f, 1.3f},
        {"plate", "bright plate-like", MakeControls(0.45f, 0.6f, 0.6f, 0.0f, 0.3f, 0.5f, 0.5f), 1.8f, 2.5f},
        {"hall", "concert hall", MakeControls(0.45f, 0.8f, 0.6f, 0.4f, 0.4f, 0.5f, 0.6f, 1), 2.5f, 3.5f},
        {"ambient", "large ambient space", MakeControls(0.5f, 0.9f, 0.7f, 0.4f, 0.4f, 0.5f, 0.75f, 1), 6.f, 10.f},
        {"ambient_fast", "ambient, fast modulation", MakeControls(0.5f, 0.9f, 0.7f, 0.4f, 0.4f, 0.5f, 0.75f, 2), 6.f, 10.f},
        {"shimmer", "large space with shimmer", MakeControls(0.5f, 0.9f, 0.7f, 0.4f, 0.4f, 0.5f, 1.0f, 1), 0.f, 0.f},
        {"reverse", "reversed pre-delay, no tail", MakeControls(1.0f, 0.0f, 0.0f, 0.9f, 0.0f, 0.5f, 0.5f, 0, true), 0.f, 0.f},
        {"heaven", "everything fully CW: endless bloom", MakeControls(0.5f, 1.0f, 1.0f, 1.0f, 0.0f, 0.5f, 0.5f), 0.f, 0.f},
        // Patch ideas from the README manual (techno / ambient).
        //                                                     mix   size  decay pre   absorb tilt  depth speed rev  char
        {"techno_room", "kick-friendly room behind the beat", MakeControls(0.3f, 0.45f, 0.45f, 0.55f, 0.75f, 0.65f, 0.5f, 1), 0.f, 0.f},
        {"techno_metal", "metallic box with drive", MakeControls(0.35f, 0.08f, 0.62f, 0.0f, 0.0f, 0.55f, 0.5f, 1, false, 2), 0.f, 0.f},
        {"techno_dub", "dark dub plate, slow drift", MakeControls(0.45f, 0.6f, 0.78f, 0.7f, 0.55f, 0.4f, 0.62f, 0, false, 1), 0.f, 0.f},
        {"techno_holdpad", "chord stab frozen into a pad", MakeControls(0.45f, 0.85f, 0.91f, 0.3f, 0.6f, 0.6f, 0.35f, 0), 0.f, 0.f},
        {"techno_reverse", "reverse throw into a room", MakeControls(0.55f, 0.55f, 0.6f, 0.62f, 0.4f, 0.55f, 0.5f, 1, true), 0.f, 0.f},
        {"ambient_endless", "endless drifting surface", MakeControls(0.6f, 0.9f, 0.91f, 0.4f, 0.5f, 0.5f, 0.78f, 0), 0.f, 0.f},
        {"ambient_shimmer", "shimmer cloud", MakeControls(0.6f, 0.92f, 0.85f, 0.45f, 0.4f, 0.55f, 1.0f, 0), 0.f, 0.f},
        {"ambient_chorus", "chorused hall for pads", MakeControls(0.5f, 0.8f, 0.72f, 0.35f, 0.45f, 0.5f, 0.2f, 0), 0.f, 0.f},
        {"ambient_swells", "reverse swells into a hall", MakeControls(0.7f, 0.8f, 0.7f, 0.75f, 0.35f, 0.5f, 0.7f, 1, true), 0.f, 0.f},
        {"ambient_bloom", "warm bloom drone", MakeControls(0.65f, 0.75f, 1.0f, 0.25f, 0.55f, 0.45f, 0.3f, 0, false, 1), 0.f, 0.f},
    };
}
} // namespace harness
