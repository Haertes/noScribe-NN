// Aether Versio – WebAssembly wrapper for the browser test page (web/).
// Exposes the very same aether::Engine that runs on the module.
#include <cstdint>
#include <cstring>

#include "engine.h"

namespace
{
constexpr int kMaxFrames = 128;

alignas(16) float g_arena[aether::Engine::MemoryFloats()];
aether::Engine   g_engine;
aether::Controls g_controls;
float            g_in_l[kMaxFrames], g_in_r[kMaxFrames];
float            g_out_l[kMaxFrames], g_out_r[kMaxFrames];
uint32_t         g_noise = 22222u;

// WebAssembly cannot flush denormals to zero, and denormal arithmetic can be
// very slow on the host CPU. A noise floor at -240 dBFS keeps the decaying
// tail out of the denormal range; it is far below anything audible.
inline float TinyNoise()
{
    g_noise = g_noise * 1664525u + 1013904223u;
    return static_cast<float>(static_cast<int32_t>(g_noise)) * (1e-12f / 2147483648.f);
}
} // namespace

#define AV_EXPORT(name) extern "C" __attribute__((export_name(#name)))

AV_EXPORT(av_init) int av_init(float sample_rate)
{
    std::memset(g_arena, 0, sizeof g_arena);
    aether::EnableDesktopFlushToZero();
    return g_engine.Init(sample_rate, g_arena, aether::Engine::MemoryFloats()) ? 1 : 0;
}

AV_EXPORT(av_in_l) float* av_in_l() { return g_in_l; }
AV_EXPORT(av_in_r) float* av_in_r() { return g_in_r; }
AV_EXPORT(av_out_l) float* av_out_l() { return g_out_l; }
AV_EXPORT(av_out_r) float* av_out_r() { return g_out_r; }

// 0 mix, 1 size, 2 decay, 3 predelay, 4 absorb, 5 tilt, 6 depth,
// 7 speed (0..2), 8 character (0..2), 9 reverse (0/1)
AV_EXPORT(av_set) void av_set(int id, float v)
{
    switch(id)
    {
        case 0: g_controls.mix = v; break;
        case 1: g_controls.size = v; break;
        case 2: g_controls.decay = v; break;
        case 3: g_controls.predelay = v; break;
        case 4: g_controls.absorb = v; break;
        case 5: g_controls.tilt = v; break;
        case 6: g_controls.depth = v; break;
        case 7: g_controls.speed = static_cast<int>(v); break;
        case 8: g_controls.character = static_cast<int>(v); break;
        case 9: g_controls.reverse = v > 0.5f; break;
        default: break;
    }
}

AV_EXPORT(av_process) void av_process(int frames)
{
    if(frames <= 0 || frames > kMaxFrames)
        return;
    for(int i = 0; i < frames; i++)
    {
        g_in_l[i] += TinyNoise();
        g_in_r[i] += TinyNoise();
    }
    g_engine.Process(g_in_l, g_in_r, g_out_l, g_out_r, static_cast<size_t>(frames), g_controls);
}

// 0 peak L, 1 peak R, 2 nominal T60 (s, inf on hold), 3 AGC gain,
// 4 loop RMS, 5 fault count, 6 recovering, 7 nominal T60 above the damping corner,
// 8 output limiter gain
AV_EXPORT(av_tele) float av_tele(int id)
{
    const aether::Telemetry& t = g_engine.GetTelemetry();
    switch(id)
    {
        case 0: return t.out_peak[0];
        case 1: return t.out_peak[1];
        case 2: return t.t60;
        case 3: return t.agc_gain;
        case 4: return t.loop_rms;
        case 5: return static_cast<float>(t.faults);
        case 6: return t.recovering ? 1.f : 0.f;
        case 7: return t.t60_hf;
        case 8: return t.limiter_gain;
        case 9: return static_cast<float>(t.mod_kind);
        case 10: return t.mod_amount;
        case 11: return t.shimmer;
        case 12: return t.mod_signal;
        case 13: return t.mod_led;
        case 14: return t.reverse;
        case 15: return t.reverse_phase;
        default: return 0.f;
    }
}
