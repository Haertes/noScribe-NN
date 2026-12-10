# Toolchain auf dem Mac einrichten

Getestet wird das Projekt mit ARM GNU Toolchain 13.2 (Linux-Container) und
Apple-Clang (Desktop-Tools). libDaisy selbst wird in seiner CI mit GCC 9 bis
zur jeweils neuesten ARM-GNU-Version gebaut, Apple Silicon und Intel sind gleichermaßen ok.

## 1. Grundlagen

```sh
xcode-select --install            # Apple Command Line Tools (clang, git, make)
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
```

## 2. ARM-Compiler, dfu-util, CMake

```sh
brew install --cask gcc-arm-embedded    # offizielle ARM GNU Toolchain inkl. newlib
brew install dfu-util cmake
arm-none-eabi-gcc --version              # muss eine Version ausgeben
```

**Wichtig:** Nicht die Formel `brew install arm-none-eabi-gcc` verwenden. Ihr
fehlt die C-Bibliothek newlib, und das Linken bricht dann mit Fehlern wie
`cannot find -lc` oder `nano.specs not found` ab. Falls sie schon installiert
ist: `brew uninstall arm-none-eabi-gcc`.

Falls `arm-none-eabi-gcc` nach der Installation nicht gefunden wird, den Pfad
ergänzen (Version im Pfad ggf. anpassen):

```sh
ls /Applications/ArmGNUToolchain/
echo 'export PATH="/Applications/ArmGNUToolchain/<VERSION>/arm-none-eabi/bin:$PATH"' >> ~/.zshrc
```

Falls macOS die Compiler-Programme blockiert („kann nicht geöffnet werden, da
der Entwickler nicht verifiziert werden kann“):

```sh
xattr -dr com.apple.quarantine /Applications/ArmGNUToolchain
```

## 3. Projekt holen und bauen

```sh
git clone --recurse-submodules <URL-des-Repos> aether-versio
cd aether-versio
make            # libDaisy (-Os), DaisySP, beide Firmwares, Desktop-Tools
make test       # automatische Desktop-Tests
```

Am Ende von `make firmware` steht die Speicherbelegung, z. B.
`FLASH: 61612 B 128 KB 47.01%`. Die Firmware-Dateien liegen unter
`firmware/aether/build/aether_versio.bin` und
`firmware/hwtest/build/aether_hwtest.bin`.

Falls die Submodule fehlen (`No rule to make target ... stm32h7xx_hal.o`):

```sh
git submodule update --init --recursive
```

## 4. dfu-util prüfen

Modul im DFU-Modus anschließen (siehe [flashing.md](flashing.md)), dann:

```sh
dfu-util --list
```

Erwartet wird eine Zeile mit `[0483:df11]` und `@Internal Flash`. Wenn nichts
erscheint, liegt es fast immer am Kabel (reines Ladekabel), an einem USB-Hub
oder daran, dass der DFU-Modus nicht aktiv ist. Alternativ funktioniert der
Electrosmith Web Programmer in Chrome (siehe flashing.md).
