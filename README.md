# Aether Versio

Eine Reverb-Firmware für die Versio-Plattform von Noise Engineering
(Desmodus Versio und Geschwister, Daisy Seed / STM32H7).

Ein einziger, modeloser Algorithmus wandert stufenlos von winzigen Räumen bis
zu riesigen Hallen, von Room über Hall und Plate bis zu schwebenden,
shimmerartigen Flächen. Bei maximalem Decay kippt er kontrolliert in
Selbstoszillation und Drones. Bedient wird alles über Regler.

> **Status:** in Entwicklung. Schritt 1 (Hardware-Test) ist fertig; der Reverb
> folgt schrittweise. Das vollständige Handbuch entsteht in Schritt 9.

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
docs/       Setup, Flashen, Recherche, Hardware-Test
lib/        libDaisy, DaisySP (Git-Submodule)
```

- Toolchain auf dem Mac: [docs/setup-macos.md](docs/setup-macos.md)
- Flashen und Rückkehr zu Desmodus: [docs/flashing.md](docs/flashing.md)
- Hardware-Test: [docs/hwtest.md](docs/hwtest.md)
- Recherche: [docs/research.md](docs/research.md)

```sh
git clone --recurse-submodules <URL> aether-versio && cd aether-versio
make          # Bibliotheken, Firmwares, Desktop-Tools
make test     # automatische Tests
```

## Lizenz

MIT (siehe [LICENSE](LICENSE)). libDaisy und DaisySP stehen unter MIT-Lizenz.
