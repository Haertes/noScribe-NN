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

// Octave band (fc/sqrt2 .. fc*sqrt2, 36 dB/octave skirts) applied to both channels.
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

// Mixing time: seconds from the first non-zero sample until the normalised
// echo density over a sliding window first reaches `threshold` (1 = as dense
// as Gaussian noise). Returns -1 if it never does.
double MixingTime(const std::vector<float>& x, int sample_rate, double threshold = 0.9,
                  double window_s = 0.02);

// Metallic ringing detector: decay time of every 11.7 Hz bin (STFT, T30-like
// fit) compared to the median of its 1/3 octave. Single modes that ring much
// longer than their neighbours sound metallic.
struct RingingStats
{
    double p99            = 0.0; // 99th percentile of bin T60 / local median
    double share_over_1_3 = 0.0; // share of bins ringing > 1.3x longer
};
RingingStats Ringing(const std::vector<float>& ir, int sample_rate, double lo_hz = 200.0,
                     double hi_hz = 8000.0);
// Peakiness of the averaged (Welch) spectrum of a tail segment: 99th
// percentile of bin power over the median of its 1/3 octave, in dB. A dense,
// smooth tail stays near the statistical floor; long-lived single modes
// (metallic ringing) stand out as peaks. Unlike Ringing() this stays valid
// when modulation moves modes between bins.
double TailPeakinessDb(const std::vector<float>& x, int sample_rate, size_t from, size_t to,
                       double lo_hz = 200.0, double hi_hz = 8000.0);

// "One mode sticks out": averaged spectrum of [from, to) (both channels,
// frames normalised), its peaks (modes) within 30 dB of the loudest between
// 50 Hz and 12 kHz, and for each the excess over the median of the other
// peaks within +-1/2 octave. Returns the largest excess in dB (at_hz: where).
// Equally strong modes stay near 5..8 dB; a single ringing mode stands out.
double ModeProminenceDb(const StereoBuffer& x, int sample_rate, size_t from, size_t to,
                        double* at_hz = nullptr);

// Share of the power of a 2^16-sample segment from `from` that lies within
// +-4 bins of its strongest bin: ~1 when one sine holds everything.
double DominantToneShare(const std::vector<float>& x, int sample_rate, size_t from);

// Spectrum of a steady tone (Hann window, 2^17 samples from `from`):
// RMS level of the fundamental (dBFS) and of its harmonics h2..h5 (dB re. fundamental),
// all harmonics together, and everything that is neither – aliases,
// intermodulation, noise (dB re. fundamental). Bins within `tol_hz` of a
// multiple of `hz` count as harmonic; below 20 Hz is ignored.
struct ToneSpectrum
{
    double fundamental_db;
    double h[6]; // h[2]..h[5]
    double harmonics_db;
    double other_db;
    double other_audible_db; // other_db below 20 kHz
};
ToneSpectrum AnalyzeTone(const std::vector<float>& x, int sample_rate, size_t from, double hz,
                         double tol_hz = 20.0);
} // namespace harness
