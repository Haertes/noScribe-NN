// Aether Versio – hardware test firmware (Step 1)
//
// Purpose: verify every hardware detail the reverb firmware relies on before
// any DSP work is flashed: knob order and direction, CV summing, switch
// orientation, button, gate polarity, LED order and colour channels, audio
// passthrough level/polarity, output voltage at known digital levels, and the
// CPU-load display.
//
// Operation: HOLD the button for ~0.7 s to go to the next page. On every page
// change the LEDs briefly show the page number:
//   pages 1-4: 1-4 white LEDs, pages 5-6: 1-2 magenta LEDs.
//
//   1 PASSTHROUGH  audio in -> out (unity). LED0/1 = input L/R peak,
//                  LED2/3 = output L/R peak (green / yellow / orange / red=clip)
//   2 KNOBS        the knob you move last is shown: knob index 0-3 -> LED 0-3
//                  in GREEN, index 4-6 -> LED 0-2 in BLUE. Brightness = value.
//                  At the very top (>= 0.985) the LED turns WHITE, at the very
//                  bottom (<= 0.015) it glows dim RED.
//   3 SWITCHES     LED0 = switch 0, LED1 = switch 1
//                  (red = position "A", green = centre, blue = position "B"),
//                  LED2 = gate input (white while Gate() is true),
//                  LED3 = button (white while pressed; a short press does
//                  not change the page)
//   4 LED ORDER    LED0 red, LED1 green, LED2 blue, LED3 white (steady)
//   5 TEST TONES   switch 0: A = 1 kHz sine at -1 dBFS, centre = -12 dBFS,
//                  B = positive polarity pulses (2 ms, every 0.5 s, +0.5 FS)
//                  switch 1: A = left only, centre = both, B = right only
//                  LED0/1 show the switch selections, LED2/3 output peaks
//   6 CPU          synthetic load set by the last moved knob; the four LEDs
//                  show the measured average CPU load as a bar graph
//                  (each LED = 25 %, green < 50 %, yellow < 75 %, red above)
//
// Boot code: the four LEDs light up one after another in cyan.

#include "daisy_versio.h"
#include "util/CpuLoadMeter.h"
#include "fpu_setup.h"
#include "led_util.h"

#include <cmath>

using namespace daisy;
using namespace aether;

