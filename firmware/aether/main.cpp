// Aether Versio – reverb firmware (hardware layer).
//
// All sound is made by aether::Engine (dsp/, hardware independent). This file
// only reads the controls, runs the engine in the audio interrupt and drives
// the LEDs from the main loop.
//
// Boot colour code: violet / blue / violet / blue.
// Diagnostic mode: hold the button while powering up -> the LEDs show the
// CPU load (see RunDiagnosticLeds).

#include <cstring>

#include "daisy_versio.h"
#include "engine.h"
#include "fpu_setup.h"
#include "hw_map.h"
#include "led_util.h"
#include "param_map.h"
#include "smoother.h"
#include "util/CpuLoadMeter.h"

using namespace daisy;
using namespace aether;

namespace
{
// 0.5 ms control rate at 48 kHz: Size, Pre-Delay, Decay and Absorb follow
// CV up to a few hundred Hz (like the inspiration, up to ~500 Hz on Size).
constexpr size_t kBlockSize = 24;

DaisyVersio  hw;
CpuLoadMeter cpu_meter;
Engine       engine;

// Delay memory in the external SDRAM. NOLOAD section: cleared in main().
DSY_SDRAM_BSS float g_arena[Engine::MemoryFloats()];

// Written by the main loop, read by the audio interrupt (single words).
volatile bool g_reverse_latch = false;

float ReadKnob(int function)
{
    float v = hw.GetKnobValue(hwmap::kKnobIndex[function]);
    if(hwmap::kKnobInverted[function])
        v = 1.f - v;
    return SnapEnds(v);
}

void AudioCallback(AudioHandle::InputBuffer  in,
                   AudioHandle::OutputBuffer out,
                   size_t                    size)
{
    cpu_meter.OnBlockStart();
    hw.ProcessAllControls();

    Controls c;
    c.predelay  = ReadKnob(hwmap::kPreDelay);
    c.tilt      = ReadKnob(hwmap::kTilt);
    c.decay     = ReadKnob(hwmap::kDecay);
    c.speed     = ReadKnob(hwmap::kSpeed);
    c.depth     = ReadKnob(hwmap::kDepth);
    c.size      = ReadKnob(hwmap::kSize);
    c.absorb    = ReadKnob(hwmap::kAbsorb);
    c.mix       = params::MixFromSwitch(hwmap::SwitchToIndex(hw.sw[hwmap::kSwitchMix].Read()));
    c.character = hwmap::SwitchToIndex(hw.sw[hwmap::kSwitchCharacter].Read());
    const bool gate = hwmap::kGateActiveHigh ? hw.Gate() : !hw.Gate();
    c.reverse       = g_reverse_latch || gate;

    engine.Process(in[0], in[1], out[0], out[1], size, c);
    cpu_meter.OnBlockEnd();
}

void SetLed(int idx, Rgb c)
{
    hw.SetLed(static_cast<size_t>(idx), c.r, c.g, c.b);
}

void ShowBootCode()
{
    const Rgb violet{0.6f, 0.f, 1.f};
    const Rgb blue{0.f, 0.2f, 1.f};
    const uint32_t t0 = System::GetNow();
    while(System::GetNow() - t0 < 800)
    {
        SetLed(0, violet);
        SetLed(1, blue);
        SetLed(2, violet);
        SetLed(3, blue);
        hw.UpdateLeds();
    }
}

// Diagnostic display: the four LEDs form a bar graph of the average CPU load
// (each LED = 25 %; green < 50 %, yellow < 75 %, red above), like page 6 of
// the hardware test. If a single block came close to overrunning (> 90 %)
// during the last ~2 s, LED 4 blinks white.
void RunDiagnosticLeds(float& peak_hold)
{
    const float avg = cpu_meter.GetAvgCpuLoad();
    const float max = cpu_meter.GetMaxCpuLoad();
    const float a   = avg == avg ? avg : 0.f; // NaN before the first block
    const float m   = max == max ? max : 0.f;
    peak_hold       = m > peak_hold ? m : peak_hold * 0.9985f; // called at 1 kHz
    for(int i = 0; i < 4; i++)
        SetLed(i, BarSegment(a, i));
    if(peak_hold > 0.9f && (System::GetNow() / 150) % 2)
        SetLed(3, kWhite);
}
} // namespace

