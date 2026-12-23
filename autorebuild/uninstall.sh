#!/bin/sh
# Removes the automatic rebuild, not the installed effect. Run with sudo.
rm -rf /usr/local/bin/geometry-change-mod-warn /etc/xdg/autostart/geometry-change-mod-warn.desktop /etc/apt/apt.conf.d/90geometry-change-mod /usr/local/sbin/geometry-change-mod-rebuild \
    /usr/local/src/geometry-change-mod /var/lib/geometry-change-mod /var/log/geometry-change-mod.log
