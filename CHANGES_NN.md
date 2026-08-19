# noScribe – angepasste Version (NN-Edition)

Diese Version basiert auf [noScribe](https://github.com/kaixxx/noScribe) von Kai Dröge
(Stand: v0.7.2+, Juli 2026) und wurde von **NN & Claude (KI)** bearbeitet.
noScribe steht unter der GPL-3.0-Lizenz; das gilt auch für diese angepasste Version.

## Änderungen gegenüber dem Original

### noScribe (Transkription)

- **Zeitmarken nur bei Sprecher:innen-Wechsel**: Neue Option (Startbildschirm und
  „Erweiterte Einstellungen“). Statt zusätzlich alle 60 Sekunden erscheint die
  Zeitmarke nur noch, wenn eine andere Person zu sprechen beginnt.

- **Eigenes Vokabular**: Namen, Fachbegriffe oder Ortsnamen können vor der
  Transkription angegeben werden (Startbildschirm) und verbessern deren Erkennung.
- **Lautstärke-Normalisierung (optional, standardmäßig aus)**: Auf Wunsch werden
  leise Aufnahmen vor der Transkription angehoben. Die Anhebung orientiert sich am
  typischen Sprachpegel (nicht am lautesten Geräusch), sodass leise Sprache auch
  dann angehoben wird, wenn z. B. ein Husten drin ist; laute Ausreißer werden dabei
  sanft heruntergeregelt (Limiter) statt hart abgeschnitten — es entsteht keine
  Verzerrung, die die Erkennung stören könnte. Standardmäßig ausgeschaltet, damit
  die Erkennung out-of-the-box exakt wie beim Original arbeitet; einschaltbar am
  Startbildschirm für sehr leise Aufnahmen.
- **Klassische Sprecher:innen-Erkennung**: noScribe 0.7 wechselte auf eine neue
  pyannote-4-Pipeline (VBx-Clustering), die bei vielen Aufnahmen stark zersplitterte,
  sich überlappende Mikro-Segmente erzeugt — mit der Folge, dass Passagen fälschlich
  als überlappende Sprache (`//`) markiert werden. Diese Version enthält zusätzlich
  die bewährte Pipeline aus noScribe 0.6 (pyannote-3-Modelle mit agglomerativem
  Clustering) und nutzt sie standardmäßig. Umschaltbar in den „Erweiterten
  Einstellungen“.
- **Erweiterte Einstellungen als Dialog**: Beam Size, VAD-Puffer,
  Kontext-Konditionierung, Halluzinations-Unterdrückung in Stille,
  Zeitmarken-Intervall, Vokabular und Pipeline-Wahl sind
  jetzt in der Oberfläche einstellbar (vorher nur per Konfigurationsdatei; einige
  Werte wurden vom Original gar nicht durchgereicht).
- **Bugfix**: Die offizielle macOS-Build-Konfiguration bündelt das Fenster-Icon
  nicht, wodurch die App beim Start über den Finder sofort abstürzt. Behoben.

### noScribe Editor

- **Frei einstellbare Abspielposition**: Schieberegler mit Zeitanzeige in der
  Werkzeugleiste, auch während der Wiedergabe nutzbar (wie in MAXQDA).
- **Rücksprung nach Pause**: Nach dem Pausieren startet die Wiedergabe 0–3 Sekunden
  (einstellbar) vor der Stopp-Stelle — egal ob per Taste, Play-Button oder Klick in
  den Text pausiert wurde.
- **Spulen**: 5 Sekunden zurück/vor mit F7/F9.
- **Play/Pause mit F4** (das ursprüngliche Ctrl/Cmd+Leertaste wird auf dem Mac oft
  vom System abgefangen).
- **Einstellbare Tastenkürzel**: Edit → „Keyboard Shortcuts…“ — alle wichtigen
  Aktionen frei belegbar (damit funktionieren auch USB-Fußpedale).
- **Abkürzungen** (wie MAXQDA): Edit → „Abbreviations…“ — bis zu 15 Kürzel
  (max. 3 Zeichen), die nach zwei Leerzeichen automatisch expandiert werden,
  optional fett. Vordefiniert u. a. `i` → **I:**, `b` → **B:**,
  `unv` → (unverständlich).
- **Sprecher:innen umbenennen**: Edit → „Rename Speaker…“ ersetzt z. B. `S01:` im
  ganzen Transkript durch einen echten Namen — inklusive der unsichtbaren
  Audio-Anker, sodass die Audio-Synchronisation erhalten bleibt.
- **Autosave**: Alle 5 Minuten wird bei ungespeicherten Änderungen eine
  Sicherungskopie (`<datei>.autosave.html`) angelegt; beim Öffnen wird eine neuere
  Sicherung zur Wiederherstellung angeboten.
- **Limiter**: Schaltfläche in der Audio-Leiste, die laute Ausreißer (Husten,
  Rumpler) automatisch auf Gesprächslautstärke absenkt — die Sprache bleibt
  unangetastet. Der Schwellwert wird robust aus dem typischen Sprachpegel der
  Aufnahme abgeleitet.
- **Wellenform-Anzeige** im Positions-Slider (Klick springt direkt zur Stelle),
  **Lautstärkeregler**, und **Zeitmarken für selbst getippten Text** (neu
  geschriebene Passagen bleiben mit dem Audio synchronisiert, wie in MAXQDA).

## Installation (macOS)

1. DMG öffnen und beide Apps (`noScribe` und `noScribeEdit`) nach `Programme` ziehen.
2. Beim ersten Start: **Rechtsklick → Öffnen** (die Apps sind nicht notariell von
   Apple beglaubigt; einmaliges Bestätigen genügt). Falls macOS die App dennoch
   blockiert, im Terminal einmalig ausführen:
   `xattr -dr com.apple.quarantine /Applications/noScribe.app /Applications/noScribeEdit.app`
3. Es wird ein Mac mit Apple Silicon (M1 oder neuer) benötigt.

## Windows

Diese Anpassungen liegen im plattformunabhängigen Python-Code. Eine
Windows-Installationsdatei muss auf einem Windows-Rechner gebaut werden
(siehe `pyinstaller/noScribe_win.spec` bzw. `pyinstaller/win_build.py` im
Quellcode). Der Quellcode mit allen Änderungen liegt auf dem Branch
`feature/transcription-workflow`.
