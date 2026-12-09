# Aether Versio

Eine Reverb-Firmware für die Versio-Plattform von Noise Engineering
(Desmodus Versio und Geschwister, Daisy Seed / STM32H7).

Ein einziger, modeloser Algorithmus wandert stufenlos von winzigen Räumen bis
zu riesigen Hallen, von Room über Hall und Plate bis zu schwebenden,
shimmerartigen Flächen. Bei maximalem Decay kippt er kontrolliert in
Selbstoszillation und Drones. Bedient wird alles über Regler, ohne Menüs und
ohne Modi.

> **Status:** Alle neun Entwicklungsschritte sind umgesetzt und automatisch
> getestet. Es fehlen noch zwei Dinge:
> - der Abgleich mit dem echten Modul: Regler-Reihenfolge,
>   Schalterrichtung, LED-Reihenfolge und Gate-Polarität kommen aus dem
>   Hardware-Test (`docs/hwtest.md`) und stehen bis dahin vorläufig in
>   `firmware/common/hw_map.h`;
> - der Feinschliff nach Hörtests.

## Inspiration

Klanglich und konzeptionell inspiriert vom Make Noise **Erbe-Verb**
(Algorithmus von Tom Erbe/SoundHack) und dessen öffentlich beschriebenen
Prinzipien (ICMC-Paper 2015, Handbuch). Aether Versio ist eine eigenständige
Implementierung und steht in keiner Verbindung zu Make Noise, SoundHack oder
Noise Engineering. „Erbe-Verb“ ist eine Marke von Make Noise; „Versio“ und
„Desmodus“ sind Bezeichnungen von Noise Engineering.

## Handbuch

Reglerstellungen sind als Uhrzeit angegeben: ganz links = 7 Uhr,
Mitte = 12 Uhr, ganz rechts = 5 Uhr.

Jeder CV-Eingang addiert sich zu seinem Regler: Der Regler setzt den
Ausgangspunkt, die CV schiebt von dort weiter (etwa 0–5 V über den ganzen
Weg).

### Übersicht

| Panel (Desmodus-Beschriftung) | Aether Versio |
|---|---|
| Blend | **Mix** |
| Regen | **Decay** |
| Size | **Size** |
| Dense | **Absorb** |
| Tone | **Tilt** (bipolar) |
| Index | **Depth** (bipolar) |
| Speed | **Pre-Delay** (mit Reverse: Stücklänge) |
| Schalter LIM / DST / SHM | **Charakter**: Clean / Warm / Drive |
| Schalter BND / LRP / JMP | **Modulation**: langsam / mittel / schnell |
| FSU-Taster / FSU-Gate | **Reverse** |

### Regler

**Size: Raumgröße.**
- Die mittlere Länge der 8 Verzögerungsleitungen läuft exponentiell von
  1,5 ms („Sarg“) bis 150 ms („Himmel“); 12 Uhr = 15 ms.
- Alle Leitungen, Diffusoren und frühen Reflexionen skalieren gemeinsam.
  Langsames Drehen lässt deshalb alle Tonhöhen zusammen gleiten:
  koordinierter Doppler, wie bei einem Bandecho.
- Auch schnelle Sprünge per CV gleiten, sie knacken nicht.
- Sehr kleine Größen klingen bewusst metallisch und kammartig: ein
  stimmbarer Resonator.

**Decay: Nachhallzeit.**
- **Bis knapp 4 Uhr:** endlicher Hall. Ungefähre Werte bei Size 12–3 Uhr
  und Absorb links (größere Räume klingen länger):
  10 Uhr ≈ 0,8–1,3 s, 12 Uhr ≈ 1,3–2,3 s, 2 Uhr ≈ 3,5–6 s.
- **Knapp 4 Uhr bis gut 4 Uhr:** **Hold**. Die Schleife verliert nichts
  mehr, der Hall steht unendlich, und neues Material schichtet sich darüber.
- **Darüber bis Rechtsanschlag:** **Bloom**. Die Schleife verstärkt (bis
  ×1,2 pro Umlauf), der Hall schwillt an und kippt in einen Drone. Eine
  Regelung und die Sättigung (siehe Charakter) halten ihn begrenzt.
