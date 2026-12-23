# Geometry Change Mod

A KWin effect for Plasma 6: windows **wobble** (or glide) when you drag them and when a tiling script such as [Krohnkite](https://codeberg.org/anametologin/Krohnkite) moves or resizes them.

It is a fork of [Geometry Change](https://github.com/peterfajdiga/kwin4_effect_geometry_change) that was rewritten in C++ on top of KDE's **Wobbly Windows** effect.

## What is different

### Compared to Geometry Change

| | Geometry Change | Geometry Change Mod |
|---|---|---|
| Written in | JavaScript | C++ |
| Moves made by scripts | glide | wobble or glide, your choice |
| Snap after you drag and release a tiled window | jumps | animated |
| Dragging with the mouse | not animated | wobbles |
| Cross-fade | optional | optional, with "Glide" |
| Duration, excluded window classes | yes | yes |
| Installation | KDE Store | compile it yourself |

### Compared to Wobbly Windows

- Also wobbles when scripts move or resize windows.
- Eases into place at the end instead of jumping the last pixels.
- Adds "Glide", cross-fade, duration and excluded window classes.
- Uses the same settings, so your wobbliness carries over.

## Don't use it together with Wobbly Windows

This effect replaces it. If both are enabled, a dialog asks whether to disable Wobbly Windows. As long as it stays enabled, this effect pauses. The dialog and notifications are in German and need `kdialog`.

## Settings

| Setting | Effect |
|---|---|
| Wobbliness | How strong the wobble is |
| Wobble when moving / resizing | For dragging with the mouse |
| Advanced mode: stiffness, drag, move factor | Fine-tune the physics |
| Snaps by scripts | Wobble or Glide |
| Cross-fade | Blend old and new window content (Glide only) |
| Duration | Speed of snaps by scripts, lower is faster. With "Glide" the global animation speed applies too |
| Excluded window classes | Snaps of these windows are not animated (default `krunner,yakuake`) |

## Install

Tested with KWin 6.7.4 on Wayland only.

Dependencies on Debian-based distributions:

```sh
sudo apt install kwin-dev extra-cmake-modules cmake g++ qt6-base-dev libkf6config-dev libkf6configwidgets-dev libkf6coreaddons-dev libkf6i18n-dev libkf6kcmutils-dev kdialog
```

Build and install:

```sh
cmake -S cpp -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

Log out and in again, then enable **Geometry Change Mod** under System Settings → Window Management → Desktop Effects.

**After a KWin update** you have to build and install it again. A bug in a compiled effect can crash KWin, so use it at your own risk.

## Uninstall

```sh
sudo xargs rm < build/install_manifest.txt
```

## Credits and license

- **Wobbly Windows** from [KWin](https://invent.kde.org/plasma/kwin) (v6.7.4, `src/plugins/wobblywindows`) by Cédric Borgese, Lucas Murray, Vlad Zahorodnii and the KDE contributors, GPL-2.0-or-later. Physics, rendering and settings dialog come from there.
- **[Geometry Change](https://github.com/peterfajdiga/kwin4_effect_geometry_change)** by Peter Fajdiga and contributors, GPLv3. The idea, the glide animation and its settings.

This project is licensed under [GPLv3](LICENSE).
