# Hörleitfaden

Zu jedem Entwicklungsschritt: welche Dateien anhören und worauf achten.
Die Dateien erzeugt `build/desktop/aether_render` in `renders/`.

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
