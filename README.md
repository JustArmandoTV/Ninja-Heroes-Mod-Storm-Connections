# Ninja Heroes

Mod für **NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS** (Steam): Hub-Freilauf in Konoha, Ninja Battles,
Ninja-Werkzeuge, Laden, Team-Formation, Online-Hub und mehr.

## Spielen

1. Unter **Releases** (rechts auf der Seite) den neuesten `Ninja Heroes Launcher.exe` herunterladen.
2. Starten. Der Launcher findet das Spiel, lädt die Mod-Dateien und hält sie aktuell.
3. „Spielen“ klicken.

Mod aus: Launcher → Einstellungen → „Mod aus (Original-Spiel)“.

## Inhalt dieses Repositorys

| Ordner / Datei | Inhalt |
|---|---|
| `dll/` | Proxy-DLL `XInput9_1_0.dll` (C, MinGW): alle Spiel-Änderungen zur Laufzeit |
| `*.py` (oben) | Bau-Skripte für Flash-Oberflächen, Hub-Szenen, Items, Stages; `install.py` spielt alles ein |
| `tools/` | Hilfsprogramme (xfbin, Kollision, Bewegungen, Prüfungen) |
| `tests/` | Offline-Tests (C + Python), siehe `tests/LIESMICH.txt` |
| `launcher/` | Launcher (Python/Tkinter, PyInstaller) mit Update über GitHub-Releases |
| `NOTIZEN.md` | Entwicklungs-Tagebuch |
| `INHALT_NINJA_HEROES.md` | Wunschliste / Inhalte |

Spieldateien von Bandai Namco / CyberConnect2 sind **nicht** enthalten. Die Bau-Skripte lesen sie aus der eigenen
Spiel-Installation; Pfade mit `DEIN_NAME` auf den eigenen Rechner anpassen.

## Bauen (Entwickler)

```
x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -shared -o dll/XInput9_1_0.dll dll/ninjaheroes.c dll/xinput9_1_0.def -s
```

Launcher: `launcher/make_assets.py`, `make_font.py`, `make_sounds.py` (aus dem Spiel), dann PyInstaller
(Befehl in `NOTIZEN.md`, Abschnitt Launcher).

Updates veröffentlichen: Launcher → Entwickler-Bereich → „Update hochladen“ (erstellt ein GitHub-Release mit
`manifest.json` und allen geänderten Dateien).
