// Deterministic test signals (mono content, duplicated to L and R like the
// Versio's L->R input normalling). Also exported dry for A/B recordings.
#pragma once

#include <string>
#include <vector>

#include "wav.h"

namespace harness
{
struct TestSignal
{
    std::string  name;
    std::string  description;
    StereoBuffer audio;
};

TestSignal MakeImpulse(int sr);
TestSignal MakeClap(int sr);
TestSignal MakeChordStab(int sr);
TestSignal MakeNoiseBurst(int sr);
TestSignal MakeMelody(int sr);
TestSignal MakeDrums(int sr);
TestSignal MakeSine(int sr, float hz, float seconds, float level_db);
TestSignal MakeWhiteNoise(int sr, float seconds, float rms_db, unsigned seed);

std::vector<TestSignal> AllSignals(int sr);
} // namespace harness
