# Aviator GMT – Connect IQ Watchface

Analoges Zifferblatt im Fliegeruhren-/GMT-Stil für die **Garmin Forerunner 170**
(390 × 390 px, rund, AMOLED). Alle Maße werden relativ zum Display-Radius
berechnet, deshalb läuft das Watchface auch auf anderen runden Geräten
(FR165/265/965/955, Venu 3, fēnix 7, epix Pro …).

| Aktiv | Always-On (AMOLED) |
|---|---|
| ![aktiv](preview/preview_active.png) | ![aod](preview/preview_aod.png) |

*(Die Vorschau wird von `tools/preview.py` mit derselben Geometrie wie der Monkey-C-Code
gerendert. Die Systemschriften der Uhr sind darin durch DejaVu Sans angenähert.)*

## Aufbau

- **Äußerer Ring:** 60 Minutenstriche, Rechteck-Indizes (Outline) bei 5/15/25…,
  radial gedrehte Ziffern 10–60.
- **24h-Skala:** 02…22 radial (Fuß zur Mitte), Strich + Kreis darunter;
  24 = Dreieck, 06/18 = schmale Rechtecke, 12 = breites Rechteck; Zwischenstriche
  bei ungeraden und halben Stunden.
- **Zeiger:** Lanzen-Zeiger (weiß, dunkle Kontur, dunkle Querfuge), GMT-Dreieck in
  Akzentfarbe, Sekundenzeiger nur im aktiven Modus.
- **Komplikationen:**
  - oben: Wetter-Icon + Temperatur (°C/°F nach Geräteeinstellung)
  - links: Body Battery (Standard)
  - **unten: aktueller Puls (Standard)**, Bogen = Puls zwischen 40 bpm und max. HF
    aus dem Benutzerprofil
  - rechts: Wochentag + Tag, lokalisiert (z.B. `WED 25` / `MI 25`)
- Fehlende Werte erscheinen als `--`.

## Dateien

```
manifest.xml                 App-Definition, Geräte, Berechtigungen, Sprachen
monkey.jungle                Build-Konfiguration
resources/strings/           englische Texte
resources-deu/strings/       deutsche Texte
resources/drawables/         Launcher-Icon
resources/settings/          properties.xml (Standardwerte), settings.xml (Einstellungs-UI)
source/AviatorGmtApp.mc      App-Einstieg, Einstellungsänderungen
source/AviatorGmtView.mc     WatchFace: Puffer, onUpdate, Komplikationen, Low-Power
source/Dial.mc               statisches Zifferblatt (+ reduzierte Always-On-Variante)
source/Hands.mc              Stunden-/Minuten-/GMT-/Sekundenzeiger
source/Icons.mc              Vektor-Icons (Wetter, Herz, Batterie, Schritte …)
source/StrokeFont.mc         Vektor-Ziffern (drehbar, skalierbar)
source/DataProvider.mc       Daten: ActivityMonitor, Activity, SensorHistory, Weather
source/Geo.mc                Farben, Polar-Geometrie
tools/preview.py             Vorschau-Renderer (Python + Pillow)
```

**Schriften:** Die Skalenziffern müssen gedreht werden; Bitmap-Fonts (`.fnt`) lassen
sich in Connect IQ nicht drehen. Darum enthält `StrokeFont.mc` eine eigene
Vektor-Ziffernschrift. Datum und Werte nutzen die Systemschriften. Dafür sucht
`fitFont()` die größte Schrift aus, die in den Platz passt. Eigene Font-Dateien sind
deshalb nicht nötig.

## Technik

- Statische Elemente werden einmal in eine `BufferedBitmap` gerendert. Ab API 4 nutzt
  das `Graphics.createBufferedBitmap` aus dem Grafik-Pool, ältere Geräte bekommen eine
  Bitmap mit Palette. Pro `onUpdate` werden nur Zeiger, Bögen und Werte gezeichnet.
