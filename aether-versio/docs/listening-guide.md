# Hörleitfaden

Zu jedem Entwicklungsschritt: welche Dateien anhören und worauf achten.
Die Dateien erzeugt `build/desktop/aether_render` in `renders/`.

## Feedback-Runde 4: einzelne Moden, Hold kippt in einen Ton

Rückmeldung: Mit den aktuellen Einstellungen klingt es wieder extrem
resonant, gefühlt sticht eine Frequenz heraus.

Gemessen wurde, wie weit die lauteste Mode der späten Fahne über ihren
Nachbarn (±½ Oktave) steht, nach einem Impuls. Es gab zwei Ursachen, beide
schon vor Runde 3.

**1. Die Matrix speiste jede Leitung zur Hälfte in sich selbst zurück.**
In der 4×4-Hadamard-Matrix ist jedes Diagonalelement ±½. Jede Leitung
wirkte so wie ein eigener Kammfilter, und dessen tiefe Moden ragten in
kleinen und mittleren Räumen 10–18 dB heraus. Bei Size 12 Uhr und Absorb
links waren es 164 Hz mit 10,5 dB, bei Size 9 Uhr und Absorb 8:30 384 Hz
mit 16 dB.

Jetzt hat die Matrix eine leere Diagonale (Konferenzmatrix / √3). Sie ist
ebenso verlustfrei, wie das Paper es verlangt („unitary feedback
matrix“), und kostet gleich viel Rechenzeit. Die Leitungslängen sind neu
gewählt: Von den Sätzen, die die Moden am besten verteilen, ist es der, mit
dem ein Hold mit tiefen Körnern so ruhig bleibt wie bisher.

| Lauteste Mode über ihren Nachbarn | vorher | jetzt |
|---|---|---|
| Testraster Size 9/10:30/12 Uhr × Absorb 7/8:30/10 Uhr, Decay 1 Uhr: schlimmster / Mittel | 16,3 / 12,2 dB | 11,3 / 9,8 dB |
| 55 Einstellungen inkl. Presets: Mittel / schlimmster / Anzahl über 10 dB | 8,7 / 19,7 dB / 22 | 7,0 / 15,5 dB / 8 |
| Size 12 Uhr, Absorb links | 164 Hz, 10,5 dB | keine tiefe Mode, 8,4 dB bei 11,8 kHz |

Die übrigen Spitzen liegen in gedämpften, kurzen Einstellungen in den
Höhen und sind teils eine Folge der Dämpfungskurve.

**2. Warm und Drive ließen Hold-Flächen in einen Sinus kippen.** Jede
Sättigung, die eine verlustfreie Schleife auf Pegel hält, bevorzugt die
lauteste Mode ein wenig. Sie drückt jede Mode mit ihrem eigenen Pegel
zusammen (beim kubischen Anteil ¾ A²), mit dem der anderen aber doppelt so
stark (³⁄₂ A²). Den gehaltenen Pegel gibt sie allen Moden gleich zurück. Über
die tausenden Umläufe eines Holds (in kleinen Räumen über hundert pro
Sekunde) blieb so ein einzelner Ton übrig. Ein erster Versuch, die Wärme im
Hold nur pro Sekunde statt pro Umlauf wirken zu lassen, half bei Rauschen,
nicht aber bei Akkorden.

Jetzt bleibt die Schleife auf dem Hold-Plateau in allen drei Stellungen
linear: Die Wärmekurve blendet aus, Drive nutzt dort die weichere
Begrenzung von Warm. Abklingende Fahnen und Bloom behalten die volle
Sättigung.

| Anteil des stärksten Tons nach 24 s Hold (Absorb 10 Uhr) | Sanft | Warm vorher → jetzt | Drive vorher → jetzt |
|---|---|---|---|
| Akkord, Size 10 Uhr | 86 → 50 % | 78 → 58 % | 82 → 58 % |
| Akkord, Size 12 Uhr | 51 → 63 % | 100 → 69 % | 100 → 69 % |
| lauter Rauschstoß, Size 10 Uhr | 4 → 6 % | 41 → 16 % | 95 → 15 % |
| lauter Rauschstoß, Size 12 Uhr | 3 → 1 % | 33 → 6 % | 16 → 7 % |

Ein Akkord klingt in wenigen Moden, deshalb ist Sanft der Vergleich: Warm
und Drive liegen jetzt höchstens 8 Prozentpunkte darüber, vorher bis zu 49.
Laute Drive-Holds sacken nicht mehr ab: in den ersten 6 s −0,2 dB statt
−3,9 dB.

**Was sich dadurch noch ändert:**
- **Warm- und Drive-Holds** färben nicht mehr selbst. Sie klingen wie
  Sanft und dunkeln wie bisher langsam ab. Gehaltene Akkorde, die vorher
  auf eine Mode trafen, sind dadurch auch etwas leiser (Sanft-Hold eines
  Akkords bei Size 10 Uhr: −25 statt −19 dBFS).
- **Bloom** ist unverändert: Ganz rechts wird die Schleife lauter als 1,
  und mit Sanft und Warm endet der Drone, wie vorher, meist in einem Ton.
  Drive bleibt dort rau und breit.
- **Hold mit tiefen Körnern:** Über drei Zufallsfolgen gemittelt ändert er
  sich in 10 s um 3,35 dB statt 3,06 dB. Der Test nimmt jetzt diesen
  Mittelwert; die eine bisher getestete Folge war ein günstiger Fall für
  die alte Matrix.
- **Size-Fahrten:** Der Klick-Wert steigt bei Absorb 10 Uhr von 5,7 auf
  6,1. Ein Klick läge über 10, die Testgrenze ist jetzt 6,5.
- **Nachklingen:** In kleinen, stark gedämpften Räumen (Size 10 Uhr,
  Absorb 1 Uhr) etwas mehr (Spitzenwert 1,47 → 1,66), in mittleren
  weniger (1,54 → 1,42).
- **Echodichte:** Bei Size 1 Uhr mit Absorb links ist der Hall nach
  586 statt 433 ms voll dicht. Mit Diffusion (Absorb ab 10 Uhr) ist er es
  unverändert nach 26 ms.
