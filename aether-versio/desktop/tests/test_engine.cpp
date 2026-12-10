// Automated measurements of the reverb engine. Run all:   test_engine
// or one group:                                           test_engine t60
#include <algorithm>
#include <chrono>
#include <complex>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <random>
#include <string>

#include "analysis.h"
#include "character.h"
#include "param_map.h"
#include "presets.h"
#include "signals.h"

using namespace harness;

namespace
{
constexpr int    kSr     = 48000;
constexpr double kTwoPiD = 6.283185307179586;
int           g_failures = 0;

void Check(bool ok, const char* what)
{
    std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", what);
    if(!ok)
        g_failures++;
}

size_t Frames(double seconds)
{
    return static_cast<size_t>(seconds * kSr);
}

ControlFn Static(const aether::Controls& c)
{
    return [c](double, aether::Controls& out) { out = c; };
}

aether::Controls WetOnly(float size, float decay, float absorb = 0.f)
{
    aether::Controls c;
    c.mix    = 1.f;
    c.size   = size;
    c.decay  = decay;
    c.absorb = absorb;
    return c;
}

// Loop decay in dB per sample (Decay curve, before the line lowpass).
float LoopDb(float size, float decay)
{
    const float len = aether::params::SizeToMeanLength(size, kSr);
    return aether::params::LoopDbPerSample(decay, len, kSr);
}

// ------------------------------------------------------------------------
// T60 measured from the impulse response vs. the nominal curve.
void TestT60()
{
    std::printf("T60 vs. Decay/Size (impulse, wet only, T20 regression)\n");
    std::printf("  checked in the 1 kHz octave; broadband and 8 kHz for information\n");
    std::printf("  size  decay   nominal    1 kHz    error   broadband   8 kHz\n");
    const float sizes[]  = {0.1f, 0.3f, 0.5f, 0.7f, 0.9f, 1.0f};
    const float decays[] = {0.15f, 0.3f, 0.5f, 0.65f, 0.78f};
    const auto  impulse  = MakeImpulse(kSr);
    double      worst    = 0.0;
    for(float s : sizes)
    {
        for(float d : decays)
        {
            const float mean_len = aether::params::SizeToMeanLength(s, kSr);
            const float nominal  = aether::params::NominalT60(d, mean_len, kSr);
            if(nominal < 0.15f)
                continue; // shorter than a few passes: no meaningful slope
            auto         box = MakeEngine(kSr);
            const auto   out = Run(*box.engine, impulse.audio, Frames(0.3 + 1.1 * nominal),
                                   Static(WetOnly(s, d)), kSr);
            const double bb  = T60FromEdc(EnergyDecayCurve(out, Frames(0.05)), kSr);
            const double t60 = BandT60(out, kSr, Frames(0.05), 1000.0);
            const double hf  = BandT60(out, kSr, Frames(0.05), 8000.0);
            const double err = (t60 - nominal) / nominal;
            worst            = std::max(worst, std::fabs(err));
            std::printf("  %.2f  %.2f   %7.2f s  %7.2f s %+6.1f %%  %7.2f s  %7.2f s\n", s, d,
                        nominal, t60, 100.0 * err, bb, hf);
        }
    }
    char msg[128];
    std::snprintf(msg, sizeof msg, "1 kHz T60 within +-15 %% of nominal (worst %.1f %%)", 100.0 * worst);
    Check(worst < 0.15, msg);
}

// Decay on the plateau: level must hold.
void TestHold()
{
    std::printf("Hold (Decay 0.91): level change over 10 s in the 250 Hz / 1 kHz octaves\n");
    std::printf("  (8 kHz for information: held tails darken slowly by design)\n");
    for(float s : {0.2f, 0.5f, 0.9f})
    {
        auto       box   = MakeEngine(kSr);
        const auto burst = MakeWhiteNoise(kSr, 0.3f, -20.f, 11);
        const auto out   = Run(*box.engine, burst.audio, Frames(13), Static(WetOnly(s, 0.91f)), kSr);
        // 2 s windows: in large rooms the held modes lie < 1 Hz apart and
        // beat, so a 1 s window's band level wanders by a few tenths of a dB.
        auto change = [&](double hz) {
            const auto   b  = BandPass(out, kSr, hz);
            const double e1 = Rms(b.l, Frames(1), Frames(3)) + Rms(b.r, Frames(1), Frames(3));
            const double e2 = Rms(b.l, Frames(11), Frames(13)) + Rms(b.r, Frames(11), Frames(13));
            return ToDb(e2 / e1);
        };
        const double d250 = change(250.0), d1k = change(1000.0), d8k = change(8000.0);
        char         msg[160];
        std::snprintf(msg, sizeof msg, "size %.1f: 250 Hz %+.2f dB, 1 kHz %+.2f dB (limit 0.5), 8 kHz %+.1f dB",
                      s, d250, d1k, d8k);
        Check(std::fabs(d250) < 0.5 && std::fabs(d1k) < 0.5 && AllFinite(out), msg);
    }
}

// Decay fully CW: blooms, but converges and stays bounded.
void TestBloom()
{
    std::printf("Bloom (Decay 1.0): bounded and converging after 30 s\n");
    for(float s : {0.0f, 0.5f, 1.0f})
    {
        auto       box   = MakeEngine(kSr);
        const auto burst = MakeWhiteNoise(kSr, 0.2f, -30.f, 5);
        float      agc   = 1.f;
        const auto out   = Run(*box.engine, burst.audio, Frames(30), Static(WetOnly(s, 1.f)), kSr,
                               48, [&](double, const aether::Engine& e) {
                                 agc = std::min(agc, e.GetTelemetry().agc_gain);
                             });
        const double r1 = Rms(out.l, Frames(20), Frames(25));
        const double r2 = Rms(out.l, Frames(25), Frames(30));
        const double pk = std::max(Peak(out.l), Peak(out.r));
        char         msg[160];
        std::snprintf(msg, sizeof msg,
                      "size %.1f: level %.1f dBFS, drift %+.2f dB (< 2), peak %.3f, AGC min %.2f",
                      s, ToDb(r2), ToDb(r2 / r1), pk, agc);
        Check(AllFinite(out) && std::fabs(ToDb(r2 / r1)) < 2.0 && pk <= 0.945 && ToDb(r2) > -40.0
                  && agc < 1.f,
              msg);
    }
}

// Random control jumps every 50 ms with loud noise: must never misbehave.
void TestCvJumps()
{
    std::printf("Random CV jumps every 50 ms, noise at -3 dBFS RMS, 20 s\n");
    auto            box   = MakeEngine(kSr);
    const auto      noise = MakeWhiteNoise(kSr, 20.f, -3.f, 99);
    std::mt19937    rng(1);
    std::uniform_real_distribution<float> u(0.f, 1.f);
    aether::Controls cur;
    double           next = 0.0;
    const auto out = Run(*box.engine, noise.audio, Frames(20),
                         [&](double t, aether::Controls& c) {
                             if(t >= next)
                             {
                                 cur.mix    = u(rng);
                                 cur.size   = u(rng);
                                 cur.decay  = u(rng) < 0.3f ? 1.f : u(rng);
                                 cur.absorb = u(rng);
                                 cur.predelay = u(rng);
                                 cur.tilt   = u(rng);
                                 cur.depth  = u(rng);
                                 cur.speed  = u(rng);
                                 cur.reverse = u(rng) < 0.3f;
                                 next += 0.05;
                             }
                             c = cur;
                         },
                         kSr);
    const double pk = std::max(Peak(out.l), Peak(out.r));
    char         msg[128];
    std::snprintf(msg, sizeof msg, "finite, peak %.4f <= 0.944, faults %u", pk,
                  box.engine->GetTelemetry().faults);
    Check(AllFinite(out) && pk <= 0.9441 && box.engine->GetTelemetry().faults == 0, msg);
}

// Static extremes, each for 10 s with a burst at the start.
void TestExtremes()
{
    std::printf("Extreme corners (10 s each)\n");
    const float corners[][3] = {{0, 0, 0},     {0, 1, 0},     {1, 0, 0},    {1, 1, 0},
                                {0, 0.91f, 0}, {1, 0.91f, 0}, {0, 1, 0.3f}, {1, 1, 0.3f},
                                {0, 1, 1},     {1, 1, 1},     {0, 0, 1},    {1, 0.91f, 1}};
    for(auto& k : corners)
    {
        auto       box   = MakeEngine(kSr);
        const auto burst = MakeWhiteNoise(kSr, 1.f, 0.f, 3);
        const auto out   = Run(*box.engine, burst.audio, Frames(10), Static(WetOnly(k[0], k[1], k[2])), kSr);
        const double pk = std::max(Peak(out.l), Peak(out.r));
        char         msg[128];
        std::snprintf(msg, sizeof msg, "size %.0f decay %.2f absorb %.1f: finite, peak %.3f", k[0], k[1],
                      k[2], pk);
        Check(AllFinite(out) && pk <= 0.9441, msg);
    }
}

// The NaN/Inf guard must recover by itself.
void TestFaultRecovery()
{
    std::printf("NaN injection and recovery\n");
    auto       box   = MakeEngine(kSr);
    const auto noise = MakeWhiteNoise(kSr, 3.f, -20.f, 8);
    bool       injected = false;
    const auto out = Run(*box.engine, noise.audio, Frames(3), Static(WetOnly(0.5f, 0.6f)), kSr, 48,
                         [&](double t, const aether::Engine&) {
                             if(!injected && t > 1.0)
                             {
                                 box.engine->InjectFaultForTest();
                                 injected = true;
                             }
                         });
    const auto& tel   = box.engine->GetTelemetry();
    const double tail = Rms(out.l, Frames(2.5), Frames(3));
    char         msg[128];
    std::snprintf(msg, sizeof msg, "faults %u, recovered %s, finite output, wet back (%.1f dBFS)",
                  tel.faults, tel.recovering ? "no" : "yes", ToDb(tail));
    Check(tel.faults == 1 && !tel.recovering && AllFinite(out) && tail > 1e-3, msg);
}

// DC in the input must not reach the wet output.
void TestDc()
{
    std::printf("DC rejection (input +0.2 DC + noise, wet only)\n");
    for(float d : {0.7f, 0.91f, 1.0f})
    {
        auto       box = MakeEngine(kSr);
        auto       in  = MakeWhiteNoise(kSr, 12.f, -30.f, 4);
        for(auto& v : in.audio.l)
            v += 0.2f;
        in.audio.r = in.audio.l;
        const auto   out = Run(*box.engine, in.audio, Frames(12), Static(WetOnly(0.5f, d)), kSr);
        const double dc  = std::max(std::fabs(Mean(out.l, Frames(9), Frames(12))),
                                    std::fabs(Mean(out.r, Frames(9), Frames(12))));
        char         msg[128];
        std::snprintf(msg, sizeof msg, "decay %.2f: |DC| %.1f dBFS (< -80)", d, ToDb(dc));
        Check(ToDb(dc) < -80.0, msg);
    }
}

// Mono in -> decorrelated stereo tail.
void TestStereo()
{
    std::printf("Stereo width of the tail (mono impulse)\n");
    for(float s : {0.3f, 0.7f, 1.0f})
    {
        auto         box = MakeEngine(kSr);
        const auto   out = Run(*box.engine, MakeImpulse(kSr).audio, Frames(3),
                               Static(WetOnly(s, 0.6f)), kSr);
        const double c   = Correlation(out.l, out.r, Frames(0.15), Frames(2.5));
        char         msg[128];
        std::snprintf(msg, sizeof msg, "size %.1f: L/R correlation %+.3f (|c| < 0.3)", s, c);
        Check(std::fabs(c) < 0.3, msg);
    }
}

// Size jumps on a sustained sine must glide, never click; the same with full
// diffusion and full damping, and for Absorb jumping between its extremes.
void TestSizeClicks()
{
    std::printf("Size sweeps on a 440 Hz sine at -24 dBFS (output stage stays linear)\n");
    const auto sine = MakeSine(kSr, 440.f, 12.f, -24.f);
    // Hand-speed moves: 0.05 <-> 0.95 in 0.4 s, then a 3 Hz wobble. Square
    // jumps (CV) are percussive by design, like the inspiration's ("cymbal-
    // like"): they are only checked for bounds below.
    for(float absorb : {0.f, 0.3f, 1.f})
    {
        auto       box = MakeEngine(kSr);
        const auto out = Run(*box.engine, sine.audio, Frames(12),
                             [absorb](double t, aether::Controls& c) {
                                 c = WetOnly(0.2f, 0.6f, absorb);
                                 if(t < 6.0)
                                 {
                                     const double u  = std::fmod(t, 0.7) / 0.4;
                                     const float  up = static_cast<float>(u < 1.0 ? u : 1.0);
                                     const bool   rising = (static_cast<int>(t / 0.7) % 2) != 0;
                                     c.size = 0.05f + 0.9f * (rising ? up : 1.f - up);
                                 }
                                 else // starts where the ramps end (0.05)
                                     c.size = 0.5f
                                              - 0.45f * static_cast<float>(std::cos(2 * 3.14159 * 3.0 * (t - 6.0)));
                             },
                             kSr);
        const double hf    = std::max(MaxHfBurstDb(out.l, kSr, Frames(0.5), Frames(12)),
                                      MaxHfBurstDb(out.r, kSr, Frames(0.5), Frames(12)));
        const double click = std::max(MaxClickScore(out.l, kSr, Frames(0.5), Frames(12)),
                                      MaxClickScore(out.r, kSr, Frames(0.5), Frames(12)));
        const double pk    = std::max(Peak(out.l), Peak(out.r));
        char         msg[160];
        std::snprintf(msg, sizeof msg,
                      "absorb %.1f: impulsiveness %.1f (< 6.5; a click scores > 10), peak %.2f (< 0.8); "
                      "worst HF burst %.0f dB",
                      absorb, click, pk, hf);
        // The mode pattern decides how busy the glide sounds: 5.2..5.7 with
        // the Hadamard mix, 5.3..6.1 with the zero-diagonal mix (no clicks).
        Check(click < 6.5 && pk < 0.8 && AllFinite(out), msg); // the limiter may just touch
    }
    {
        auto       box = MakeEngine(kSr);
        const auto out = Run(*box.engine, sine.audio, Frames(8),
                             [](double t, aether::Controls& c) {
                                 c      = WetOnly(0.2f, 0.6f, 0.3f);
                                 c.size = (static_cast<int>(t / 0.7) % 2) ? 0.95f : 0.05f;
                             },
                             kSr);
        const double pk = std::max(Peak(out.l), Peak(out.r));
        char         msg[128];
        std::snprintf(msg, sizeof msg, "Size square jumps 0.05 <-> 0.95 (percussive by design): peak %.2f (< 0.9)",
                      pk);
        Check(pk < 0.9 && AllFinite(out), msg);
    }
    {
        auto       box = MakeEngine(kSr);
        const auto out = Run(*box.engine, sine.audio, Frames(12),
                             [](double t, aether::Controls& c) {
                                 c        = WetOnly(0.6f, 0.7f, 0.f);
                                 c.absorb = (static_cast<int>(t / 0.5) % 2) ? 1.f : 0.f;
                             },
                             kSr);
        const double click = std::max(MaxClickScore(out.l, kSr, Frames(0.5), Frames(12)),
                                      MaxClickScore(out.r, kSr, Frames(0.5), Frames(12)));
        char msg[128];
        std::snprintf(msg, sizeof msg, "Absorb jumping 0 <-> 1 every 0.5 s: impulsiveness %.1f (< 6)", click);
        Check(click < 6.0 && AllFinite(out), msg);
    }
    // Sanity check of the detector itself: a 1-sample step must be caught.
    auto stepped = sine.audio.l;
    for(size_t i = Frames(3); i < stepped.size(); i++)
        stepped[i] += 0.05f;
    const double ref = MaxClickScore(stepped, kSr, Frames(0.5), Frames(6));
    char         msg[128];
    std::snprintf(msg, sizeof msg, "detector sees a 0.05 step on the dry sine (score %.0f)", ref);
    Check(ref > 10.0, msg);
}

// Long silence must not slow down (denormals) and must decay to silence.
void TestDenormals()
{
    std::printf("Denormal timing: impulse then 60 s silence\n");
    auto       box = MakeEngine(kSr);
    const auto imp = MakeImpulse(kSr);
    std::vector<double> chunk_ms;
    auto                last = std::chrono::steady_clock::now();
    double              next = 10.0;
    const auto out = Run(*box.engine, imp.audio, Frames(60), Static(WetOnly(0.5f, 0.5f)), kSr, 48,
                         [&](double t, const aether::Engine&) {
                             if(t >= next)
                             {
                                 const auto now = std::chrono::steady_clock::now();
                                 chunk_ms.push_back(
                                     std::chrono::duration<double, std::milli>(now - last).count());
                                 last = now;
                                 next += 10.0;
                             }
                         });
    double lo = 1e9, hi = 0;
    for(size_t i = 1; i < chunk_ms.size(); i++) // skip the first chunk (cache warm-up)
    {
        lo = std::min(lo, chunk_ms[i]);
        hi = std::max(hi, chunk_ms[i]);
    }
    const double tail = std::max(Peak(out.l, Frames(55)), Peak(out.r, Frames(55)));
    char         msg[160];
    std::snprintf(msg, sizeof msg, "10 s chunks %.0f..%.0f ms (ratio < 2), tail peak %.1e", lo, hi, tail);
    Check(hi < 2.0 * lo && tail < 1e-6, msg);
}

// Wet level vs. dry level for the presets (report + loose check).
void TestLevels()
{
    std::printf("Wet/dry balance: steady noise at -18 dBFS RMS, wet only\n");
    const auto noise = MakeWhiteNoise(kSr, 8.f, -18.f, 21);
    double     lo = 1e9, hi = -1e9;
    for(const auto& p : AllPresets())
    {
        if(p.c.decay > aether::params::kPlateauStart)
            continue; // hold/bloom accumulate by design
        auto c = p.c;
        c.mix  = 1.f;
        auto         box = MakeEngine(kSr);
        const auto   out = Run(*box.engine, noise.audio, Frames(8), Static(c), kSr);
        const double wet = 0.5 * (Rms(out.l, Frames(5), Frames(8)) + Rms(out.r, Frames(5), Frames(8)));
        const double rel = ToDb(wet) + 18.0;
        lo               = std::min(lo, rel);
        hi               = std::max(hi, rel);
        std::printf("  %-13s wet %+5.1f dB re. dry\n", p.name.c_str(), rel);
    }
    char msg[128];
    std::snprintf(msg, sizeof msg, "all presets within -8..+6 dB of dry (%.1f..%.1f)", lo, hi);
    Check(lo > -8.0 && hi < 6.0, msg);
}

// Hermite vs. 6-point Lagrange: per-band T60 and run time.
void TestInterpolation()
{
    std::printf("Interpolation comparison (Decay 0.78): T60 per octave, run time\n");
    std::printf("  size  interp      1k      4k      8k     12k     16k    time\n");
    for(float s : {0.2f, 0.5f, 0.8f})
    {
        for(int mode = 0; mode < 2; mode++)
        {
            auto box = MakeEngine(kSr);
            box.engine->SetInterpolation(mode ? aether::Fdn::Interp::kLagrange6
                                              : aether::Fdn::Interp::kHermite);
            const float len     = aether::params::SizeToMeanLength(s, kSr);
            const float nominal = aether::params::NominalT60(0.78f, len, kSr);
            const auto  t0      = std::chrono::steady_clock::now();
            const auto  out = Run(*box.engine, MakeImpulse(kSr).audio, Frames(0.3 + 1.1 * nominal),
                                  Static(WetOnly(s, 0.78f)), kSr);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::printf("  %.1f   %-9s", s, mode ? "lagrange6" : "hermite");
            for(double hz : {1000.0, 4000.0, 8000.0, 12000.0, 16000.0})
                std::printf(" %6.2f", BandT60(out, kSr, Frames(0.05), hz));
            std::printf("  %5.0f ms/%.0f s\n", ms, 0.3 + 1.1 * nominal);
        }
    }
}

// T60 at `hz` predicted from the uniform loop gain and the line lowpass: both
// act once per pass of the mean length (see fdn.h).
double LowpassT60(float size, float decay, float absorb, double hz)
{
    namespace pm      = aether::params;
    const double l_eff = pm::SizeToMeanLength(size, kSr);
    const double pole  = pm::DampPole(pm::Damping(absorb), kSr);
    const double per_pass = LoopDb(size, decay) * l_eff
                            + 20.0 * std::log10(pm::DampGainAt(static_cast<float>(pole),
                                                               static_cast<float>(hz), kSr));
    return per_pass >= 0.0 ? INFINITY : 60.0 / (-per_pass / l_eff * kSr);
}

// Absorb: T60 per band against the damping shelf's design response.
void TestAbsorbT60()
{
    std::printf("Absorb: T60 per octave (impulse, wet only, Decay 0.6)\n");
    std::printf("  design = uniform loop gain + first-order line lowpass\n");
    std::printf("  measured (design) in s\n");
    std::printf("  size absorb      250 Hz          1 kHz          4 kHz          8 kHz\n");
    bool ok_lo = true, ok_hi = true, ok_mono = true, ok_ratio = true, ok_short = true;
    for(float s : {0.5f, 0.8f})
    {
        double prev4k = 1e9, undamped250 = 0.0;
        for(float a : {0.f, 0.3f, 0.65f, 1.f})
        {
            const double lo    = aether::params::T60FromDbPerSample(LoopDb(s, 0.6f), kSr);
            auto         box   = MakeEngine(kSr);
            const auto   out   = Run(*box.engine, MakeImpulse(kSr).audio, Frames(0.3 + 1.1 * lo),
                                     Static(WetOnly(s, 0.6f, a)), kSr);
            const double t250  = BandT60(out, kSr, Frames(0.05), 250.0);
            const double t1k   = BandT60(out, kSr, Frames(0.05), 1000.0);
            const double t4k   = BandT60(out, kSr, Frames(0.05), 4000.0);
            const double t8k   = BandT60(out, kSr, Frames(0.05), 8000.0);
            const double e250 = LowpassT60(s, 0.6f, a, 250.0), e1k = LowpassT60(s, 0.6f, a, 1000.0);
            const double e4k = LowpassT60(s, 0.6f, a, 4000.0), e8k = LowpassT60(s, 0.6f, a, 8000.0);
            std::printf("  %.1f  %.2f   %5.2f (%5.2f)  %5.2f (%5.2f)  %5.2f (%5.2f)  %5.2f (%5.2f)\n", s, a,
                        t250, e250, t1k, e1k, t4k, e4k, t8k, e8k);
            // Full diffusion lengthens the loops at low frequencies (the
            // +g allpasses delay lows by up to (1+g)/(1-g) times their
            // length), so 250 Hz may ring up to 20 % longer.
            ok_lo = ok_lo && t250 > 0.95 * e250 && t250 < 1.2 * e250;
            if(a >= 0.65f)
            {
                // Interpolation adds a little HF loss; in large rooms a short
                // HF decay spans only 2-3 loop passes (plus the gently damped
                // early reflections), so the regression reads it longer.
                ok_hi   = ok_hi && t8k > 0.6 * e8k && t8k < 1.5 * e8k;
                ok_mono = ok_mono && t4k < 0.8 * prev4k;
            }
            if(a == 0.f)
                undamped250 = t250;
            if(a >= 1.f)
            {
                ok_ratio = ok_ratio && t8k < 0.15 * t250;
                ok_short = ok_short && t250 > 0.5 * undamped250 && t250 < 0.9 * undamped250;
            }
            prev4k = t4k;
        }
    }
    Check(ok_lo, "250 Hz T60 within -5..+20 % of the design response");
    Check(ok_hi, "8 kHz T60 within 0.6..1.5 x design response (Absorb >= 0.65)");
    Check(ok_short, "full Absorb shortens the 250 Hz T60 by 10..50 %");
    Check(ok_mono, "4 kHz T60 falls by > 20 % per step from Absorb 0.3 to 0.65 to 1");
    Check(ok_ratio, "full Absorb: 8 kHz T60 < 15 % of 250 Hz T60");
}

// Held drones darken with Absorb, but keep their body.
void TestAbsorbHold()
{
    std::printf("Hold (Decay 0.91) with Absorb: level change over 10 s per octave\n");
    for(float a : {0.65f, 1.f})
    {
        auto       box   = MakeEngine(kSr);
        const auto burst = MakeWhiteNoise(kSr, 0.3f, -20.f, 11);
        const auto out   = Run(*box.engine, burst.audio, Frames(13), Static(WetOnly(0.5f, 0.91f, a)), kSr);
        auto change = [&](double hz) {
            const auto   b  = BandPass(out, kSr, hz);
            const double e1 = Rms(b.l, Frames(2), Frames(3)) + Rms(b.r, Frames(2), Frames(3));
            const double e2 = Rms(b.l, Frames(12), Frames(13)) + Rms(b.r, Frames(12), Frames(13));
            return ToDb(e2 / e1);
        };
        const double d125 = change(125.0), d1k = change(1000.0), d4k = change(4000.0);
        char         msg[160];
        // Like the inspiration the line lowpass also works on hold: a held
        // tail darkens, and at full Absorb even the lows fade slowly (the
        // highs are gone before the measurement starts, so the check uses
        // 1 kHz there).
        const double lo_min = a < 1.f ? -12.0 : -20.0;
        const double hi     = a < 1.f ? d4k : d1k;
        std::snprintf(msg, sizeof msg,
                      "absorb %.2f: 125 Hz %+.1f dB (> %.0f), 1 kHz %+.1f dB, 4 kHz %+.1f dB (%s < -20, below 125 Hz)",
                      a, d125, lo_min, d1k, d4k, a < 1.f ? "4 kHz" : "1 kHz");
        Check(d125 > lo_min && hi < -20.0 && hi < d125 && AllFinite(out), msg);
    }
}

// Diffusion: the tail becomes noise-like (dense) much sooner.
void TestDiffusion()
{
    std::printf("Diffusion: mixing time (echo density reaches 0.9 of Gaussian, 20 ms window)\n");
    bool ok = true;
    // Up to size 0.8 (mean loop ~85 ms): in larger rooms the diffuser stages
    // themselves are tens of ms long and the mixing time is set by the first
    // loop returns, not by diffusion.
    for(float s : {0.3f, 0.6f, 0.8f})
    {
        double t[2];
        int    k = 0;
        for(float a : {0.f, 0.3f})
        {
            auto       box = MakeEngine(kSr);
            const auto out = Run(*box.engine, MakeImpulse(kSr).audio, Frames(3),
                                 Static(WetOnly(s, 0.7f, a)), kSr);
            t[k++]         = MixingTime(out.l, kSr);
        }
        const float  len   = aether::params::SizeToMeanLength(s, kSr) / kSr * 1000.f;
        std::printf("  size %.1f (mean loop %.0f ms): absorb 0 -> %.0f ms, absorb 0.3 -> %.0f ms\n", s, len,
                    1000.0 * t[0], 1000.0 * t[1]);
        // 25 %: the oversampler's phase dispersion already makes the plain
        // network a little denser at small sizes (30 -> 28 ms at size 0.3).
        ok = ok && t[1] > 0.0 && (t[0] < 0.0 || t[1] < 0.75 * t[0]);
    }
    Check(ok, "full diffusion reaches density at least 25 % sooner");
}

// No narrow band may ring much longer than its neighbours (metallic), and
// diffusion must not make that worse than the plain network.
void TestRinging()
{
    std::printf("Metallic ringing: bin T60 vs. 1/3-octave median (impulse, Decay 0.7)\n");
    bool ok = true;
    for(float s : {0.3f, 0.6f, 0.9f})
    {
        RingingStats r[3];
        int          k = 0;
        for(float a : {0.f, 0.3f, 0.6f})
        {
            auto       box = MakeEngine(kSr);
            const auto out = Run(*box.engine, MakeImpulse(kSr).audio, Frames(6),
                                 Static(WetOnly(s, 0.7f, a)), kSr);
            r[k++]         = Ringing(out.l, kSr);
        }
        std::printf("  size %.1f: p99 %.2f / %.2f / %.2f (absorb 0 / 0.3 / 0.6), bins > 1.3x %.1f / %.1f / %.1f %%\n",
                    s, r[0].p99, r[1].p99, r[2].p99, 100 * r[0].share_over_1_3,
                    100 * r[1].share_over_1_3, 100 * r[2].share_over_1_3);
        // Four lines (like the inspiration) ring more in small rooms than
        // eight; whole-sample snapping, gains scaled per line and allpasses
        // up to 0.6 bring it back to the former eight-line values.
        ok = ok && r[1].p99 < 1.6 && r[1].share_over_1_3 < 0.08;
    }
    Check(ok, "full diffusion: p99 < 1.6, < 8 % of bins > 1.3x");

    // On hold every loop must be equally lossless (fdn.cpp, whole-sample
    // snapping): otherwise the treble collapses into a few standing tones
    // within seconds (peakiness +16 dB, 6 kHz band -9 dB in 10 s before).
    bool hold_ok = true;
    for(float s : {0.6f, 0.85f})
    {
        auto       box = MakeEngine(kSr);
        const auto out = Run(*box.engine, MakeWhiteNoise(kSr, 0.3f, -20.f, 7).audio, Frames(13),
                             Static(WetOnly(s, 0.91f, 0.3f)), kSr);
        const double p1 = TailPeakinessDb(out.l, kSr, Frames(1), Frames(3), 2000.0, 16000.0);
        const double p2 = TailPeakinessDb(out.l, kSr, Frames(11), Frames(13), 2000.0, 16000.0);
        const auto   b6 = BandPass(out, kSr, 6000.0);
        const double ch = ToDb(Rms(b6.l, Frames(11), Frames(13)) / Rms(b6.l, Frames(1), Frames(3)));
        std::printf("  hold size %.2f: treble peakiness 1-3 s %.1f dB, 11-13 s %.1f dB, 6 kHz %+.1f dB\n", s, p1,
                    p2, ch);
        hold_ok = hold_ok && p2 < p1 + 2.0 && std::fabs(ch) < 2.0;
    }
    Check(hold_ok, "hold: treble stays as even as at the start (+2 dB), 6 kHz band within 2 dB over 10 s");

    // Single modes standing out of the late tail (feedback round 4): with the
    // Hadamard mix every line fed half of itself back, four strong combs whose
    // low modes rang out by up to 16 dB above their neighbours in small and
    // medium rooms. Without self-feedback (fdn.cpp) they stay below ~13 dB.
    std::printf("  loudest mode vs. its neighbours (impulse, Decay 0.6, late tail):\n");
    double worst = 0.0, sum = 0.0;
    int    count = 0;
    for(float s : {0.2f, 0.35f, 0.5f})
    {
        std::printf("   size %.2f:", s);
        for(float a : {0.f, 0.15f, 0.3f})
        {
            auto       box = MakeEngine(kSr);
            const auto out = Run(*box.engine, MakeImpulse(kSr).audio, Frames(2.6), Static(WetOnly(s, 0.6f, a)), kSr);
            const double ref = Rms(out.l, Frames(0.15), Frames(0.25));
            size_t       end = Frames(0.6);
            while(end < Frames(2.4) && Rms(out.l, end, end + Frames(0.1)) > ref * 0.01)
                end += Frames(0.1);
            end = std::max(end, Frames(0.5) + 20000);
            double     at  = 0.0;
            const double p = ModeProminenceDb(out, kSr, Frames(0.5), end, &at);
            std::printf("  absorb %.2f %4.1f dB @ %5.0f Hz", a, p, at);
            worst = std::max(worst, p);
            sum += p;
            count++;
        }
        std::printf("\n");
    }
    char msg[160];
    std::snprintf(msg, sizeof msg, "no single mode stands out: worst %.1f dB (< 14), mean %.1f dB (< 11)", worst,
                  sum / count);
    Check(worst < 14.0 && sum / count < 11.0, msg);
}

// Pre-Delay: the wet onset follows the curve, the dry path is never delayed,
// and jumps/sweeps bend pitch instead of clicking.
void TestPreDelay()
{
    std::printf("Pre-Delay: wet onset (size 0, full diffusion), dry path, jumps\n");
    bool ok = true;
    for(float p : {0.f, 0.25f, 0.5f, 0.75f, 1.f})
    {
        aether::Controls c = WetOnly(0.f, 0.5f, 0.3f);
        c.predelay         = p;
        auto         box   = MakeEngine(kSr);
        const auto   out   = Run(*box.engine, MakeImpulse(kSr).audio, Frames(1.0), Static(c), kSr);
        const double pk    = std::max(Peak(out.l), Peak(out.r));
        size_t       onset = 0;
        while(onset < out.l.size() && std::fabs(out.l[onset]) < 1e-3 * pk && std::fabs(out.r[onset]) < 1e-3 * pk)
            onset++;
        const double ms   = 1000.0 * static_cast<double>(onset) / kSr - 50.0; // impulse at 50 ms
        const double want = aether::params::PreDelaySamples(p, kSr) * 1000.0 / kSr;
        std::printf("  predelay %.2f: onset %6.1f ms (curve %6.1f ms)\n", p, ms, want);
        ok = ok && std::fabs(ms - want) < 0.5;
    }
    Check(ok, "wet onset within 0.5 ms of 7 ms * (500/7)^knob");

    {
        aether::Controls c = WetOnly(0.5f, 0.6f, 0.3f);
        c.mix              = 0.f;
        c.predelay         = 1.f;
        auto       box     = MakeEngine(kSr);
        const auto in      = MakeWhiteNoise(kSr, 1.f, -20.f, 3);
        const auto out     = Run(*box.engine, in.audio, Frames(1.0), Static(c), kSr);
        double     err     = 0.0;
        for(size_t i = 0; i < Frames(1.0); i++)
            err = std::max(err, static_cast<double>(std::fabs(out.l[i] - in.audio.l[i])));
        char msg[96];
        std::snprintf(msg, sizeof msg, "Mix 0 with Pre-Delay 500 ms: output = input (max error %.1e)", err);
        Check(err < 1e-6, msg);
    }

    const auto sine = MakeSine(kSr, 440.f, 12.f, -24.f);
    auto       box  = MakeEngine(kSr);
    const auto out  = Run(*box.engine, sine.audio, Frames(12),
                          [](double t, aether::Controls& c) {
                              c = WetOnly(0.5f, 0.6f, 0.3f);
                              if(t < 6.0)
                                  c.predelay = (static_cast<int>(t / 0.7) % 2) ? 1.f : 0.f;
                              else
                                  c.predelay = 0.5f + 0.5f * static_cast<float>(std::sin(2 * 3.14159 * 2.0 * t));
                          },
                          kSr);
    const double click = std::max(MaxClickScore(out.l, kSr, Frames(0.5), Frames(12)),
                                  MaxClickScore(out.r, kSr, Frames(0.5), Frames(12)));
    char msg[128];
    std::snprintf(msg, sizeof msg, "Pre-Delay jumps 7 <-> 500 ms and 2 Hz sweep: impulsiveness %.1f (< 6)", click);
    Check(click < 6.0 && AllFinite(out), msg);

    {
        // The switch steps: 10 / 50 / 250 ms.
        bool steps_ok = true;
        for(int pos = 0; pos < 3; pos++)
        {
            aether::Controls c = WetOnly(0.f, 0.5f, 0.3f);
            c.predelay         = aether::params::PreDelayFromSwitch(pos);
            auto         b     = MakeEngine(kSr);
            const auto   o     = Run(*b.engine, MakeImpulse(kSr).audio, Frames(1.0), Static(c), kSr);
            const double pk    = std::max(Peak(o.l), Peak(o.r));
            size_t       onset = 0;
            while(onset < o.l.size() && std::fabs(o.l[onset]) < 1e-3 * pk && std::fabs(o.r[onset]) < 1e-3 * pk)
                onset++;
            const double ms = 1000.0 * static_cast<double>(onset) / kSr - 50.0;
            std::printf("  switch position %d: onset %6.1f ms (step %6.1f ms)\n", pos, ms,
                        static_cast<double>(aether::params::kPreDelayStepMs[pos]));
            steps_ok = steps_ok && std::fabs(ms - aether::params::kPreDelayStepMs[pos]) < 0.5;
        }
        Check(steps_ok, "switch steps: wet onset within 0.5 ms of 10 / 50 / 250 ms");
    }
    {
        // Flipping the switch crossfades: no tape swoosh (the pitch of a sine
        // stays put; a glide would smear it far off), no click.
        const auto tone  = MakeSine(kSr, 440.f, 6.f, -24.f);
        double     other[2];
        double     clk = 0.0;
        for(int flip = 0; flip < 2; flip++)
        {
            auto       b = MakeEngine(kSr);
            const auto o = Run(*b.engine, tone.audio, Frames(6),
                               [flip](double t, aether::Controls& c) {
                                   c                 = WetOnly(0.f, 0.f, 0.f);
                                   const int seq[4]  = {0, 1, 2, 1};
                                   c.predelay        = aether::params::PreDelayFromSwitch(
                                       flip ? seq[static_cast<int>(t / 0.3) % 4] : 1);
                               },
                               kSr);
            other[flip] = AnalyzeTone(o.l, kSr, Frames(1.5), 440.0, 60.0).other_db;
            if(flip)
                clk = std::max(MaxClickScore(o.l, kSr, Frames(0.5), Frames(6)),
                               MaxClickScore(o.r, kSr, Frames(0.5), Frames(6)));
        }
        char m2[160];
        std::snprintf(m2, sizeof m2,
                      "switch flips every 0.3 s on a sine: off-pitch energy %.1f dB (static %.1f, < -30), impulsiveness %.1f (< 6)",
                      other[1], other[0], clk);
        Check(other[1] < -30.0 && clk < 6.0, m2);
    }
}

// Tilt: exact bypass at the centre, strong opposite shelves at the ends
// (bass +-12 dB, treble +-24 dB, no loudness compensation), no zipper noise
// on jumps.
void TestTilt()
{
    std::printf("Tilt: wet band levels re. centre (pink noise, size 0.6, decay 0.5, absorb 0.3)\n");
    auto noise = MakeWhiteNoise(kSr, 6.f, -30.f, 17);
    {
        // Pink (-3 dB/octave, Kellet's economy filter) like a music spectrum.
        float b0 = 0, b1 = 0, b2 = 0;
        for(auto& v : noise.audio.l)
        {
            b0 = 0.99765f * b0 + v * 0.0990460f;
            b1 = 0.96300f * b1 + v * 0.2965164f;
            b2 = 0.57000f * b2 + v * 1.0526913f;
            v  = 0.25f * (b0 + b1 + b2 + v * 0.1848f);
        }
        noise.audio.r = noise.audio.l;
    }
    auto       run   = [&](float tilt) {
        aether::Controls c = WetOnly(0.6f, 0.5f, 0.3f);
        c.tilt             = tilt;
        auto box           = MakeEngine(kSr);
        return Run(*box.engine, noise.audio, Frames(6), Static(c), kSr);
    };
    const auto centre = run(0.5f);
    const auto dead   = run(0.51f);
    bool       same   = true;
    for(size_t i = 0; i < centre.l.size(); i++)
        same = same && centre.l[i] == dead.l[i] && centre.r[i] == dead.r[i];
    Check(same, "centre dead zone (0.5 vs 0.51) is an exact bypass");

    auto band = [&](const StereoBuffer& b, double hz) {
        const auto f = BandPass(b, kSr, hz);
        return ToDb(Rms(f.l, Frames(2), Frames(6)) + Rms(f.r, Frames(2), Frames(6)));
    };
    auto broad = [&](const StereoBuffer& b) {
        return ToDb(Rms(b.l, Frames(2), Frames(6)) + Rms(b.r, Frames(2), Frames(6)));
    };
    const double c100 = band(centre, 100), c1k = band(centre, 1000), c10k = band(centre, 10000);
    const double cbb  = broad(centre);
    bool         ok   = true;
    for(float t : {0.f, 0.25f, 0.75f, 1.f})
    {
        const auto   o   = run(t);
        const double d100 = band(o, 100) - c100, d1k = band(o, 1000) - c1k, d10k = band(o, 10000) - c10k;
        const double dbb  = broad(o) - cbb;
        std::printf("  tilt %.2f: 100 Hz %+5.1f, 1 kHz %+5.1f, 10 kHz %+5.1f, broadband %+4.1f dB\n", t, d100,
                    d1k, d10k, dbb);
        if(t == 1.f)
            ok = ok && d10k > 20.0 && d100 < -9.0 && d100 > -13.0;
        if(t == 0.f)
            ok = ok && d10k < -20.0 && d100 > 9.0 && d100 < 13.0;
    }
    Check(ok, "ends: 10 kHz beyond +-20 dB, 100 Hz +-9..13 dB (opposite)");

    const auto sine = MakeSine(kSr, 440.f, 8.f, -24.f);
    auto       box  = MakeEngine(kSr);
    const auto out  = Run(*box.engine, sine.audio, Frames(8),
                          [](double t, aether::Controls& c) {
                              c      = WetOnly(0.4f, 0.6f, 0.3f);
                              c.tilt = (static_cast<int>(t / 0.5) % 2) ? 1.f : 0.f;
                          },
                          kSr);
    const double click = std::max(MaxClickScore(out.l, kSr, Frames(0.5), Frames(8)),
                                  MaxClickScore(out.r, kSr, Frames(0.5), Frames(8)));
    char msg[96];
    std::snprintf(msg, sizeof msg, "Tilt jumping 0 <-> 1 every 0.5 s: impulsiveness %.1f (< 6)", click);
    Check(click < 6.0 && AllFinite(out), msg);
}

// Output limiter: clean below the threshold, linked, low distortion when it
// works, never above the ceiling.
void TestLimiter()
{
    {
        // Wet leveller: drones and tails fed again and again are held near
        // -20 dBFS RMS; ordinary tails are not touched.
        std::printf("Wet leveller: repeated chord (every 4 s)\n");
        const auto chord = MakeChordStab(kSr).audio;
        StereoBuffer in;
        in.Resize(Frames(16));
        for(int k = 0; k < 4; k++)
            for(size_t i = 0; i < chord.Frames(); i++)
            {
                in.l[Frames(4.0 * k) + i] += chord.l[i];
                in.r[Frames(4.0 * k) + i] += chord.r[i];
            }
        auto level = [&](float size, float decay, bool on) {
            auto box = MakeEngine(kSr);
            box.engine->SetLeveler(on);
            const auto   out = Run(*box.engine, in, Frames(16), Static(WetOnly(size, decay)), kSr);
            const double l = Rms(out.l, Frames(12), Frames(16)), r = Rms(out.r, Frames(12), Frames(16));
            return ToDb(std::sqrt(0.5 * (l * l + r * r)));
        };
        const double hall_on = level(0.8f, 0.7f, true), hall_off = level(0.8f, 0.7f, false);
        const double bloom_on = level(0.85f, 1.f, true), bloom_off = level(0.85f, 1.f, false);
        char msg[192];
        std::snprintf(msg, sizeof msg,
                      "hall %.1f dBFS (%+.2f dB by the leveller, |.| < 0.3); bloom %.1f -> %.1f dBFS (< -16)",
                      hall_on, hall_on - hall_off, bloom_off, bloom_on);
        Check(std::fabs(hall_on - hall_off) < 0.3 && bloom_on < -16.0 && bloom_on < bloom_off - 3.0, msg);
    }
    std::printf("Output limiter (dry path, Mix 0)\n");
    auto run = [&](float amp_l, float amp_r) {
        StereoBuffer in;
        in.Resize(Frames(2));
        for(size_t i = 0; i < in.Frames(); i++)
        {
            const float s = static_cast<float>(std::sin(2 * 3.14159265358979 * 1000.0 * i / kSr));
            in.l[i]       = amp_l * s;
            in.r[i]       = amp_r * s;
        }
        aether::Controls c;
        c.mix    = 0.f;
        auto box = MakeEngine(kSr);
        return Run(*box.engine, in, Frames(2), Static(c), kSr);
    };
    {
        const auto   o  = run(0.5f, 0.5f);
        const double pk = Peak(o.l, Frames(1), Frames(2));
        char         msg[96];
        std::snprintf(msg, sizeof msg, "-6 dBFS passes untouched (peak %.4f)", pk);
        Check(std::fabs(pk - 0.5) < 1e-4, msg);
    }
    {
        const auto o  = run(1.f, 0.1f);
        const double pk = std::max(Peak(o.l), Peak(o.r));
        // Harmonic distortion of the steady part: energy at 2..9 kHz harmonics
        // vs. the fundamental, by correlation with sines.
        auto amp = [&](double hz) {
            double sc = 0, ss = 0;
            for(size_t i = Frames(1); i < Frames(2); i++)
            {
                const double ph = 2 * 3.14159265358979 * hz * i / kSr;
                sc += o.l[i] * std::cos(ph);
                ss += o.l[i] * std::sin(ph);
            }
            return std::sqrt(sc * sc + ss * ss);
        };
        double h = 0;
        for(int k = 2; k <= 9; k++)
            h += amp(1000.0 * k) * amp(1000.0 * k);
        const double thd   = ToDb(std::sqrt(h) / amp(1000.0));
        const double ratio = ToDb(Rms(o.r, Frames(1), Frames(2)) / Rms(o.l, Frames(1), Frames(2)));
        char         msg[160];
        std::snprintf(msg, sizeof msg,
                      "0 dBFS sine: peak %.3f (<= 0.944), THD %.0f dB (< -40), L/R ratio %.2f dB (linked: -20)",
                      pk, thd, ratio);
        Check(pk <= 0.9441 && thd < -40.0 && std::fabs(ratio + 20.0) < 0.1, msg);
    }
}

// The manual's example settings must land in their T60 ranges (500 Hz).
void TestPresets()
{
    std::printf("Preset T60 at 500 Hz vs. target range (+-10 %% tolerance)\n");
    bool ok = true;
    for(const auto& p : AllPresets())
    {
        if(p.t60_max <= 0.f)
            continue;
        auto c = p.c;
        c.mix  = 1.f;
        const double nom = aether::params::T60FromDbPerSample(LoopDb(c.size, c.decay), kSr);
        auto         box = MakeEngine(kSr);
        const auto   out = Run(*box.engine, MakeImpulse(kSr).audio, Frames(0.3 + 1.2 * nom), Static(c), kSr);
        const double t   = BandT60(out, kSr, Frames(0.01), 500.0);
        const bool   in  = t > 0.9 * p.t60_min && t < 1.1 * p.t60_max;
        ok               = ok && in;
        std::printf("  %-13s %6.2f s   (nominal %.2f, target %.1f-%.1f s)%s\n", p.name.c_str(), t, nom,
                    p.t60_min, p.t60_max, in ? "" : "  <-- out of range");
    }
    Check(ok, "all presets with a target are within range");
}


// ------------------------------------------------------------------------
// Modulation (Depth / Speed).
aether::Controls Modded(float size, float decay, float absorb, float depth, float speed)
{
    auto c  = WetOnly(size, decay, absorb);
    c.depth = depth;
    c.speed = speed;
    return c;
}

// Runs a modulator and records, for a line delay of `delay` samples, the
// largest read-position step per sample (pitch deviation of a sine; must be
// ~0 for grains) and the largest excursion.
struct ModRun
{
    double max_step   = 0.0; // samples per sample (sine: excursion change)
    double max_abs    = 0.0; // largest |offset| as share of the delay
    double grain_jump = 0.0; // largest change of a grain's delay while audible
    double weight_err = 0.0; // largest |sum of weights - 1|
    double grains_per_s = 0.0; // new grains per second and line
    int    off_blocks   = 0;
};

ModRun RunModulator(aether::Modulator& m, double seconds, size_t block, float delay,
                    const std::function<void(double, aether::ModTargets&)>& targets)
{
    constexpr int L = aether::Modulator::kLines;
    constexpr int K = aether::kGrainLayers;
    ModRun        r;
    std::vector<aether::ModFrame> buf(block);
    aether::ModFrame last{};
    bool             have = false;
    long             starts = 0;
    const size_t     total  = Frames(seconds);
    aether::ModTargets t;
    for(size_t pos = 0; pos < total; pos += block)
    {
        targets(static_cast<double>(pos) / kSr, t);
        t.max_delay = delay;
        const auto mode = m.Process(block, t, buf.data());
        if(mode == aether::ModMode::kOff)
            r.off_blocks++;
        for(size_t s = 0; s < block; s++)
        {
            aether::ModFrame& f = buf[s];
            if(mode != aether::ModMode::kGrains)
            {
                for(int i = 0; i < L; i++)
                {
                    const float o = mode == aether::ModMode::kOff ? 0.f : f.off[i][0];
                    for(int k = 0; k < K; k++)
                    {
                        f.off[i][k] = o;
                        f.w[i][k]   = k == 0 ? 1.f : 0.f;
                    }
                }
            }
            for(int i = 0; i < L; i++)
            {
                double wsum = 0.0, pos_now = 0.0, pos_last = 0.0;
                for(int k = 0; k < K; k++)
                {
                    wsum += f.w[i][k];
                    pos_now += f.w[i][k] * f.off[i][k];
                    pos_last += last.w[i][k] * last.off[i][k];
                    r.max_abs = std::max(r.max_abs, static_cast<double>(std::fabs(f.off[i][k])));
                    if(have && mode == aether::ModMode::kGrains)
                    {
                        const double jump = std::fabs(f.off[i][k] - last.off[i][k]) * delay;
                        if(jump > 1e-3)
                        {
                            if(f.w[i][k] > 1e-3f && last.w[i][k] > 1e-3f)
                                r.grain_jump = std::max(r.grain_jump, jump);
                            starts++;
                        }
                    }
                }
                r.weight_err = std::max(r.weight_err, std::fabs(wsum - 1.0));
                if(have && mode != aether::ModMode::kGrains)
                    r.max_step = std::max(r.max_step, std::fabs(pos_now - pos_last) * delay);
            }
            last = f;
            have = true;
        }
    }
    r.grains_per_s = static_cast<double>(starts) / (L * seconds);
    return r;
}

void TestModulation()
{
    namespace pm = aether::params;
    std::printf("Modulator: depth as a share of the line delay (1000 samples)\n");
    constexpr float kDelay = 1000.f;
    bool ok = true;
    const float  kSpeeds[4]     = {kSpeedSlow, kSpeedMed, kSpeedFast, 1.f};
    const char*  kSpeedNames[4] = {"slow", "medium", "fast", "max"};
    for(float amount : {0.25f, 0.5f, 1.f})
    {
        for(int sp = 0; sp < 4; sp++)
        {
            aether::Modulator m;
            m.Init(kSr);
            const float frac = pm::ModFraction(amount);
            const float hz   = pm::ModRateHz(kSpeeds[sp]);
            const auto  res  = RunModulator(m, 4.0, 48, kDelay, [&](double, aether::ModTargets& t) {
                t.cyclic  = frac;
                t.rate_hz = hz;
            });
            // A sine of amplitude A = frac D / 2 at f moves at most 2 pi f A / fs
            // samples per sample (+5 % detune); A is capped so that the base
            // rate moves at most kModMaxPitch.
            const double cap  = aether::kModMaxPitch * kSr / (kTwoPiD * hz * kDelay);
            const double amp  = std::min(0.5 * frac, cap);
            const double step = kTwoPiD * hz * 1.053 * amp * kDelay / kSr;
            const bool   in   = res.max_abs <= amp * 1.001 && res.max_abs >= 0.98 * amp
                             && res.max_step <= step * 1.01 + 1e-6;
            ok                = ok && in;
            if(sp == 1 || amount == 1.f)
                std::printf("  sine   amount %.2f (%5.1f %% of the delay) %-6s %5.1f Hz: excursion +-%.1f samples, "
                            "pitch up to %+.1f %%%s\n",
                            amount, 100.0 * frac, kSpeedNames[sp], hz, res.max_abs * kDelay, 100.0 * res.max_step,
                            in ? "" : "  <--");
        }
    }
    Check(ok, "sine: excursion = half the depth share of the delay (pitch <= 15 %); speed as expected for the rate");

    {
        bool ok_g = true;
        for(float amount : {0.5f, 1.f})
        {
            for(int sp = 0; sp < 4; sp++)
            {
                aether::Modulator m;
                m.Init(kSr);
                const float frac = pm::ModFraction(amount);
                const float hz   = pm::ModRateHz(kSpeeds[sp]);
                const double secs = std::max(4.0, 40.0 / hz);
                const auto  res  = RunModulator(m, secs, 48, kDelay, [&](double, aether::ModTargets& t) {
                    t.grain   = frac;
                    t.rate_hz = hz;
                });
                const bool in = res.grain_jump < 1e-3 && res.weight_err < 1e-4
                                && res.max_abs <= 0.5 * frac * 1.001 && res.max_abs > 0.4 * frac
                                && res.grains_per_s > 0.9 * hz && res.grains_per_s < 1.1 * hz;
                ok_g = ok_g && in;
                std::printf("  grains amount %.2f (spread %5.1f %%) %-6s %5.1f Hz: %.1f grains/s per line, "
                            "largest delay +-%.1f samples, jump while audible %.4f%s\n",
                            amount, 100.0 * frac, kSpeedNames[sp], hz, res.grains_per_s, res.max_abs * kDelay,
                            res.grain_jump, in ? "" : "  <--");
            }
        }
        Check(ok_g, "grains: weights sum to 1, a grain keeps its delay while audible (no Doppler), "
                    "rate = Speed, spread = depth");
    }
    {
        // Depth jumping between the extremes (sine <-> grains) at slow speed:
        // the depth glides, the read heads never jerk.
        aether::Modulator m;
        m.Init(kSr);
        double worst = 0.0;
        std::vector<aether::ModFrame> buf(32), prev(1);
        bool have = false;
        for(size_t pos = 0; pos < Frames(8); pos += 32)
        {
            const double t  = static_cast<double>(pos) / kSr;
            const bool   on = (static_cast<int>(t / 0.7) % 2) != 0;
            aether::ModTargets mt;
            mt.rate_hz   = pm::ModRateHz(kSpeedSlow);
            mt.cyclic    = on ? 0.f : 1.f;
            mt.grain     = on ? 1.f : 0.f;
            mt.max_delay = kDelay;
            const auto mode = m.Process(32, mt, buf.data());
            for(size_t s = 0; s < 32; s++)
            {
                auto& f = buf[s];
                if(mode == aether::ModMode::kSingle)
                    for(int i = 0; i < aether::Modulator::kLines; i++)
                        for(int k = 0; k < aether::kGrainLayers; k++)
                        {
                            f.off[i][k] = f.off[i][0];
                            f.w[i][k]   = k == 0 ? 1.f : 0.f;
                        }
                // Largest move of any audible read head (weight > 1e-3).
                if(have)
                    for(int i = 0; i < aether::Modulator::kLines; i++)
                        for(int k = 0; k < aether::kGrainLayers; k++)
                            if(f.w[i][k] > 1e-3f && prev[0].w[i][k] > 1e-3f)
                                worst = std::max(worst, static_cast<double>(std::fabs(f.off[i][k] - prev[0].off[i][k])) * kDelay);
                prev[0] = f;
                have    = true;
            }
        }
        char msg[160];
        std::snprintf(msg, sizeof msg, "Depth jumps sine <-> grains (slow): largest read-head step %.3f samples/sample (< 0.12)",
                      worst);
        Check(worst < 0.12, msg);
    }
    {
        aether::Modulator m;
        m.Init(kSr);
        const auto res = RunModulator(m, 1.0, 48, kDelay, [](double, aether::ModTargets& t) {
            t.rate_hz = 7.f;
        });
        Check(res.off_blocks == static_cast<int>(Frames(1.0) / 48 + (Frames(1.0) % 48 ? 1 : 0)),
              "no depth: the modulator reports kOff (lines are read unmodulated)");
    }

    std::printf("Engine with modulation\n");
    {
        // Centre dead zone: no modulation at all, bit-exact.
        const auto burst = MakeWhiteNoise(kSr, 0.5f, -20.f, 21);
        auto       b1    = MakeEngine(kSr);
        auto       b2    = MakeEngine(kSr);
        const auto o1    = Run(*b1.engine, burst.audio, Frames(3), Static(Modded(0.6f, 0.7f, 0.3f, 0.5f, 0)), kSr);
        const auto o2    = Run(*b2.engine, burst.audio, Frames(3), Static(Modded(0.6f, 0.7f, 0.3f, 0.52f, kSpeedFast)), kSr);
        double     diff  = 0.0;
        for(size_t i = 0; i < o1.l.size(); i++)
            diff = std::max(diff, static_cast<double>(std::fabs(o1.l[i] - o2.l[i])));
        char msg[128];
        std::snprintf(msg, sizeof msg, "Depth 0.50 vs 0.52 (dead zone): max difference %.1e", diff);
        Check(diff == 0.0, msg);
    }
    {
        // T60 nearly unchanged by deep modulation (1 kHz octave): full sine
        // (0) and the deepest grains before the shimmer (0.88). Fast rates
        // may shorten it a little more (FM sidebands, grain fades).
        double worst = 0.0, worst_fast = 0.0;
        for(float s : {0.5f, 0.9f})
        {
            for(float dp : {0.f, 0.88f})
            {
                for(float sp : {kSpeedSlow, kSpeedMed, kSpeedFast, 1.f})
                {
                    const float mean_len = pm::SizeToMeanLength(s, kSr);
                    const float nominal  = pm::NominalT60(0.6f, mean_len, kSr);
                    auto        box      = MakeEngine(kSr);
                    const auto  out = Run(*box.engine, MakeImpulse(kSr).audio, Frames(0.3 + 1.1 * nominal),
                                          Static(Modded(s, 0.6f, 0.f, dp, sp)), kSr);
                    const double t  = BandT60(out, kSr, Frames(0.05), 1000.0);
                    double&      w  = sp > kSpeedMed ? worst_fast : worst;
                    w               = std::max(w, std::fabs(t - nominal) / nominal);
                }
            }
        }
        char msg[160];
        std::snprintf(msg, sizeof msg,
                      "1 kHz T60 with deep sine / grains: worst error %.1f %% (< 15), fast and max Speed %.1f %% (< 25)",
                      100.0 * worst, 100.0 * worst_fast);
        Check(worst < 0.15 && worst_fast < 0.25, msg);
    }
    {
        // Held tails keep their level under deep modulation (medium Speed).
        // An octave band holds only a few modes, so one burst is luck: the
        // change is averaged over three bursts.
        double worst = 0.0;
        for(float dp : {0.1f, 0.85f})
        {
            double change[2] = {};
            for(uint32_t seed : {11u, 3u, 7u})
            {
                auto       box   = MakeEngine(kSr);
                const auto burst = MakeWhiteNoise(kSr, 0.3f, -20.f, seed);
                const auto out
                    = Run(*box.engine, burst.audio, Frames(13), Static(Modded(0.5f, 0.91f, 0.f, dp, kSpeedMed)), kSr);
                int band = 0;
                for(double hz : {250.0, 1000.0})
                {
                    const auto   b  = BandPass(out, kSr, hz);
                    const double e1 = Rms(b.l, Frames(2), Frames(3)) + Rms(b.r, Frames(2), Frames(3));
                    const double e2 = Rms(b.l, Frames(12), Frames(13)) + Rms(b.r, Frames(12), Frames(13));
                    change[band++] += ToDb(e2 / e1) / 3.0;
                }
            }
            worst = std::max(worst, std::max(std::fabs(change[0]), std::fabs(change[1])));
        }
        char msg[128];
        std::snprintf(msg, sizeof msg, "hold (Decay 0.91) with deep modulation: 250 Hz / 1 kHz change %.2f dB over 10 s (mean of 3, < 4)",
                      worst);
        Check(worst < 4.0, msg);
    }
    {
        // Metallic ringing: modulation smears long-lived single modes. The
        // late tail's averaged spectrum gets smoother (white noise: ~1.1 dB).
        std::printf("  late-tail spectral peakiness 0.5-3 s (dB): none / sine medium / random medium / random slow / random fast\n");
        bool better = true;
        for(float s : {0.1f, 0.3f, 0.6f, 0.9f})
        {
            double      p[5];
            const float depths[5] = {0.5f, 0.15f, 0.85f, 0.85f, 0.85f};
            const float speeds[5] = {kSpeedMed, kSpeedMed, kSpeedMed, kSpeedSlow, kSpeedFast};
            for(int k = 0; k < 5; k++)
            {
                auto       box = MakeEngine(kSr);
                const auto out = Run(*box.engine, MakeImpulse(kSr).audio, Frames(3),
                                     Static(Modded(s, 0.7f, 0.3f, depths[k], speeds[k])), kSr);
                p[k]           = TailPeakinessDb(out.l, kSr, Frames(0.5), Frames(3));
            }
            std::printf("    size %.1f: %5.1f / %4.1f / %4.1f / %4.1f / %4.1f\n", s, p[0], p[1], p[2], p[3], p[4]);
            // Below 2 dB the averaged spectrum is as smooth as noise (white
            // noise reads ~1.1 dB): no peaks to judge there.
            // Slow grains keep one fractional delay per line for seconds,
            // which costs a little of the whole-sample snapping's evenness
            // (fdn.cpp): they may add up to 1 dB.
            for(int k = 1; k < 5; k++)
                better = better && (p[k] <= p[0] + (k == 3 ? 1.0 : 0.3) || p[k] < 2.5);
            // Up to size 0.6 the plain tail is peaky; medium modulation must
            // smooth it by > 1.5 dB or down to < 3 dB (nearly noise-like).
            // Slow grains keep each delay for seconds: they change the room
            // instead of smearing its modes (no requirement).
            // Grains smear modes only where they switch: they must smooth
            // by > 1 dB or down to < 4 dB.
            if(s < 0.7f)
                better = better && (p[1] < p[0] - 1.5 || p[1] < 3.0) && (p[2] < p[0] - 1.0 || p[2] < 4.0);
        }
        Check(better, "modulation never adds peaks; medium sine smooths by > 1.5 dB or to < 3 dB, grains > 1 dB "
                      "or to < 4 dB (up to size 0.6)");
    }
    {
        double worst = 0.0;
        for(float dp : {0.f, 0.9f})
        {
            auto         box = MakeEngine(kSr);
            const auto   out = Run(*box.engine, MakeImpulse(kSr).audio, Frames(3),
                                   Static(Modded(0.7f, 0.6f, 0.3f, dp, kSpeedMed)), kSr);
            worst = std::max(worst, std::fabs(Correlation(out.l, out.r, Frames(0.15), Frames(2.5))));
        }
        char msg[128];
        std::snprintf(msg, sizeof msg, "stereo tail with modulation: |L/R correlation| %.3f (< 0.3)", worst);
        Check(worst < 0.3, msg);
    }
    {
        // Fast grains get smoother (listening test: 1.5 ms fades at 256 Hz
        // turned a tone into broadband crackle). Treble splatter of a sine,
        // 3 kHz octave re. 440 Hz, deep grains (3:30) at 2:00 and fully CW.
        const auto tone = MakeSine(kSr, 440.f, 6.f, -18.f);
        double     hf[2];
        const float sp[2] = {kSpeedFast, 1.f};
        for(int k = 0; k < 2; k++)
        {
            auto       b = MakeEngine(kSr);
            const auto o = Run(*b.engine, tone.audio, Frames(6), Static(Modded(0.7f, 0.7f, 0.3f, 0.85f, sp[k])), kSr);
            const auto a = BandPass(o, kSr, 3000.0), f = BandPass(o, kSr, 440.0);
            hf[k]        = ToDb((Rms(a.l, Frames(3), Frames(6)) + Rms(a.r, Frames(3), Frames(6)))
                                / (Rms(f.l, Frames(3), Frames(6)) + Rms(f.r, Frames(3), Frames(6))));
        }
        char msg[160];
        std::snprintf(msg, sizeof msg,
                      "fast grains stay smooth: 3 kHz re. tone %.1f dB at 45 Hz, %.1f dB at 256 Hz (< -30, rise < 8 dB)",
                      hf[0], hf[1]);
        Check(hf[1] < -30.0 && hf[1] - hf[0] < 8.0, msg);
    }
    {
        // Depth and Speed moves on a sustained sine: glides, no clicks.
        const auto sine = MakeSine(kSr, 440.f, 12.f, -24.f);
        auto       box  = MakeEngine(kSr);
        const auto out  = Run(*box.engine, sine.audio, Frames(12),
                              [](double t, aether::Controls& c) {
                                  c = Modded(0.5f, 0.7f, 0.3f, 0.5f, kSpeedMed);
                                  const float sp[3] = {kSpeedSlow, 1.f, kSpeedMed};
                                  if(t < 4.0)
                                      c.depth = (static_cast<int>(t / 0.5) % 2) ? 1.f : 0.f;
                                  else if(t < 8.0)
                                  {
                                      c.depth = 0.05f;
                                      c.speed = sp[static_cast<int>(t / 0.4) % 3];
                                  }
                                  else
                                  {
                                      c.depth = 0.84f;
                                      c.speed = sp[static_cast<int>(t / 0.4) % 3];
                                  }
                              },
                              kSr);
        const double click = std::max(MaxClickScore(out.l, kSr, Frames(0.5), Frames(12)),
                                      MaxClickScore(out.r, kSr, Frames(0.5), Frames(12)));
        char         msg[128];
        // Deep grains switch between unrelated delays with short fades: on a
        // pure sine that alone scores ~8 (granular by design; a click > 10).
        std::snprintf(msg, sizeof msg, "Depth jumps 0 <-> 1 and Speed jumps: impulsiveness %.1f (< 9)", click);
        Check(click < 9.0 && AllFinite(out), msg);
    }
    {
        // Extremes with full modulation (tiny rooms hit the excursion cap).
        bool   fin = true;
        double pk  = 0.0;
        for(float s : {0.f, 1.f})
            for(float d : {0.91f, 1.f})
                for(float dp : {0.f, 1.f})
                    for(float sp : {kSpeedSlow, 1.f})
                    {
                        auto       box   = MakeEngine(kSr);
                        const auto burst = MakeWhiteNoise(kSr, 1.f, 0.f, 3);
                        const auto out   = Run(*box.engine, burst.audio, Frames(6),
                                               Static(Modded(s, d, 0.f, dp, sp)), kSr);
                        fin              = fin && AllFinite(out) && box.engine->GetTelemetry().faults == 0;
                        pk               = std::max({pk, Peak(out.l), Peak(out.r)});
                    }
        char msg[128];
        std::snprintf(msg, sizeof msg, "size/decay/depth/speed corners: finite, no faults, peak %.3f (<= 0.944)", pk);
        Check(fin && pk <= 0.9441, msg);
    }
}

// Shimmer: octave-up voice fed back into the loop at the end of the Depth travel.
void TestShimmer()
{
    std::printf("Shimmer (Depth > 0.91): octave cascade, bounded on hold and bloom\n");
    {
        // A 440 Hz tone: the shimmer adds a falling cascade of octaves.
        auto tone = MakeSine(kSr, 440.f, 0.5f, -12.f);
        const auto run = [&](float depth) {
            auto box = MakeEngine(kSr);
            return Run(*box.engine, tone.audio, Frames(5), Static(Modded(0.9f, 0.7f, 0.3f, depth, kSpeedMed)), kSr);
        };
        const auto off = run(0.88f), on = run(1.f);
        auto band = [&](const StereoBuffer& b, double hz) {
            const auto x = BandPass(b, kSr, hz);
            return ToDb(Rms(x.l, Frames(1), Frames(4)) + Rms(x.r, Frames(1), Frames(4)));
        };
        double rel_on[4], rel_off[4];
        for(int k = 0; k < 4; k++)
        {
            const double hz = 880.0 * (1 << k);
            rel_on[k]       = band(on, hz) - band(on, 440.0);
            rel_off[k]      = band(off, hz) - band(off, 440.0);
        }
        std::printf("  octaves re. 440 Hz, depth 0.88 (none): %+.0f / %+.0f / %+.0f / %+.0f dB\n", rel_off[0],
                    rel_off[1], rel_off[2], rel_off[3]);
        std::printf("  octaves re. 440 Hz, depth 1.00       : %+.0f / %+.0f / %+.0f / %+.0f dB\n", rel_on[0],
                    rel_on[1], rel_on[2], rel_on[3]);
        const bool falling = rel_on[0] > rel_on[1] && rel_on[1] > rel_on[2] && rel_on[2] > rel_on[3];
        Check(rel_on[0] > -10.0 && rel_on[1] > -20.0 && rel_off[0] < -12.0 && falling && AllFinite(on),
              "880 Hz within 10 dB and 1760 Hz within 20 dB of the tone, each octave weaker; none without shimmer");
    }
    for(float d : {0.7f, 0.91f, 1.f})
    {
        for(float s : {0.3f, 1.f})
        {
            auto       box   = MakeEngine(kSr);
            const auto burst = MakeWhiteNoise(kSr, 0.5f, -6.f, 13);
            const auto out   = Run(*box.engine, burst.audio, Frames(30), Static(Modded(s, d, 0.f, 1.f, kSpeedMed)), kSr);
            const double r1  = Rms(out.l, Frames(20), Frames(25));
            const double r2  = Rms(out.l, Frames(25), Frames(30));
            const double pk  = std::max(Peak(out.l), Peak(out.r));
            const bool   hold = d > 0.9f;
            char         msg[160];
            std::snprintf(msg, sizeof msg, "size %.1f decay %.2f: level %.1f dBFS, drift %+.2f dB, peak %.3f",
                          s, d, ToDb(r2), hold ? ToDb(r2 / r1) : 0.0, pk);
            Check(AllFinite(out) && pk <= 0.9441 && (!hold || std::fabs(ToDb(r2 / r1)) < 2.0), msg);
        }
    }
}

// ------------------------------------------------------------------------
// Reverse: the pre-delay buffer played backwards in 42..500 ms segments.
aether::Controls ReverseOnly(float predelay, bool on)
{
    auto c     = WetOnly(0.f, 0.f, 0.f); // smallest, shortest, plain room
    c.predelay = predelay;
    c.reverse  = on;
    return c;
}

void TestReverse()
{
    namespace pm = aether::params;
    std::printf("Reverse (Mix 1, Size 0, Decay 0: the reversed signal almost alone)\n");
    {
        // An impulse comes back within two segment lengths, never later.
        bool ok = true;
        for(float p : {0.f, 0.5f, 1.f})
        {
            const double seg = pm::ReverseSamples(p, kSr) / kSr;
            StereoBuffer in;
            in.Resize(Frames(0.2));
            in.l[Frames(0.1)] = in.r[Frames(0.1)] = 0.5f;
            auto       box = MakeEngine(kSr);
            const auto out = Run(*box.engine, in, Frames(0.1 + 2 * seg + 0.6), Static(ReverseOnly(p, true)), kSr);
            double     total = 0.0, late = 0.0, early = 0.0;
            for(size_t i = 0; i < out.l.size(); i++)
            {
                const double e = static_cast<double>(out.l[i]) * out.l[i] + static_cast<double>(out.r[i]) * out.r[i];
                total += e;
                if(i > Frames(0.1 + 2 * seg + 0.03))
                    late += e;
                if(i < Frames(0.1))
                    early += e;
            }
            const double late_db = ToDb(std::sqrt(late / total));
            std::printf("  pre-delay knob %.1f: segment %5.0f ms, energy later than 2 segments + 30 ms: %6.1f dB\n",
                        p, 1000 * seg, late_db);
            ok = ok && late_db < -40.0 && early == 0.0 && total > 0.0;
        }
        Check(ok, "segment length follows the knob (42..500 ms), nothing arrives later than two segments");
    }
    {
        // A sharp attack with a 30 ms decay must come back as a swell that
        // ends abruptly: more energy just before the loudest point than after.
        StereoBuffer in;
        in.Resize(Frames(0.5));
        uint32_t rng = 7;
        for(size_t i = 0; i < Frames(0.25); i++)
        {
            rng          = rng * 1664525u + 1013904223u;
            const float n = static_cast<float>(rng >> 8) / 8388608.f - 1.f;
            in.l[Frames(0.1) + i] = in.r[Frames(0.1) + i]
                = 0.5f * n * std::exp(-static_cast<float>(i) / (0.03f * kSr));
        }
        // Level in dB (2.5 ms frames, floor 60 dB below the loudest frame);
        // slope of a straight-line fit over the 100 ms before and after the
        // loudest frame. The burst decays by 0.29 dB/ms: forward it must
        // fall after the peak, reversed it must rise into it.
        const size_t fr    = Frames(0.0025);
        auto         slope = [&](const std::vector<float>& x, double& before, double& after) {
            std::vector<double> e;
            for(size_t i = 0; i + fr <= x.size(); i += fr)
                e.push_back(Rms(x, i, i + fr));
            const size_t pk  = static_cast<size_t>(std::max_element(e.begin(), e.end()) - e.begin());
            const double top = e[pk];
            for(auto& v : e)
                v = std::max(-60.0, ToDb(v / top + 1e-12));
            auto fit = [&](size_t from, size_t to) {
                double sx = 0, sy = 0, sxx = 0, sxy = 0, k = 0;
                for(size_t i = from; i < to && i < e.size(); i++, k++)
                {
                    const double t = 2.5 * static_cast<double>(i); // ms
                    sx += t;
                    sy += e[i];
                    sxx += t * t;
                    sxy += t * e[i];
                }
                return k > 2 ? (k * sxy - sx * sy) / (k * sxx - sx * sx) : 0.0;
            };
            before = pk >= 40 ? fit(pk - 40, pk) : 0.0;
            after  = fit(pk + 1, pk + 41);
        };
        double fb, fa, rb, ra;
        for(int k = 0; k < 2; k++)
        {
            auto       box = MakeEngine(kSr);
            const auto out = Run(*box.engine, in, Frames(1.6), Static(ReverseOnly(1.f, k == 1)), kSr);
            slope(out.l, k ? rb : fb, k ? ra : fa);
        }
        char msg[200];
        std::snprintf(msg, sizeof msg,
                      "decaying burst, level slope before / after the peak (dB/ms): forward %+.2f / %+.2f, "
                      "reversed %+.2f / %+.2f",
                      fb, fa, rb, ra);
        // Forward, the reverb's own build-up rises into the peak a little
        // too; reversed it must rise clearly more steeply.
        Check(rb > 0.2 && rb > fb + 0.08 && fa < -0.2, msg);
    }
    {
        // Equal-power windows: steady noise keeps its level.
        const auto noise = MakeWhiteNoise(kSr, 8.f, -20.f, 31);
        double     lv[2];
        for(int k = 0; k < 2; k++)
        {
            auto       box = MakeEngine(kSr);
            const auto out = Run(*box.engine, noise.audio, Frames(8), Static(ReverseOnly(0.6f, k == 1)), kSr);
            lv[k]          = Rms(out.l, Frames(2), Frames(8)) + Rms(out.r, Frames(2), Frames(8));
        }
        char msg[128];
        std::snprintf(msg, sizeof msg, "steady noise: reverse level %+.2f dB re. forward (+-1.5)", ToDb(lv[1] / lv[0]));
        Check(std::fabs(ToDb(lv[1] / lv[0])) < 1.5, msg);
    }
    {
        // Toggling and length jumps on a sine: crossfades and window jumps, no clicks.
        const auto sine = MakeSine(kSr, 440.f, 12.f, -24.f);
        double     worst = 0.0;
        for(float decay : {0.f, 0.6f})
        {
            auto       box = MakeEngine(kSr);
            const auto out = Run(*box.engine, sine.audio, Frames(12),
                                 [decay](double t, aether::Controls& c) {
                                     c = ReverseOnly(0.5f, true);
                                     c.decay = decay;
                                     c.size  = decay > 0.f ? 0.4f : 0.f;
                                     if(t < 6.0)
                                         c.reverse = (static_cast<int>(t / 0.37) % 2) != 0;
                                     else
                                         c.predelay = (static_cast<int>(t / 0.53) % 2) ? 1.f : 0.f;
                                 },
                                 kSr);
            worst = std::max({worst, MaxClickScore(out.l, kSr, Frames(0.5), Frames(12)),
                              MaxClickScore(out.r, kSr, Frames(0.5), Frames(12))});
        }
        char msg[128];
        std::snprintf(msg, sizeof msg, "toggling every 0.37 s, length 100 <-> 500 ms every 0.53 s: impulsiveness %.1f (< 6)",
                      worst);
        Check(worst < 6.0, msg);
    }
    {
        // The dry path is never reversed.
        const auto noise = MakeWhiteNoise(kSr, 2.f, -12.f, 5);
        auto       box   = MakeEngine(kSr);
        auto       c     = ReverseOnly(1.f, true);
        c.mix            = 0.f;
        const auto out   = Run(*box.engine, noise.audio, Frames(2), Static(c), kSr);
        double     err   = 0.0;
        for(size_t i = 0; i < out.l.size(); i++)
            err = std::max(err, static_cast<double>(std::fabs(out.l[i] - noise.audio.l[i])));
        char msg[128];
        std::snprintf(msg, sizeof msg, "Mix 0 with Reverse on: output = input (max error %.1e)", err);
        Check(err < 1e-6, msg);
    }
    {
        // Reverse into a held, modulated, shimmering room: bounded.
        const auto noise = MakeWhiteNoise(kSr, 1.f, 0.f, 6);
        auto       box   = MakeEngine(kSr);
        auto       c     = Modded(0.9f, 1.f, 0.2f, 1.f, kSpeedSlow);
        c.reverse        = true;
        c.predelay       = 1.f;
        const auto out   = Run(*box.engine, noise.audio, Frames(15), Static(c), kSr);
        const double pk  = std::max(Peak(out.l), Peak(out.r));
        char         msg[128];
        std::snprintf(msg, sizeof msg, "reverse into bloom + shimmer: finite, peak %.3f (<= 0.944)", pk);
        Check(AllFinite(out) && pk <= 0.9441, msg);
    }
}

// ------------------------------------------------------------------------
// Character: Soft / Warm / Drive loop saturation, 2x oversampled.
const char* const kCharName[3] = {"soft ", "warm ", "drive"};

aether::SatCurve CurveOf(int ch)
{
    const auto c = aether::params::Character(ch);
    return {c.knee, c.ceil, c.c3};
}

// Gain (dB) and phase delay (samples) of a sine through a block, from the
// complex amplitude over a settled segment.
void SineResponse(const std::function<float(float)>& f, double hz, double& gain_db, double& delay)
{
    const size_t n0 = 4096, n = 48000;
    std::complex<double> in_acc = 0.0, out_acc = 0.0;
    for(size_t i = 0; i < n0 + n; i++)
    {
        const double ph = 2.0 * M_PI * hz * static_cast<double>(i) / kSr;
        const float  x  = static_cast<float>(0.1 * std::sin(ph));
        const float  y  = f(x);
        if(i >= n0)
        {
            const std::complex<double> e = std::polar(1.0, -ph);
            in_acc += static_cast<double>(x) * e;
            out_acc += static_cast<double>(y) * e;
        }
    }
    const std::complex<double> h = out_acc / in_acc;
    gain_db = ToDb(std::abs(h));
    double ph = -std::arg(h);
    if(ph < 0.0)
        ph += 2.0 * M_PI;
    delay = ph / (2.0 * M_PI * hz / kSr);
}

void TestCharacter()
{
    std::printf("Character: halfband oversampler\n");
    {
        // Linear region: up/down pair is flat and delays by kOversamplingDelay.
        double worst = 0.0, delay_lf = 0.0;
        for(double hz : {100.0, 1000.0, 5000.0, 10000.0, 15000.0, 20000.0})
        {
            aether::OversampledSaturator sat;
            sat.Reset();
            const auto clean = CurveOf(0);
            double     g, d;
            const aether::Warmth neutral; // f(x) = x
            SineResponse([&](float x) { return sat.Process(x, clean, neutral); }, hz, g, d);
            worst = std::max(worst, std::fabs(g));
            if(hz == 100.0)
                delay_lf = d;
        }
        char msg[160];
        std::snprintf(msg, sizeof msg, "up/down flat to 20 kHz: worst %.3f dB (< 0.05); delay %.2f samples (nominal %.2f)",
                      worst, delay_lf, aether::kOversamplingDelay);
        Check(worst < 0.05 && std::fabs(delay_lf - aether::kOversamplingDelay) < 0.05, msg);

        // Interpolated stream at 96 kHz: the image at 48 kHz - f is removed.
        double worst_img = -300.0;
        for(double hz : {997.0, 10007.0, 19001.0})
        {
            aether::HalfbandPath p0, p1;
            p0.Reset();
            p1.Reset();
            std::vector<float> u(2 * 160000);
            for(size_t i = 0; i < 160000; i++)
            {
                const float x = static_cast<float>(0.5 * std::sin(2.0 * M_PI * hz * static_cast<double>(i) / kSr));
                u[2 * i]      = p0.Process(x, aether::kHalfbandA0);
                u[2 * i + 1]  = p1.Process(x, aether::kHalfbandA1);
            }
            // 60 Hz around the tone is the window's own skirt, not an image.
            const auto t = AnalyzeTone(u, 2 * kSr, 20000, hz, 60.0);
            worst_img    = std::max(worst_img, t.other_db);
        }
        std::snprintf(msg, sizeof msg, "image rejection at 96 kHz: worst image %.1f dB (< -90)", worst_img);
        Check(worst_img < -90.0, msg);
    }

    std::printf("Character: saturation curves\n");
    {
        bool   linear = true, bounded = true, monotone = true;
        double os_peak = 0.0;
        for(int ch = 0; ch < 3; ch++)
        {
            const auto c = CurveOf(ch);
            for(int i = -1000; i <= 1000; i++)
            {
                const float x = 0.001f * static_cast<float>(i);
                if(std::fabs(x) <= c.knee && aether::Saturate(x, c) != x)
                    linear = false;
            }
            float prev = aether::Saturate(-1e6f, c);
            for(int i = -20000; i <= 20000; i++)
            {
                const float x = 0.001f * static_cast<float>(i);
                const float y = aether::Saturate(x, c);
                if(y < prev - 1e-7f)
                    monotone = false;
                if(std::fabs(y) > c.ceil + 1e-6f || aether::Saturate(-x, c) != -y)
                    bounded = false;
                prev = y;
            }
            bounded = bounded && aether::Saturate(1e30f, c) <= c.ceil && aether::Saturate(-1e30f, c) >= -c.ceil;
            // With the warmth polynomial in front (quiet to very loud loop
            // statistics): still monotone and within the ceiling.
            for(float sigma : {0.f, 0.05f, 0.3f, 1.f})
            {
                const float m2 = sigma * sigma;
                const auto  w  = aether::MakeWarmth(c, m2, 3.f * m2 * m2);
                float       pv = aether::Saturate(aether::Warm(-1e30f, w), c);
                for(int i = -20000; i <= 20000; i++)
                {
                    const float y = aether::Saturate(aether::Warm(0.001f * static_cast<float>(i), w), c);
                    monotone      = monotone && y >= pv - 1e-6f;
                    bounded       = bounded && std::fabs(y) <= c.ceil + 1e-6f;
                    pv            = y;
                }
                const float top = aether::Saturate(aether::Warm(1e30f, w), c);
                bounded         = bounded && std::isfinite(top) && top <= c.ceil + 1e-6f;
            }
            // The oversampled path may overshoot the ceiling a little
            // (decimator ringing on hard-clipped input) but stays bounded.
            aether::OversampledSaturator sat;
            sat.Reset();
            const auto                            w = aether::MakeWarmth(c, 0.09f, 0.0243f);
            std::mt19937                          rng(7);
            std::uniform_real_distribution<float> big(-20.f, 20.f);
            for(int i = 0; i < 200000; i++)
            {
                const float x = (i / 64) % 2 ? big(rng) : (i % 2 ? 20.f : -20.f);
                os_peak       = std::max(os_peak, static_cast<double>(std::fabs(sat.Process(x, c, w))));
            }
        }
        Check(linear, "exactly linear below the knees (all modes)");
        Check(bounded && monotone,
          "odd-symmetric, monotone, never beyond the ceiling, also for +-1e30 (with and without warmth)");
        char msg[128];
        std::snprintf(msg, sizeof msg,
                      "oversampled path on +-20 noise and Nyquist squares: peak %.2f (bound %.2f)", os_peak,
                      static_cast<double>(aether::kOversampledPeakBound));
        Check(os_peak < aether::kOversampledPeakBound, msg);
    }

    std::printf("Character: the warmth polynomial is level neutral\n");
    {
        // Gaussian noise and a sine at several levels: the part of f(x) that
        // correlates with x has gain 1 (the loop's decay is untouched).
        double worst = 0.0;
        for(int ch = 0; ch < 3; ch++)
        {
            const auto c = CurveOf(ch);
            for(int kind = 0; kind < 2; kind++)
            {
                for(float sigma : {0.02f, 0.1f, 0.2f, 0.3f})
                {
                    std::mt19937               rng(5);
                    std::normal_distribution<float> nd(0.f, sigma);
                    std::vector<float>         x(200000);
                    for(size_t i = 0; i < x.size(); i++)
                        x[i] = kind == 0 ? nd(rng)
                                         : sigma * 1.41421356f
                                               * std::sin(0.0123f * static_cast<float>(i));
                    double m2 = 0.0, m4 = 0.0;
                    for(float v : x)
                    {
                        m2 += v * v;
                        m4 += v * v * v * v;
                    }
                    m2 /= x.size();
                    m4 /= x.size();
                    const auto w  = aether::MakeWarmth(c, static_cast<float>(m2), static_cast<float>(m4));
                    double     xy = 0.0;
                    for(float v : x)
                        xy += v * aether::Warm(v, w);
                    worst = std::max(worst, std::fabs(ToDb((xy / x.size()) / m2)));
                }
            }
        }
        char msg[128];
        std::snprintf(msg, sizeof msg, "noise and sine, RMS 0.02..0.3, all modes: linear gain off by %.3f dB (< 0.05)",
                      worst);
        Check(worst < 0.05, msg);
    }

    std::printf("Character: quiet signals are nearly untouched\n");
    {
        const auto burst = MakeWhiteNoise(kSr, 0.3f, -40.f, 21);
        StereoBuffer ref;
        for(int ch = 0; ch < 3; ch++)
        {
            auto box = MakeEngine(kSr);
            auto c   = WetOnly(0.5f, 0.7f, 0.3f);
            c.character   = ch;
            const auto out = Run(*box.engine, burst.audio, Frames(6), Static(c), kSr);
            if(ch == 0)
            {
                ref = out;
                continue;
            }
            double diff = 0.0, sum = 0.0;
            for(size_t i = 0; i < out.l.size(); i++)
            {
                diff += (out.l[i] - ref.l[i]) * (out.l[i] - ref.l[i]) + (out.r[i] - ref.r[i]) * (out.r[i] - ref.r[i]);
                sum += ref.l[i] * ref.l[i] + ref.r[i] * ref.r[i];
            }
            char msg[128];
            std::snprintf(msg, sizeof msg, "%s vs soft, -40 dB burst: difference %.1f dB (< -50)", kCharName[ch],
                          10.0 * std::log10(diff / sum + 1e-30));
            Check(10.0 * std::log10(diff / sum + 1e-30) < -50.0, msg);
        }
    }

    std::printf("Character: harmonics of a loud 220 Hz tone (-6 dBFS, size 0.6, absorb 0.5)\n");
    {
        const auto tone = MakeSine(kSr, 220.f, 8.f, -6.f);
        ToneSpectrum sp[3][2];
        for(int ch = 0; ch < 3; ch++)
        {
            for(int k = 0; k < 2; k++)
            {
                auto box    = MakeEngine(kSr);
                auto c      = WetOnly(0.6f, k ? 0.91f : 0.6f, 0.5f);
                c.character = ch;
                const auto out = Run(*box.engine, tone.audio, Frames(8), Static(c), kSr);
                sp[ch][k]      = AnalyzeTone(out.l, kSr, Frames(4), 220.0);
                std::printf("  %s decay %.2f: h2 %6.1f  h3 %6.1f  h4 %6.1f  h5 %6.1f  all %6.1f dB\n", kCharName[ch],
                            k ? 0.91 : 0.6, sp[ch][k].h[2], sp[ch][k].h[3], sp[ch][k].h[4], sp[ch][k].h[5],
                            sp[ch][k].harmonics_db);
            }
        }
        // On hold every mode the tone's onset excited keeps ringing (h2, h4
        // there are held modes, not distortion): the hold checks use h3.
        Check(sp[0][0].harmonics_db > -55.0 && sp[0][0].harmonics_db < -38.0 && sp[0][1].h[3] < -50.0,
              "soft: gentle harmonics on a loud tail (-55..-38 dB), clean hold (h3 < -50 dB)");
        Check(sp[1][0].harmonics_db > sp[0][0].harmonics_db + 6.0 && sp[1][0].h[3] > sp[1][0].h[2] + 20.0,
              "warm: > 6 dB more than soft, odd (h3 > h2 + 20 dB)");
        Check(sp[2][0].harmonics_db > -40.0 && sp[2][0].h[3] > -45.0,
              "drive: dense harmonics (> -40 dB, h3 > -45 dB) already at decay 0.6");
        // On the hold plateau the loop stays linear below Warm's knee in all
        // three modes (kCharacter): a held chord keeps its notes instead of
        // ending as the loudest one.
        Check(sp[1][1].h[3] < -50.0 && sp[2][1].h[3] < -50.0 && std::fabs(sp[2][1].h[3] - sp[0][1].h[3]) < 3.0,
              "warm, drive: clean hold like soft (h3 < -50 dB)");
    }

    std::printf("Character: aliasing (sine -1 dBFS, size 0.5, decay 0.6, absorb 0)\n");
    {
        for(int ch = 1; ch < 3; ch++)
        {
            double worst_os = -300.0, os15 = 0.0, raw15 = 0.0;
            for(float hz : {5000.f, 10000.f, 15000.f})
            {
                const auto tone = MakeSine(kSr, hz, 7.f, -1.f);
                double     other[2];
                for(int os = 0; os < 2; os++)
                {
                    auto box = MakeEngine(kSr);
                    box.engine->SetOversampling(os == 1);
                    auto c      = WetOnly(0.5f, 0.6f, 0.f);
                    c.character = ch;
                    const auto out = Run(*box.engine, tone.audio, Frames(7), Static(c), kSr);
                    const auto ts  = AnalyzeTone(out.l, kSr, Frames(3), hz);
                    // With OS: what can be heard. Products above 20 kHz (the
                    // 5 kHz tone's 5th harmonic folds from 25 to 23 kHz at
                    // the halfband's edge) are not aliasing anyone hears.
                    other[os]      = os == 1 ? ts.other_audible_db : ts.other_db;
                }
                worst_os = std::max(worst_os, other[1]);
                if(hz == 15000.f)
                {
                    os15  = other[1];
                    raw15 = other[0];
                }
            }
            char msg[192];
            std::snprintf(msg, sizeof msg,
                          "%s: audible non-harmonic products (< 20 kHz) with 2x OS worst %.1f dB (< -60); 15 kHz "
                          "%.1f dB vs %.1f dB without OS",
                          kCharName[ch], worst_os, os15, raw15);
            Check(worst_os < -60.0 && os15 < raw15 - 20.0, msg);
        }
    }

    std::printf("Character: DC, hold and bloom per mode\n");
    {
        double bloom_db[3];
        for(int ch = 0; ch < 3; ch++)
        {
            // Loud noise into hold: no DC from the saturation.
            auto in = MakeWhiteNoise(kSr, 12.f, -10.f, 4);
            {
                auto box    = MakeEngine(kSr);
                auto c      = WetOnly(0.5f, 0.91f, 0.f);
                c.character = ch;
                const auto out = Run(*box.engine, in.audio, Frames(12), Static(c), kSr);
                const double dc = std::max(std::fabs(Mean(out.l, Frames(6), Frames(12))),
                                           std::fabs(Mean(out.r, Frames(6), Frames(12))));
                char msg[128];
                std::snprintf(msg, sizeof msg, "%s: loud noise on hold, |DC| %.1f dBFS (< -80)", kCharName[ch], ToDb(dc));
                Check(ToDb(dc) < -80.0 && AllFinite(out), msg);
            }
            // Bloom from a quiet burst: converges, bounded, no DC.
            {
                auto       box   = MakeEngine(kSr);
                const auto burst = MakeWhiteNoise(kSr, 0.2f, -30.f, 5);
                auto       c     = WetOnly(0.5f, 1.f);
                c.character      = ch;
                const auto   out = Run(*box.engine, burst.audio, Frames(30), Static(c), kSr);
                const double r1  = Rms(out.l, Frames(20), Frames(25));
                const double r2  = Rms(out.l, Frames(25), Frames(30));
                const double pk  = std::max(Peak(out.l), Peak(out.r));
                const double dc  = std::max(std::fabs(Mean(out.l, Frames(20), Frames(30))),
                                            std::fabs(Mean(out.r, Frames(20), Frames(30))));
                bloom_db[ch]     = ToDb(r2);
                char msg[192];
                std::snprintf(msg, sizeof msg, "%s: bloom level %.1f dBFS, drift %+.2f dB (< 1), peak %.3f, |DC| %.1f dBFS",
                              kCharName[ch], ToDb(r2), ToDb(r2 / r1), pk, ToDb(dc));
                Check(AllFinite(out) && std::fabs(ToDb(r2 / r1)) < 1.0 && pk <= 0.9441 && ToDb(dc) < -80.0
                          && ToDb(r2) > -30.0,
                      msg);
            }
            // Loud burst on hold: saturation may compress, but converges.
            {
                auto       box   = MakeEngine(kSr);
                const auto burst = MakeWhiteNoise(kSr, 0.3f, -3.f, 11);
                auto       c     = WetOnly(0.5f, 0.91f);
                c.character      = ch;
                const auto   out = Run(*box.engine, burst.audio, Frames(13), Static(c), kSr);
                const double r1  = Rms(out.l, Frames(2), Frames(3));
                const double r2  = Rms(out.l, Frames(8), Frames(9));
                const double r3  = Rms(out.l, Frames(12), Frames(13));
                char         msg[192];
                std::snprintf(msg, sizeof msg,
                              "%s: loud burst on hold, %+.1f dB after 6 s (> %.0f), %+.2f dB in the next 4 s (< %.1f)",
                              kCharName[ch], ToDb(r2 / r1), ch == 2 ? -5.0 : -4.0, ToDb(r3 / r2),
                              ch == 0 ? 1.0 : 2.0);
                // Warm and Drive: a loud hold sinks slowly into the saturation
                // and the lowpass floor (like tape).
                Check(ToDb(r2 / r1) > (ch == 2 ? -5.0 : -4.0) && std::fabs(ToDb(r3 / r2)) < (ch == 0 ? 1.0 : 2.0),
                      msg);
            }
            // Long loud hold (loop only, no leveller): with the cubic still
            // active, one tone must not win and swallow the drone (it would
            // drop by several dB within a second or two, then ring alone).
            if(ch > 0)
            {
                auto box = MakeEngine(kSr);
                box.engine->SetLeveler(false);
                const auto burst = MakeWhiteNoise(kSr, 0.3f, -3.f, 11);
                auto       c     = WetOnly(0.5f, 0.91f);
                c.character      = ch;
                const auto out   = Run(*box.engine, burst.audio, Frames(40), Static(c), kSr);
                double     worst = 0.0; // after the first sink into the saturation
                for(int t = 6; t + 2 < 40; t++)
                {
                    const double a = Rms(out.l, Frames(t), Frames(t + 1)) + Rms(out.r, Frames(t), Frames(t + 1));
                    const double b = Rms(out.l, Frames(t + 2), Frames(t + 3)) + Rms(out.r, Frames(t + 2), Frames(t + 3));
                    worst          = std::min(worst, ToDb(b / a));
                }
                char msg[160];
                std::snprintf(msg, sizeof msg, "%s: 40 s loud hold, steepest drop after 6 s %.2f dB per 2 s (> -2)",
                              kCharName[ch], worst);
                Check(worst > -2.0 && AllFinite(out), msg);
            }
        }
        char msg[128];
        std::snprintf(msg, sizeof msg, "bloom levels within 6 dB of soft (warm %+.1f, drive %+.1f dB)",
                      bloom_db[1] - bloom_db[0], bloom_db[2] - bloom_db[0]);
        Check(std::fabs(bloom_db[1] - bloom_db[0]) < 6.0 && std::fabs(bloom_db[2] - bloom_db[0]) < 6.0, msg);
    }

    std::printf("Character: Warm / Drive holds keep many modes (absorb 0.3, share of the strongest tone after 24 s)\n");
    {
        // Saturation that keeps a loop at its level favours the loudest mode
        // on every pass; on the hold plateau the loop stays linear now
        // (kCharacter). Before, Warm and Drive holds of a chord ended at
        // 78..100 % in one tone and a loud noise burst on Drive at 95 %. A
        // chord rings in few modes anyway, so it is compared with Soft.
        double worst_noise = 0.0, worst_chord = -1.0;
        for(float s : {0.3f, 0.5f})
        {
            double share[3][2];
            for(int ch = 0; ch < 3; ch++)
            {
                for(int sig = 0; sig < 2; sig++)
                {
                    auto       box = MakeEngine(kSr);
                    const auto in  = sig ? MakeChordStab(kSr) : MakeWhiteNoise(kSr, 0.3f, -3.f, 11);
                    auto       c   = WetOnly(s, 0.91f, 0.3f);
                    c.character    = ch;
                    const auto out = Run(*box.engine, in.audio, Frames(26), Static(c), kSr);
                    share[ch][sig] = DominantToneShare(out.l, kSr, Frames(24));
                }
                std::printf("  %s size %.1f: loud noise burst %3.0f %%, chord %3.0f %%\n", kCharName[ch], s,
                            100.0 * share[ch][0], 100.0 * share[ch][1]);
                if(ch > 0)
                {
                    worst_noise = std::max(worst_noise, share[ch][0]);
                    worst_chord = std::max(worst_chord, share[ch][1] - share[0][1]);
                }
            }
        }
        char msg[160];
        std::snprintf(msg, sizeof msg,
                      "no hold collapses into one tone: noise worst %.0f %% (< 50 %%), chord worst %+.0f %% vs soft (< +15)",
                      100.0 * worst_noise, 100.0 * worst_chord);
        Check(worst_noise < 0.5 && worst_chord < 0.15, msg);
    }

    std::printf("Character: switching modes on a loud held tail\n");
    {
        auto       box   = MakeEngine(kSr);
        const auto burst = MakeWhiteNoise(kSr, 0.5f, -6.f, 17);
        const auto out   = Run(*box.engine, burst.audio, Frames(8), [](double t, aether::Controls& c) {
            c           = WetOnly(0.5f, 0.91f, 0.3f);
            c.character = static_cast<int>(t / 0.37) % 3;
        }, kSr);
        const double click = std::max(MaxClickScore(out.l, kSr, Frames(0.6), Frames(8)),
                                      MaxClickScore(out.r, kSr, Frames(0.6), Frames(8)));
        char msg[128];
        std::snprintf(msg, sizeof msg, "mode change every 0.37 s: click score %.1f (< 6)", click);
        Check(click < 6.0 && AllFinite(out), msg);
    }

    std::printf("Character: 120 s Heaven (size 1, pre-delay 1, decay 1, depth 0.9) per mode\n");
    {
        // A noise burst every 10 s keeps feeding the bloom.
        auto in = MakeWhiteNoise(kSr, 120.f, -6.f, 31);
        for(size_t i = 0; i < in.audio.l.size(); i++)
        {
            if(i % Frames(10) >= Frames(0.3))
                in.audio.l[i] = in.audio.r[i] = 0.f;
        }
        for(int ch = 0; ch < 3; ch++)
        {
            auto box = MakeEngine(kSr);
            aether::Controls c = Modded(1.f, 1.f, 0.f, 0.9f, kSpeedMed);
            c.predelay         = 1.f;
            c.character        = ch;
            const auto   out = Run(*box.engine, in.audio, Frames(120), Static(c), kSr);
            const double r1  = Rms(out.l, Frames(30), Frames(40));
            const double r2  = Rms(out.l, Frames(110), Frames(120));
            const double pk  = std::max(Peak(out.l), Peak(out.r));
            const double dc  = std::max(std::fabs(Mean(out.l, Frames(60), Frames(120))),
                                        std::fabs(Mean(out.r, Frames(60), Frames(120))));
            char         msg[192];
            std::snprintf(msg, sizeof msg, "%s: level %.1f dBFS, 30-40 s -> 110-120 s %+.2f dB (< 3), peak %.3f, |DC| %.1f dBFS",
                          kCharName[ch], ToDb(r2), ToDb(r2 / r1), pk, ToDb(dc));
            Check(AllFinite(out) && std::fabs(ToDb(r2 / r1)) < 3.0 && pk <= 0.9441 && ToDb(dc) < -80.0, msg);
        }
    }
}

struct Entry
{
    const char* name;
    void (*fn)();
};
const Entry kTests[] = {{"t60", TestT60},           {"hold", TestHold},
                        {"bloom", TestBloom},       {"cvjumps", TestCvJumps},
                        {"extremes", TestExtremes}, {"fault", TestFaultRecovery},
                        {"dc", TestDc},             {"stereo", TestStereo},
                        {"clicks", TestSizeClicks}, {"denormals", TestDenormals},
                        {"levels", TestLevels},     {"interp", TestInterpolation},
                        {"absorb", TestAbsorbT60},  {"absorbhold", TestAbsorbHold},
                        {"diffusion", TestDiffusion}, {"ringing", TestRinging},
                        {"predelay", TestPreDelay}, {"tilt", TestTilt},
                        {"limiter", TestLimiter},   {"modulation", TestModulation},
                        {"shimmer", TestShimmer},   {"reverse", TestReverse},
                        {"character", TestCharacter}, {"presets", TestPresets}};
} // namespace

int main(int argc, char** argv)
{
    aether::EnableDesktopFlushToZero();
    const char* only = argc > 1 ? argv[1] : nullptr;
    bool        ran  = false;
    for(const auto& t : kTests)
    {
        if(only != nullptr && std::strcmp(only, t.name) != 0)
            continue;
        t.fn();
        ran = true;
    }
    if(!ran)
    {
        std::printf("unknown test '%s'\n", only);
        return 2;
    }
    if(g_failures)
        std::printf("%d check(s) FAILED\n", g_failures);
    else
        std::printf("all checks passed\n");
    return g_failures ? 1 : 0;
}
