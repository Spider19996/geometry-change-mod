#!/bin/sh
# Installs everything: dependencies, the effect, automatic rebuilds after KWin updates.
set -e
[ "$(id -u)" -ne 0 ] || { echo "Run without sudo, you will be asked for your password."; exit 1; }
cd "$(dirname "$0")"

sudo apt-get install -y kwin-dev extra-cmake-modules cmake g++ qt6-base-dev libkf6config-dev \
    libkf6configwidgets-dev libkf6coreaddons-dev libkf6i18n-dev libkf6kcmutils-dev kdialog python3-pyqt6
sudo ./autorebuild/install.sh
[ -f /var/lib/geometry-change-mod/kwin-version ] || { echo "Installation failed."; exit 1; }

kwriteconfig6 --file kwinrc --group Plugins --key kwin4_effect_geometry_change_modEnabled true
kwriteconfig6 --file kwinrc --group Plugins --key wobblywindowsEnabled false
echo "Installed. Log out and in again, that's it."
