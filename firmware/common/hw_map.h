// Aether Versio – hardware mapping (knob order, switches, LEDs, levels).
//
// PROVISIONAL until the results of the hardware test (docs/hwtest.md) are in.
// Every value here that is marked "assumed" is replaced by the measured one
// before the reverb firmware is flashed.
#pragma once

#include "daisy_versio.h"

namespace aether
{
namespace hwmap
{
// Reverb functions in the order of the Desmodus panel labels.
enum Function : int
{
    kMix = 0,      // Blend
    kTilt,         // Tone   (bipolar)
    kDecay,        // Regen
    kSpeed,        // Speed  (modulation rate)
    kDepth,        // Index  (bipolar)
    kSize,         // Size
    kAbsorb,       // Dense
    kFunctionCount
};

// libDaisy knob index for each function. Assumed: libDaisy index order equals
// the label order above (Blend, Tone, Regen, Speed, Index, Size, Dense).
constexpr int kKnobIndex[kFunctionCount] = {
    daisy::DaisyVersio::KNOB_0, daisy::DaisyVersio::KNOB_1, daisy::DaisyVersio::KNOB_2,
    daisy::DaisyVersio::KNOB_3, daisy::DaisyVersio::KNOB_4, daisy::DaisyVersio::KNOB_5,
    daisy::DaisyVersio::KNOB_6};

// Assumed: libDaisy already reports 0 = fully CCW, 1 = fully CW.
constexpr bool kKnobInverted[kFunctionCount] = {false, false, false, false, false, false, false};

// Switches (assumed): SW_0 = character (LIM/DST/SHM), SW_1 = Pre-Delay
// (BND/LRP/JMP).
constexpr int kSwitchCharacter = daisy::DaisyVersio::SW_0;
constexpr int kSwitchPreDelay  = daisy::DaisyVersio::SW_1;

// Switch3 position -> 0 / 1 / 2 (assumed: up = first label = 0).
inline int SwitchToIndex(int pos)
{
    switch(pos)
    {
        case daisy::Switch3::POS_UP: return 0;
        case daisy::Switch3::POS_DOWN: return 2;
        default: return 1;
    }
}

// LED roles (assumed: LED index 0..3 from left/top to right/bottom).
constexpr int kLedModulation = 0;
constexpr int kLedReverse    = 1;
constexpr int kLedLevelL     = 2;
constexpr int kLedLevelR     = 3;

// Gate: assumed Gate() == true while a high voltage is present.
constexpr bool kGateActiveHigh = true;
} // namespace hwmap
} // namespace aether
