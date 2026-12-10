# Recherche: Vorbild, Hardware, Plattform

Stand: Dezember 2026. Aether Versio ist eine **eigene Implementierung** nach
öffentlich beschriebenen Prinzipien. Kein Code aus dem Vorbild oder aus
GPL-Projekten wurde übernommen.

## Quellenlage

| Quelle | Status |
|---|---|
| Make Noise Erbe-Verb Handbuch v2.4 und Neuauflage 2024 | vollständig gelesen, Unterschiede verglichen |
| T. Erbe, *Building the Erbe-Verb*, ICMC 2015 (CC BY 3.0) | Volltext gelesen (vom Nutzer bereitgestellt), siehe „Abgleich mit dem Paper“ |
| T. Erbe, Folien *Reverb Topologies and Design* (2018) | nicht erreichbar (Zertifikat des Servers) |
| Noise Engineering: Desmodus-Versio-Handbuch, Firmware-Swap-App, Blog | gelesen |
| libDaisy (Versio-Klasse, Seed, System/MPU, HID, CpuLoadMeter, SDRAM, Makefile, Linker-Skript) | im Quellcode gelesen |
| dm-Reverb (Rust, GPL-3) | nur konzeptionell, kein Code übernommen |
| Versio-Firmwares: Campestria/Plateau (GPL-3), Repetita (MIT), Resilio (MIT) | Konventionen gelesen |

## Was über das Vorbild bekannt ist

- **Struktur:** FDN mit 4 Delay-Leitungen (Gerzon; Puckette/Stautner), unitäre
  Rückkopplungsmatrix, also verlustfrei bei Verstärkung 1.
- **Diffusion:** Allpass vor jeder Delay-Leitung, Verstärkung 0,0–0,8; erhöht
  die Dichte der frühen Reflexionen.
- **Frühe Reflexionen:** zusätzliche Abgriffe im Delay-Netz, mit Size skaliert.
- **Size:** Alle Delay- und ER-Zeiten sind teilerfremd und hängen an einem
  einzigen Parameter. Langsames Drehen erzeugt koordinierte Doppler-Verschiebungen
  („mass of coordinated doppler shifts“), schnelle Modulation bis ~500 Hz wirkt
  wie FM. Handbuch: 35 bis 9,3 Mio. Kubikfuß („coffin“ bis „heavens“).
- **Decay:** 0–120 % Reflexionsverstärkung (Paper: Maximum 1,25), unendlich
  am Rechtsanschlag.
- **Begrenzung:** Sättigung auf Basis eines Chebyshev-Polynoms 3. Grades vor der
  Matrix; die Tiefpässe (Absorb) gleichen die erzeugten Obertöne aus. Daraus
  entstehen die Drones und unendlichen Flächen.
- **Absorb:** links 0 Diffusion/0 Dämpfung, 10:00 volle Diffusion/0 Dämpfung,
  rechts volle Diffusion/volle Dämpfung. Wirkt dunkler und kürzer.
- **Modulation:** Delay-Zeiten mit Sinus oder Zufallsfunktion (keine konstante
  Steigung). Depth bipolar: links zyklisch (mehrphasiger, kaskadierter Chorus),
  rechts ergodisch (zufällige Raumverschiebungen, bei viel Depth körnig), ganz
  rechts „Shimmer“. Speed 0,5–256 Hz; hohe Raten glätten den Klang.
- **Pre-Delay:** 7–500 ms, unabhängig von Size; schnelles Ändern verschiebt die Tonhöhe.
- **Reverse:** Der Pre-Delay-Puffer wird rückwärts gelesen, Länge 42–500 ms.
  Taster schaltet um, Gate wirkt momentan.
- **Tilt:** letzte Stufe, außerhalb der Rückkopplung. Tiefen ±12 dB, Höhen ±24 dB.
- **Plattform:** Cortex-M4 mit FPU. ADC-Rauschen auf Size/Pre-Delay war hörbar;
  gelöst durch schnelles Abtasten und kaskadierte Tiefpässe.

## Abgleich mit dem Paper (Volltext, Dezember 2026)

T. Erbe, *Building the Erbe-Verb: Extending the Feedback Delay Network Reverb
for Modular Synthesizer Use*, ICMC 2015, S. 262–264. © 2015 Tom Erbe,
CC BY 3.0. Den Volltext hat der Nutzer bereitgestellt; zuvor waren nur
Zitate aus Suchmaschinen verfügbar.

### Aussagen des Papers und Stand von Aether Versio

