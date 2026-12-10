# Aether Versio – reverb firmware
TARGET = aether_versio

LIBDAISY_DIR = ../../lib/libDaisy
DAISYSP_DIR  = ../../lib/DaisySP
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
DSP_DIR = ../../dsp

DSP_SOURCES := $(wildcard $(DSP_DIR)/*.cpp)
CPP_SOURCES  = main.cpp $(DSP_SOURCES)
C_INCLUDES  += -I../common -I$(DSP_DIR)

# Internal flash at 0x08000000, no Daisy bootloader (same region as the
# original Noise Engineering firmware -> trivial way back).
APP_TYPE = BOOT_NONE
# Size-optimised by default (128 KB flash); the DSP objects get -O3 below.
OPT = -Os
CPP_STANDARD = -std=gnu++17

include $(SYSTEM_FILES_DIR)/Makefile

# Treat libDaisy/DaisySP headers as system headers so that our stricter
# warning flags only apply to our own code.
C_INCLUDES := $(patsubst -I$(LIBDAISY_DIR)%,-isystem$(LIBDAISY_DIR)%,$(C_INCLUDES))
C_INCLUDES := $(patsubst -I$(DAISYSP_DIR)%,-isystem$(DAISYSP_DIR)%,$(C_INCLUDES))

CPPFLAGS += -Wextra -Wdouble-promotion -Wshadow -DAETHER_FIRMWARE=1

# DSP core: speed-optimised, FMA contraction allowed, no -ffast-math
# (keeps IEEE semantics; NaN/Inf checks use bit tests anyway).
DSP_OBJECTS := $(addprefix $(BUILD_DIR)/,$(notdir $(DSP_SOURCES:.cpp=.o)))
$(DSP_OBJECTS): OPT = -O3 -ffp-contract=fast -fno-math-errno
