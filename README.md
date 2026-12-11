# Crosshairs

![Crosshairs editor with live preview](docs/editor.png)

**Your Aim. Your Style. Your Crosshair.**

Crosshairs is a native Linux desktop app built with C++ and Qt Quick for designing custom crosshairs. The editor offers six shapes, RGB and HEX color controls, size, line thickness, gap, opacity, outline, center dot, and rotation. Dynamic mode animates the crosshair independently of the game. Your current design is saved locally as you edit.

Under **Presets**, you can apply built-in designs, save, edit, or delete your own, and mark favorites. Under **Community Crosshairs**, you can import shared Crosshairs JSON files or export your current design. Imported designs also appear in your preset library. Crosshairs has no public online catalog and does not require an account.

## Installation and launch

On Omarchy, launch the installed app with **Super+Space → Crosshairs**. On Arch Linux, building requires a C++17 compiler, CMake, `qt6-base`, `qt6-declarative`, and `layer-shell-qt`. Desktop use also requires `qt6-wayland`, `qt6-svg`, and a running XDG desktop portal with file chooser support.

```sh
bin/test
cmake --install build --prefix ~/.local
```

In **Settings**, choose German, English, Danish, or the system language. English is used when the system language has no translation. You can also choose the Crosshairs dark or light theme, or follow the Omarchy system theme as it changes. **Launch at login** creates an XDG autostart entry. **Reset settings** keeps your presets and current crosshair.

If you used the app under its former name, Crossharis, close that version before opening Crosshairs. Your existing settings, presets, and exported JSON files still work.

Local installations have no update channel. Arch package installations under `/usr/bin/crosshairs` can use `checkupdates` to check for package updates at launch or on demand. Install package updates through Omarchy.

## Overlay

Use the button in the upper-right corner or press **Ctrl+Shift+O** in Crosshairs to toggle the overlay. The transparent layer sits above regular windows in Hyprland and does not intercept mouse or keyboard input. You can select the monitor and adjust the scale and X/Y offsets. A static crosshair redraws only when something changes. The overlay closes with the app.

The overlay uses Wayland Layer Shell on Hyprland without interacting with game processes. Whether you can see or use it in a game depends on the game, its display mode, and its overlay rules.

## Keyboard shortcuts

| Shortcut | Action |
|---|---|
| Ctrl+1 through Ctrl+5 | Switch dashboard sections |
| Ctrl+S | Save the current crosshair as a preset |
| Ctrl+O | Import a preset |
| Ctrl+Shift+O | Toggle the overlay |
| Ctrl+Z / Ctrl+Shift+Z | Undo / redo an editor change |
| F1 / Ctrl+? | Show keyboard shortcuts |
| Ctrl+Q / Ctrl+W | Close Crosshairs |

## Tests

`bin/test` covers the editor, preset import and export, local storage, translation catalogs, and error handling. On Hyprland, run the live compositor test separately:

```sh
QT_QPA_PLATFORM=wayland ./build/crosshairs_tests overlayUsesCompositorLayer
```

`crosshairs check preset.json --json` validates an exported preset without a desktop session and prints the normalized JSON to standard output on success.

The portal file chooser is adapted from [Omacut](https://github.com/omacom/omacut), copyright © 2026 David Heinemeier Hansson, MIT license.
