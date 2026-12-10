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
> - der Feinschliff nach Hörtests. Eingearbeitet sind die erste Hörrunde
>   (Speed-Regler, Mix-Schalter, mehr Korn und Wärme) und der Abgleich mit
>   dem Paper zum Vorbild: 4 Leitungen, Tiefpass-Dämpfung, Diffusion (jetzt bis 0,6),
>   Chebyshev-Sättigung, Bloom bis 1,25, Körner-Modulation, schnelle CV,
>   Tilt ±24 dB, und die zweite Hörrunde: keine stehenden hohen Töne mehr,
>   rauere Körner, gezähmte Lautstärke; die dritte: Pre-Delay auf dem
>   Schalter, Mix wieder auf dem Regler, glattere Körner bei voller Speed;
>   die vierte: keine Leitung speist sich mehr selbst (einzelne tiefe Moden
>   standen in kleinen und mittleren Räumen heraus), und Warm- und
>   Drive-Holds kippen nicht mehr in einen einzelnen Ton
>   (siehe [docs/listening-guide.md](docs/listening-guide.md)).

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
| Blend | **Mix** (trocken bis nur Hall) |
| Regen | **Decay** |
| Size | **Size** |
| Dense | **Absorb** |
| Tone | **Tilt** (bipolar) |
| Index | **Depth** (bipolar) |
| Speed | **Speed** (Tempo der Modulation, 0,5–256 Hz) |
| Schalter LIM / DST / SHM | **Charakter**: Sanft / Warm / Drive |
| Schalter BND / LRP / JMP | **Pre-Delay**: 10 / 50 / 250 ms (mit Reverse: Stücklänge) |
| FSU-Taster / FSU-Gate | **Reverse** |

### Regler

**Size: Raumgröße.**
- Die mittlere Länge der 4 Verzögerungsleitungen läuft exponentiell von
  1,5 ms („Sarg“) bis 230 ms („Himmel“); 12 Uhr ≈ 19 ms.
- Alle Leitungen, Diffusoren und frühen Reflexionen skalieren gemeinsam.
  Langsames Drehen lässt deshalb alle Tonhöhen zusammen gleiten:
  koordinierter Doppler, wie bei einem Bandecho.
- Size folgt CV bis in den Audiobereich (wie beim Vorbild bis etwa
  500 Hz). Schnelle Sprünge klingen perkussiv, wie ein Becken-Swoosh, und
  knacken nicht. Audio-Rate-CV ergibt FM.
- Sehr kleine Größen klingen bewusst metallisch und kammartig: ein
  stimmbarer Resonator.

**Decay: Nachhallzeit.**
- **Bis knapp 4 Uhr:** endlicher Hall. Ungefähre Werte bei Size 12–3 Uhr
  und Absorb links (größere Räume klingen länger):
  10 Uhr ≈ 1,0–2,1 s, 12 Uhr ≈ 1,8–3,8 s, 2 Uhr ≈ 4,7–10 s,
  3 Uhr ≈ 14–29 s.
- **Knapp 4 Uhr bis gut 4 Uhr:** **Hold**. Die Schleife verliert nichts
  mehr, der Hall steht unendlich, und neues Material schichtet sich darüber.
- **Darüber bis Rechtsanschlag:** **Bloom**. Die Schleife verstärkt (bis
  ×1,25 pro Umlauf, wie beim Vorbild), der Hall schwillt an und kippt in
  einen Drone. Eine Regelung und die Sättigung (siehe Charakter) halten ihn
  begrenzt, ein Pegelausgleich hält ihn bei etwa −20 dBFS.
- Decay folgt CV schnell (einige hundert Hz): Hüllkurven und Gates können
  den Hall einfrieren oder in den Bloom schieben.
- **Klang:** Absorb und Charakter färben den Drone. Über Size gleitet seine
  Tonhöhe.

**Absorb: Diffusion, dann Dämpfung.**
- **7 bis 10 Uhr:** Die Diffusion steigt: Allpässe vor jeder Leitung (alle
  kürzer als 15 ms) gehen von 0 auf 0,6 (das Vorbild geht bis 0,8, das
  ließ kleine Räume mit 4 Leitungen nachklingen). Links hört man einzelne,
  klare Echos; bei 10 Uhr ist der Einsatz dicht und weich. Es gibt keine
  Dämpfung.
- **10 bis 5 Uhr:** Die Dämpfung steigt. Ein einfacher Tiefpass in jeder
  Leitung, für alle gleich, schließt von 16 kHz auf 1,2 kHz. Die Höhen
  klingen schneller ab, und der ganze Hall wird um bis zu ein Viertel
  kürzer.