- `dc.setAntiAlias(true)` ist aktiv, sowohl im Puffer als auch auf dem Display.
- Im **Low-Power-Modus** gibt es keinen Sekundenzeiger. Auf AMOLED
  (`requiresBurnInProtection`) wird außerdem ein reduziertes Layout aus Umrissen und
  gedimmtem Grau gezeichnet. Dabei verschiebt sich alles jede Minute um ca. 1 % des
  Radius (Pixel-Shifting).
- **Puls:** Zuerst `Activity.getActivityInfo().currentHeartRate`, sonst der neueste
  Wert aus `ActivityMonitor.getHeartRateHistory`. Hinweis: Ein Watchface bekommt im
  aktiven Modus (ca. 10 s nach dem Handgelenk-Heben) jede Sekunde ein Update, im
  Ruhe-/Always-On-Modus nur einmal pro Minute. Öfter wird auch der Puls auf dem
  Zifferblatt nicht aktualisiert. Das ist eine Grenze der Plattform.

## Einstellungen

| Einstellung | Werte | Standard |
|---|---|---|
| Akzentfarbe (GMT-Zeiger) | Rot, Orange, Gelb, Grün, Blau, Weiß | Rot `#C0392B` |
| GMT-Zeiger zeigt | Ortszeit (24h) / zweite Zeitzone | Ortszeit |
| UTC-Offset 2. Zeitzone | −12 … +14 (auch 5.5 usw.) | 0 |
| Hilfszifferblatt links | Body Battery, Herzfrequenz, Stress, Schritte, Kalorien, Uhr-Akku | Body Battery |
| Hilfszifferblatt unten | wie oben | **Herzfrequenz** |
| Sekundenzeiger | an/aus | an |

Kalorien haben in der API kein Tagesziel; der Bogen ist bei 3000 kcal voll
(`CALORIE_SCALE` in `DataProvider.mc`).

## Build, Simulator, Sideload

1. **SDK installieren:** Den *Connect IQ SDK Manager* von
   developer.garmin.com/connect-iq/sdk/ installieren. Damit das aktuelle SDK und unter
   *Devices* die **Forerunner 170** laden. Die Geräte-ID dort prüfen. Falls sie nicht
   `fr170` heißt, die Zeile in `manifest.xml` anpassen. Nicht installierte Geräte aus
   der Produktliste streichen oder ebenfalls laden.
2. **Entwicklerschlüssel** (einmalig):
   ```bash
   openssl genrsa -out developer_key.pem 4096
   openssl pkcs8 -topk8 -inform PEM -outform DER -in developer_key.pem -out developer_key.der -nocrypt
   ```
   Alternativ geht das in VS Code mit der Extension *Monkey C*: `Monkey C: Generate a Developer Key`.
3. **Bauen:**
   ```bash
   monkeyc -f monkey.jungle -d fr170 -o bin/AviatorGMT.prg -y developer_key.der
   ```
   In VS Code: `Monkey C: Build for Device`.
4. **Simulator:**
   ```bash
   connectiq &                      # Simulator starten
   monkeydo bin/AviatorGMT.prg fr170
   ```
   - Low-Power testen: *Settings → Low Power Mode*.
   - Einstellungen testen: *File → Edit Persistent Storage → Edit Application.Properties data*.
   - Puls, Schritte, Wetter: über das Menü *Simulation* (Activity Data, Weather) oder
     durch Abspielen einer FIT-Datei.
5. **Sideload aufs Gerät:** Die Uhr per USB verbinden und `bin/AviatorGMT.prg` nach
   `GARMIN/APPS/` kopieren. Unter Windows geht das im Explorer, auf dem Mac mit OpenMTP.
   Danach die Uhr trennen und das Watchface unter *Zifferblatt* auswählen.
   Für eine Release-Datei: `monkeyc -e -f monkey.jungle -o bin/AviatorGMT.iq -y developer_key.der`.
   Hinweis: Bei per Sideload installierten Apps lassen sich die Einstellungen nicht über
   Garmin Connect ändern. Dafür vor dem Build die Standardwerte in
   `resources/settings/properties.xml` anpassen oder die App als Beta im Connect IQ
   Store hochladen.

## Vorschau neu erzeugen

```bash
python3 tools/preview.py 390      # schreibt preview/preview_active.png und preview_aod.png
```
