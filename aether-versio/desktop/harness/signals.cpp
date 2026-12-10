#include "signals.h"

#include <cmath>
#include <cstdint>

namespace harness
{
namespace
{
constexpr double kPi = 3.14159265358979323846;

// Small deterministic PRNG (xorshift32) so renders are bit-identical.
struct Rng
{
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 1u) {}
    float Uniform() // -1..1
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return static_cast<float>(static_cast<double>(s) / 2147483648.0 - 1.0);
    }
};

double DbToLin(double db)
{
    return std::pow(10.0, db / 20.0);
}

void SetMono(StereoBuffer& b, const std::vector<float>& x)
{
    b.l = x;
    b.r = x;
}

// Band-limited sawtooth-like tone by additive synthesis.
double Saw(double phase, double f0, double sr)
{
    double s = 0.0;
    for(int k = 1; k * f0 < 0.45 * sr && k <= 40; k++)
        s += std::sin(2.0 * kPi * k * phase) / k;
    return s * (2.0 / kPi);
}
} // namespace

TestSignal MakeImpulse(int sr)
{
    TestSignal t{"impulse", "single sample at -6 dBFS", {}};
    std::vector<float> x(static_cast<size_t>(0.25 * sr), 0.f);
    x[static_cast<size_t>(0.05 * sr)] = 0.5f;
    SetMono(t.audio, x);
    return t;
}

TestSignal MakeClap(int sr)
{
    TestSignal         t{"clap", "hand-clap style noise bursts, peak ~ -6 dBFS", {}};
    std::vector<float> x(static_cast<size_t>(0.4 * sr), 0.f);
    Rng                rng(1234);
    // Two-pole resonator around 1.2 kHz shapes the noise.
    const double f = 1200.0, q = 2.0;
    const double w = 2.0 * kPi * f / sr, alpha = std::sin(w) / (2.0 * q);
    const double b0 = alpha, a0 = 1.0 + alpha, a1 = -2.0 * std::cos(w), a2 = 1.0 - alpha;
    double       x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    const double starts[] = {0.050, 0.061, 0.071, 0.080};
    for(size_t n = 0; n < x.size(); n++)
    {
        const double tt  = static_cast<double>(n) / sr;
        double       env = 0.0;
        for(int k = 0; k < 4; k++)
        {
            const double d = tt - starts[k];
            if(d >= 0)
                env += std::exp(-d / (k == 3 ? 0.030 : 0.004));
        }
        const double in = rng.Uniform() * env;
        const double y  = (b0 * in - b0 * x2 - a1 * y1 - a2 * y2) / a0;
        x2 = x1;
        x1 = in;
        y2 = y1;
        y1 = y;
        x[n] = static_cast<float>(y * 1.6);
    }
    SetMono(t.audio, x);
    return t;
}

TestSignal MakeChordStab(int sr)
{
    TestSignal t{"chord", "Cmaj9 stab, 250 ms, ~ -9 dBFS peak", {}};
    std::vector<float> x(static_cast<size_t>(0.5 * sr), 0.f);
    const double notes[] = {130.81, 164.81, 196.00, 246.94, 293.66};
    for(size_t n = 0; n < x.size(); n++)
    {
        const double tt = static_cast<double>(n) / sr - 0.05;
        if(tt < 0)
            continue;
        const double att = std::fmin(1.0, tt / 0.003);
        const double rel = tt < 0.25 ? 1.0 : std::exp(-(tt - 0.25) / 0.02);
        const double env = att * rel * std::exp(-tt / 0.4);
        double       s   = 0.0;
        for(double f : notes)
            s += Saw(f * tt, f, sr);
        x[n] = static_cast<float>(0.09 * env * s);
    }
    SetMono(t.audio, x);
    return t;
}

TestSignal MakeNoiseBurst(int sr)
{
    TestSignal         t{"noise", "white noise burst 200 ms, -15 dBFS RMS", {}};
    std::vector<float> x(static_cast<size_t>(0.35 * sr), 0.f);
    Rng                rng(42);
    const double       g = DbToLin(-15.0) * std::sqrt(3.0);
    for(size_t n = 0; n < x.size(); n++)
    {
        const double tt = static_cast<double>(n) / sr - 0.05;
        if(tt < 0 || tt > 0.2)
            continue;
        const double env = std::sin(kPi * std::fmin(1.0, tt / 0.004) * 0.5)
                           * std::sin(kPi * std::fmin(1.0, (0.2 - tt) / 0.004) * 0.5);
        x[n] = static_cast<float>(g * env * rng.Uniform());
    }
    SetMono(t.audio, x);
    return t;
}