- **Ganz links** ist der Tiefpass aus (außer bei Warm und Drive im Hold,
  siehe Charakter). Der Eingang des Halls ist ab 10 kHz sanft begrenzt, das
  trockene Signal bleibt unberührt.
- **Auch Hold und Bloom** dunkeln mit Dämpfung über die Zeit ab. Ganz
  rechts klingen im Hold sogar die Tiefen langsam aus.
- Absorb folgt CV schnell. Die Diffusion gleitet dabei in etwa 10 ms, die
  Dämpfung sofort.

**Mix (Blend-Regler): Anteil des Halls, equal-power.**
- **Ganz links:** nur das trockene Signal; **12 Uhr:** beide gleich laut;
  **ganz rechts:** nur Hall, für einen Mixer-Send oder für Reverse-Effekte.
- Für Drums als Insert etwa 10:30, für Flächen etwa 1:30.
- Vor dem Mix gleicht ein langsamer Pegelausgleich nur den Hall aus: Ab
  etwa −20 dBFS RMS wird er sanft leiser (3:1), normale Fahnen bleiben
  unberührt.
- Dahinter sitzt ein Stereo-Limiter ab −2 dBFS. Er hält den Ausgang unter
  −0,5 dBFS, auch bei Bloom und Drive.

**Tilt: Klangwaage nur für den Hall.**
- **12 Uhr:** neutral, mit einer kleinen Totzone.
- **Nach links:** dunkler und voller (Tiefen bis +12 dB, Höhen bis −24 dB).
- **Nach rechts:** heller und schlanker (Höhen bis +24 dB, Tiefen bis
  −12 dB), wie beim Vorbild.
- Beide Kuhschwanzfilter erreichen ihre halbe Wirkung immer bei derselben
  Frequenz (250 Hz bzw. 2,5 kHz), egal ob sie anheben oder absenken.
- Es gibt keinen Lautheitsausgleich: Ganz rechts wird der Hall lauter. Ein
  langsamer Pegelausgleich auf dem Hall hält laute Flächen bei etwa
  −20 dBFS, der Limiter fängt die Spitzen.

**Depth: Modulation der Leitungslängen, bipolar.**
- **12 Uhr ± ein Hauch:** aus.
- **Tiefe:** Wie beim Vorbild ist sie ein Anteil der Laufzeit jeder
  Leitung, bis 100 %. Der Anteil wächst exponentiell: Die erste Hälfte
  jeder Seite bleibt dezent (bis etwa 3 %), die letzte geht ins Extreme.
- **Nach links: Sinus.** Jede der 4 Leitungen hat einen eigenen, leicht
  verstimmten LFO: ein mehrphasiger Chorus bis zu wilden Doppler-Schlieren.
  Die Tonhöhe schwankt höchstens um ±15 %. Bei schneller Speed wird die
  Tiefe deshalb automatisch kleiner, sonst zerfiele der Hall in Audio-FM.
- **Nach rechts: Körner.** Jede Leitung wird aus einer Folge von Körnern
  gelesen. Jedes Korn wählt eine zufällige, feste Verzögerung innerhalb der
  Tiefe, es gibt also weder Chorus noch Doppler. Die Körner sind
  unregelmäßig lang (½- bis 2-mal) und wechseln mit einer kurzen Blende von
  1,5 ms: Jeder Wechsel hinterlässt ein leises Knistern. Langsam ändert der
  Raum von Korn zu Korn Größe und Form, schneller knistert es und die Töne
  bekommen Rauschseitenbänder. Ab etwa 2 Uhr (45 Hz) werden die Blenden mit
  Speed länger und die Körner gleichmäßiger, ganz rechts überlappen sie
  vollständig: Dort glättet es zu gleichmäßigem Rauschen, statt zu
  zerbröseln.
- **Ab etwa 4 Uhr** kommt der **Shimmer** dazu, eine Oktave nach oben in
  der Rückkopplung. Bis zum Rechtsanschlag wächst er zu einer steigenden
  Kaskade aus Oktaven.

**Speed: Tempo der Depth-Modulation.**
- Exponentiell von 0,5 Hz (7 Uhr) bis 256 Hz (5 Uhr):

  | Uhr | 7 | 9 | 10 | 11:15 | 12 | 1 | 2:15 | 3 | 4 | 5 |
  |---|---|---|---|---|---|---|---|---|---|---|
  | Hz | 0,5 | 1,7 | 3,3 | 7 | 11 | 21 | 45 | 74 | 137 | 256 |

