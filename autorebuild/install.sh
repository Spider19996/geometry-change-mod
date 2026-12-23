#!/bin/sh
# Sets up the automatic rebuild. Run with sudo; run again after updating the source.
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
# root-owned copy: apt must not build files a normal user can change
rm -rf /usr/local/src/geometry-change-mod
mkdir -p /usr/local/src/geometry-change-mod
cp -r "$here/cpp" /usr/local/src/geometry-change-mod/
install -m755 "$here/autorebuild/rebuild.sh" /usr/local/sbin/geometry-change-mod-rebuild
echo 'DPkg::Post-Invoke { "if [ -x /usr/local/sbin/geometry-change-mod-rebuild ]; then /usr/local/sbin/geometry-change-mod-rebuild; fi"; };' \
    >/etc/apt/apt.conf.d/90geometry-change-mod
rm -f /var/lib/geometry-change-mod/kwin-version
/usr/local/sbin/geometry-change-mod-rebuild
