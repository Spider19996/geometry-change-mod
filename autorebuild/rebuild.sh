#!/bin/sh
# Run by apt after package changes: rebuilds the effect when KWin has a new version.
# Never fails, so that a broken build cannot break apt.
SRC=${SRC:-/usr/local/src/geometry-change-mod}
STAMP=${STAMP:-/var/lib/geometry-change-mod/kwin-version}
LOG=${LOG:-/var/log/geometry-change-mod.log}
PREFIX=${PREFIX:-/usr}

version=$(dpkg-query -W -f='${Version}' kwin-dev 2>/dev/null)
[ -n "$version" ] || exit 0
[ "$version" = "$(cat "$STAMP" 2>/dev/null)" ] && exit 0

echo "Geometry Change Mod: building for KWin $version ..."
build=$(mktemp -d) || exit 0
if cmake -S "$SRC/cpp" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" >"$LOG" 2>&1 &&
    cmake --build "$build" -j"$(nproc)" >>"$LOG" 2>&1 &&
    cmake --install "$build" >>"$LOG" 2>&1; then
    mkdir -p "$(dirname "$STAMP")" && echo "$version" >"$STAMP"
    echo "Geometry Change Mod: done. Log out and in again to use it."
else
    echo "Geometry Change Mod: BUILD FAILED, the effect will not load. See $LOG"
fi
rm -rf "$build"
exit 0
