# Geometry Change Mod (wobbly version)

A KWin effect that wobbles windows when you drag them and when scripts such as Krohnkite move or resize them.

## Based on

- **Wobbly Windows** from [KWin](https://invent.kde.org/plasma/kwin) (v6.7.4, `src/plugins/wobblywindows`), by Cédric Borgese, Lucas Murray and the KDE contributors, GPL-2.0-or-later. The physics, the rendering and the settings dialog come from there. The changes are wobbling on moves made by scripts, extra settings and the handling of the original effect.
- **[Geometry Change](https://github.com/peterfajdiga/kwin4_effect_geometry_change)** by Peter Fajdiga and contributors, GPLv3. The idea, and the "Glide" option with cross-fade, rewritten here in C++.

Use it instead of Wobbly Windows, not together with it.

## Build and install

Needs `kwin-dev`, CMake, ECM and the Qt 6 and KF 6 development packages.

```sh
cmake -S cpp -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

Log in again, then enable "Geometry Change Mod" in System Settings. Rebuild after KWin updates.
