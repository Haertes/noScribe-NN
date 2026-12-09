// Automated measurements of the reverb engine. Run all:   test_engine
// or one group:                                           test_engine t60
#include <chrono>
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

aether::Controls WetOnly(float size, float decay)
{
    aether::Controls c;
    c.mix   = 1.f;
    c.size  = size;
    c.decay = decay;
    return c;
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
    const float corners[][2] = {{0, 0}, {0, 1}, {1, 0}, {1, 1}, {0, 0.91f}, {1, 0.91f}};
    for(auto& k : corners)
    {
        auto       box   = MakeEngine(kSr);
        const auto burst = MakeWhiteNoise(kSr, 1.f, 0.f, 3);
        const auto out   = Run(*box.engine, burst.audio, Frames(10), Static(WetOnly(k[0], k[1])), kSr);
        const double pk = std::max(Peak(out.l), Peak(out.r));
        char         msg[128];
        std::snprintf(msg, sizeof msg, "size %.0f decay %.2f: finite, peak %.3f", k[0], k[1], pk);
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

// Size jumps on a sustained sine must glide, never click.
void TestSizeClicks()
{
    std::printf("Size jumps/sweeps on a 440 Hz sine at -24 dBFS (output stage stays linear)\n");
    auto       box  = MakeEngine(kSr);
    const auto sine = MakeSine(kSr, 440.f, 12.f, -24.f);
    const auto out  = Run(*box.engine, sine.audio, Frames(12),
                          [](double t, aether::Controls& c) {
                              c = WetOnly(0.2f, 0.6f);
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
    char msg[160];
    const double pk = std::max(Peak(out.l), Peak(out.r));
    std::snprintf(msg, sizeof msg, "impulsiveness %.1f (< 6; a click scores > 10), peak %.2f", click, pk);
    Check(click < 6.0 && pk < 0.7 && AllFinite(out), msg);
    std::printf("  info: worst 5 ms burst above 10 kHz %.1f dB re. signal (glide content)\n", hf);
    // Sanity check of the detector itself: a 1-sample step must be caught.
    auto stepped = sine.audio.l;
    for(size_t i = Frames(3); i < stepped.size(); i++)
        stepped[i] += 0.05f;
    const double ref = MaxClickScore(stepped, kSr, Frames(0.5), Frames(6));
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

// Informational: nominal T60 of the manual presets (Absorb not yet active).
void ReportPresets()
{
    std::printf("Preset T60 (nominal, without Absorb; targets apply from step 3 on)\n");
    for(const auto& p : AllPresets())
    {
        const float len = aether::params::SizeToMeanLength(p.c.size, kSr);
        const float t60 = aether::params::NominalT60(p.c.decay, len, kSr);
        if(p.t60_max > 0)
            std::printf("  %-13s %6.2f s   (target %.1f-%.1f s)\n", p.name.c_str(), t60, p.t60_min, p.t60_max);
        else
            std::printf("  %-13s %6.2f s\n", p.name.c_str(), t60);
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
                        {"presets", ReportPresets}};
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
