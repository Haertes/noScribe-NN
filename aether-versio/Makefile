# Aether Versio – top-level convenience Makefile
#
#   make            build libraries, both firmwares and the desktop tools
#   make firmware   build the reverb firmware   -> firmware/aether/build/aether_versio.bin
#   make hwtest     build the hardware test     -> firmware/hwtest/build/aether_hwtest.bin
#   make desktop    build the desktop renderer/analyzer (CMake)
#   make test       run the automated desktop tests
#   make web        build the browser test page   -> build/web/ (needs clang
#                   with the wasm32-wasi target and a WASI sysroot)
#   make program         flash the reverb firmware via dfu-util (module in DFU mode!)
#   make program-hwtest  flash the hardware test firmware via dfu-util
#
# See docs/setup-macos.md and docs/flashing.md.

LIBDAISY_DIR := lib/libDaisy
DAISYSP_DIR  := lib/DaisySP
DESKTOP_BUILD := build/desktop
CMAKE_BUILD_TYPE ?= Release

.PHONY: all libs firmware hwtest desktop test web program program-hwtest clean distclean

all: firmware hwtest desktop

# libDaisy is built size-optimised (-Os): saves ~18 KB of the 128 KB
# internal flash compared with its default -O3. Our DSP code is -O3.
libs:
	$(MAKE) -C $(LIBDAISY_DIR) OPT=-Os
	$(MAKE) -C $(DAISYSP_DIR)

firmware: libs
	$(MAKE) -C firmware/aether

hwtest: libs
	$(MAKE) -C firmware/hwtest

desktop:
	cmake -S desktop -B $(DESKTOP_BUILD) -DCMAKE_BUILD_TYPE=$(CMAKE_BUILD_TYPE)
	cmake --build $(DESKTOP_BUILD) --parallel

test: desktop
	ctest --test-dir $(DESKTOP_BUILD) --output-on-failure

# Browser test page: the same DSP core compiled to WebAssembly.
WASM_CXX     ?= clang++
WASI_SYSROOT ?= /usr
WEB_BUILD    := build/web
web: desktop
	mkdir -p $(WEB_BUILD)
	$(WASM_CXX) --target=wasm32-wasi --sysroot=$(WASI_SYSROOT) -std=c++17 -O3 \
	  -ffp-contract=fast -fno-math-errno -fno-exceptions -fno-rtti -Wall -Wextra \
	  -Idsp -nostartfiles -Wl,--no-entry -Wl,--strip-debug \
	  -o $(WEB_BUILD)/aether.wasm web/aether_wasm.cpp $(wildcard dsp/*.cpp)
	cp web/index.html web/worklet.js $(WEB_BUILD)/
	$(DESKTOP_BUILD)/aether_render --web-signals $(WEB_BUILD)/signals

program: firmware
	$(MAKE) -C firmware/aether program-dfu

program-hwtest: hwtest
	$(MAKE) -C firmware/hwtest program-dfu

clean:
	$(MAKE) -C firmware/aether clean
	$(MAKE) -C firmware/hwtest clean
	rm -rf $(DESKTOP_BUILD)

distclean: clean
	$(MAKE) -C $(LIBDAISY_DIR) clean
	$(MAKE) -C $(DAISYSP_DIR) clean
