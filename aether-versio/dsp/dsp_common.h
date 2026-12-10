// Aether Versio – common DSP helpers (hardware independent).
//
// Everything in dsp/ must compile both for the STM32H7 firmware and for the
// desktop test tools. No libDaisy includes, no allocation, no exceptions.
#pragma once

#include <cstdint>
#include <cstring>

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__)
#include <xmmintrin.h>
#endif

// Number of feedback delay lines. 4 like the inspiration (default); 8 can be
// built for comparison (-DAETHER_FDN_LINES=8, desktop renders only).
#ifndef AETHER_FDN_LINES
#define AETHER_FDN_LINES 4
#endif

namespace aether
{
constexpr int kFdnLines = AETHER_FDN_LINES;
static_assert(kFdnLines == 4 || kFdnLines == 8, "AETHER_FDN_LINES must be 4 or 8");

constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float Clamp(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

inline float Lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

// True if x is neither NaN nor +-Inf. Uses the bit pattern so that it keeps
// working even if a translation unit is ever compiled with -ffast-math.
inline bool IsFinite(float x)
{
    uint32_t bits;
    std::memcpy(&bits, &x, sizeof bits);
    return (bits & 0x7f800000u) != 0x7f800000u;
}

// Enables flush-to-zero / denormals-are-zero for the *calling thread* on the
// desktop. The firmware uses firmware/common/fpu_setup.h instead (which also
// covers interrupt context).
inline void EnableDesktopFlushToZero()
{
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__)
    _mm_setcsr(_mm_getcsr() | 0x8040u); // FTZ | DAZ
#elif defined(__aarch64__) && !defined(AETHER_FIRMWARE)
    uint64_t fpcr;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    fpcr |= (1ull << 24); // FZ
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
#endif
}
} // namespace aether
