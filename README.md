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
| Installation | KDE Store | one `.deb` package, compiles itself during installation |

### Compared to Wobbly Windows

- Also wobbles when scripts move or resize windows.
- Eases into place at the end instead of jumping the last pixels.
- Adds "Glide", cross-fade, duration and excluded window classes.
- Uses the same settings, so your wobbliness carries over.

> [!WARNING]
> **Don't use it together with Wobbly Windows.**
> This effect replaces it. If both are enabled, a dialog asks whether to disable Wobbly Windows. As long as it stays enabled, this effect pauses. The dialog and notifications are in German and need `kdialog`.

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

For Debian-based distributions with Plasma 6. Tested with KWin 6.7.4 on Wayland only.

### Package

Download the `.deb` from the [latest release](https://github.com/Spider19996/geometry-change-mod/releases/latest) and install it:

```sh
sudo apt install ./geometry-change-mod_*_all.deb
```

Log out and in again. The package compiles the effect on your machine, and again after KWin updates. If Wobbly Windows is enabled, a dialog asks to disable it. Remove it with `sudo apt remove geometry-change-mod`.

### Build the package yourself

```sh
git clone https://github.com/Spider19996/geometry-change-mod.git
cd geometry-change-mod
./packaging/build-deb.sh
sudo apt install ./build/geometry-change-mod_*_all.deb
```

**KWin updates:** `apt` rebuilds the effect automatically afterwards, just log in again. If a new KWin version changes its interfaces the build can fail; a dialog lets you view or copy the log (also in `/var/log/geometry-change-mod.log`).

**Updating the mod:** once a day at login, the package asks GitHub for the latest release and tells you about a new one (GitHub sees your IP address). It downloads and installs nothing by itself. Install the newer `.deb` yourself. To turn the check off, tick the box in that dialog, or run:

```sh
sudo sed -i 's/^Exec=.*/&\nHidden=true/' /etc/xdg/autostart/geometry-change-mod-update-check.desktop
```

A bug in a compiled effect can crash KWin, so use it at your own risk.

## Credits and license

- **Wobbly Windows** from [KWin](https://invent.kde.org/plasma/kwin) (v6.7.4, `src/plugins/wobblywindows`) by Cédric Borgese, Lucas Murray, Vlad Zahorodnii and the KDE contributors, GPL-2.0-or-later. Physics, rendering and settings dialog come from there.
- **[Geometry Change](https://github.com/peterfajdiga/kwin4_effect_geometry_change)** by Peter Fajdiga and contributors, GPLv3. The idea, the glide animation and its settings.

This project is licensed under [GPLv3](LICENSE).