- **Aliasing-Test:** Bei Drive zählt jetzt nur, was unter 20 kHz liegt. Der
  5. Oberton eines 5-kHz-Tons faltet an der Halbband-Kante von 25 auf
  23 kHz, das hört niemand. Hörbare Produkte bleiben unter −66 dB.

Zwei neue Tests halten beide Fehler fest. Mit dem alten Stand schlagen sie
fehl (16,3 dB, 95 % in einem Ton), mit dem neuen bestehen sie.

| Datei | Worauf achten |
|---|---|
| `01_grundeinstellung_melodie__vorher_jetzt.mp3` | Melodie, Size/Decay 12 Uhr, Absorb links: brummt eine tiefe Mode mit? |
| `02_grundeinstellung_clap__vorher_jetzt.mp3` | Clap, nur Hall: Hört man vorher einen Ton bei etwa 164 Hz? |
| `03_kleiner_raum_drums__vorher_jetzt.mp3` | Drums, Size 9 Uhr, Absorb 8:30: Klingt die Snare vorher nach einer Röhre (384 Hz)? |
| `04_mittlerer_raum_akkord__vorher_jetzt.mp3` | Akkord, Size 10:30, Decay 2 Uhr: Singt eine Frequenz länger als die anderen? |
| `05_warm_hold_akkord_kleiner_raum__vorher_jetzt.mp3` | Warm, Hold, Size 10 Uhr: Bleibt der Akkord ein Akkord? (30 s je Teil) |
| `06_drive_hold_akkord_mittlerer_raum__vorher_jetzt.mp3` | Drive, Hold, Size 12 Uhr: Vorher wird daraus nach einigen Sekunden ein Sinus, der pumpt. |

## Feedback-Runde 3: Körner bei voller Speed, Pre-Delay auf dem Schalter

Rückmeldung: Die Körner klingen bei voll aufgedrehter Speed sehr kaputt.
Pre-Delay lieber auf den Kippschalter.

**Körner:** Bei 256 Hz entstehen pro Sekunde und Leitung 256 Körner. Mit
den 1,5-ms-Blenden aus Runde 2 und zufälligen Kornlängen wurde ein Ton dort
fast nur noch Knistern: Die Höhen zwischen 1,5 und 6 kHz lagen nur 8 dB
unter dem Ton (vor Runde 2: 18 dB). Jetzt werden die Blenden ab 45 Hz
(2 Uhr) mit Speed länger und die Kornlängen gleichmäßiger, bis die Körner
ganz rechts wieder voll überlappen. Der Übergang folgt der dritten Potenz
der Oktavlage, die Rauheit steigt also gleichmäßig an, statt in der Mitte
einen Buckel zu machen. Bis 2 Uhr bleibt alles wie in Runde 2. Jedes Korn
behält die Blende, mit der es begonnen hat: Ein Speed-Sprung schaltet
nichts mitten im Korn um.

| Höhen (1,5–6 kHz) re. Ton, Sinus 440 Hz, Depth 3:30 | 21 Hz | 45 Hz | 74 Hz | 100 Hz | 155 Hz | 256 Hz |
|---|---|---|---|---|---|---|
| vor Runde 2 | −39 | −37 | −34 | −31 | −26 | −18 |
| Runde 2 | −35 | −26 | −22 | −18 | −13 | −8,5 |
| jetzt | −35 | −26 | −24 | −25 | −22 | −19 |

Kompromiss: Voll überlappende Körner verlieren mehr Energie (die Summe
zweier unabhängiger Lesungen ist leiser als jede einzelne). Ein Hold mit
tiefen Körnern bei voller Speed verliert in großen Räumen jetzt etwa
3–5 dB in 10 s in den Tiefen (Runde 2: unter 1 dB, vor Runde 2: 1–3 dB).

**Pre-Delay auf dem Schalter, Mix auf dem Regler:**
- BND / LRP / JMP: 10, 50 oder 250 ms. Die Beispiel-Settings des Vorbilds
  nutzen 7 ms (Coffin, Plate), 40–60 ms (Room, Hall, Ambient) und
  210–500 ms (Reverse, Heaven).
- Umschalten blendet in 30 ms von der alten zur neuen Verzögerung über.
  Ein Gleiten (wie beim Drehen des alten Reglers) hätte bei jedem Umlegen
  einen Bandjauler erzeugt, im Test lag dabei die Energie neben dem Ton bei
  −12 dB, mit Überblendung bei −44 dB.
- Mit Reverse stellt der Schalter die Stücklänge ein: 114, 210 oder
  385 ms. Die Kurve beginnt jetzt bei 100 statt 42 ms, sonst wäre die
  kürzeste Stufe ein 52-ms-Stottern.
- Mix sitzt wieder stufenlos auf Blend (Werte der Beispiel-Settings:
  10:30 statt 35 %, 1:30 statt 65 %, ganz rechts statt 100 %).
- Pre-Delay folgt keiner CV mehr (Schalter haben am Versio keinen
  CV-Eingang). Dafür folgt jetzt Mix der Blend-CV.

| Datei | Worauf achten |
|---|---|
| `01_koerner_voll_melodie__vorher_jetzt.mp3` | Melodie, Hall, Depth 3:30, Speed ganz rechts: kaputt oder gleichmäßig? |
| `02_koerner_sweep_melodie__vorher_jetzt.mp3` | Speed fährt in 12 s von 12 Uhr bis ganz rechts: steigt die Rauheit gleichmäßig? |
| `03_predelay_schalter_drums__vorher_jetzt.mp3` | Drums, Room; vorher dreht der Regler in Sprüngen 10 → 50 → 250 ms (Jaulen), jetzt wird der Schalter umgelegt. |

## Feedback-Runde 2: Resonanzen, rauere Körner, Lautstärke

Rückmeldung nach dem Paper-Abgleich: Die 4-Leitungs-Version klingt zum Teil
sehr resonant; im Browser bleiben bei langem Decay einzelne hohe Töne
stehen; die Körner dürften rauer sein; die Lautstärke ist zum Teil sehr
krass.

