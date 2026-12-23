#!/bin/sh
# Builds a .deb that contains the source and compiles it on the user's machine,
# at installation and again after KWin updates. Usage: packaging/build-deb.sh [outdir]
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
out=${1:-$here/build}
version=$(sed -n 's/.*"Version": *"\([^"]*\)".*/\1/p' "$here/cpp/metadata.json")
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT

install -d "$root/DEBIAN" "$root/usr/src/geometry-change-mod" "$root/usr/lib/geometry-change-mod" \
    "$root/usr/bin" "$root/etc/apt/apt.conf.d" "$root/etc/xdg/autostart" "$out"
cp -r "$here/cpp" "$root/usr/src/geometry-change-mod/"
# a package is installed to be used: on unless the user switches it off
sed -i 's/"EnabledByDefault": false/"EnabledByDefault": true/' "$root/usr/src/geometry-change-mod/cpp/metadata.json"

cp "$here/packaging/rebuild.sh" "$root/usr/lib/geometry-change-mod/rebuild"
cp "$here/packaging/warn.py" "$root/usr/bin/geometry-change-mod-warn"
cp "$here/packaging/update-check.py" "$root/usr/bin/geometry-change-mod-update-check"
chmod 755 "$root/usr/bin/geometry-change-mod-update-check"
chmod 755 "$root/usr/lib/geometry-change-mod/rebuild" "$root/usr/bin/geometry-change-mod-warn"

echo 'DPkg::Post-Invoke { "if [ -x /usr/lib/geometry-change-mod/rebuild ]; then /usr/lib/geometry-change-mod/rebuild; fi"; };' \
    >"$root/etc/apt/apt.conf.d/90geometry-change-mod"
cat >"$root/etc/xdg/autostart/geometry-change-mod-warn.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Geometry Change Mod build check
Exec=/usr/bin/geometry-change-mod-warn
NoDisplay=true
OnlyShowIn=KDE;
DESKTOP
cat >"$root/etc/xdg/autostart/geometry-change-mod-update-check.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Geometry Change Mod update check
Exec=/usr/bin/geometry-change-mod-update-check
NoDisplay=true
OnlyShowIn=KDE;
DESKTOP
printf '/etc/xdg/autostart/geometry-change-mod-update-check.desktop\n' >"$root/DEBIAN/conffiles"
printf '/etc/apt/apt.conf.d/90geometry-change-mod\n/etc/xdg/autostart/geometry-change-mod-warn.desktop\n' >>"$root/DEBIAN/conffiles"

cat >"$root/DEBIAN/control" <<CONTROL
Package: geometry-change-mod
Version: $version
Architecture: all
Maintainer: Spider19996 <53911689+Spider19996@users.noreply.github.com>
Depends: kwin-dev (>= 4:6.7), extra-cmake-modules, cmake, g++, make, qt6-base-dev, libkf6config-dev, libkf6configwidgets-dev, libkf6coreaddons-dev, libkf6i18n-dev, libkf6kcmutils-dev, kdialog, python3-pyqt6, libkf6config-bin
Section: kde
Priority: optional
Homepage: https://github.com/Spider19996/geometry-change-mod
Description: KWin effect that wobbles or glides dragged and tiled windows
 Compiles itself during installation and after KWin updates.
CONTROL

cat >"$root/DEBIAN/postinst" <<'POSTINST'
#!/bin/sh
set -e
if [ "$1" = configure ]; then
    # build again, the source may be new
    rm -f /var/lib/geometry-change-mod/kwin-version /var/lib/geometry-change-mod/failed
    /usr/lib/geometry-change-mod/rebuild
fi
POSTINST
cat >"$root/DEBIAN/postrm" <<'POSTRM'
#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
    # the compiled files are not known to dpkg
    plugins=$(echo /usr/lib/*/qt6/plugins/kwin/effects)
    for dir in $plugins; do
        rm -f "$dir/plugins/kwin4_effect_geometry_change_mod.so" "$dir/configs/kwin_geometry_change_mod_config.so"
    done
    rm -rf /var/lib/geometry-change-mod /var/log/geometry-change-mod.log
fi
POSTRM
chmod 755 "$root/DEBIAN/postinst" "$root/DEBIAN/postrm"
chmod -R go-w "$root"; chmod 755 "$root"
dpkg-deb --root-owner-group --build "$root" "$out/geometry-change-mod_${version}_all.deb"