- **Links (Sinus)** ist Speed die LFO-Rate: Langsam klingt es schwebend,
  um 12 Uhr chorusartig, ab etwa 2 Uhr glättend und schimmernd, ganz rechts
  wie ein schnelles Vibrato mit Seitenbändern.
- **Rechts (Körner)** ist Speed die Kornrate, also neue Körner pro Sekunde
  und Leitung. Langsam springt der Raum alle paar Sekunden, um 2 Uhr raut
  es am meisten, ganz rechts glättet es. Tiefe, schnelle Körner dunkeln den Hall etwas ab und
  verkürzen ihn, in kleinen Räumen am deutlichsten.
- Drehen und CV gleiten, es gibt keine Sprünge. Per CV lässt sich das
  Tempo also auch fahren (Hüllkurve, LFO).
- Bei Depth 12 Uhr hat Speed keine Wirkung.

### Schalter und Taster

**Pre-Delay (BND / LRP / JMP):** Abstand zwischen Signal und Hall.
- **10 ms:** Der Hall setzt direkt am Signal an.
- **50 ms:** Der Hall löst sich hörbar vom Signal, der Einsatz bleibt klar.
- **250 ms:** deutlich abgesetzt, fast wie ein Echo vor dem Raum.
- Das trockene Signal bleibt unverzögert. Umschalten blendet in 30 ms von
  der alten zur neuen Verzögerung über, ohne Bandjaulen und ohne Knacken.
- Mit Reverse stellt derselbe Schalter die Stücklänge ein (siehe Reverse).
- Die Schalterrichtung (welche Stellung oben ist) ist noch vorläufig und
  wird im Hardware-Test bestätigt.

**Charakter (LIM / DST / SHM):** Wie die Schleife laute Signale begrenzt.
- **Grundprinzip:** Wie beim Vorbild sitzt vor der Matrix in jeder Leitung
  eine symmetrische Kennlinie auf Basis eines Chebyshev-Polynoms 3. Grades.
  Sie fügt vor allem den 3. Oberton zu und ist pegelneutral: Sie färbt
  schon normale Fahnen, ohne sie lauter, leiser oder kürzer zu machen.
  Dahinter begrenzt ein Sättiger laute Signale.
- **Sanft:** wenig Färbung (3. Oberton um −45 dB bei normalem Hall), eine
  obertonfreie Regelung hält den Pegel. Hold bleibt sauber stehen. Für
  klare Räume und reine Drones.
- **Warm:** deutlich mehr Färbung (um −35 dB) auf abklingenden Fahnen und
  im Bloom. Für Pads und Dub.
- **Drive:** kräftige Sättigung (um −30 dB, laute Fahnen und Bloom
  deutlich mehr). Drones im Bloom knurren und verdichten sich.
- **Hold bleibt in allen drei Stellungen sauber:** Je näher Decay am Hold
  steht, desto weniger Wärmekurve wirkt; im Hold ist sie aus, und Drive
  nutzt dort die weichere Begrenzung von Warm. Jede Sättigung, die eine
  verlustfreie Schleife auf Pegel hält, bevorzugt den lautesten Ton ein
  wenig. Über die tausenden Umläufe eines Holds bliebe so nur ein Sinus
  übrig: Ein gehaltener Akkord endete mit Warm und Drive früher nach
  5–30 s zu 78–100 % in einem Ton. Jetzt behält er seine Töne wie bei
  Sanft. Bei Warm und Drive bleibt im Hold und Bloom ein ganz leichter
  Tiefpass aktiv, auch mit Absorb links (wie beim Vorbild gleichen die
  Tiefpässe die Obertöne aus): Die Fläche dunkelt langsam ab. Sanft-Holds
  stehen auch in den Höhen unverändert.
- **Technik:** Wärmekurve und Sättigung rechnen mit doppelter Abtastrate,
  damit hohe Töne nicht in die Schleife zurückfalten. Umschalten gleitet in
  30 ms.

**Reverse (FSU-Taster / FSU-Gate):** Der Taster schaltet um und rastet. Das
Gate schaltet zusätzlich ein, solange es high ist.
- **Was passiert:** Statt des vorverzögerten Signals bekommt der Hall das
  Eingangssignal rückwärts, in Stücken von 114, 210 oder 385 ms
  (Pre-Delay-Schalter). Das Vorbild beginnt bei 42 ms; mit nur drei Stufen
  würde die kürzeste aber stottern.