**Ursachen und Änderungen:**
- **Stehende hohe Töne:** Eine Laufzeit mit Nachkommaanteil wird
  interpoliert, und das kostet etwas Höhen, je nach Anteil zwischen 0 und
  0,5 dB pro Umlauf bei 10 kHz. Jede Leitung verlor also anders viel. Im
  Hold und bei langem Decay überlebten die Töne der verlustärmsten Leitung:
  Nach 10 s ragten einzelne hohe Töne über 20 dB heraus, mit 4 wie mit
  8 Leitungen. Jetzt rasten ruhende Laufzeiten mit höchstens 4 Samples pro
  Sekunde auf ganze Samples ein (Tonhöhenänderung < 0,2 Cent). Alle
  Leitungen verlieren gleich viel, eine Sanft-Hold-Fläche steht auch in den
  Höhen unverändert.
- **Gleichmäßiges Abklingen:** Die Verstärkung pro Umlauf richtet sich nach
  der Länge jeder Leitung (wie bei Jot). Mit einer gemeinsamen Verstärkung
  (Paper) klingen Moden der längsten Leitung länger.
- **Diffusion bis 0,6** statt 0,8: Bei 0,8 klangen kleine Räume mit
  4 Leitungen nach.
- **Rauere Körner:** Blende 1,5 statt 4 ms, Kornlängen zufällig ½- bis
  2-mal. Das Knistern an den Kornwechseln ist im Mittel etwa 10 dB
  lauter (bei schneller Speed 16 dB) und kommt unregelmäßig. Nebenbei hält der Hold mit Körnern
  besser, weil seltener zwei Körner gleichzeitig klingen.
- **Lautstärke:** Ein langsamer Pegelausgleich nur auf dem Hall (ab
  −20 dBFS RMS, 3:1, Ansprechzeit 0,2 s, Rücklauf 2 s). Normale Fahnen
  bleiben darunter und werden nicht angefasst. Bloom ist etwa 4–5 dB
  leiser, Hold mit immer neuem Material wächst nicht mehr so weit. Die
  Sättigung in der Schleife bleibt unverändert, Drive klingt also gleich.
- **Warm und Drive im Hold:** Weil die Schleife jetzt in den Höhen
  verlustfrei ist, gewann bei Warm nach etwa 12 s ein einzelner Ton
  (794 Hz mit ungeraden Obertönen) und schluckte die Fläche. Wie im Paper
  beschrieben, gleicht jetzt ein ganz leichter Tiefpass die Obertöne aus:
  Er bleibt bei Warm und Drive im Hold und Bloom aktiv, auch mit Absorb
  links. Die Fläche dunkelt dadurch langsam ab, statt zu kippen.

**Messwerte (vorher → jetzt):**

| Messung | vorher | jetzt |
|---|---|---|
| Hold, Spitzen in den Höhen nach 10 s (Größe 0,6 / 0,85) | 25 / 22 dB | 9 / 5 dB |
| Hold, Höhen bei 6 kHz in 10 s | −4 bis −9 dB | ±0 dB |
| Nachklingen einzelner Frequenzen (Mittel über 12 Räume) | 1,45× | 1,30× |
| dasselbe mit voller Diffusion, kleiner Raum (Größe 0,25) | 1,75× | 1,4× |
| Knistern an den Kornwechseln (schnelle Speed) | −41 dB | −25 dB |
| Hold mit tiefen Körnern, schlechtester Fall in 10 s | −7,2 dB | −3,3 dB |
| Bloom mit wiederholtem Akkord | −13 dBFS | −18 dBFS |
| Bloom mit Drive | −11 dBFS | −17 dBFS |
| Flash | 105,7 KB | 109,2 KB |

| Datei | Worauf achten |
|---|---|
| `NN_…__vorher_jetzt.mp3` | Je 10 s vorher, kurze Pause, 10 s jetzt. |
| `04_kleiner_raum_diffus_clap…` | Kleiner Raum, volle Diffusion: weniger Nachklingen? |
| `05_hold_absorb_links_akkord…` | Hold wie im Browser (Absorb links): Vorher dünnen die Höhen aus und einzelne Töne bleiben stehen, jetzt steht die Fläche. |
| `06_hold_warm_akkord…` | Warm im Hold: lebt die Fläche, ohne zu kippen? |
| `07_…`, `08_koerner_schnell_tief_melodie…` | Rau genug? Zu knisternd? |
| `09_heaven_bloom_akkord…`, `10_hall_tilt_rechts_akkord…` | Lautstärke jetzt im Rahmen? |

## Paper-Abgleich: alle Abweichungen vom Vorbild umgebaut

Grundlage ist der Volltext des Papers zum Vorbild (ICMC 2015). Gewünscht
war, alle Abweichungen anzugleichen. Den Abgleich im Detail zeigt
[research.md](research.md), „Aussagen des Papers“.

**Was jetzt wie beim Vorbild ist:**
- **4 Leitungen** mit einer Hadamard-Matrix statt 8 in zwei Gruppen (seit
  Runde 4 eine ebenso verlustfreie Matrix ohne Selbstrückkopplung). Die
  8-Leitungs-Version gibt es noch als Vergleichs-Build
  (`-DAETHER_FDN_LINES=8`).
- **Dämpfung:** ein Tiefpass 1. Ordnung pro Leitung, für alle gleich
  (16 kHz → 1,2 kHz), und eine Verstärkung pro Umlauf für alle Leitungen.
- **Diffusion:** Allpässe bis 0,8, alle kürzer als 15 ms.
- **Sättigung:** symmetrisch, Chebyshev 3. Grades, also vor allem der
  3. Oberton.
- **Bloom** bis ×1,25 pro Umlauf.
- **Depth rechts: Körner.** Jedes Korn liest mit einer zufälligen, festen
  Verzögerung, Speed ist die Kornrate. Kein Chorus, kein Doppler.
- **Depth links:** Sinus bis 100 % der Laufzeit.
- **Shimmer** bleibt am Ende des rechten Wegs.
- **Schnelle CV:** Steuerrate 2 kHz (Web-Seite 1,5 kHz), Median aus 3 gegen
  Ausreißer, Glättung, die beim Bewegen bis 400 Hz aufmacht.
- **Reverse:** Die Stücke überlappen nur kurz (ein Achtel, 4–12 ms).
- **Tilt:** ±24 dB in den Höhen, symmetrisch, ohne Lautheitsausgleich.