- **Klang:** Absorb und Charakter färben den Drone. Über Size gleitet seine
  Tonhöhe.

**Absorb: Diffusion, dann Dämpfung.**
- **7 bis 10 Uhr:** Die Diffusion steigt. Links hört man einzelne, klare
  Echos; bei 10 Uhr ist der Einsatz dicht und weich. Es gibt keine
  Dämpfung.
- **10 bis 5 Uhr:** Die Dämpfung steigt. Die Höhen klingen schneller ab
  (Eckfrequenz 10 kHz → 1,2 kHz), und der ganze Hall wird bis zu einem
  Viertel kürzer.
- **Auch Hold und Bloom** dunkeln mit Dämpfung über die Zeit ab.

**Pre-Delay: Abstand zwischen Signal und Hall.**
- Exponentiell von 7 bis 500 ms; 12 Uhr ≈ 60 ms.
- Schnelles Drehen verbiegt die Tonhöhe des Halls wie bei einem Band. Das
  trockene Signal bleibt unverzögert.
- Mit Reverse stellt derselbe Regler die Stücklänge ein (siehe Reverse).

**Tilt: Klangwaage nur für den Hall.**
- **12 Uhr:** neutral, mit einer kleinen Totzone.
- **Nach links:** dunkler und voller (Tiefen bis +12 dB, Höhen bis −18 dB).
- **Nach rechts:** heller und schlanker.
- Eine grobe Lautheitskorrektur hält die Lautstärke ungefähr gleich.

**Mix: trocken / nass, equal-power.**
- 7 Uhr ist rein trocken, 5 Uhr rein nass.
- Dahinter sitzt ein Stereo-Limiter ab −2 dBFS. Er hält den Ausgang unter
  −0,5 dBFS, auch bei Bloom und Drive.

**Depth: Modulation der Leitungslängen, bipolar.**
- **12 Uhr ± ein Hauch:** aus.
- **Nach links:** zyklisch. Jede der 8 Leitungen hat einen eigenen, leicht
  verstimmten Sinus-LFO: ein vielstimmiger Chorus, bis ±17 Cent.
- **Nach rechts:** zufällig. Weiche Zufallsbewegungen lassen den Raum
  atmen, bei viel Depth wird es körnig; bis ±27 Cent.
- **Ab etwa 4 Uhr** kommt der **Shimmer** dazu, eine Oktave nach oben in
  der Rückkopplung. Bis zum Rechtsanschlag wächst er zu einer steigenden
  Kaskade aus Oktaven.

### Schalter und Taster

**Modulation (BND / LRP / JMP):** Tempo der Depth-Modulation.
- langsam 0,5 Hz, mittel 7 Hz, schnell 45 Hz.
- Die Tonhöhenschwankung ist in allen drei Stellungen gleich groß. Schnell
  wirkt deshalb glättend und schimmernd, langsam schwebend.
- Umschalten gleitet, es springt nicht.

**Charakter (LIM / DST / SHM):** Wie die Schleife laute Signale begrenzt.
- **Leise Signale** klingen in allen Stellungen identisch.
- **Clean:** Eine obertonfreie Regelung hält den Pegel. Für saubere Räume und
  klare Drones.
- **Warm:** weiche, unsymmetrische Sättigung, vor allem der 2. Oberton.
  Hörbar bei Hold, Bloom und lauten Fahnen.
- **Drive:** kräftige Sättigung. Laute Fahnen und Drones knurren und
  verdichten sich.
- **Technik:** Die Sättigung rechnet mit doppelter Abtastrate, damit hohe
  Töne nicht in die Schleife zurückfalten. Umschalten gleitet in 30 ms.

**Reverse (FSU-Taster / FSU-Gate):** Der Taster schaltet um und rastet. Das
Gate schaltet zusätzlich ein, solange es high ist.
- **Was passiert:** Statt des vorverzögerten Signals bekommt der Hall das
  Eingangssignal rückwärts, in Stücken von 42 bis 500 ms (Pre-Delay-Regler;
  12 Uhr ≈ 145 ms).