- Eine neue Stücklänge wird erst am Ende des laufenden Stücks übernommen.
  Die Stücke überlappen nur kurz (ein Achtel des Stücks, 4–12 ms), damit
  nichts knackt. Ein- und Ausschalten blendet über.
- **Mix ganz rechts, Size und Decay ganz zu:** nur das umgedrehte Signal.
- **Size und Decay auf:** rückwärts in einen Hall.

### LEDs

| LED | Anzeige |
|---|---|
| 1 | **Modulation**: blau = Sinus, bernstein = Körner, mit Shimmer Richtung weiß. Die Helligkeit folgt der Modulation; hohe Tempi werden auf höchstens 6 Hz gebremst, damit man es sieht. Aus bei Depth 12 Uhr. |
| 2 | **Reverse**: magenta, fällt über jedes Stück sägezahnförmig ab (zeigt die Stücklänge). |
| 3, 4 | **Ausgangspegel** links/rechts: grün → gelb → orange; **flackerndes Rot** = Limiter arbeitet. Nach dem Umlegen des Charakter-Schalters zeigen beide 1,5 s ruhig den Modus: weiß = Sanft, bernstein = Warm, rot = Drive. |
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

| Setting | Size | Decay | Absorb | Pre-Delay | Depth | Speed | Mix | Sonstiges |
|---|---|---|---|---|---|---|---|---|
| Coffin (0,2 s) | 7 | 9 | 9 | 10 ms | 12 | 7 | 10:30 |  |
| Room (1,9 s) | 12 | 12 | 2 | 50 ms | 12 | 7 | 10:30 |  |
| Plate (3,9 s) | 1 | 1 | 10 | 10 ms | 12 | 7 | 10:30 |  |
| Hall (6,1 s) | 3 | 1 | 11 | 50 ms | 1 | 11:15 | 1:30 |  |
| Ambient (13 s) | 4 | 2 | 11 | 50 ms | 2:30 | 11:15 oder 2:15 | 1:30 |  |
| Shimmer | 4 | 2 | 11 | 50 ms | 5 | 11:15 | 1:30 |  |
| Reverse | 7 | 7 | 7 | 250 ms | 12 | 7 | 5 | Reverse an |
| Heaven | 5 | 5 | 7 | 250 ms | 12 | 7 | 1:30 | endloser Bloom |

### Patch-Ideen: Techno

| Name | Size | Decay | Absorb | Pre-Delay | Tilt | Depth | Speed | Mix | Charakter | Idee |
|---|---|---|---|---|---|---|---|---|---|---|
| Kick-Room | 11:30 | 11:30 | 2:30 | 50 ms | 1:30 | 12 | 11:15 | 10:30 | Sanft | Kurzer, dunkler Raum, der hinter dem Schlag einsetzt; Tilt rechts hält den Bass sauber. |
| Metall-Kiste | 7:45 | 1:15 | 7 | 10 ms | 12:30 | 12 | 11:15 | 10:30 | Drive | Winziger, ungedämpfter Raum: ein knurrender Resonator. Size stimmt ihn, perfekt für Claps und Hats. |
| Dub-Platte | 1 | 2:45 | 12:30 | 250 ms | 11 | 1:15 | 8:30 | 10:30 | Warm | Dunkle, lange Fahne, deren Raum leicht wandert, für Snare-Throws. |
| Hold-Pad | 3:30 | 4 | 1 | 50 ms | 1 | 10:30 | 9:30 | 10:30 | Sanft | Einen Akkord-Stab spielen, dann Ruhe: Er steht als Fläche unter dem Track. Decay zurück auf 2 Uhr lässt ihn ausklingen. |
| Reverse-Throw | 12:30 | 1 | 11 | 50 ms | 12:30 | 12 | 11:15 | 1:30 |  | Gate vom Sequencer auf den FSU-Gate-Eingang, nur auf dem letzten Schlag vor dem Break: rückwärts angesaugte Hits (Stücke 210 ms). |

Weitere Tricks:
- **Size per LFO:** sanfte Bandleier. Per Hüllkurve gibt es Doppler-Swooshes.
- **Decay per CV in den Bloom:** für Fills und Breaks.
- **Speed per Hüllkurve** (Depth etwa 2 Uhr): Jeder Schlag lässt den Hall
  kurz aufrauen und beruhigt ihn dann wieder.

### Patch-Ideen: Ambient

