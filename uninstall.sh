#!/bin/sh
# Removes the effect and the automatic rebuild.
set -e
cd "$(dirname "$0")"
plugins=/usr/lib/$(dpkg-architecture -qDEB_HOST_MULTIARCH)/qt6/plugins/kwin/effects
sudo rm -f "$plugins/plugins/kwin4_effect_geometry_change_mod.so" "$plugins/configs/kwin_geometry_change_mod_config.so"
sudo ./autorebuild/uninstall.sh
kwriteconfig6 --file kwinrc --group Plugins --key kwin4_effect_geometry_change_modEnabled --delete
echo "Removed. Log out and in again."