**Eigene Lösungen und Kompromisse:**
- **Körner nacheinander statt in vier Lagen.** Vier überlappende Fenster
  verlieren bei unkorrelierten Lesepositionen gut 4 dB pro Umlauf: Hold
  und lange Fahnen sterben. Jeder Ausgleich dafür wurde instabil. Jetzt
  klingt jedes Korn allein und blendet in 4 ms ins nächste über; nur dort
  werden die Höhen leistungsrichtig ausgeglichen. Klanglich bleibt es
  körnig ohne Doppler.
- **Tiefe, schnelle Körner** dunkeln den Hall etwas ab und verkürzen ihn,
  in kleinen Räumen deutlich (bei schneller Speed bis 10–25 dB weniger
  in 10 s Hold). Bei langsamer und mittlerer Speed bleibt der Hold
  innerhalb ±4 dB.
- **Sinus-Tonhöhendeckel ±15 %.** Ohne ihn wird tiefe, schnelle Modulation
  zu Audio-FM, und der Hall klingt in Sekundenbruchteilen ab. Bei schneller
  Speed sinkt die Tiefe deshalb automatisch.
- **Nachklingen kleiner Räume:** 4 Leitungen mit Diffusion 0,8 lassen in
  kleinen Räumen einzelne Frequenzen etwas länger stehen als 8 Leitungen
  (auch mit 0,7 kaum besser). Wenn dich das stört: Absorb etwas weiter
  rechts, Depth etwas aus der Mitte, oder wir gehen zurück auf 8 Leitungen.
  (Runde 4: Die Hauptursache war die Selbstrückkopplung der Matrix, siehe
  oben.)
- **Warm und Drive** färben jetzt mit ungeraden Obertönen, also eher
  „Röhre/Band“ als „Transistor-warm“. Laute Drive-Holds sacken in 4 s um
  bis zu 1,5 dB ab und pendeln sich dann ein.
- **Tilt ganz rechts** wird deutlich lauter; der Limiter fängt es.
- **Schnelle Size-Sprünge** klingen perkussiv (Becken-Swoosh), wie im
  Paper beschrieben.

**Messwerte (vorher → jetzt):**

| Messung | vorher | jetzt |
|---|---|---|
| Nachhall Coffin / Room / Plate / Hall / Ambient | 0,2 / 1,3 / 3,4 / 5,4 / 12 s | 0,19 / 1,9 / 3,9 / 6,1 / 12,8 s |
| Obertöne Sanft / Warm / Drive (220 Hz, Decay 0,6) | −47 / −33 / −21 dB | −45 / −35 / −30 dB |
| 3. Oberton im Hold, Sanft / Warm / Drive | – | −56 / −45 / −36 dB |
| Pegelneutralität der Wärmekurve | – | 0,03 dB |
| Körner Depth 3–4 Uhr, Nachhall-Änderung | – | +14 / −21 % |
| Steuerrate Modul | 1 kHz | 2 kHz |
| Flash | ~105 KB | 105,7 KB von 128 KB |
| Rechenlast (Schätzung) | 47–68 % | 35–55 % |

Spektraler Schwerpunkt der Vergleichs-Renders, vorher → 4 Leitungen →
8 Leitungen (ohne die erste Sekunde):

| Render | Schwerpunkt (Hz) | Pegel (dB) |
|---|---|---|
| Room, Drums | 286 → 217 → 265 | −20,2 → −19,0 → −19,8 |
| Plate, Clap | 1333 → 1509 → 1533 | −59,6 → −58,0 → −59,2 |
| Hall, Akkord | 448 → 356 → 377 | −47,4 → −45,5 → −45,7 |
| Ambient, Melodie | 755 → 737 → 760 | −32,0 → −32,9 → −33,4 |
| Ambient schnell, Akkord | 401 → 442 → 449 | −44,5 → −44,9 → −44,7 |
| Shimmer, Melodie | 1088 → 1520 → 1135 | −32,9 → −32,7 → −33,3 |
| Techno-Hold-Pad, Akkord | 387 → 355 → 309 | −39,0 → −36,7 → −38,3 |
| Heaven, Akkord | 629 → 739 → 711 | −16,9 → −18,1 → −18,2 |
| Coffin, Drums | 293 → 328 → 303 | −19,5 → −20,0 → −19,7 |

| Datei | Worauf achten |
|---|---|
| `vergleich/NN_<preset>_<signal>__alt_neu4_neu8.mp3` | Je 10 s: alte Version, dann 4 Leitungen (neu), dann 8 Leitungen, getrennt durch kurze Pausen. Klingt 4 näher am Vorbild? Ist 4 zu metallisch oder zu ringend gegenüber 8? |
| `06_shimmer_melody…` | Der Shimmer ist mit 4 Leitungen heller. Zu grell? |
| `05_ambient_fast_chord…` | Körner bei schneller Speed: rau genug, zu dunkel, zu kurz? |
| `07_techno_holdpad_chord…` | Hold mit Körnern: steht die Fläche, oder sackt sie ab? |

Im Browser-Hörtest: Depth rechts langsam aufdrehen (Speed 7 Uhr, dann
12 Uhr), Size schnell hin und her drehen, Tilt ganz rechts, Drive im Hold.

## Feedback-Runde 1: Speed-Regler, Mix-Schalter, mehr Charakter

Rückmeldung nach dem ersten Hörtest: klingt gut, hat aber noch nicht ganz
den Charakter des Vorbilds; Speed soll ein Drehregler sein. Gewünscht:
mehr Korn und weniger Hi-Fi, wärmer mit mehr Sättigung, größer, länger und
dunkler. Mehr Bewegung war ausdrücklich nicht gewünscht.

**Bedienung:**
- **Speed** ist jetzt der Speed-Regler: stufenlos und exponentiell von
  0,5 bis 256 Hz, wie beim Vorbild. 12 Uhr ≈ 11 Hz. Die alten Stufen
  liegen bei 7 Uhr (0,5 Hz), 11:15 (7 Hz) und 2:15 (45 Hz).
- **Mix** wandert auf den Schalter BND / LRP / JMP: 35 % / 65 % / 100 % nass.
- **Pre-Delay** liegt jetzt auf dem Blend-Regler.
- **Depth** war schon da: der Index-Regler (bipolar, links Sinus, rechts
  Zufall und Shimmer).