| Thema | Paper (wörtlich) | Aether Versio | Bewertung |
|---|---|---|---|
| Struktur | „4-delay feedback delay network“, „unitary feedback matrix … lossless“, „early reflections … as multiple taps in the delay network“ | 8 Leitungen, Hadamard in zwei gekoppelten Gruppen, 12 ER-Abgriffe | Abweichung (8 statt 4) |
| Unendlich | „sustain indefinitely when the feedback gain is 1.0 … of importance to frozen or infinite reverb“ | Plateau mit genau 1,0 (Hold) | passt; das Plateau macht den Punkt 1,0 nur leicht treffbar |
| Diffusion | „allpass filters are placed before each delay“, Verstärkung „0.0 to 0.8“, Längen teilerfremd, „kept under 15 milliseconds to maintain fusion“ | Allpass vor jeder Leitung, Verstärkung bis 0,5, Länge 9–17 % der Leitung (bei großen Räumen bis ~50 ms) | Abweichung |
| Dämpfung | „first order low pass filters are placed in each delay branch. The filter frequencies (absorption) and the feedback gain (decay) are set uniformly for all branches“ | Shelf-Filter, Verstärkung und Höhendämpfung pro Leitung nach Länge (Jot) | Abweichung |
| Size | Änderungen „as fast as 500Hz“, „football stadium“ bis „closet“, Leitungen und ER mit einem Parameter skaliert; schnell: „percussive effects“, „cymbal-like sounds“, Audiorate: FM | gemeinsame Skalierung passt; Änderungen gleiten (Ratenbegrenzung, Glättung bis 150 Hz) | Abweichung: schnelle Size-Sprünge werden weichgezeichnet |
| Audiorate | „FM sidebands on the internal delay or absorption filters“ | Absorb und Decay mit 10 Hz geglättet | Abweichung |
| Decay | „maximum gain of 1.25“ | bis 1,2 | Kleinigkeit |
| Sättigung | „simple saturation functions (based on a 3rd-degree chebyshev polynomial), placed before the feedback matrix. The harmonic generation of the saturation stages is balanced by the lowpass filters.“ | pro Leitung vor der Matrix; Warm betont den 2. Oberton | weitgehend passend |
| Ohne Sättigung | CV-Ausgang (Gesamtpegel) negativ auf Decay: „like an audio compressor with a feedback topology … control the sustain without saturation“ | Regelung (AGC) in der Schleife, bei Sanft maßgeblich | passt: eingebaute Variante dieses Patches (der Versio hat keinen CV-Ausgang) |
| Zyklische Modulation | „separate sine modulation for each of the four delay lines“, „0 to 100% of the delay time“, Rate 0,1–30 Hz (Handbuch, spätere Firmware: 0,5–256 Hz); „kept low to minimize chorusing“ beschreibt nur übliche andere Designs | Sinus pro Leitung, aber nur ±17 Cent | Abweichung: Vorbild reicht bis zu extremen Doppler-Schwüngen |
| Zufallsmodulation | „four layer granular/raised cosine envelopes on each delay line, with each grain selecting a random delay time, constrained by the modulation depth. The modulation speed is the grain creation speed“, „without adding any chorusing or doppler shift“; langsam: „hear the space change size“, schnell: „noise sidebands to all harmonics“; inspiriert von Gordon Mumma, *Stressed Space Palindromes* | gleitende Zufallsbewegung der Leitungslängen (Doppler), ±27 Cent | grundlegende Abweichung |
| Pre-Delay | „simple delay“ am Eingang, Reverse „with a slight overlap to avoid clicking“ | Reverse mit zwei Leseköpfen und durchgehenden Sinus-Fenstern (ständiges Überblenden) | Abweichung: Vorbild spielt die Stücke fast unverändert rückwärts |
| Ausgang | „three-band shelf filter“ (Handbuch: Tiefen ±12 dB, Höhen ±24 dB) | zwei Shelves, Höhen ±18 dB, Lautheitsausgleich | Kleinigkeit |
| Steuerung | ADCs mit höchster Rate, „several cascaded low-pass filters, while at the same time rejecting outlier sample values“, Bandbreite bleibt hoch | dynamische Glättung, keine Ausreißer-Unterdrückung | Abweichung |
| Plattform | Cortex-M4, Prototyp in Pure Data, Mathe-Funktionen als interpolierte Tabellen | Cortex-M7, Tabellen/Transzendente nur pro Block | passt |

Nicht im Paper (2015) beschrieben: Shimmer (laut Handbuch später am Ende des
ergodischen Wegs ergänzt), Interpolation, genaue Leitungslängen, Formel der
Sättigung, Aufbau des Tilt-Filters.

### Weitere Hinweise aus dem Handbuch (v2.4 und Neuauflage 2024)

- Interne Modulation „may have a very dramatic effect on the sound of the
  reverb, adding and removing energy“; wenig davon ist „useful for smoothing
  resonances and reigning in the Decay parameter“. Das passt zu Grains: Das
  Überblenden unkorrelierter Lesepositionen kostet Energie, vor allem in den
  Höhen.
- 2024 neu: „Absorb is highly influenced by the Decay parameter. The greater
  the Decay setting, the more dramatic the Absorb response.“ Das folgt aus
  einfachen Tiefpässen mit gleicher Verstärkung.