| Name | Size | Decay | Absorb | Pre-Delay | Tilt | Depth | Speed | Mix | Charakter | Idee |
|---|---|---|---|---|---|---|---|---|---|---|
| Endlosfläche | 4 | 4 | 12 | 50 ms | 12 | 2:45 | 9 | 1:30 | Sanft | Hold mit langsam wechselnden Körnern: Töne schichten sich zu einer Wolke, deren Raum sich alle paar Sekunden verschiebt. |
| Shimmer-Wolke | 4:15 | 3:30 | 11 | 50 ms | 12:30 | 5 | 10 | 1:30 | Sanft | Steigende Oktaven über einem großen Raum. |
| Chorus-Hall | 3 | 2:15 | 11:30 | 50 ms | 12 | 9 | 8:15 | 1:30 | Sanft | Breiter, schwebender Hall für Pads und Gitarren. |
| Reverse-Swells | 3 | 2 | 10:30 | 250 ms | 12 | 2 | 11:15 | 1:30 | Sanft, Reverse an | Jeder Ton schwillt rückwärts an (Stücke 385 ms) und mündet in einen Hall. |
| Warmer Bloom | 2:30 | 5 | 12:30 | 10 ms | 11:30 | 10 | 8 | 1:30 | Warm | Ein Akkord genügt: Er blüht zu einem warmen Drone auf. Size langsam drehen für Glides, Absorb färbt ihn. |

Weitere Tricks:
- **Hold als Looper:** Decay in den Hold, einspielen, dann aufhören: Die
  Fläche steht. Mit Mix auf etwa 10:30 lässt sich darüber spielen (neue Töne
  schichten sich dazu); Decay zurück, um die Fläche ausklingen zu
  lassen.
- **Speed langsam durchdrehen** (Depth links): Der Chorus wird vom
  Schweben über ein Vibrato zu einem glatten Schimmern.
- **Langsame Körner im Hold** (Depth 3 Uhr, Speed 7 Uhr): Die stehende
  Fläche wechselt alle paar Sekunden ihre Raumform.
- **Absorb im Hold langsam nach rechts:** Die Fläche dunkelt ab, ohne
  leiser zu werden.
- **Drive im Bloom mit Size auf 9–10 Uhr:** ein rauer, tonaler Drone.

## Technische Daten

| | |
|---|---|
| Algorithmus | Feedback-Delay-Netzwerk mit 4 Leitungen (wie das Vorbild) und einer verlustfreien Matrix ohne Selbstrückkopplung (Konferenzmatrix/√3; 8 Leitungen als Vergleichs-Build mit Hadamard-Matrix), Verstärkung pro Leitung nach ihrer Länge, ruhende Laufzeiten auf ganze Samples eingerastet, Allpass-Diffusion vor jeder Leitung, Tiefpass pro Leitung, Eingangsdiffusor, 12 frühe Reflexionen |
| Abtastrate, Format | 48 kHz, 32-Bit-Gleitkomma, Stereo |
| Interpolation | 4-Punkt-Hermite in der Schleife (unter Modulation leicht weicher als Lagrange, gewollt) |
| Sättigung | symmetrische Chebyshev-Wärmekurve und Sättiger mit 2× Oversampling (eigener IIR-Halbband, Spiegel < −99 dB) |
| Nachhall | 0,15 s bis unendlich; Hold bei Decay ≈ 4 Uhr, Bloom darüber |
| Latenz trocken | keine zusätzliche (Codec-Latenz der Hardware) |
| Steuerrate | 2 kHz (Blöcke à 24 Samples), Werte pro Sample interpoliert; Size, Decay und Absorb mit Ausreißerfilter (Median aus 3) und Glättung, die beim Bewegen bis 400 Hz aufmacht; Pre-Delay-Schalter mit 30 ms Überblendung |
| Pegel | langsamer Pegelausgleich auf dem Hall (ab −20 dBFS RMS, 3:1), Limiter am Ausgang (−2 dBFS) |
| Speicher | 1,3 MB im SDRAM, ~111 KB Flash (von 128 KB) |
| Prozessorlast | geschätzt 35–55 % bei 480 MHz, siehe unten |
| Sicherheit | NaN/Inf-Erkennung pro Block mit Neustart des Halls, Denormal-Schutz, DC-Blocker in Ein- und Rückkopplungsweg, Stereo-Limiter |

Die Prozessorlast ist eine Schätzung: Die Befehle pro Sample wurden auf dem
Desktop gezählt und auf den Cortex-M7 übertragen. Mit 4 Leitungen braucht
die Engine auf dem Desktop 65–78 % der Zeit der 8-Leitungs-Version, dazu
kommt der doppelt so häufige Steuerpfad. Den echten Wert zeigt der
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
