# Windows-Version der NN-Edition bauen

Eine Windows-Installationsdatei kann nur **auf einem Windows-Rechner** erstellt
werden (PyInstaller kann nicht plattformübergreifend bauen). Alle Anpassungen der
NN-Edition liegen im plattformunabhängigen Python-Code — auf Windows gebaut,
enthält die App also automatisch alle Funktionen.

## Schritte (auf einem Windows-PC, einmalig ca. 30–60 Minuten)

1. **Python 3.12** installieren: https://www.python.org/downloads/
   (beim Installieren „Add python.exe to PATH“ ankreuzen)

2. **Quellcode holen** (diesen Ordner `noScribe` komplett auf den Windows-PC
   kopieren — z. B. per USB-Stick; die Ordner `.venv`, `pyinstaller/build` und
   `pyinstaller/dist` dabei weglassen. Wichtig: der Ordner `models/` mit den
   Whisper-Modellen (ca. 2,3 GB) muss mitkopiert werden, ebenso `pyannote/`
   und `pyannote_legacy/`).

3. **Eingabeaufforderung** im `noScribe`-Ordner öffnen und ausführen:

   ```bat
   python -m venv .venv
   .venv\Scripts\activate
   pip install -r environments\requirements_win_cpu.txt
   cd pyinstaller
   pyinstaller --noconfirm noScribe_win.spec
   ```

   (Für PCs mit NVIDIA-Grafikkarte stattdessen `requirements_win_cuda.txt`.)

4. Das Ergebnis liegt in `pyinstaller\dist\noScribe\` — dieser Ordner ist die
   fertige App (`noScribe.exe`). Für einen echten Installer kann zusätzlich
   NSIS (https://nsis.sourceforge.io) mit der Vorlage
   `pyinstaller\nsis_template.txt` verwendet werden (siehe
   `pyinstaller\win_build.py`).

5. Für den Editor dasselbe im Ordner `noScribeEditor`:

   ```bat
   python -m venv .venv
   .venv\Scripts\activate
   pip install -r environments\requirements.txt
   pyinstaller --noconfirm noScribeEdit_win.spec
   ```

## Alternative ohne Windows-PC

Das Projekt auf GitHub (eigener Fork) pushen und die Windows-Version von GitHub
Actions bauen lassen — dafür gibt es im Repo bereits eine CI-Grundlage. Das
erfordert einen GitHub-Account.