- Zyklisch: „from very subtle chorusing to extreme doppler swirls“.
- Decay Hell: „Use the Decay knob to find the point just before the
  Erbe-Verb feeds back infinitely.“
- Raumvolumen 35 bis 9,3 Mio. Kubikfuß: Kantenlänge etwa 1 : 64.

## Handbuch-Beispiele (Uhrzeit → Wert 0…1)

ganz links = 0, 9:00 = 0,2, 10:00 = 0,3, 11:00 = 0,4, 12:00 = 0,5,
1:00 = 0,6, 2:00 = 0,7, 3:00 = 0,8, 4:00 = 0,9, ganz rechts = 1.

| Raum | Size | Pre-Delay | Decay | Absorb | Depth | Speed | Sonstiges |
|---|---|---|---|---|---|---|---|
| Coffin | 0 | 0 | 0,2 | 0,2 (Eiche) / 0,7 (Luxus) | – | – | |
| Room | 0,5 | 0,5 | 0,5 | 0,7 | 0,5 | – | |
| Plate | 0,6 | 0 | 0,6 | 0,3 | 0,5 | – | |
| Hall | 0,8 | 0,4 | 0,6 | 0,4 | 0,6 | 0,4 | |
| Ambient | 0,9 | 0,4 | 0,7 | – | 0,7–0,8 | 0,5–0,8 | |
| Reverse | 0 | 0,8–1 | 0 | 0 | 0,5 | – | Mix 1, Reverse an |
| Shimmer | 0,9 | 0,4 | 0,7 | – | 1 | 0,5–0,8 | |
| Heaven | 1 | 1 | 1 | – | – | – | |

Typischer Mix laut Handbuch: 11:00 (0,4).

## Versio-Hardware (belegt)

- Daisy Seed (STM32H750, 480 MHz, 64 MB SDRAM, 128 KB interner Flash).
- 7 Potis, jeweils **hardwareseitig mit CV summiert** (CV 0–5 V, Poti = Offset).
- 2 Dreifach-Kippschalter, 1 Taster (FSU), 1 Gate-Eingang (spricht ab +2 V an).
- 4 RGB-LEDs, in libDaisy per Software-PWM.
- Audio: Stereo-In mit **L→R-Normalisierung in Hardware**, Stereo-Out.
  Eingänge clippen bei ca. 16 Vpp.
- Zwei Hardware-Revisionen (unterschiedliche Stromaufnahme); libDaisy erkennt
  die Seed-Revision und den Codec zur Laufzeit.
- Desmodus-Firmware: interner Flash ab `0x08000000`, kein Daisy-Bootloader.

## Unverifizierte Hardware-Details (→ Hardware-Test)

- Reihenfolge der Poti-Indizes in libDaisy vs. Panel (laut Resilio nicht in Panel-Reihenfolge).
- Polarität von `Gate()` (Doku widersprüchlich).
- LED-Reihenfolge und Farbkanäle.
- Ausgangspegel und Polarität des Analogpfads (Resilio misst invertiert, +1,17 dB).
- Flackern oder Knistern durch die Software-PWM (bei Plateau/Resilio beobachtet).

## Quellen

- Erbe-Verb-Handbuch v2.4: <https://www.analoguehaven.com/make-noise/erbe-verb/manual.pdf>
- Erbe-Verb-Handbuch 2024: <https://www.makenoisemusic.com/wp-content/uploads/2024/03/Erbe-VerbManual.pdf>
- Make Noise: <https://www.makenoisemusic.com/retired/retired-modules/erbe-verb/>
- Folien: <https://tre.ucsd.edu/wordpress/wp-content/uploads/2018/10/reverbtopo.pdf>
- Paper (ICMC 2015): <https://quod.lib.umich.edu/i/icmc/bbp2372.2015.054/1/--building-the-erbe-verb-extending-the-feedback-delay-network?page=root;size=150;view=text>
- Desmodus-Versio-Handbuch: <https://noiseengineering.us/manuals/desmodus-versio/>
- NE Firmware Swap: <https://noiseengineering.us/portal/firmware/>
- NE-Blog zu eigener Firmware: <https://noiseengineering.us/blogs/loquelic-literitas-the-blog/create-your-own-firmware-on-a-versio-module/>
- Daisy Web Programmer: <https://flash.daisy.audio/>
- libDaisy: <https://github.com/electro-smith/libDaisy> · DaisySP: <https://github.com/electro-smith/DaisySP>
- dm-Reverb (nur konzeptionell): <https://github.com/davemollen/dm-Reverb>
- Versio-Firmwares: <https://github.com/digitalartifactmusic/PlateauNEVersio>,
  <https://github.com/hirnlego/repetita-versio>, <https://github.com/jeffebauer/resilio-versio>
- Firmware-Index: <https://github.com/Maxhodges/noise-engineering-firmware-index>