TestSignal MakeMelody(int sr)
{
    TestSignal t{"melody", "plucked A-minor pentatonic phrase, 8 notes", {}};
    const double notes[] = {440.0, 523.25, 587.33, 659.25, 783.99, 659.25, 587.33, 880.0};
    const double step    = 0.18;
    std::vector<float> x(static_cast<size_t>((0.05 + 8 * step + 0.4) * sr), 0.f);
    for(int k = 0; k < 8; k++)
    {
        const double f  = notes[k];
        const size_t n0 = static_cast<size_t>((0.05 + k * step) * sr);
        for(size_t n = n0; n < x.size(); n++)
        {
            const double tt  = static_cast<double>(n - n0) / sr;
            const double env = std::fmin(1.0, tt / 0.002) * std::exp(-tt / 0.12);
            if(env < 1e-5 && tt > 0.01)
                break;
            const double s = std::sin(2 * kPi * f * tt) + 0.35 * std::sin(4 * kPi * f * tt)
                             + 0.12 * std::sin(6 * kPi * f * tt);
            x[n] += static_cast<float>(0.22 * env * s);
        }
    }
    SetMono(t.audio, x);
    return t;
}

TestSignal MakeDrums(int sr)
{
    TestSignal t{"drums", "2 bars 4/4 at 128 BPM: kick, clap on 2/4, off-beat hats", {}};
    const double beat = 60.0 / 128.0;
    std::vector<float> x(static_cast<size_t>((8 * beat + 0.2) * sr), 0.f);
    Rng rng(7);
    for(int b = 0; b < 8; b++)
    {
        // Kick: pitch-swept sine.
        const size_t n0 = static_cast<size_t>(b * beat * sr);
        double       ph = 0.0;
        for(size_t n = n0; n < n0 + static_cast<size_t>(0.35 * sr) && n < x.size(); n++)
        {
            const double tt = static_cast<double>(n - n0) / sr;
            const double f  = 48.0 + 110.0 * std::exp(-tt / 0.03);
            ph += f / sr;
            x[n] += static_cast<float>(0.5 * std::exp(-tt / 0.18) * std::sin(2 * kPi * ph));
        }
        // Off-beat hat: high-passed noise.
        const size_t h0 = static_cast<size_t>((b + 0.5) * beat * sr);
        double       prev = 0.0;
        for(size_t n = h0; n < h0 + static_cast<size_t>(0.06 * sr) && n < x.size(); n++)
        {
            const double tt = static_cast<double>(n - h0) / sr;
            const double w  = rng.Uniform();
            const double hp = w - prev;
            prev            = w;
            x[n] += static_cast<float>(0.12 * std::exp(-tt / 0.015) * hp);
        }
        // Clap on beats 2 and 4.
        if(b % 2 == 1)
        {
            for(size_t n = n0; n < n0 + static_cast<size_t>(0.12 * sr) && n < x.size(); n++)
            {
                const double tt  = static_cast<double>(n - n0) / sr;
                double       env = std::exp(-tt / 0.03);
                for(double d : {0.0, 0.011, 0.021})
                    if(tt >= d && tt < d + 0.004)
                        env += 1.0;
                x[n] += static_cast<float>(0.12 * env * rng.Uniform());
            }
        }
    }
    SetMono(t.audio, x);
    return t;
}

TestSignal MakeSine(int sr, float hz, float seconds, float level_db)
{
    TestSignal         t{"sine", "sine", {}};
    std::vector<float> x(static_cast<size_t>(seconds * sr));
    const double       g = DbToLin(level_db);
    for(size_t n = 0; n < x.size(); n++)
        x[n] = static_cast<float>(g * std::sin(2 * kPi * hz * n / sr));
    SetMono(t.audio, x);
    return t;
}

TestSignal MakeWhiteNoise(int sr, float seconds, float rms_db, unsigned seed)
{
    TestSignal         t{"white", "white noise", {}};
    std::vector<float> x(static_cast<size_t>(seconds * sr));
    Rng                rng(seed);
    const double       g = DbToLin(rms_db) * std::sqrt(3.0);
    for(auto& v : x)
        v = static_cast<float>(g * rng.Uniform());
    SetMono(t.audio, x);
    return t;
}

std::vector<TestSignal> AllSignals(int sr)
{
    return {MakeImpulse(sr), MakeClap(sr),   MakeChordStab(sr),
            MakeNoiseBurst(sr), MakeMelody(sr), MakeDrums(sr)};
}
} // namespace harness
