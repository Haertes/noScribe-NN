# Aether Versio

Eine Reverb-Firmware für die Versio-Plattform von Noise Engineering
(Desmodus Versio und Geschwister, Daisy Seed / STM32H7).

Ein einziger, modeloser Algorithmus wandert stufenlos von winzigen Räumen bis
zu riesigen Hallen, von Room über Hall und Plate bis zu schwebenden,
shimmerartigen Flächen. Bei maximalem Decay kippt er kontrolliert in
Selbstoszillation und Drones. Bedient wird alles über Regler.

> **Status:** in Entwicklung. Fertig: Schritt 1 (Hardware-Test), Schritt 2
> (FDN-Kern mit Size und Decay inkl. Hold und Bloom, Mix) und Schritt 3
> (Absorb: Diffusion, Dämpfung, Eingangsdiffusor, frühe Reflexionen) und
> Schritt 4 (Pre-Delay), Schritt 5 (Tilt, Ausgangslimiter) und Schritt 6
> (Modulation: Sinus-Chorus, Zufallsbewegung, Oktav-Shimmer, drei Tempi,
> Modulations-LED), Schritt 7 (Reverse: Pre-Delay-Puffer rückwärts in
> 42–500-ms-Stücken, Taster rastet, Gate schaltet zusätzlich) und Schritt 8
> (Charakter: Clean, Warm, Drive als Sättigung in der Schleife mit 2×
> Oversampling). Feinschliff nach Hörtest und das vollständige Handbuch
> folgen in Schritt 9.

## Inspiration

Klanglich und konzeptionell inspiriert vom Make Noise **Erbe-Verb**
(Algorithmus von Tom Erbe/SoundHack) und dessen öffentlich beschriebenen
Prinzipien (ICMC-Paper 2015, Handbuch). Aether Versio ist eine eigenständige
Implementierung und steht in keiner Verbindung zu Make Noise, SoundHack oder
Noise Engineering. „Erbe-Verb“ ist eine Marke von Make Noise; „Versio“ und
„Desmodus“ sind Bezeichnungen von Noise Engineering.

## Bedienung (geplant)

| Panel (Desmodus-Beschriftung) | Aether Versio |
|---|---|
| Blend | Mix (Dry/Wet, equal-power) |
| Regen | Decay (kurz → unendlich → Bloom/Drone) |
| Size | Size (winzig → riesig) |
| Dense | Absorb (Diffusion → Dämpfung) |
| Tone | Tilt (bipolar, Mitte = neutral) |
| Index | Depth (Mitte = aus, links zyklisch, rechts zufällig, ganz rechts Shimmer) |
| Speed | Pre-Delay (7–500 ms) |
| LIM / DST / SHM | Charakter: Clean / Warm / Drive |
| BND / LRP / JMP | Modulation: langsam / mittel / schnell |
| FSU-Taster / FSU-Gate | Reverse (Taster schaltet um, Gate high = Reverse) |

## Projekt

```
dsp/        hardwareunabhängiger DSP-Kern (C++17)
firmware/   aether/ (Reverb), hwtest/ (Hardware-Test), common/
desktop/    Desktop-Renderer und Tests (CMake), nutzt denselben DSP-Kern
web/        Hörtest-Seite im Browser (DSP-Kern als WebAssembly)
docs/       Setup, Flashen, Recherche, Hardware-Test
lib/        libDaisy, DaisySP (Git-Submodule)
```

- Toolchain auf dem Mac: [docs/setup-macos.md](docs/setup-macos.md)
- Flashen und Rückkehr zu Desmodus: [docs/flashing.md](docs/flashing.md)
- Hardware-Test: [docs/hwtest.md](docs/hwtest.md)
- Recherche: [docs/research.md](docs/research.md)
- Hörleitfaden zu den einzelnen Schritten: [docs/listening-guide.md](docs/listening-guide.md)

```sh
git clone --recurse-submodules <URL> aether-versio && cd aether-versio
make          # Bibliotheken, Firmwares, Desktop-Tools
make test     # automatische Tests
```

### Desktop-Renderer

`build/desktop/aether_render` schickt Testsignale (Impuls, Clap, Akkord,
Rauschen, Melodie, Drums) durch dieselbe DSP-Engine wie die Firmware, mit den
Beispiel-Settings als Presets (`--list` zeigt alle):

```sh
build/desktop/aether_render                    # alles nach renders/
build/desktop/aether_render --preset hall      # nur ein Preset
build/desktop/aether_render --input mein.wav   # eigene Datei (48 kHz)
```

`renders/dry/` enthält die trockenen Testsignale für A/B-Aufnahmen durch
andere Hallgeräte.

### Hörtest im Browser

`make web` baut `build/web/`: eine Seite, auf der der DSP-Kern als
WebAssembly in einem AudioWorklet läuft, mit Reglern, Presets, Testsignalen,
eigenen Dateien und Spektrogramm. Lokal öffnen mit einem beliebigen
Webserver, zum Beispiel `python3 -m http.server -d build/web`. Benötigt
clang mit dem Ziel `wasm32-wasi` und einen WASI-Sysroot
(`WASI_SYSROOT=...`).

## Lizenz

MIT (siehe [LICENSE](LICENSE)). libDaisy und DaisySP stehen unter MIT-Lizenz.
