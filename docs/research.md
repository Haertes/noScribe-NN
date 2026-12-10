# Recherche: Vorbild, Hardware, Plattform

Stand: Dezember 2026. Aether Versio ist eine **eigene Implementierung** nach
öffentlich beschriebenen Prinzipien. Kein Code aus dem Vorbild oder aus
GPL-Projekten wurde übernommen.

## Quellenlage

| Quelle | Status |
|---|---|
| Make Noise Erbe-Verb Handbuch v2.4 und Neuauflage 2024 | vollständig gelesen, Unterschiede verglichen |
| T. Erbe, *Building the Erbe-Verb*, ICMC 2015 (CC BY 3.0) | nur über wörtliche Zitate in Suchmaschinen (Server sperrt automatische Abrufe), siehe „Zweite Durchsicht“ |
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

## Zweite Durchsicht (Dezember 2026)

Das Paper ist weiterhin nicht im Volltext abrufbar (Bibliothek: Cloudflare,
Spiegel: vom Netzwerk gesperrt), die Folien auch nicht (Erbes Server liefert
ein Zertifikat, das sich hier nicht prüfen lässt). Suchmaschinen zitieren aber
wörtliche Sätze aus dem Paper. Es steht unter CC BY 3.0. Neu gefunden:

| Thema | Wortlaut (Paper) | Folge für Aether Versio |
|---|---|---|
| Ergodische Modulation | „Four layer granular/raised cosine envelopes on each delay line, with each grain selecting a random delay time, constrained by the modulation depth. The modulation speed is the grain creation speed.“ – „effective at breaking up resonances and pulsing, without adding any chorusing or doppler shift. At extreme settings … it imparts its own characteristic sound.“ | **Abweichung:** Aether bewegt die Leitungslängen zufällig und gleitend (Doppler, Tonhöhe schwankt). Das Vorbild liest jede Leitung mit 4 überlappenden Grains an festen Zufallspositionen: kein Doppler, sondern körniges Überblenden. Speed ist die Grain-Rate. |
| Modulationstiefe | „The modulation depth varies from 0 to 100% of the delay time.“ | **Abweichung:** Aether begrenzt auf eine Tonhöhenschwankung von ±17/±27 Cent und höchstens 30 % der Leitung. |
| Zyklische Modulation | „multiphase sine modulation …, with separate sine modulation for each of the four delay lines“ – „The depth of modulation is kept low to minimize chorusing effects.“ | entspricht Aether. |
| Dämpfung | „First order low pass filters are placed in each delay branch. The filter frequencies (absorption) and the feedback gain (decay) are set uniformly for all branches of the network.“ Handbuch 2024 ergänzt: „Absorb is highly influenced by the Decay parameter. The greater the Decay setting, the more dramatic the Absorb response.“ | **Abweichung:** Aether nutzt Shelf-Filter und pro Leitung angepasste Verstärkungen (Jot), damit alle Leitungen gleich schnell abklingen und Absorb bei jeder Decay-Stellung gleich wirkt. Das Vorbild hat einfache Tiefpässe und gleiche Verstärkung: Absorb wirkt umso stärker, je länger der Hall. |
| Decay und Unendlich | „The feedback gain (decay) is given a maximum gain of 1.25, which can quickly put the reverb network into infinite sustain. This feedback is controlled by simple saturation functions (based on a 3rd-degree chebyshev polynomial), placed before the feedback matrix. The harmonic generation of the saturation stages is balanced by the lowpass filters.“ | **Abweichung:** Das Vorbild hat kein sauberes Hold-Plateau. Unendlich entsteht immer über Verstärkung > 1, Sättigung und Tiefpass. Das Plateau und die Regelung (AGC) bei Sanft sind eigene Ergänzungen. |
| Sättigung | 3rd-degree Chebyshev, symmetrisch | Das Vorbild erzeugt vor allem den 3. Oberton; Aether-Warm betont den 2. |
| Diffusion | Allpass vor jeder Leitung, Verstärkung 0,0–0,8, „kept low enough to avoid audible ringing“, Längen teilerfremd | Aether: in der Schleife höchstens 0,5. |
| Struktur | 4 Leitungen, unitäre Matrix, frühe Reflexionen als Abgriffe, Pre-Delay als „simple delay at the input“ | Aether: 8 Leitungen (dichter, „hi-fi-iger“). |
| Steuerung | „running the ADCs at the highest possible sample rate, and downsampling with several cascaded low-pass filters“ | entspricht Aether (Glättung). |

Nicht dokumentiert bleiben: Umsetzung des Shimmers (das Paper ist von 2015,
Shimmer kam laut Handbuch an das Ende des ergodischen Wegs), Interpolation,
Filter des Tilt, genaue Leitungslängen.

Weitere Hinweise aus dem Handbuch:
- Interne Modulation „may have a very dramatic effect on the sound of the
  reverb, adding and removing energy“; wenig davon ist „useful for smoothing
  resonances and reigning in the Decay parameter“. Das passt zu Grains: Das
  Überblenden unkorrelierter Lesepositionen kostet Energie, vor allem in den
  Höhen.
- Tilt: Tiefen ±12 dB, Höhen ±24 dB, „dramatically boosted“ (Aether: ±18 dB
  mit Lautheitskorrektur).
- Decay Hell: „Use the Decay knob to find the point just before the
  Erbe-Verb feeds back infinitely“ – es gibt also einen Kipppunkt, kein
  breites Plateau.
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
