# Hardware-Test (Schritt 1)

Die Test-Firmware `aether_hwtest.bin` prüft alle Hardware-Details, auf die sich
der Reverb später verlässt. Deine Ergebnisse trage ich in `firmware/common/hw_map.h`
ein (Reihenfolge der Potis, LED-Reihenfolge, Schalterorientierung, Gate-Polarität,
Pegel).

**Bedienung:** Taster ca. 0,7 s **halten** → nächste Seite. Beim Seitenwechsel
zeigen die LEDs kurz die Seitennummer: Seite 1–4 = 1–4 weiße LEDs,
Seite 5–6 = 1–2 magentafarbene LEDs. Beim Einschalten leuchten die vier LEDs
nacheinander cyan auf.

Im Folgenden heißt „LED 0…3“ die interne Nummer. Wo sie auf dem Panel sitzt,
findest du auf Seite 4 heraus.

---

## Seite 4 zuerst: LED-Reihenfolge und Farben
LED 0 rot, LED 1 grün, LED 2 blau, LED 3 weiß (Dauerlicht).

| Frage | Antwort |
|---|---|
| Wo sitzt die **rote** LED (z. B. „oben links“)? | |
| Wo sitzt die **grüne**? | |
| Wo sitzt die **blaue**? | |
| Wo sitzt die **weiße**? | |
| Sind alle Farben „rein“ (kein Rot, das grün aussieht usw.)? | |

## Seite 1: Durchreichen und Pegel
Audio In → Out ohne Bearbeitung (Verstärkung exakt 1). LED 0/1 = Eingang L/R,
LED 2/3 = Ausgang L/R. Farben: grün (leise) → gelb (ab −18 dBFS) → orange (ab −6 dBFS)
→ **rot = ab −1 dBFS (Clipping-Grenze)**.

| Test | Ergebnis |
|---|---|
| Signal nur in **In L**: leuchten beide Eingangs-LEDs (L→R-Normalisierung)? | |
| Signal in In L **und** In R: getrennte Anzeige? | |
| Ab welcher Eingangsspannung (Vpp) wird die Eingangs-LED **rot**? (z. B. Oszillator mit bekanntem Pegel, Lautstärke hochdrehen) | |
| Klingt der Durchgang sauber (kein Rauschen, Brummen, LED-Knistern)? | |
| Optional: Polarität. Ein Klick/Impuls durch das Modul und daneben direkt aufnehmen – gleiche Richtung oder gespiegelt? | |

## Seite 2: Potis und CV
Das zuletzt bewegte Poti wird angezeigt: Index 0–3 → LED 0–3 **grün**,
Index 4–6 → LED 0–2 **blau**. Helligkeit = Wert. Ganz oben (≥ 98,5 %) wird
die LED **weiß**, ganz unten (≤ 1,5 %) **dunkelrot**.

| Panel-Beschriftung (Desmodus) | Farbe + LED | Rechtsanschlag weiß? | Linksanschlag dunkelrot? | CV 0→5 V bewegt dieselbe LED? |
|---|---|---|---|---|
| Blend | | | | |
| Tone | | | | |
| Regen | | | | |
| Speed | | | | |
| Index | | | | |
| Size | | | | |
| Dense | | | | |

Außerdem: Wird die LED beim Drehen im Uhrzeigersinn **heller**? Zittert die
Helligkeit, wenn du nichts berührst (Rauschen)?

## Seite 3: Schalter, Gate, Taster
LED 0 = Schalter 0, LED 1 = Schalter 1 (rot = Position „A“, grün = Mitte,
blau = Position „B“). LED 2 = Gate (weiß bei aktivem Gate), LED 3 = Taster
(weiß beim Drücken; kurzes Drücken wechselt die Seite nicht).

| Test | Ergebnis |
|---|---|
| Welcher Schalter steuert LED 0 (LIM/DST/SHM oder BND/LRP/JMP)? | |
| Schalter 0: welche Stellung ist rot, welche blau? | |
| Schalter 1: welche Stellung ist rot, welche blau? | |
| Gate: LED 2 **an**, wenn +5 V am FSU-Eingang? (oder umgekehrt: an ohne Kabel?) | |
| Taster: LED 3 an beim Drücken? | |

## Seite 5: Testtöne
Schalter 0: A = 1-kHz-Sinus bei **−1 dBFS**, Mitte = **−12 dBFS**,
B = positive Polaritäts-Pulse (2 ms, alle 0,5 s, halbe Vollaussteuerung).
Schalter 1: A = nur links, Mitte = beide, B = nur rechts.

| Test | Ergebnis |
|---|---|
| Ausgangsspannung bei −1 dBFS (Vpp am Oszilloskop oder Multimeter AC-Effektivwert) | |
| Ausgangsspannung bei −12 dBFS | |
| Kommt „nur links“ wirklich nur aus Out L? | |
| Polaritäts-Pulse: zeigen sie nach oben (positiv) oder unten in deiner DAW/am Oszi? | |

(Multimeter: Effektivwert in V × 2,83 ≈ Vpp für den Sinus.)

## Seite 6: CPU-Anzeige
Das zuletzt bewegte Poti erzeugt künstliche Rechenlast. Die LEDs zeigen die
gemessene Durchschnittslast als Balken (je LED 25 %, grün < 50 %, gelb < 75 %, rot).

| Test | Ergebnis |
|---|---|
| Poti links: nur LED 0 schwach grün? | |
| Poti aufdrehen: Balken wächst, wird gelb/rot? Audio knackt erst bei ~100 %? | |

---

**Rückmeldung:** Am einfachsten die Tabellen kopieren und ausgefüllt in den Chat
schicken. Fotos vom Panel mit leuchtenden LEDs helfen ebenfalls.
