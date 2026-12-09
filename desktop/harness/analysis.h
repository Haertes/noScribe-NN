// Measurements used by the automated tests and the render report.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "engine.h"
#include "wav.h"

namespace harness
{
// ---- running the engine ----
using ControlFn = std::function<void(double t, aether::Controls& c)>;

struct EngineBox
{
    std::vector<float>             memory;
    std::unique_ptr<aether::Engine> engine;
};

// Creates an engine with zeroed memory (like the firmware's SDRAM clear).
EngineBox MakeEngine(int sample_rate);

// Feeds `input` (zero-padded to `total_frames`) through the engine in blocks
// of `block` frames. `controls` is called once per block with the block's
// start time; `on_block` (optional) after every block, e.g. for telemetry.
StereoBuffer Run(aether::Engine&      engine,
                 const StereoBuffer&  input,
                 size_t               total_frames,
                 const ControlFn&     controls,
                 int                  sample_rate,
                 size_t               block = 48,
                 const std::function<void(double t, const aether::Engine&)>&
                     on_block = nullptr);

// ---- measurements ----
double Rms(const std::vector<float>& x, size_t from, size_t to);
double Peak(const std::vector<float>& x, size_t from = 0, size_t to = SIZE_MAX);
double Mean(const std::vector<float>& x, size_t from, size_t to);
double Correlation(const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to);
bool   AllFinite(const StereoBuffer& b);

double ToDb(double lin);

// Schroeder backward integration of l^2 + r^2, in dB (0 dB at the start).
std::vector<double> EnergyDecayCurve(const StereoBuffer& b, size_t from);

// T60 from the EDC by linear regression between `hi_db` and `lo_db`
// (T20: -5..-25 dB). Returns a negative value if the range is not reached.
double T60FromEdc(const std::vector<double>& edc, int sample_rate, double hi_db = -5.0, double lo_db = -25.0);

// Octave band (2nd-order band-pass, Q = 1.41) applied to both channels.
StereoBuffer BandPass(const StereoBuffer& b, int sample_rate, double centre_hz);

// Largest 5 ms burst of energy above `hp_hz`, relative to the mean total
// energy of the analysed range, in dB. Clicks show up as high values.
double MaxHfBurstDb(const std::vector<float>& x, int sample_rate, size_t from, size_t to, double hp_hz = 10000.0);
// Impulsiveness detector: largest |second difference| relative to the RMS of
// the second difference in the surrounding +-10 ms. Sines, glides and dense
// reverb tails stay below ~5; a discontinuity (click) stands out far above.
double MaxClickScore(const std::vector<float>& x, int sample_rate, size_t from, size_t to);

// T60 in one octave band (impulse response starting at `from`).
double BandT60(const StereoBuffer& ir, int sample_rate, size_t from, double centre_hz);
} // namespace harness