**Klang:**
- **Korn:** Die 8 Leitungen bilden zwei Hadamard-Gruppen à 4, die pro
  Umlauf nur einen Teil ihrer Energie austauschen (6 % bei Absorb links,
  20 % ab 10 Uhr; die alte Matrix entsprach 50 %). Das Echo wird dadurch
  langsamer dicht, der Hall flattert und körnt mehr, bleibt aber verlustfrei.
- **Weniger Hi-Fi:** In der Schleife rechnet jetzt eine 4-Punkt-Hermite-
  statt einer 6-Punkt-Lagrange-Interpolation. Unter Modulation verliert sie
  pro Umlauf etwas Höhen.
- **Wärme:** Jede Leitung hat eine pegelneutrale Polynomkurve
  (2. und 3. Oberton). Sie wird aus dem laufenden Signalpegel jeder Leitung
  nachgeführt (Bussgang-Ausgleich), deshalb wird der Hall nicht lauter oder
  kürzer. Sie färbt auch normale Fahnen, nicht nur laute.
  Clean heißt jetzt **Sanft**.
- **Größer und länger:** Size reicht bis 230 statt 150 ms mittlerer
  Leitungslänge, und Decay dehnt mit wachsender Größe stärker.
- **Dunkler:** Absorb-Eckfrequenz 7 kHz → 1 kHz (vorher 10 → 1,2 kHz).
  Auch ganz links klingen die Höhen etwas schneller ab als die Tiefen
  (T60 der Höhen ≈ 60 %). Der Halleingang ist ab 10 kHz sanft begrenzt.

**Was ich dabei abgewogen habe:**
- **Hold:** Eine nichtlineare Kurve in einer verlustfreien Schleife lässt
  über tausende Umläufe einzelne Töne gewinnen; im Test fiel eine
  Hold-Fläche damit um 9,5 dB. Deshalb blendet die Wärme zum Hold hin aus:
  bei Sanft ganz (Hold steht wie eingefroren), bei Warm bleiben 30 %, bei
  Drive 50 %. Warm- und Drive-Holds leben dadurch und verschieben sich
  langsam (bis etwa 2 dB in 10 s bei kleinen Räumen), das ist gewollt.
- **Bloom-Balance:** Ohne Modulation kann ein Bloom links und rechts
  unterschiedlich laut werden (bis etwa 10 dB). Das war schon vorher so
  und kommt aus der Raumresonanz, die gerade gewinnt; mit etwas Depth
  gleicht es sich aus. Ich habe es notiert und noch nicht geändert.

**Messwerte:**

| Messung | vorher | jetzt |
|---|---|---|
| Nachhall Room / Plate / Hall / Ambient | 1,1 / 2,4 / 3,4 / 7 s | 1,3 / 3,4 / 5,4 / 12 s |
| Obertöne Sanft / Warm / Drive (220 Hz, −6 dBFS, Decay 0,6) | −77 / −71 / −33 dB | −47 / −33 / −21 dB |
| dasselbe auf Hold | −57 / −20 / −28 dB | −67 / −21 / −17 dB |
| Hold-Pegeländerung Sanft in 10 s (Size 9 Uhr / 12 / 4 Uhr) | – | −0,4 / −0,1 / ±0,2 dB |
| Aliasing mit Oversampling | < −72 dB | < −72 dB |
| Rechenlast (Schätzung) | 45–65 % | 47–68 % |

Spektraler Schwerpunkt der Vergleichs-Renders (vorher → jetzt): Hall-Drums
227 → 214 Hz, Ambient-Akkord 626 → 495 Hz, Plate-Melodie 759 → 677 Hz,
Clap mit Absorb links 1692 → 1623 Hz. Nur der Room-Drums-Render ist heller
(199 → 236 Hz), weil Size und Mix dort anders wirken.

| Datei | Worauf achten |
|---|---|
| `vergleich/*_vorher.wav`, `vergleich/*_neu.wav` | Gleiche Einstellungen vor und nach der Runde: Room- und Hall-Drums, Ambient-Akkord, Plate-Melodie, Clap mit Absorb links (Korn). Ist es wärmer, dunkler, größer? Zu dunkel? Zu körnig? |
| `demos/mod_speed.wav` | Speed wird in 14 s von 7 Uhr bis 5 Uhr und zurück gedreht, erst mit Sinus, dann mit Zufall. Wo kippt Chorus in Vibrato, wo in raue FM? Knackt etwas? |
| `ambient/*.wav`, `hall/*.wav` | Länger und dunkler als vorher; passt die Länge zu den Beispiel-Settings des Vorbilds? |
| `heaven/*.wav` | Bloom mit der neuen Wärme. |

Im Browser-Hörtest: Speed langsam durchdrehen, den Mix-Schalter umlegen,
Sanft / Warm / Drive im Hold vergleichen.

## Schritt 9: Feinschliff, Review, Handbuch

- **Handbuch:** in der README, mit Uhrzeit-Stellungen, LEDs,
  Beispiel-Settings und je fünf Patch-Ideen für Techno und Ambient.
  - Die Patch-Ideen gibt es auch als Presets im Renderer
    (`--preset techno_room` usw.) und als Knöpfe auf der Hörtest-Seite.
  - Unter jedem Regler der Seite steht die Uhrzeit-Stellung fürs Modul.
- **Review:**
  - **Echtzeit:** keine Allokation, keine Ausnahmen, Transzendente nur
    pro Block.
  - **Klicks:**
    - Ein Charakterwechsel mitten in einer Überblendung konnte springen.
      Jetzt gleitet die Kennlinie selbst, das spart nebenbei Rechenzeit.
    - Ansonsten sind alle Wege rampen- oder gleitgeschützt.
  - **Stabilität:** Die Ausgangsgrenze des Oversamplers ist berechnet und
    getestet.
- **Rechenlast:**
  - Die Befehle pro Sample wurden mit callgrind gezählt (skalar, ohne SIMD,
    wie auf dem Cortex-M7): ~5 900 im schlimmsten Fall (Drive, Shimmer,
    Reverse, Bloom), ~5 350 ohne Modulation.
  - Der ARM-Code ist statisch 5–25 % kürzer als der x86-Code. Daraus folgt
    eine Schätzung von 45–65 % der 480 MHz. Den Messwert liefert der
    Diagnosemodus am Modul.
  - Neu: Die Modulation rechnet nicht, solange Depth in der Mitte steht.