int main()
{
    hw.Init(true); // 480 MHz
    EnableFlushToZero();
    hw.SetAudioBlockSize(kBlockSize);
    // libDaisy smooths every knob with a 2 ms one-pole at the control rate
    // (a ~200 Hz lowpass at 2 kHz): off, the engine rejects ADC outliers
    // and smooths each control itself (median of 3, then a dynamic
    // smoother that opens up while the control moves).
    for(auto& k : hw.knobs)
        k.SetCoeff(1.f);

    std::memset(g_arena, 0, sizeof(g_arena));
    const bool engine_ok = engine.Init(hw.AudioSampleRate(), g_arena, Engine::MemoryFloats());
    cpu_meter.Init(hw.AudioSampleRate(), static_cast<int>(hw.AudioBlockSize()));

    // Button held during power-up -> diagnostic mode.
    for(int i = 0; i < 20; i++)
    {
        hw.tap.Debounce();
        System::Delay(2);
    }
    const bool diagnostic = hw.tap.Pressed();

    ShowBootCode();
    if(!engine_ok)
    {
        // Should never happen (arena too small): blink all LEDs red forever.
        for(;;)
        {
            const bool on = (System::GetNow() / 250) % 2;
            for(int i = 0; i < 4; i++)
                SetLed(i, on ? kRed : kOff);
            hw.UpdateLeds();
        }
    }

    hw.StartAdc();
    hw.StartAudio(AudioCallback);

    float level[2]  = {0.f, 0.f};
    float lim_hold  = 0.f; // > 0 while the output limiter works (with ~150 ms hold)
    float cpu_peak  = 0.f;
    int   shown_char = -1;  // character mode seen last
    float char_show  = 0.f; // > 0: the level LEDs show the mode (1 -> 0 in 1.5 s)
    bool  was_down  = hw.tap.Pressed();
    uint32_t last_ms = System::GetNow();

    for(;;)
    {
        hw.tap.Debounce();

        // Reverse latch: toggles on each press (after the diagnostic hold).
        const bool down = hw.tap.Pressed();
        if(down && !was_down)
            g_reverse_latch = !g_reverse_latch;
        was_down = down;

        const uint32_t now = System::GetNow();
        if(now != last_ms)
        {
            last_ms                = now;
            const Telemetry& tele  = engine.GetTelemetry();
            for(int c = 0; c < 2; c++)
            {
                const float pk = tele.out_peak[c];
                level[c]       = pk > level[c] ? pk : level[c] * 0.993f;
            }
            lim_hold = tele.limiter_gain < 0.944f ? 1.f : lim_hold * 0.985f;
            if(tele.character != shown_char)
            {
                char_show  = shown_char >= 0 ? 1.f : 0.f; // not at power-up
                shown_char = tele.character;
            }

            if(diagnostic)
            {
                RunDiagnosticLeds(cpu_peak);
            }
            else if(tele.recovering)
            {
                for(int i = 0; i < 4; i++)
                    SetLed(i, kRed);
            }
            else
            {
                SetLed(hwmap::kLedModulation,
                       ModulationColor(tele.mod_kind, tele.mod_amount, tele.shimmer, tele.mod_signal,
                                       tele.mod_led, tele.mod_rate_hz));
                SetLed(hwmap::kLedReverse, ReverseColor(tele.reverse, tele.reverse_phase));
                if(char_show > 0.f)
                {
                    // Character switch moved: show the mode, fade out at the end.
                    const Rgb cc = Scale(CharacterColor(shown_char), Clamp01(3.f * char_show));
                    SetLed(hwmap::kLedLevelL, cc);
                    SetLed(hwmap::kLedLevelR, cc);
                    char_show -= 1.f / 1500.f;
                }
                else
                {
                    // Red on both level LEDs while the limiter takes off > 0.5 dB.
                    const bool limiting = lim_hold > 0.1f;
                    SetLed(hwmap::kLedLevelL, limiting ? kRed : LevelColor(level[0]));
                    SetLed(hwmap::kLedLevelR, limiting ? kRed : LevelColor(level[1]));
                }
            }
        }

        // Software PWM: call as often as possible.
        hw.UpdateLeds();
    }
}