- Eine neue Stücklänge wird erst am Ende des laufenden Stücks übernommen.
  Ein- und Ausschalten blendet über.
- **Mix ganz auf, Size und Decay ganz zu:** nur das umgedrehte Signal.
- **Size und Decay auf:** rückwärts in einen Hall.

### LEDs

| LED | Anzeige |
|---|---|
| 1 | **Modulation**: blau = Sinus, bernstein = Zufall, mit Shimmer Richtung weiß. Die Helligkeit folgt der Modulation; bei „schnell“ mit 1/16 des Tempos, damit man es sieht. Aus bei Depth 12 Uhr. |
| 2 | **Reverse**: magenta, fällt über jedes Stück sägezahnförmig ab (zeigt die Stücklänge). |
| 3, 4 | **Ausgangspegel** links/rechts: grün → gelb → orange; **flackerndes Rot** = Limiter arbeitet. Nach dem Umlegen des Charakter-Schalters zeigen beide 1,5 s ruhig den Modus: weiß = Clean, bernstein = Warm, rot = Drive. |
| alle | **Start:** violett / blau / violett / blau (0,8 s). **Alle rot:** Schutzschaltung hat ungültige Werte erkannt und setzt den Hall zurück (das trockene Signal läuft weiter). |

**Diagnosemodus:** Den Taster beim Einschalten gedrückt halten. Die vier
LEDs zeigen dann die mittlere Prozessorlast als Balken (je LED 25 %; grün
< 50 %, gelb < 75 %, rot darüber). Blinkt LED 4 weiß, war ein Block kurz vor
der Überlast.

### Ein- und Ausgänge

- **Stereo-Eingang:** Links ist in Hardware auf rechts normalisiert, Mono
  geht also links hinein.
- **Mono-Signal:** regt alle Leitungen an und kommt als breiter, dekorrelierter
  Stereo-Hall heraus.
- **Gleichanteil:** wird am Eingang und in der Schleife entfernt.

### Beispiel-Settings

Aus den Settings des Vorbilds übertragen. Die Werte in Klammern sind die
Nachhallzeiten, die in den automatischen Tests gemessen wurden.

| Setting | Size | Decay | Absorb | Pre-Delay | Depth | Sonstiges |
|---|---|---|---|---|---|---|
| Coffin (0,2 s) | 7 | 9 | 9 | 7 | 12 | |
| Room (1,1 s) | 12 | 12 | 2 | 12 | 12 | |
| Plate (2,4 s) | 1 | 1 | 10 | 7 | 12 | |
| Hall (3,4 s) | 3 | 1 | 11 | 11 | 1 | Modulation mittel |
| Ambient (7 s) | 4 | 2 | 11 | 11 | 2:30 | mittel oder schnell |
| Shimmer | 4 | 2 | 11 | 11 | 5 | |
| Reverse | 7 | 7 | 7 | 4 | 12 | Mix 5 Uhr, Reverse an |
| Heaven | 5 | 5 | 7 | 5 | 12 | endloser Bloom |

### Patch-Ideen: Techno

| Name | Size | Decay | Absorb | Pre-Delay | Tilt | Depth | Mix | Schalter | Idee |
|---|---|---|---|---|---|---|---|---|---|
| Kick-Room | 11:30 | 11:30 | 2:30 | 12:30 | 1:30 | 12 | 10 | mittel, Clean | Kurzer, dunkler Raum, der hinter dem Schlag einsetzt; Tilt rechts hält den Bass sauber. |
| Metall-Kiste | 7:45 | 1:15 | 7 | 7 | 12:30 | 12 | 10:30 | mittel, Drive | Winziger, ungedämpfter Raum: ein knurrender Resonator. Size stimmt ihn, perfekt für Claps und Hats. |
| Dub-Platte | 1 | 2:45 | 12:30 | 2 | 11 | 1:15 | 11:30 | langsam, Warm | Dunkle, lange Fahne mit leichtem Driften, für Snare-Throws. |
| Hold-Pad | 3:30 | 4 | 1 | 10 | 1 | 10:30 | 11:30 | langsam, Clean | Einen Akkord-Stab spielen, dann Ruhe: Er steht als Fläche unter dem Track. Decay zurück auf 2 Uhr lässt ihn ausklingen. |
| Reverse-Throw | 12:30 | 1 | 11 | 1:15 | 12:30 | 12 | 12:30 | mittel | Gate vom Sequencer auf den FSU-Gate-Eingang, nur auf dem letzten Schlag vor dem Break: rückwärts angesaugte Hits (Stücke ≈ 200 ms). |