| Datei | Worauf achten |
|---|---|
| `techno_*/drums.wav` | Kick-Room, Metall-Kiste, Dub-Platte, Hold-Pad, Reverse-Throw mit Drums: Taugt es im Track? |
| `ambient_*/melody.wav`, `ambient_*/chord.wav` | Endlosfläche, Shimmer-Wolke, Chorus-Hall, Reverse-Swells, Warmer Bloom. |

## Schritt 8: Charakter (Clean / Warm / Drive)

Neu: der Charakter-Schalter (Panel LIM / DST / SHM). Er bestimmt, wie die
Schleife laute Signale begrenzt.
- **Alle Modi:** Unter einer Kniespannung sind die Kennlinien exakt linear.
  Leise Signale klingen in allen drei Stellungen bitgleich, auch der T60
  bleibt gleich.
- **Clean:** Die Schleifen-AGC regelt den Pegel ohne Obertöne. Die
  Kennlinie (Knie 0,6, Decke 1) fängt nur Spitzen ab.
- **Warm:** Die Kennlinie ist unsymmetrisch; die negative Seite setzt früher
  und tiefer ein. Das ergibt vor allem den 2. Oberton und rundere Spitzen.
  Hörbar wird es bei Hold, Bloom und lauten Signalen.
- **Drive:** niedrige Knie und Decke (0,12 / 0,5). Die Sättigung bestimmt den
  Pegel lauter Fahnen und Drones, nicht die AGC, deren Schwelle ×1,6 höher
  liegt. Klangbild: dichte Obertöne, Knurren, Verdichtung.
- **Oversampling:** Die Sättigung läuft mit 96 kHz.
  - Ein eigener polyphaser IIR-Halbband (6 Allpass-Koeffizienten) tastet
    hoch und wieder herunter: flach bis 20 kHz, Spiegel < −99 dB.
  - Seine Verzögerung (3,19 Samples) ist in den Leitungslängen ausgeglichen.
- **Gleichanteil:** Die unsymmetrische Kennlinie erzeugt in jedem Umlauf
  Gleichspannung. Ein DC-Blocker direkt hinter dem Sättiger entfernt sie,
  bevor sie in die Leitungen läuft.
- **Umschalten:** Die Kennlinie gleitet in 30 ms von einer Form zur anderen,
  auch wenn mitten im Gleiten erneut umgeschaltet wird.
- **LEDs:** Nach dem Umschalten zeigen die beiden Pegel-LEDs 1,5 s lang den
  Modus: Clean weiß, Warm bernstein, Drive rot (ruhig, anders als das
  flackernde Rot des Limiters).

| Datei | Worauf achten |
|---|---|
| `demos/character_bloom.wav` | Ein Akkord, Decay ganz rechts (Bloom). Alle 8 s Clean → Warm → Drive → Clean. Gleicher Drone, drei Farben: Wird Warm runder, Drive rauer? Klickt das Umschalten, springt die Lautstärke? |
| `demos/character_drums.wav` | Heiße Drums (+6 dB) im Room, je zwei Takte Clean, Warm, Drive. Warm ist hier dezent, Drive deutlich: Klingt es nach Bandsättigung oder nach Kaputt? |
| `heaven/*.wav` | Unverändert Clean; zum Vergleich mit dem Bloom oben. |

Messwerte (Test `character`):

| Messung | Clean | Warm | Drive |
|---|---|---|---|
| Obertöne, 220 Hz mit −6 dBFS, Decay 0,6 | −77 dB | −71 dB | −33 dB (h2 −34, h3 −39) |
| dasselbe auf Hold | −57 dB | −20 dB (h2 −20, h3 −45) | −28 dB |
| Bloom-Pegel (Größe 0,5) | −13,3 dBFS | −11,4 dBFS | −16,7 dBFS |
| lauter Burst auf Hold, nach 6 s | −1,0 dB | −1,6 dB | −2,2 dB |
| Gleichanteil (laut auf Hold / im Bloom) | −88 / −114 dBFS | −90 / −118 dBFS | −97 / −116 dBFS |
| 120 s Heaven mit Depth 0,9: Pegeländerung | −0,01 dB | −0,02 dB | +0,03 dB |

- **Aliasing:** Sinus mit −1 dBFS bei 5, 10 und 15 kHz, Absorb 0. Mit 2×
  Oversampling liegen alle nicht-harmonischen Anteile unter −65 dB. Ohne
  Oversampling wären es bis −12 dB (Drive, 15 kHz).
- **Grenzfall:** Bei einem Vollaussteuerungs-Sinus über 10 kHz im
  ungedämpften Drive-Sättiger allein (Messung ohne die Hallschleife) bleiben
  auch mit 2× Oversampling Faltungsprodukte von −28 bis −50 dB. In der
  Schleife kommen so hohe Pegel bei so hohen Frequenzen praktisch nicht vor.
  Falls es am Gerät doch hörbar wird, ist 4× Oversampling für Drive die
  Reserve.
- **Umschalten im Hold alle 0,37 s:** Impulsivität 4,7 (Klick > 10).
- **Rechenlast:** Das Oversampling kostet am Desktop etwa 17 % der
  Hall-Rechenzeit. Der Wert am Modul folgt aus dem Diagnosemodus.

## Schritt 7: Reverse

Neu: Reverse.
- **Schalten:** Der FSU-Taster rastet ein und aus; zusätzlich schaltet der
  Gate-Eingang, solange er high ist (ODER).
- **Was passiert:** Statt des vorverzögerten Signals bekommt der Hall das
  Eingangssignal rückwärts, in Stücken von 42 bis 500 ms. Die Stücklänge
  stellt dann das Pre-Delay-Poti ein (12 Uhr ≈ 145 ms).
- **Technik:**
  - Zwei Leseköpfe laufen um ein halbes Stück versetzt rückwärts durch
    den Pre-Delay-Puffer. Jeder springt nur dort zurück, wo sein Fenster
    null ist.
  - Die Fenster sind sin-förmig (equal power): Die beiden Köpfe lesen
    unabhängige Stellen, also bleibt die Lautstärke gleich.
  - Eine neue Stücklänge wird nur an einem Sprung übernommen. Drehen am
    Poti knackt deshalb nie.