namespace
{
DaisyVersio  hw;
CpuLoadMeter cpu_meter;

enum Page : int
{
    kPagePassthrough = 0,
    kPageKnobs,
    kPageSwitches,
    kPageLeds,
    kPageTones,
    kPageCpu,
    kPageCount
};

// Shared between the audio interrupt and the main loop. All values are
// single 32-bit words, so reads/writes are atomic on the Cortex-M7.
volatile int   g_page          = kPagePassthrough;
volatile int   g_tone_level    = 0; // Switch3 value of switch 0
volatile int   g_tone_channels = 0; // Switch3 value of switch 1
volatile float g_synth_load    = 0.f;
volatile float g_peak_in[2]    = {0.f, 0.f};
volatile float g_peak_out[2]   = {0.f, 0.f};

constexpr float kSampleRate = 48000.f;
constexpr float kTwoPi      = 6.28318530718f;

float    tone_phase    = 0.f;
uint32_t pulse_counter = 0;

float DbToLin(float db)
{
    return std::pow(10.f, db / 20.f);
}

// Raised-cosine positive pulse, 2 ms wide, repeating every 0.5 s.
float PolarityPulse()
{
    constexpr uint32_t kPeriod = 24000; // 0.5 s
    constexpr uint32_t kWidth  = 96;    // 2 ms
    const uint32_t     n       = pulse_counter;
    pulse_counter              = (pulse_counter + 1) % kPeriod;
    if(n >= kWidth)
        return 0.f;
    const float x = static_cast<float>(n) / static_cast<float>(kWidth);
    return 0.5f * (0.5f - 0.5f * std::cos(kTwoPi * x));
}

void AudioCallback(AudioHandle::InputBuffer  in,
                   AudioHandle::OutputBuffer out,
                   size_t                    size)
{
    cpu_meter.OnBlockStart();
    hw.ProcessAllControls();

    const int page     = g_page;
    const int level    = g_tone_level;
    const int channels = g_tone_channels;

    float pk_in[2]  = {0.f, 0.f};
    float pk_out[2] = {0.f, 0.f};

    const float tone_gain
        = (level == Switch3::POS_UP) ? DbToLin(-1.f) : DbToLin(-12.f);
    const float phase_inc = 1000.f / kSampleRate;

    for(size_t i = 0; i < size; i++)
    {
        const float in_l = in[0][i];
        const float in_r = in[1][i];
        float       out_l = in_l;
        float       out_r = in_r;

        if(page == kPageTones)
        {
            float s;
            if(level == Switch3::POS_DOWN)
            {
                s = PolarityPulse();
            }
            else
            {
                s = tone_gain * std::sin(kTwoPi * tone_phase);
                tone_phase += phase_inc;
                if(tone_phase >= 1.f)
                    tone_phase -= 1.f;
            }
            out_l = (channels == Switch3::POS_DOWN) ? 0.f : s;
            out_r = (channels == Switch3::POS_UP) ? 0.f : s;
        }

        out[0][i] = out_l;
        out[1][i] = out_r;

        pk_in[0]  = std::fmax(pk_in[0], std::fabs(in_l));
        pk_in[1]  = std::fmax(pk_in[1], std::fabs(in_r));
        pk_out[0] = std::fmax(pk_out[0], std::fabs(out_l));
        pk_out[1] = std::fmax(pk_out[1], std::fabs(out_r));
    }

    if(page == kPageCpu)
    {
        // Synthetic load: roughly 70-100 % of a 1 ms block at 480 MHz at the
        // knob's maximum (exact figure depends on the cache; the meter shows it).
        const int   iterations = static_cast<int>(g_synth_load * 80000.f);
        volatile float acc     = 1.f;
        for(int k = 0; k < iterations; k++)
            acc = acc * 0.999999f + 1e-7f;
    }

    // Peak hold with ~300 ms decay (block rate 1 kHz).
    for(int c = 0; c < 2; c++)
    {
        g_peak_in[c]  = std::fmax(pk_in[c], g_peak_in[c] * 0.993f);
        g_peak_out[c] = std::fmax(pk_out[c], g_peak_out[c] * 0.993f);
    }

    cpu_meter.OnBlockEnd();
}

void SetLed(int idx, Rgb c)
{
    hw.SetLed(static_cast<size_t>(idx), c.r, c.g, c.b);
}

void AllLeds(Rgb c)
{
    for(int i = 0; i < 4; i++)
        SetLed(i, c);
}

// Shows the page number for a moment (pages 1-4 white, 5-6 magenta).
void ShowPageNumber(int page)
{
    const int  number = page + 1;
    const Rgb  colour = number <= 4 ? kWhite : kMagenta;
    const int  count  = number <= 4 ? number : number - 4;
    for(int i = 0; i < 4; i++)
        SetLed(i, i < count ? colour : kOff);
}

Rgb SwitchColor(int pos)
{
    if(pos == Switch3::POS_UP)
        return kRed;
    if(pos == Switch3::POS_DOWN)
        return kBlue;
    return kGreen;
}

void BootAnimation()
{
    for(int i = 0; i < 4; i++)
    {
        const uint32_t t0 = System::GetNow();
        while(System::GetNow() - t0 < 180)
        {
            for(int k = 0; k < 4; k++)
                SetLed(k, k <= i ? kCyan : kOff);
            hw.UpdateLeds();
        }
    }
}
} // namespace

