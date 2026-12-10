// aether_render – renders test signals through the reverb engine as WAV files.
//
//   aether_render                       all presets x all signals + demos + dry
//   aether_render --preset hall         one preset, all signals
//   aether_render --signal chord        all presets, one signal
//   aether_render --input my.wav        your own file through every preset
//   aether_render --out DIR             output directory (default: renders)
//   aether_render --list                list presets and signals
//   aether_render --web-signals DIR     only write the test signals as small
//                                       16-bit mono WAVs (for web/)
//
// Output: DIR/<preset>/<signal>.wav, DIR/demos/*.wav, DIR/dry/<signal>.wav
// (the dry signals are meant for A/B recordings through other reverbs).
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "analysis.h"
#include "param_map.h"
#include "presets.h"
#include "signals.h"

using namespace harness;

namespace
{
constexpr int kSr = 48000;

void MakeDir(const std::string& path)
{
    std::string partial;
    for(size_t i = 0; i < path.size(); i++)
    {
        partial += path[i];
        if(path[i] == '/' || i + 1 == path.size())
            mkdir(partial.c_str(), 0755);
    }
}

double TailSeconds(const aether::Controls& c)
{
    const float len = aether::params::SizeToMeanLength(c.size, kSr);
    const float t60 = aether::params::NominalT60(c.decay, len, kSr);
    if(!std::isfinite(t60))
        return 20.0;
    return std::fmin(20.0, std::fmax(1.5, 1.2 * t60 + 0.5));
}

void Render(const std::string& path, const StereoBuffer& in, double seconds, const ControlFn& fn)
{
    auto       box = MakeEngine(kSr);
    const auto out = Run(*box.engine, in, static_cast<size_t>(seconds * kSr), fn, kSr);
    const double pk = std::max(Peak(out.l), Peak(out.r));
    const bool   ok = WriteWav24(path, out, kSr);
    std::printf("  %-44s %5.1f s  peak %6.1f dBFS%s%s\n", path.c_str(), seconds, ToDb(pk),
                AllFinite(out) ? "" : "  NON-FINITE!", ok ? "" : "  WRITE FAILED");
}

// Starts `sig` every `period` seconds during the first `total` seconds. The
// last instance is never cut off (a cut-off note would itself be a click).
StereoBuffer Repeat(const StereoBuffer& sig, double period, double total)
{
    StereoBuffer out;
    const size_t step  = static_cast<size_t>(period * kSr);
    const size_t limit = static_cast<size_t>(total * kSr);
    out.Resize(limit + sig.Frames());
    for(size_t start = 0; start < limit; start += step)
        for(size_t i = 0; i < sig.Frames() && start + i < out.Frames(); i++)
        {
            out.l[start + i] += sig.l[i];
            out.r[start + i] += sig.r[i];
        }
    return out;
}

void RenderDemos(const std::string& dir)
{
    MakeDir(dir);
    std::printf("demos (control automation):\n");
    const auto chord  = MakeChordStab(kSr).audio;
    const auto melody = MakeMelody(kSr).audio;

    // Size glides slowly from small to large and back: coordinated Doppler.
    Render(dir + "/size_glide.wav", Repeat(chord, 2.0, 12.0), 16.0, [](double t, aether::Controls& c) {
        c       = aether::Controls{};
        c.mix   = 0.5f;
        c.decay = 0.7f;
        c.size  = static_cast<float>(0.55 - 0.35 * std::cos(2 * 3.14159265 * t / 12.0));
    });
    // Size jumps every second: must glide, never click.
    Render(dir + "/size_jumps.wav", Repeat(melody, 1.6, 9.6), 13.0, [](double t, aether::Controls& c) {
        c       = aether::Controls{};
        c.mix   = 0.5f;
        c.decay = 0.65f;
        const float steps[] = {0.3f, 0.8f, 0.1f, 0.95f, 0.5f, 0.2f, 0.7f, 0.4f, 0.9f, 0.6f};
        c.size              = steps[static_cast<int>(t) % 10];
    });
    // Decay sweeps through hold into bloom and back down.
    Render(dir + "/decay_to_bloom.wav", Repeat(chord, 3.0, 6.0), 24.0, [](double t, aether::Controls& c) {
        c      = aether::Controls{};
        c.mix  = 0.5f;
        c.size = 0.75f;
        if(t < 12.0)
            c.decay = static_cast<float>(0.5 + 0.5 * t / 12.0);
        else
            c.decay = static_cast<float>(std::fmax(0.55, 1.0 - 0.45 * (t - 12.0) / 6.0));
    });
    // Absorb, part 1: diffusion 0 -> full on claps (discrete echoes -> dense).
    const auto clap = MakeClap(kSr).audio;
    Render(dir + "/absorb_diffusion.wav", Repeat(clap, 1.5, 12.0), 15.0, [](double t, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.5f;
        c.size   = 0.6f;
        c.decay  = 0.6f;
        c.absorb = static_cast<float>(std::fmin(0.3, 0.3 * t / 10.5));
    });
    // Absorb, part 2: damping from none to full on a melody (darker, shorter).
    Render(dir + "/absorb_damping.wav", Repeat(melody, 2.0, 12.0), 16.0, [](double t, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.5f;
        c.size   = 0.8f;
        c.decay  = 0.7f;
        c.absorb = static_cast<float>(std::fmin(1.0, 0.3 + 0.7 * t / 12.0));
    });
    // A held drone with damping: the body stays, the top fades away.
    Render(dir + "/hold_absorb.wav", Repeat(melody, 2.0, 4.0), 16.0, [](double, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.5f;
        c.size   = 0.85f;
        c.decay  = 0.91f;
        c.absorb = 0.75f;
    });
    // Pre-Delay: steps through its range on claps, then a fast sweep on a held
    // chord (tape-like pitch bend of what is in the buffer, no clicks).
    Render(dir + "/predelay.wav", Repeat(clap, 1.0, 16.0), 19.0, [](double t, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.5f;
        c.size   = 0.4f;
        c.decay  = 0.45f;
        c.absorb = 0.35f;
        if(t < 10.0)
            c.predelay = static_cast<float>(static_cast<int>(t / 2.0)) / 4.f;
        else
            c.predelay = static_cast<float>(0.5 + 0.45 * std::sin(2 * 3.14159265 * 0.7 * (t - 10.0)));
    });
    // Tilt: centre -> fully dark -> fully bright -> centre on a melody.
    Render(dir + "/tilt.wav", Repeat(melody, 2.0, 14.0), 17.0, [](double t, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.5f;
        c.size   = 0.85f;
        c.decay  = 0.7f;
        c.absorb = 0.4f;
        c.tilt   = static_cast<float>(0.5 - 0.5 * std::sin(2 * 3.14159265 * t / 14.0));
    });
    // Infinite hold: play into it, then it sustains.
    Render(dir + "/hold.wav", Repeat(melody, 2.0, 4.0), 16.0, [](double, aether::Controls& c) {
        c       = aether::Controls{};
        c.mix   = 0.5f;
        c.size  = 0.85f;
        c.decay = 0.91f;
    });
    // Modulation in a small room, 4 s each: none (metallic modes), sine
    // medium, random medium, random slow. Claps make the ringing audible.
    Render(dir + "/mod_small_room.wav", Repeat(clap, 1.0, 15.0), 17.0, [](double t, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.6f;
        c.size   = 0.25f;
        c.decay  = 0.65f;
        c.absorb = 0.3f;
        const int   k         = static_cast<int>(t / 4.0) % 4;
        const float depths[4] = {0.5f, 0.15f, 0.85f, 0.85f};
        const float speeds[4] = {kSpeedMed, kSpeedMed, kSpeedMed, kSpeedSlow};
        c.depth               = depths[k];
        c.speed               = speeds[k];
    });
    // Depth sweep on a hall: centre -> fully left (sine chorus) -> centre ->
    // fully right (random, then shimmer in the last part).
    Render(dir + "/mod_depth_sweep.wav", Repeat(melody, 2.0, 22.0), 26.0, [](double t, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.5f;
        c.size   = 0.8f;
        c.decay  = 0.75f;
        c.absorb = 0.35f;
        c.speed  = kSpeedMed;
        if(t < 6.0)
            c.depth = static_cast<float>(0.5 - 0.5 * t / 6.0);
        else if(t < 12.0)
            c.depth = static_cast<float>(0.5 * (t - 6.0) / 6.0);
        else
            c.depth = static_cast<float>(std::fmin(1.0, 0.5 + 0.5 * (t - 12.0) / 10.0));
    });
    // Speed knob swept from fully CCW to fully CW (0.5 .. 256 Hz) over 14 s
    // and back, first with the sine LFOs, then with the random motion.
    Render(dir + "/mod_speed.wav", Repeat(chord, 2.5, 28.0), 32.0, [](double t, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.5f;
        c.size   = 0.8f;
        c.decay  = 0.75f;
        c.absorb = 0.35f;
        c.depth  = t < 15.0 ? 0.08f : 0.88f;
        const double u = std::fmod(t, 15.0) / 7.0;
        c.speed  = static_cast<float>(u < 1.0 ? u : std::fmax(0.0, 2.0 - u));
    });
    // Shimmer: a melody into a large space with Depth fully CW.
    Render(dir + "/shimmer.wav", Repeat(melody, 2.0, 8.0), 20.0, [](double, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.5f;
        c.size   = 0.9f;
        c.decay  = 0.8f;
        c.absorb = 0.35f;
        c.depth  = 1.f;
    });
    // Reverse: a melody played backwards in ~200 ms segments into a small
    // room (wet only, like the "reverse" example setting but with a tail).
    Render(dir + "/reverse_melody.wav", Repeat(melody, 3.0, 9.0), 14.0, [](double, aether::Controls& c) {
        c          = aether::Controls{};
        c.mix      = 1.f;
        c.size     = 0.3f;
        c.decay    = 0.45f;
        c.absorb   = 0.3f;
        c.predelay = 0.65f;
        c.reverse  = true;
    });
    // Reverse segment length: 42 / 95 / 220 / 500 ms (Pre-Delay knob), 4 s
    // each, chords into a hall.
    Render(dir + "/reverse_lengths.wav", Repeat(chord, 1.0, 16.0), 19.0, [](double t, aether::Controls& c) {
        c          = aether::Controls{};
        c.mix      = 0.7f;
        c.size     = 0.75f;
        c.decay    = 0.6f;
        c.absorb   = 0.35f;
        c.predelay = static_cast<float>(std::fmin(3, static_cast<int>(t / 4.0))) / 3.f;
        c.reverse  = true;
    });
    // Drums in a room, Reverse latched on and off every two bars (gate-like).
    const auto drums = MakeDrums(kSr).audio;
    Render(dir + "/reverse_toggle.wav", Repeat(drums, 3.75, 15.0), 18.0, [](double t, aether::Controls& c) {
        c          = aether::Controls{};
        c.mix      = 0.5f;
        c.size     = 0.5f;
        c.decay    = 0.5f;
        c.absorb   = 0.6f;
        c.predelay = 0.55f;
        c.reverse  = (static_cast<int>(t / 3.75) % 2) != 0;
    });
    // Shimmer on hold: one chord becomes an endless rising drone.
    Render(dir + "/shimmer_drone.wav", chord, 24.0, [](double, aether::Controls& c) {
        c        = aether::Controls{};
        c.mix    = 0.6f;
        c.size   = 0.9f;
        c.decay  = 0.91f;
        c.absorb = 0.45f;
        c.depth  = 1.f;
        c.speed  = kSpeedSlow;
    });
    // Character on a bloom drone: one chord, Decay fully CW; the mode steps
    // Clean -> Warm -> Drive every 8 s, then back to Clean.
    Render(dir + "/character_bloom.wav", chord, 32.0, [](double t, aether::Controls& c) {
        c           = aether::Controls{};
        c.mix       = 0.7f;
        c.size      = 0.7f;
        c.decay     = 1.f;
        c.absorb    = 0.45f;
        c.character = static_cast<int>(t / 8.0) % 3;
    });
    // Character on hot drums in a room: Clean, Warm, Drive for two bars each.
    auto hot = Repeat(drums, 3.75, 22.5);
    for(auto* ch : {&hot.l, &hot.r})
        for(auto& v : *ch)
            v *= 2.f;
    Render(dir + "/character_drums.wav", hot, 24.0, [](double t, aether::Controls& c) {
        c           = aether::Controls{};
        c.mix       = 0.5f;
        c.size      = 0.55f;
        c.decay     = 0.8f;
        c.absorb    = 0.35f;
        c.character = static_cast<int>(t / 7.5) % 3;
    });
}
} // namespace