Weitere Tricks:
- **Size per LFO:** sanfte Bandleier. Per Hüllkurve gibt es Doppler-Swooshes.
- **Decay per CV in den Bloom:** für Fills und Breaks.
- **Mix per Hüllkurve:** Der Hall öffnet sich nur zwischen den Kicks.

### Patch-Ideen: Ambient

| Name | Size | Decay | Absorb | Pre-Delay | Tilt | Depth | Mix | Schalter | Idee |
|---|---|---|---|---|---|---|---|---|---|
| Endlosfläche | 4 | 4 | 12 | 11 | 12 | 2:45 | 1 | langsam, Clean | Hold mit atmender Zufallsbewegung: Töne schichten sich zu einer Wolke. |
| Shimmer-Wolke | 4:15 | 3:30 | 11 | 11:30 | 12:30 | 5 | 1 | langsam | Steigende Oktaven über einem großen Raum. |
| Chorus-Hall | 3 | 2:15 | 11:30 | 10:30 | 12 | 9 | 12 | langsam | Breiter, schwebender Hall für Pads und Gitarren. |
| Reverse-Swells | 3 | 2 | 10:30 | 2:30 | 12 | 2 | 2 | mittel, Reverse an | Jeder Ton schwillt rückwärts an (Stücke ≈ 270 ms) und mündet in einen Hall. |
| Warmer Bloom | 2:30 | 5 | 12:30 | 9:30 | 11:30 | 10 | 1:30 | langsam, Warm | Ein Akkord genügt: Er blüht zu einem warmen Drone auf. Size langsam drehen für Glides, Absorb färbt ihn. |

Weitere Tricks:
- **Hold als Looper:** Decay in den Hold, einspielen, Mix nach links, um
  darüber trocken zu spielen; Decay zurück, um die Fläche ausklingen zu
  lassen.
- **Absorb im Hold langsam nach rechts:** Die Fläche dunkelt ab, ohne
  leiser zu werden.
- **Drive im Bloom mit Size auf 9–10 Uhr:** ein rauer, tonaler Drone.

## Technische Daten

| | |
|---|---|
| Algorithmus | Feedback-Delay-Netzwerk mit 8 Leitungen, Hadamard-Matrix, Allpass-Diffusion in jeder Leitung, Eingangsdiffusor, 12 frühe Reflexionen |
| Abtastrate, Format | 48 kHz, 32-Bit-Gleitkomma, Stereo |
| Interpolation | 6-Punkt-Lagrange in der Schleife (wenig Höhenverlust unter Modulation) |
| Sättigung | 2× Oversampling (eigener IIR-Halbband, Spiegel < −99 dB) |
| Latenz trocken | keine zusätzliche (Codec-Latenz der Hardware) |
| Steuerrate | 1 kHz (Blöcke à 48 Samples), Werte pro Sample interpoliert |
| Speicher | 1,8 MB im SDRAM, ~101 KB Flash (von 128 KB) |
| Prozessorlast | geschätzt 45–65 % bei 480 MHz, siehe unten |
| Sicherheit | NaN/Inf-Erkennung pro Block mit Neustart des Halls, Denormal-Schutz, DC-Blocker in Ein- und Rückkopplungsweg, Stereo-Limiter |

Die Prozessorlast ist eine Schätzung: Die Befehle pro Sample wurden auf dem
Desktop gezählt und auf den Cortex-M7 übertragen. Den echten Wert zeigt der
Diagnosemodus. Falls er über 75 % liegt, gibt es vorbereitete Sparstufen:
- einfachere Interpolation im Eingangsdiffusor;
- Modulation mit reduzierter Rate;
- Oversampling nur bei Warm und Drive.

