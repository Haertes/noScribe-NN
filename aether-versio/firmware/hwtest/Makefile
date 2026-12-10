# Aether Versio – hardware test firmware (Step 1)
TARGET = aether_hwtest

LIBDAISY_DIR = ../../lib/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core

CPP_SOURCES = main.cpp
C_INCLUDES += -I../common

# Internal flash at 0x08000000, no Daisy bootloader (same region as the
# original Noise Engineering firmware -> trivial way back).
APP_TYPE = BOOT_NONE
OPT = -Os
CPP_STANDARD = -std=gnu++17

include $(SYSTEM_FILES_DIR)/Makefile

# Treat libDaisy/DaisySP headers as system headers so that our stricter
# warning flags only apply to our own code.
C_INCLUDES := $(patsubst -I$(LIBDAISY_DIR)%,-isystem$(LIBDAISY_DIR)%,$(C_INCLUDES))

CPPFLAGS += -Wextra -Wdouble-promotion -Wshadow
