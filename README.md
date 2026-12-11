# Crossharis

![Crossharis: Fadenkreuz-Editor mit Live-Vorschau](docs/editor.png)

**Your Aim. Your Style. Your Crosshair.**

Crossharis ist eine native Linux-Desktop-App in C++ und Qt Quick für eigene Fadenkreuze. Im Editor stehen sechs Formen, RGB und HEX, Größe, Linienstärke, Abstand, Deckkraft, Kontur, Mittelpunkt und Drehung zur Verfügung. Der dynamische Modus animiert das Fadenkreuz unabhängig vom Spiel. Das aktuelle Design wird automatisch lokal gespeichert.

Unter **Presets** kannst du Vorlagen anwenden, eigene Entwürfe speichern, bearbeiten oder löschen und Favoriten markieren. Unter **Community** importierst du geteilte Crossharis-JSON-Dateien oder exportierst dein aktuelles Design. Geteilte Designs landen auch in deiner Preset-Bibliothek. Die App hat keinen öffentlichen Online-Katalog und benötigt kein Konto.

## Start und Installation

Unter Omarchy findest du die installierte App mit **Super+Leertaste → Crossharis**. Auf Arch Linux benötigt der Build einen C++17-Compiler, CMake, `qt6-base`, `qt6-declarative` und `layer-shell-qt`; für den Desktop-Betrieb außerdem `qt6-wayland`, `qt6-svg` und einen laufenden XDG-Dateiauswahl-Portal-Dienst.

```sh
bin/test
cmake --install build --prefix ~/.local
```

In den Einstellungen kannst du Deutsch, Englisch, Dänisch oder die Systemsprache wählen; weitere Systemsprachen ohne Übersetzung fallen auf Englisch zurück. Außerdem stehen das dunkle und helle Crossharis-Design sowie das Live-Systemtheme von Omarchy zur Verfügung. **Beim Anmelden starten** legt einen XDG-Autostart-Eintrag an. **Einstellungen zurücksetzen** behält die Presets und das aktuelle Fadenkreuz.

Die lokale Installation hat keinen Update-Kanal. Installationen als Arch-Paket unter `/usr/bin/crossharis` können mit `checkupdates` beim App-Start oder auf Anfrage nach Paketupdates suchen. Installiert werden Paketupdates über Omarchy.

## Overlay

Aktiviere das Overlay über die Schaltfläche oben rechts oder mit **Ctrl+Shift+O** in Crossharis. Die transparente Ebene liegt in Hyprland über normalen Fenstern und nimmt weder Maus- noch Tastatureingaben an. Monitor, Skalierung sowie X- und Y-Versatz sind einstellbar. Bei einem statischen Fadenkreuz wird nur bei Änderungen neu gezeichnet. Die Ebene schließt mit der App.

Das Overlay verwendet Wayland Layer Shell auf Hyprland, ohne in einen Spielprozess einzugreifen. Ob es in einem Spiel angezeigt werden kann oder verwendet werden darf, hängt vom jeweiligen Spiel und dessen Anzeigemodus ab.

## Tastenkürzel

| Kürzel | Funktion |
|---|---|
| Ctrl+1 bis Ctrl+5 | Dashboard-Bereich wechseln |
| Ctrl+S | Aktuelles Fadenkreuz als Preset speichern |
| Ctrl+O | Preset importieren |
| Ctrl+Shift+O | Overlay ein- oder ausschalten |
| Ctrl+Z / Ctrl+Shift+Z | Änderung im Editor rückgängig machen / wiederholen |
| F1 / Ctrl+? | Tastenkürzel anzeigen |
| Ctrl+Q / Ctrl+W | Crossharis schließen |

## Tests

`bin/test` prüft den Editor, Preset-Rundläufe, lokale Speicherung, Sprachkataloge und Fehlerfälle. Unter Hyprland lässt sich das echte Layer-Shell-Overlay separat prüfen:

```sh
QT_QPA_PLATFORM=wayland ./build/crossharis_tests overlayUsesCompositorLayer
```

`crossharis check preset.json --json` validiert exportierte Presets ohne Desktop-Sitzung und schreibt bei Erfolg das normalisierte Preset auf die Standardausgabe.

Der Portal-Dateidialog basiert auf [Omacut](https://github.com/omacom/omacut), Copyright © 2026 David Heinemeier Hansson, MIT-Lizenz.
