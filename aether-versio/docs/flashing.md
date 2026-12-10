# Flashen und Rückkehr zur Desmodus-Firmware

Kurzfassung: Die Firmware landet im internen Flash des Daisy Seed ab Adresse
`0x08000000`. Dorthin schreibt auch Noise Engineering die originale Desmodus
Versio Firmware (offizieller Build 22151, 83 708 Byte, kein Daisy-Bootloader).
Zurück geht es deshalb jederzeit mit der Firmware-Swap-App von Noise Engineering.
Der eingebaute ROM-Bootloader des STM32 (DFU) lässt sich nicht überschreiben;
das Modul kann über DFU also immer neu bespielt werden. Aether Versio schreibt
**nie** in den QSPI-Flash.

## Sicherheitsregeln

1. **Nie USB und Eurorack-Strom gleichzeitig anschließen.** Noise Engineering
   schreibt vor, das Rack auszuschalten, das Modul auszubauen und das
   Flachbandkabel **am Modul** abzuziehen, bevor USB angesteckt wird.
2. Ein **Datenkabel** verwenden (Micro-USB). Reine Ladekabel funktionieren nicht.
   Möglichst direkt am Mac, ohne Hub.
3. Beim Wiedereinbau auf die Polung des Flachbandkabels achten (roter Streifen
   an −12 V).

## Vorbereitung

1. Rack ausschalten, Modul ausschrauben, Flachbandkabel am Modul abziehen.
2. Auf der Rückseite sitzt der gelbe Daisy Seed mit Micro-USB-Buchse und zwei
   kleinen Tastern **BOOT** und **RESET**.
3. Micro-USB-Kabel an den Seed, anderes Ende an den Mac.

## DFU-Modus aktivieren

1. **BOOT** gedrückt halten.
2. **RESET** kurz drücken und loslassen.
3. **BOOT** loslassen.

Es passiert sichtbar nichts. Das ist normal. Prüfen mit `dfu-util --list`:
eine Zeile mit `[0483:df11]` muss erscheinen.

## Optional: Sicherungskopie des aktuellen Flash-Inhalts

Nicht nötig, weil Noise Engineering die Desmodus-Firmware jederzeit über die
App bereitstellt. Wer trotzdem eine Kopie möchte, liest im DFU-Modus aus:

```sh
dfu-util -a 0 -s 0x08000000:131072 -U desmodus_backup.bin -d ,0483:df11
```

Ist der Flash vom Hersteller lesegeschützt, bricht dieser Befehl mit einem
Fehler ab. Das ist harmlos: Lesen verändert nichts am Modul.

## Variante A: Kommandozeile (empfohlen)

```sh
make program-hwtest    # Hardware-Test-Firmware (Schritt 1)
make program           # Aether-Versio-Reverb
```

Intern läuft
`dfu-util -a 0 -s 0x08000000:leave -D build/<name>.bin -d ,0483:df11`.
Erfolg: `File downloaded successfully`. Je nach dfu-util-Version kann danach
noch eine Meldung beim Verlassen des DFU-Modus erscheinen; entscheidend ist
die Erfolgszeile. Danach startet die Firmware sofort (USB versorgt den Seed).

## Variante B: Electrosmith Web Programmer (Chrome)

1. In Chrome <https://flash.daisy.audio/> öffnen.
2. Reiter **File Upload** → `.bin`-Datei wählen.
3. **Connect** → im Dialog „DFU in FS Mode“ wählen → **Flash**.

## Variante C: Noise-Engineering-App

Die Firmware-Swap-App von Noise Engineering
(<https://noiseengineering.us/portal/firmware/>) soll laut anderen
Community-Firmwares auch eigene Dateien („Custom File“) annehmen. Das konnte
ich in der App nicht selbst prüfen. Für eigene Firmware deshalb A oder B nutzen.

## Prüfen nach dem Flashen

- Die Firmware startet bereits am USB-Strom. Ob die LEDs dabei leuchten, hängt
  davon ab, wie die Versio-Platine die LEDs versorgt (nicht geprüft). Bleiben
  sie dunkel, ist das noch kein Fehler: Entscheidend ist der Boot-Farbcode im
  Rack (Hardware-Test: vier LEDs nacheinander cyan).
- USB abziehen, Modul einbauen, Flachbandkabel richtig herum anstecken, Rack
  einschalten.

## Zurück zur Desmodus Versio Firmware

1. Rack aus, Modul ausbauen, Flachbandkabel am Modul abziehen.
2. Micro-USB an den Seed anschließen.
3. In Chrome <https://noiseengineering.us/portal/firmware/> öffnen.
4. Plattform **Versio** → Firmware **Desmodus Versio** wählen → **Connect**
   → Firmware wechseln. Die App führt durch den Rest (inkl. DFU-Modus).
5. Erkennbar am Boot-Farbcode von Desmodus: gelb / gelb / cyan / magenta.

Falls die App das Modul nicht findet: DFU-Modus manuell aktivieren (siehe oben)
und erneut verbinden.

## Fehlerbehebung

| Symptom | Ursache / Lösung |
|---|---|
| `No DFU capable USB device available` | Kabel ohne Datenleitungen, Hub, DFU-Modus nicht aktiv. Kabel tauschen, direkt anschließen, BOOT/RESET-Folge wiederholen. |
| Web Programmer zeigt kein Gerät | Nur Chrome/Edge unterstützen WebUSB. DFU-Modus aktivieren, Seite neu laden. |
| LEDs bleiben nach dem Flashen dunkel | RESET am Seed drücken oder USB kurz abziehen. Hilft das nicht: erneut flashen – DFU ist immer erreichbar. |
| Falsche Firmware erwischt | Einfach die richtige Datei erneut flashen. |