- **Ein/Aus:** blendet in 20 ms über (equal power).
- **Reverse-LED (LED 2):** magenta. Die Helligkeit fällt über jedes Stück
  sägezahnförmig ab, so sieht man die Stücklänge.

| Datei | Worauf achten |
|---|---|
| `reverse/*.wav` | Preset Reverse (Mix voll, Size 0, Decay 0, ~390 ms): fast nur das umgedrehte Signal. Klingen die Anschläge sauber rückwärts angeschwollen? Pumpt oder flattert die Lautstärke an den Stückgrenzen? |
| `demos/reverse_melody.wav` | Melodie rückwärts (~200-ms-Stücke) in eine kleine Kammer. |
| `demos/reverse_lengths.wav` | Akkorde in einen Hall, Stücklänge 42 / 95 / 220 / 500 ms, je 4 s. Ab welcher Länge wird es musikalisch, wo zu zerhackt? |
| `demos/reverse_toggle.wav` | Drums im Room, Reverse wechselt alle zwei Takte: Ein- und Ausschalten ohne Knacken. |

Messwerte (Test `reverse`):

- Ein Impuls kommt spätestens nach zwei Stücklängen zurück (danach < −47 dB).
- Ein abklingender Burst kehrt sich um:
  - rückwärts: Anstieg +0,37 dB/ms vor der lautesten Stelle
  - vorwärts: −0,29 dB/ms danach
- Rauschen bleibt gleich laut (+0,2 dB).
- Umschalten und Längensprünge: Impulsivität 3,1 (Klick > 10).
- Mix 0: das trockene Signal bleibt unverändert.

Im Browser-Hörtest: Melodie mit Preset Reverse; dann Drums mit Preset Room,
„alle 3,75 s“, und Reverse im Takt umschalten.

## Schritt 6: Modulation (Depth, Speed, Shimmer)

Neu: Depth (Index-Poti, bipolar, Mitte = exakt aus) und das Modulationstempo
(Schalter BND/LRP/JMP = langsam 0,5 Hz / mittel 7 Hz / schnell 45 Hz).

- **Links von der Mitte:** Jede der 8 Leitungen hat einen eigenen Sinus-LFO
  mit eigener Phase und um ±5 % verstimmter Rate. Das ergibt einen
  Mehrphasen-Chorus ohne gemeinsames Schweben. Voll links: ±17 Cent.
- **Rechts von der Mitte:** weiche Zufallsbewegung je Leitung; der Raum
  „atmet“ und wandert. Voll bei etwa 2:30 Uhr: ±27 Cent.
- **Letzte 20 % rechts (ab etwa 2:30 Uhr):** Der Oktav-Shimmer blendet linear
  ein. Ein Tonhöhenschieber (+12 Halbtöne) in der Rückkopplung lässt jeden
  Durchlauf eine Oktave höher klingen, jede Oktave leiser als die vorige.

Die Tonhöhenschwankung ist bei allen drei Tempi gleich groß; beim schnellen
Tempo sind die Auslenkungen also winzig („Glätten“), beim langsamen groß. Die
Auslenkung ist auf 30 % jeder Leitung begrenzt, damit winzige Räume
funktionieren. Tempo-Wechsel und Depth-Sprünge gleiten, die zusätzliche
Tonhöhenänderung beim Umschalten bleibt unter der Modulation selbst.

Mod-LED (LED 1): blau = Sinus, bernstein = Zufall, mit Shimmer zunehmend
weiß. Die Helligkeit folgt der Modulation; beim schnellen Tempo blinkt sie
mit 1/16 der Rate, damit man es sieht.

| Datei | Worauf achten |
|---|---|
| `demos/mod_small_room.wav` | Kleine Kammer mit Claps, je 4 s: ohne Modulation (metallisch, „Röhre“), Sinus mittel, Zufall mittel, Zufall langsam. Wird der Klang glatter, ohne zu leiern? |
| `demos/mod_depth_sweep.wav` | Hall mit Melodie: Depth von der Mitte nach ganz links (Chorus), zurück und nach ganz rechts (Zufall, am Ende Shimmer). Wo kippt es ins Leiern? Ist der Einsatz des Shimmers zu früh, zu spät, zu laut? |
| `demos/mod_speed.wav` | Akkord, je 5 s langsam/mittel/schnell, erst Sinus, dann Zufall. Klingt „schnell“ glättend oder schon rau/körnig? Knackt das Umschalten? |
| `demos/shimmer.wav` | Shimmer auf einem großen Raum: Die Oktaven bauen sich auf und verklingen. Zu viel Glitzer, zu wenig? Zischelt es oben? |
| `demos/shimmer_drone.wav` | Ein Akkord in Hold mit Shimmer: endlos steigende Fläche, begrenzt durch AGC und Absorb. |
| `hall/*.wav`, `ambient/*.wav`, `ambient_fast/*.wav` | Die Presets haben jetzt ihre Modulation aus den Beispiel-Settings (Hall: Depth 0,6 mittel; Ambient: 0,75 mittel bzw. schnell). |
| `shimmer/*.wav` | Preset Shimmer (Depth voll rechts). |

Messwerte (Tests `modulation`, `shimmer`):

- Spitzen im Spektrum des späten Nachhalls bei Size 0,3 (weißes Rauschen ≈ 1,1 dB):
  - ohne Modulation 10,4 dB
  - Sinus mittel 5,3 dB
  - Zufall mittel 2,9 dB
  - Zufall langsam 4,0 dB
- Die T60 bleibt innerhalb von 5 %.
- Hold-Pegel stabil (< 0,5 dB in 10 s).
- Shimmer-Oktaven relativ zum Ton: −5 / −14 / −24 / −38 dB.

Im Browser-Hörtest: Preset Shimmer und Akkord; Clap in einer kleinen Kammer
mit Depth Mitte gegen 10 Uhr und 2 Uhr; Melodie im Hall mit Depth links und
den drei Tempi.

## Schritt 5: Tilt und Ausgangslimiter

Neu: Tilt (nur auf dem Hall, letzte Stufe) und ein Stereo-Limiter am Ausgang
(ab −2 dBFS, Decke −0,5 dBFS). Die Pegel-LEDs leuchten rot, solange der
Limiter mehr als 0,5 dB wegnimmt.