## Flashen und Rückweg zu Desmodus

Ausführlich in [docs/flashing.md](docs/flashing.md). Kurz:

1. **Vorbereiten:** Rack aus, Modul ausbauen, **Flachbandkabel am Modul
   abziehen**. Nie USB und Rack-Strom gleichzeitig anschließen.
2. **Verbinden:** Micro-USB-Datenkabel an den Daisy Seed auf der Rückseite.
3. **DFU-Modus:** BOOT halten, RESET drücken und loslassen, BOOT loslassen.
4. **Flashen:** `make program` (dfu-util) oder im Electrosmith Web
   Programmer (Chrome, <https://flash.daisy.audio/>, Reiter „File Upload“)
   die Datei `firmware/aether/build/aether_versio.bin`.
5. **Prüfen:** Modul wieder einbauen. Beim Start leuchten die LEDs
   violett / blau / violett / blau.

**Zurück zu Desmodus:** Die Firmware-Swap-App von Noise Engineering
(<https://noiseengineering.us/portal/firmware/>, Chrome) aufrufen → Versio →
„Desmodus Versio“ → Connect → wechseln. Danach zeigt Desmodus beim Start
gelb / gelb / cyan / magenta.

Aether Versio schreibt nie in den QSPI-Flash. Der DFU-Bootloader des STM32
liegt im ROM und lässt sich nicht überschreiben, das Modul ist also immer
wieder bespielbar.

## Projekt

```
dsp/        hardwareunabhängiger DSP-Kern (C++17)
firmware/   aether/ (Reverb), hwtest/ (Hardware-Test), common/
desktop/    Desktop-Renderer und Tests (CMake), nutzt denselben DSP-Kern
web/        Hörtest-Seite im Browser (DSP-Kern als WebAssembly)
docs/       Setup, Flashen, Recherche, Hardware-Test, Hörleitfaden
lib/        libDaisy, DaisySP (Git-Submodule)
```

- Toolchain auf dem Mac: [docs/setup-macos.md](docs/setup-macos.md)
- Flashen und Rückkehr zu Desmodus: [docs/flashing.md](docs/flashing.md)
- Hardware-Test: [docs/hwtest.md](docs/hwtest.md)
- Recherche: [docs/research.md](docs/research.md)
- Hörleitfaden mit Messwerten zu jedem Schritt: [docs/listening-guide.md](docs/listening-guide.md)

```sh
git clone --recurse-submodules <URL> aether-versio && cd aether-versio
make          # Bibliotheken, Firmwares, Desktop-Tools
make test     # automatische Tests (über 100 Messungen)
```

### Desktop-Renderer

`build/desktop/aether_render` schickt Testsignale (Impuls, Clap, Akkord,
Rauschen, Melodie, Drums) durch dieselbe DSP-Engine wie die Firmware. Als
Presets dienen die Beispiel-Settings und die Patch-Ideen; `--list` zeigt alle.

```sh
build/desktop/aether_render                    # alles nach renders/
build/desktop/aether_render --preset hall      # nur ein Preset
build/desktop/aether_render --input mein.wav   # eigene Datei (48 kHz)
```

`renders/dry/` enthält die trockenen Testsignale für A/B-Aufnahmen durch
andere Hallgeräte; `renders/demos/` enthält Reglerfahrten zu jedem
Entwicklungsschritt.

### Hörtest im Browser

`make web` baut `build/web/`: eine Seite, auf der der DSP-Kern als
WebAssembly in einem AudioWorklet läuft, mit Reglern, Schaltern, LEDs,
Presets, Testsignalen, eigenen Dateien und Spektrogramm.
- **Lokal öffnen:** mit einem beliebigen Webserver, zum Beispiel
  `python3 -m http.server -d build/web`.
- **Voraussetzung:** clang mit dem Ziel `wasm32-wasi` und einen
  WASI-Sysroot (`WASI_SYSROOT=...`).

## Lizenz

MIT (siehe [LICENSE](LICENSE)). libDaisy und DaisySP stehen unter MIT-Lizenz.
