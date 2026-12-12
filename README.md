# Crosshairs

![Crosshairs layer editor with a live preview](docs/editor.png)

**Your Aim. Your Style. Your Crosshair.**

Crosshairs is a native Linux desktop app built with C++ and Qt Quick. It combines a layered design editor, a local preset library, configurable keyboard shortcuts, and a transparent desktop overlay.

## Install

### Arch Linux and Omarchy

Download the `.pkg.tar.zst` file for `x86_64` from the [latest GitHub release](https://github.com/LuisTheOne147/crosshairs/releases/latest). From the folder containing the package:

```sh
sudo pacman -U ./crosshairs-0.2.2-1-x86_64.pkg.tar.zst
```

Open **Crosshairs** from the app launcher (**Super+Space** on Omarchy). To uninstall it, run `sudo pacman -R crosshairs`.

### Portable AppImage

The x86-64 AppImage bundles Qt and targets Debian 13 or similarly recent Linux distributions. From the directory containing the file:

```sh
chmod +x Crosshairs-0.2.1-x86_64.AppImage
./Crosshairs-0.2.1-x86_64.AppImage
```

If FUSE is unavailable, run it with `APPIMAGE_EXTRACT_AND_RUN=1`. Keep the file in a stable location if you enable **Launch at login**. The AppImage does not add a launcher automatically.

### Debian package

Build the package on the Debian-family release you plan to install it on. Qt, LayerShellQt, and system library versions differ between releases. Do not use the Debian 13 build on an older Ubuntu, Debian, or Mint release.

```sh
sudo apt install ./crosshairs_0.2.1_amd64.deb
```

Launch **Crosshairs** from the application menu or run `crosshairs`. Uninstall the package with `sudo apt remove crosshairs`.

### Build from source

Use a C++17 compiler, CMake, Qt 6.4 or newer with Qt Quick, the Qt Quick Controls, Layouts and Dialogs QML modules, the Qt SVG plugin, and `dbus-run-session`. On Debian 13, install the build and runtime dependencies with:

```sh
sudo apt install build-essential cmake pkg-config dbus-daemon \
  qt6-base-dev qt6-declarative-dev qt6-wayland-dev libwayland-dev \
  liblayershellqtinterface-dev libx11-dev libxcb-keysyms1-dev libxkbcommon-dev \
  qt6-svg-plugins qt6-wayland qml6-module-qtquick \
  qml6-module-qtquick-window qml6-module-qtquick-controls \
  qml6-module-qtquick-layouts qml6-module-qtquick-dialogs \
  qml6-module-qtquick-templates qml6-module-qtqml-workerscript \
  xdg-desktop-portal
```

On Arch Linux or Omarchy, the corresponding packages include `qt6-base`, `qt6-declarative`, `qt6-svg`, `qt6-wayland`, `layer-shell-qt`, `libx11`, `libxcb`, and `xcb-util-keysyms`. On Fedora, use the Qt 6 base and declarative development packages, the Qt Wayland and SVG modules, and the equivalent XCB and LayerShellQt development packages. LayerShellQt and XCB keysyms are optional at build time; missing backends are disabled. The editor works without the overlay.

```sh
bin/test
cmake --install build --prefix ~/.local
```

On Omarchy, open **Super+Space → Crosshairs**. For a local user installation, uninstall by removing the paths listed in `build/install_manifest.txt`. To build a `.deb` on a Debian-family system, install `dpkg-dev` and run `cpack --config build/CPackConfig.cmake -G DEB -B build/packages`. No Flatpak package is provided.

## Design and organize

- **Home** shows the current design, recently applied presets, and favorites.
- **Crosshair Editor** supports up to 64 layers and 14 shapes, including custom polygons. Choose **Add shape**, select a layer on the canvas or in the layer list, and use **Move**, **Scale**, or **Rotate** to manipulate it with the mouse. Drag with the middle button to pan; use the wheel to zoom. The target button resets both. The background menu includes a grid, dark surface, landscape, and a custom HEX color.
- Use the layer checkboxes to select members for **Group**. Dragging a grouped layer transforms the group; the inspector still edits only the selected layer. The arrow buttons change stacking order, and the copy button duplicates a layer. Custom polygons accept 3–32 `x,y` pairs between `-1` and `1`, such as `0,-1 1,1 -1,1`.
- Each layer has RGB sliders, a HEX field, a color picker, opacity, an optional two-color linear gradient, and a separate outline. Enter a six-digit HEX code to apply it immediately. Use **+** below the RGB sliders to save a swatch, and press and hold a swatch to remove it.
- **My Crosshairs** manages saved designs. **Presets** shows the six original built-in shapes in black and white. Search by name, filter favorites, and use the `⋯` menu to duplicate or export a design. In **My Crosshairs**, you can also rename, categorize, and delete your designs. Import and export use JSON; files from older Crosshairs and Crossharis versions still import.

## Keybinds and overlay

Open **Keybinds**, select **Add shortcut**, then choose a crosshair. Press a key or click a mouse button inside the recording area. Choose the same crosshair again to add another shortcut. Select an individual shortcut in the list to change or remove it. You can use single keys, modifiers, combinations, and mouse buttons, including side buttons. Duplicate bindings and combinations reserved for app commands are rejected.

Enable **Works in other windows** when adding or editing a shortcut to use it from another window or while the editor is hidden with the overlay running. Native X11 supports keys and buttons through passive grabs that replay the original input. On Lua-enabled Hyprland, Crosshairs registers keys and mouse buttons through `hyprctl` for the running session and restores them after a compositor config reload. Other Wayland desktops use the XDG GlobalShortcuts portal for keyboard shortcuts only.

If automatic registration is unavailable on Hyprland, **Copy Hyprland binding** provides a fallback for your Lua configuration. For example, a back-button binding to Vector Cross looks like this:

```lua
hl.bind("mouse:275", hl.dsp.exec_cmd("crosshairs activate vector"), { non_consuming = true })
```

Crosshairs must be running to receive this command. If you launch a portable AppImage, use its absolute path in a manually copied binding in place of `crosshairs`. Remove or update a manually added compositor binding when you change its shortcut.

Crosshairs shows the click-through overlay on startup by default. Change this in **Settings → Overlay**, or toggle it during a session with the toolbar button or **Ctrl+Shift+O**. Closing the window with the overlay enabled hides the editor and leaves the overlay and desktop-wide shortcuts running by default. Launch Crosshairs again to reopen the same editor. **Ctrl+Q**, **Quit Crosshairs**, or `crosshairs quit` stops both the app and overlay. Wayland desktops without layer shell cannot display the overlay; composited X11 is also supported. Use overlays only in games and display modes that allow them.

**Home** shows the current crosshair, overlay status, and shortcuts to every section. In **Settings**, use **Overlay** for monitor, scale, and position, **Appearance** for theme, accent, and language, or **Application** for startup and saving. Explicitly saved presets are kept when settings are reset. Designs stay local.

## Testing

`bin/test` runs the offscreen UI and backend tests, including a test GlobalShortcuts portal. Run the real Hyprland overlay check separately:

```sh
QT_QPA_PLATFORM=wayland ./build/crosshairs_tests overlayUsesCompositorLayer windowCanHideWithoutStoppingOverlay
```

On composited X11, the following verifies the overlay window flags and real registered keyboard and side-button bindings. Install the XCB XTest development library before building the tests.

```sh
QT_QPA_PLATFORM=xcb ./build/crosshairs_tests x11GlobalSwitch x11OverlayUsesTransparentTopmostWindow
```

`crosshairs check preset.json --json` validates a preset and prints normalized JSON without opening the desktop app.

The portal file chooser is adapted from [Omacut](https://github.com/omacom/omacut), copyright © 2026 David Heinemeier Hansson, MIT license.