| Datei | Worauf achten |
|---|---|
| `demos/tilt.wav` | Tilt wandert von der Mitte ganz nach links (dunkel, voll), dann ganz nach rechts (hell, schlank) und zurück. Bleibt die Lautstärke ungefähr gleich? Klingt die helle Seite zischelig oder die dunkle dröhnend? |
| `heaven/*.wav`, `demos/decay_to_bloom.wav` | Laute Bloom-Flächen laufen jetzt durch den Limiter statt nur durch die weiche Begrenzung: sauberer, kein Kratzen auf Spitzen. |
| `ambient/drums.wav` | Lauter Hall plus Drums: Pumpt der Limiter hörbar? |

Im Browser-Hörtest: Preset Ambient, Melodie, Tilt ganz nach links und ganz
nach rechts; die Anzeige „Limiter“ zeigt, wann er eingreift.

## Schritt 4: Pre-Delay

Neu: Pre-Delay 7–500 ms (12 Uhr ≈ 60 ms) vor dem ganzen Hall; das trockene
Signal bleibt unverzögert.

| Datei | Worauf achten |
|---|---|
| `demos/predelay.wav` | Claps, Pre-Delay in fünf Stufen von 7 bis 500 ms: Der Hall setzt immer später ein und löst sich vom Schlag. Danach wird schnell hin- und hergedreht: Der Hall „jault“ wie ein Bandecho (gewollt), aber es knackt nie. |
| `room/drums.wav`, `hall/melody.wav` | Room und Hall haben jetzt ihr Pre-Delay aus den Beispiel-Settings (60 bzw. 38 ms): Bleiben die Anschläge klarer als vorher? |
| `heaven/*.wav` | 500 ms Pre-Delay vor dem endlosen Bloom. |

Im Browser-Hörtest: Drums, Preset Room, dann Pre-Delay langsam hoch- und
einmal schnell herunterdrehen.

## Schritt 3: Absorb

Neu: Absorb. Bis 10 Uhr (0,3) steigt die Diffusion, danach die Dämpfung.
Noch aus: Pre-Delay, Tilt, Modulation, Reverse, Charaktermodi. Ohne
Modulation kann ein großer, dichter Hall noch etwas „stehend“ klingen; das
löst Schritt 6.

| Datei | Worauf achten |
|---|---|
| `demos/absorb_diffusion.wav` | Claps, Absorb wandert von ganz links bis 10 Uhr: Am Anfang hört man einzelne Echos (körnig, flatternd), am Ende ein dichtes, weiches Rauschen ohne Einzelechos. Klingt es irgendwo metallisch, nach Feder oder Röhre? |
| `demos/absorb_damping.wav` | Melodie, Absorb wandert von 10 Uhr bis Rechtsanschlag: Der Hall wird dunkler und kürzer, die Bässe bleiben am längsten. Wird er dumpf-dröhnend oder „mulmig“? |
| `demos/hold_absorb.wav` | Hold mit viel Absorb: Die Fläche steht, die Höhen verschwinden in wenigen Sekunden, der Körper bleibt. |
| `plate/clap.wav`, `plate/impulse.wav` | Plate (Absorb 0,3, volle Diffusion, keine Dämpfung): hell, dicht, ohne Flatterecho. |
| `room/drums.wav` | Room (Absorb 0,7): kurzer, dunkler Raum. Bleibt der Groove trocken genug? |
| `coffin/clap.wav` vs. `coffin_dark/clap.wav` | Winzige Kiste hell gegen gedämpft. |
| `hall/melody.wav`, `ambient/chord.wav` | Natürlicher Ausklang: Die Höhen verklingen vor den Mitten, ohne dass einzelne Töne nachklingen. |

Im Browser-Hörtest: Preset Plate, Clap, Absorb von ganz links nach 10 Uhr
drehen; danach Preset Hall mit der Melodie und Absorb langsam nach rechts.

## Schritt 2: FDN-Kern, Size und Decay

Noch nicht aktiv: Absorb (keine Diffusion, keine Dämpfung), Pre-Delay, Tilt,
Modulation, Reverse und die Charaktermodi. Die Presets klingen deshalb noch
heller und körniger im Einschwingen, als sie am Ende sollen.

| Datei | Worauf achten |
|---|---|
| `room/melody.wav`, `plate/chord.wav` | Ist der Nachhall gleichmäßig dicht, oder hört man einzelne Echos und „Flatterecho“? Klingt er metallisch bzw. nach Röhre? (Erwartung: der Anfang ist noch etwas körnig, weil Diffusion erst in Schritt 3 kommt; der Rest sollte glatt sein.) |
| `hall/drums.wav`, `ambient/melody.wav` | Breite: Füllt der Hall das Stereobild, obwohl das Eingangssignal mono ist? Klingt das Ende natürlich aus, ohne Pumpen? |
| `coffin/clap.wav` | Winziger Raum: metallisch-boxiger Charakter ist hier erwünscht. Kein Brummen, kein Klirren. |
| `demos/size_glide.wav` | Size wird langsam auf- und zugedreht: Tonhöhen gleiten koordiniert (gewollter Doppler-Effekt). Achten auf: Knackser, Aliasing (metallisches Zirpen beim Verkleinern). |
| `demos/size_jumps.wav` | Size springt jede Sekunde: Es muss gleiten, nie knacken. Beim Sprung nach klein gleitet der Hall nach oben und wird dabei gedämpft. |
| `demos/hold.wav` | Decay im Hold-Bereich: Der Hall steht, Bässe und Mitten bleiben, Höhen werden langsam dunkler. |
| `demos/decay_to_bloom.wav` | Decay wird bis zum Anschlag gedreht: Der Hall schwillt an (Bloom), wird zur Fläche, bleibt aber begrenzt. Beim Zurückdrehen klingt er wieder aus. Kein hartes Clipping, keine Pumpeffekte, kein Brummen im Infraschall. |
| `heaven/*.wav` | Alles auf Rechtsanschlag: endloser Drone. Pegel stabil? Klingt er rau oder verzerrt? |

Rückmeldung am besten pro Datei: was gefällt, was stört (Wörter wie
„metallisch“, „körnig“, „zu hell“, „pumpt“, „knackt bei 0:04“).
