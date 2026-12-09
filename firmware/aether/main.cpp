// Aether Versio – reverb firmware (Step 0 placeholder: clean passthrough).
// The reverb engine is integrated from Step 2 on.

#include "daisy_versio.h"
#include "fpu_setup.h"
#include "led_util.h"

using namespace daisy;
using namespace aether;

namespace
{
DaisyVersio hw;

void AudioCallback(AudioHandle::InputBuffer  in,
                   AudioHandle::OutputBuffer out,
                   size_t                    size)
{
    hw.ProcessAllControls();
    for(size_t i = 0; i < size; i++)
    {
        out[0][i] = in[0][i];
        out[1][i] = in[1][i];
    }
}
} // namespace

int main()
{
    hw.Init(true);
    EnableFlushToZero();
    hw.SetAudioBlockSize(48);
    hw.StartAdc();
    hw.StartAudio(AudioCallback);

    for(;;)
    {
        // Boot colour code of Aether Versio: violet / blue / violet / blue.
        hw.SetLed(0, 0.6f, 0.f, 1.f);
        hw.SetLed(1, 0.f, 0.2f, 1.f);
        hw.SetLed(2, 0.6f, 0.f, 1.f);
        hw.SetLed(3, 0.f, 0.2f, 1.f);
        hw.UpdateLeds();
    }
}