int main(int argc, char** argv)
{
    aether::EnableDesktopFlushToZero();
    std::string out_dir = "renders", only_preset, only_signal, input_path;
    bool        demos = true, dry = true;
    for(int i = 1; i < argc; i++)
    {
        const std::string a    = argv[i];
        auto              next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if(a == "--out")
            out_dir = next();
        else if(a == "--preset")
            only_preset = next();
        else if(a == "--signal")
            only_signal = next();
        else if(a == "--input")
            input_path = next();
        else if(a == "--no-demos")
            demos = false;
        else if(a == "--no-dry")
            dry = false;
        else if(a == "--web-signals")
        {
            const std::string dir = next();
            MakeDir(dir);
            for(const auto& sig : AllSignals(kSr))
                if(!WriteWav16Mono(dir + "/" + sig.name + ".wav", sig.audio.l, kSr))
                    return 1;
            // Near-silent loop (±1 LSB, about -96 dBFS) for the page's media
            // element: playing it puts iOS into the "playback" audio session,
            // so the ring/silent switch no longer mutes Web Audio.
            std::vector<float> quiet(static_cast<size_t>(kSr / 2));
            uint32_t seed = 22222u;
            for(auto& v : quiet)
            {
                seed = seed * 1664525u + 1013904223u;
                v    = static_cast<float>(static_cast<int>((seed >> 16) % 3u) - 1) / 32767.f;
            }
            if(!WriteWav16Mono(dir + "/silence.wav", quiet, kSr))
                return 1;
            return 0;
        }
        else if(a == "--list")
        {
            std::printf("presets:\n");
            for(const auto& p : AllPresets())
                std::printf("  %-13s %s\n", p.name.c_str(), p.description.c_str());
            std::printf("signals:\n");
            for(const auto& s : AllSignals(kSr))
                std::printf("  %-13s %s\n", s.name.c_str(), s.description.c_str());
            return 0;
        }
        else
        {
            std::printf("unknown option %s (see source header for usage)\n", a.c_str());
            return 2;
        }
    }

    std::vector<TestSignal> signals;
    if(!input_path.empty())
    {
        TestSignal t;
        int        sr = 0;
        if(!ReadWav(input_path, t.audio, sr))
        {
            std::printf("cannot read %s\n", input_path.c_str());
            return 1;
        }
        if(sr != kSr)
            std::printf("warning: %s is %d Hz, rendered as 48 kHz\n", input_path.c_str(), sr);
        const size_t slash = input_path.find_last_of('/');
        t.name = input_path.substr(slash == std::string::npos ? 0 : slash + 1);
        t.name = t.name.substr(0, t.name.find_last_of('.'));
        signals.push_back(t);
        demos = dry = false;
    }
    else
    {
        for(auto& s : AllSignals(kSr))
            if(only_signal.empty() || s.name == only_signal)
                signals.push_back(s);
    }

    MakeDir(out_dir);
    if(dry)
    {
        MakeDir(out_dir + "/dry");
        for(const auto& s : signals)
            WriteWav24(out_dir + "/dry/" + s.name + ".wav", s.audio, kSr);
    }

    for(const auto& p : AllPresets())
    {
        if(!only_preset.empty() && p.name != only_preset)
            continue;
        std::printf("%s – %s\n", p.name.c_str(), p.description.c_str());
        MakeDir(out_dir + "/" + p.name);
        for(const auto& s : signals)
        {
            const double len = static_cast<double>(s.audio.Frames()) / kSr + TailSeconds(p.c);
            const auto   c   = p.c;
            Render(out_dir + "/" + p.name + "/" + s.name + ".wav", s.audio, len,
                   [c](double, aether::Controls& out) { out = c; });
        }
    }

    if(demos && only_preset.empty() && only_signal.empty())
        RenderDemos(out_dir + "/demos");
    return 0;
}
