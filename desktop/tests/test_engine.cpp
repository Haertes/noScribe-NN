// Automated measurements of the reverb engine. Run all:   test_engine
// or one group:                                           test_engine t60
#include <chrono>
#include <complex>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>

#include "analysis.h"
#include "param_map.h"
#include "presets.h"
#include "signals.h"

using namespace harness;

namespace
{
constexpr int kSr = 48000;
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

aether::params::LoopDecay Rates(float size, float decay, float absorb)
{
    const float len = aether::params::SizeToMeanLength(size, kSr);
    return aether::params::LoopDecayRates(decay, absorb, len, kSr);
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
    std::printf("  (8 kHz for information: interpolation makes held tails darken slowly)\n");
    for(float s : {0.2f, 0.5f, 0.9f})
    {
        auto       box   = MakeEngine(kSr);
        const auto burst = MakeWhiteNoise(kSr, 0.3f, -20.f, 11);
        const auto out   = Run(*box.engine, burst.audio, Frames(13), Static(WetOnly(s, 0.91f)), kSr);
        auto change = [&](double hz) {
            const auto   b  = BandPass(out, kSr, hz);
            const double e1 = Rms(b.l, Frames(2), Frames(3)) + Rms(b.r, Frames(2), Frames(3));
            const double e2 = Rms(b.l, Frames(12), Frames(13)) + Rms(b.r, Frames(12), Frames(13));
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
    std::printf("Size jumps/sweeps on a 440 Hz sine at -24 dBFS (output stage stays linear)\n");
    const auto sine = MakeSine(kSr, 440.f, 12.f, -24.f);
    for(float absorb : {0.f, 0.3f, 1.f})
    {
        auto       box = MakeEngine(kSr);
        const auto out = Run(*box.engine, sine.audio, Frames(12),
                             [absorb](double t, aether::Controls& c) {
                                 c = WetOnly(0.2f, 0.6f, absorb);
                                 if(t < 6.0)
                                     c.size = (static_cast<int>(t / 0.7) % 2) ? 0.95f : 0.05f;
                                 else
                                     c.size = 0.5f + 0.45f * static_cast<float>(std::sin(2 * 3.14159 * 3.0 * t));
                             },
                             kSr);
        const double hf    = std::max(MaxHfBurstDb(out.l, kSr, Frames(0.5), Frames(12)),
                                      MaxHfBurstDb(out.r, kSr, Frames(0.5), Frames(12)));
        const double click = std::max(MaxClickScore(out.l, kSr, Frames(0.5), Frames(12)),
                                      MaxClickScore(out.r, kSr, Frames(0.5), Frames(12)));
        const double pk    = std::max(Peak(out.l), Peak(out.r));
        char         msg[160];
        std::snprintf(msg, sizeof msg,
                      "absorb %.1f: impulsiveness %.1f (< 6; a click scores > 10), peak %.2f; "
                      "worst HF burst %.0f dB",
                      absorb, click, pk, hf);
        Check(click < 6.0 && pk < 0.7 && AllFinite(out), msg);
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

// T60 at `hz` predicted from the damping shelf of a loop of mean length: the
// first-order shelf blends the low and high decay gradually (like air
// absorption), so lows are shortened a little too.
double ShelfT60(float size, float decay, float absorb, double hz)
{
    namespace pm      = aether::params;
    const double len  = pm::SizeToMeanLength(size, kSr);
    const auto   r    = Rates(size, decay, absorb);
    const double g_lo = std::pow(10.0, r.lo * len / 20.0);
    const double g_hi = std::pow(10.0, r.hi * len / 20.0);
    const double fc   = std::min(pm::DampCornerHz(pm::Damping(absorb)), 0.45f * kSr);
    const double t    = std::tan(3.14159265358979 * fc / kSr);
    const std::complex<double> z = std::polar(1.0, -2.0 * 3.14159265358979 * hz / kSr);
    const std::complex<double> lp = t * (1.0 + z) / ((1.0 + t) + (t - 1.0) * z);
    const double db = 20.0 * std::log10(std::abs(g_hi + (g_lo - g_hi) * lp));
    return db >= 0.0 ? INFINITY : 60.0 / (-db / len * kSr);
}

// Absorb: T60 per band against the damping shelf's design response.
void TestAbsorbT60()
{
    std::printf("Absorb: T60 per octave (impulse, wet only, Decay 0.6)\n");
    std::printf("  measured (design) in s\n");
    std::printf("  size absorb      250 Hz          1 kHz          4 kHz          8 kHz\n");
    bool ok_lo = true, ok_hi = true, ok_mono = true, ok_ratio = true, ok_short = true;
    for(float s : {0.5f, 0.8f})
    {
        double prev4k = 1e9, undamped250 = 0.0;
        for(float a : {0.f, 0.3f, 0.65f, 1.f})
        {
            const auto   r     = Rates(s, 0.6f, a);
            const double lo    = aether::params::T60FromDbPerSample(r.lo, kSr);
            const double hi    = aether::params::T60FromDbPerSample(r.hi, kSr);
            auto         box   = MakeEngine(kSr);
            const auto   out   = Run(*box.engine, MakeImpulse(kSr).audio, Frames(0.3 + 1.1 * lo),
                                     Static(WetOnly(s, 0.6f, a)), kSr);
            const double t250  = BandT60(out, kSr, Frames(0.05), 250.0);
            const double t1k   = BandT60(out, kSr, Frames(0.05), 1000.0);
            const double t4k   = BandT60(out, kSr, Frames(0.05), 4000.0);
            const double t8k   = BandT60(out, kSr, Frames(0.05), 8000.0);
            const double e250 = ShelfT60(s, 0.6f, a, 250.0), e1k = ShelfT60(s, 0.6f, a, 1000.0);
            const double e4k = ShelfT60(s, 0.6f, a, 4000.0), e8k = ShelfT60(s, 0.6f, a, 8000.0);
            std::printf("  %.1f  %.2f   %5.2f (%5.2f)  %5.2f (%5.2f)  %5.2f (%5.2f)  %5.2f (%5.2f)\n", s, a,
                        t250, e250, t1k, e1k, t4k, e4k, t8k, e8k);
            (void)lo;
            (void)hi;
            ok_lo = ok_lo && std::fabs(t250 - e250) < 0.15 * e250;
            if(a >= 0.65f)
            {
                // Interpolation adds a little HF loss; in large rooms a short
                // HF decay spans only 2-3 loop passes (plus the gently damped
                // early reflections), so the regression reads it longer.
                ok_hi   = ok_hi && t8k > 0.6 * e8k && t8k < 1.4 * e8k;
                ok_mono = ok_mono && t4k < 0.8 * prev4k;
            }
            if(a == 0.f)
                undamped250 = t250;
            if(a >= 1.f)
            {
                ok_ratio = ok_ratio && t8k < 0.15 * t250;
                ok_short = ok_short && t250 > 0.5 * undamped250 && t250 < 0.8 * undamped250;
            }
            prev4k = t4k;
        }
    }
    Check(ok_lo, "250 Hz T60 within +-15 % of the design response");
    Check(ok_hi, "8 kHz T60 within 0.6..1.4 x design response (Absorb >= 0.65)");
    Check(ok_short, "full Absorb shortens the 250 Hz T60 by 20..50 %");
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
        std::snprintf(msg, sizeof msg, "absorb %.2f: 125 Hz %+.1f dB (> -12), 1 kHz %+.1f dB, 4 kHz %+.1f dB (< -20)",
                      a, d125, d1k, d4k);
        Check(d125 > -12.0 && d4k < -20.0 && d4k < d1k && AllFinite(out), msg);
    }
}

// Diffusion: the tail becomes noise-like (dense) much sooner.
void TestDiffusion()
{
    std::printf("Diffusion: mixing time (echo density reaches 0.9 of Gaussian, 20 ms window)\n");
    bool ok = true;
    for(float s : {0.3f, 0.6f, 0.9f})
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
        ok = ok && t[1] > 0.0 && (t[0] < 0.0 || t[1] < 0.7 * t[0]);
    }
    Check(ok, "full diffusion reaches density at least 30 % sooner");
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
        ok = ok && r[1].p99 < r[0].p99 + 0.08 && r[1].p99 < 1.45 && r[1].share_over_1_3 < 0.04;
    }
    Check(ok, "full diffusion: p99 < 1.45, at most +0.08 over the plain network, < 4 % of bins > 1.3x");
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
}

// Tilt: exact bypass at the centre, strong opposite shelves at the ends,
// loudness roughly kept, no zipper noise on jumps.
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
            ok = ok && d10k - d100 > 22.0;
        if(t == 0.f)
            ok = ok && d100 - d10k > 22.0;
        ok = ok && std::fabs(dbb) < 4.0;
    }
    Check(ok, "ends tilt by > 22 dB between 100 Hz and 10 kHz; pink-noise level within +-4 dB");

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
        const auto   r   = Rates(c.size, c.decay, c.absorb);
        const double nom = aether::params::T60FromDbPerSample(r.lo, kSr);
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
                        {"limiter", TestLimiter},
                        {"presets", TestPresets}};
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