int main()
{
    hw.Init(true); // 480 MHz
    EnableFlushToZero();
    hw.SetAudioBlockSize(48);
    cpu_meter.Init(hw.AudioSampleRate(), static_cast<int>(hw.AudioBlockSize()));

    BootAnimation();

    hw.StartAdc();
    hw.StartAudio(AudioCallback);
    System::Delay(100); // let the knob values settle before taking references

    float    knob_ref[DaisyVersio::KNOB_LAST];
    int      active_knob   = -1;
    bool     page_advanced = false;
    uint32_t page_shown_at = System::GetNow();
    for(int k = 0; k < DaisyVersio::KNOB_LAST; k++)
        knob_ref[k] = hw.GetKnobValue(k);

    for(;;)
    {
        hw.tap.Debounce();

        // Long press (>= 0.7 s) -> next page.
        if(hw.tap.Pressed())
        {
            if(!page_advanced && hw.tap.TimeHeldMs() >= 700.f)
            {
                g_page        = (g_page + 1) % kPageCount;
                page_advanced = true;
                page_shown_at = System::GetNow();
            }
        }
        else
        {
            page_advanced = false;
        }

        g_tone_level    = hw.sw[DaisyVersio::SW_0].Read();
        g_tone_channels = hw.sw[DaisyVersio::SW_1].Read();

        // Track the most recently moved knob.
        for(int k = 0; k < DaisyVersio::KNOB_LAST; k++)
        {
            const float v = hw.GetKnobValue(k);
            if(std::fabs(v - knob_ref[k]) > 0.03f)
            {
                active_knob = k;
                knob_ref[k] = v;
            }
            if(k == active_knob)
                knob_ref[k] = v;
        }
        if(active_knob >= 0)
            g_synth_load = hw.GetKnobValue(active_knob);

        const int page = g_page;
        if(System::GetNow() - page_shown_at < 700)
        {
            ShowPageNumber(page);
        }
        else
        {
            switch(page)
            {
                case kPagePassthrough:
                    SetLed(0, LevelColor(g_peak_in[0]));
                    SetLed(1, LevelColor(g_peak_in[1]));
                    SetLed(2, LevelColor(g_peak_out[0]));
                    SetLed(3, LevelColor(g_peak_out[1]));
                    break;

                case kPageKnobs:
                {
                    AllLeds(kOff);
                    if(active_knob >= 0)
                    {
                        const float v   = hw.GetKnobValue(active_knob);
                        const int   led = active_knob < 4 ? active_knob
                                                          : active_knob - 4;
                        Rgb c = active_knob < 4 ? kGreen : kBlue;
                        if(v >= 0.985f)
                            c = kWhite;
                        else if(v <= 0.015f)
                            c = Scale(kRed, 0.35f);
                        else
                            c = Scale(c, 0.2f + 0.8f * v); // stays visible
                        SetLed(led, c);
                    }
                    break;
                }

                case kPageSwitches:
                    SetLed(0, SwitchColor(hw.sw[DaisyVersio::SW_0].Read()));
                    SetLed(1, SwitchColor(hw.sw[DaisyVersio::SW_1].Read()));
                    SetLed(2, hw.Gate() ? kWhite : kOff);
                    SetLed(3, hw.tap.Pressed() ? kWhite : kOff);
                    break;

                case kPageLeds:
                    SetLed(0, kRed);
                    SetLed(1, kGreen);
                    SetLed(2, kBlue);
                    SetLed(3, kWhite);
                    break;

                case kPageTones:
                    SetLed(0, SwitchColor(g_tone_level));
                    SetLed(1, SwitchColor(g_tone_channels));
                    SetLed(2, LevelColor(g_peak_out[0]));
                    SetLed(3, LevelColor(g_peak_out[1]));
                    break;

                case kPageCpu:
                {
                    const float load = cpu_meter.GetAvgCpuLoad();
                    for(int i = 0; i < 4; i++)
                        SetLed(i, BarSegment(std::isnan(load) ? 0.f : load, i));
                    break;
                }

                default: AllLeds(kOff); break;
            }
        }

        // Software PWM: call as often as possible (libDaisy's Led::Update
        // advances the PWM phase per call).
        hw.UpdateLeds();
    }
}
