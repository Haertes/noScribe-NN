// Aether Versio – FPU configuration for the STM32H7 (Cortex-M7).
//
// Flush-to-zero (FZ) and default-NaN (DN) make denormal handling deterministic
// and identical to the desktop build. Important detail: on Cortex-M, exception
// handlers do NOT inherit the thread-mode FPSCR. On exception entry the FPSCR is
// loaded from FPDSCR. libDaisy runs the audio callback inside the SAI DMA
// interrupt, so FPDSCR must be configured as well, otherwise the whole DSP
// would run without flush-to-zero.
#pragma once

#include "stm32h7xx.h"

namespace aether
{
inline void EnableFlushToZero()
{
    constexpr uint32_t kFZ = 1u << 24; // flush-to-zero
    constexpr uint32_t kDN = 1u << 25; // default NaN
    __set_FPSCR(__get_FPSCR() | kFZ | kDN);
    FPU->FPDSCR = FPU->FPDSCR | kFZ | kDN;
    __DSB();
    __ISB();
}
} // namespace aether
