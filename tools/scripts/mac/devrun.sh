#!/bin/bash
# Quick install + run for development. No bundling, uses Homebrew libs directly.
#
#   devrun.sh <build-dir> [install-prefix [leechcraft-args...]]    (default prefix: <build-dir>/devrun)
set -euo pipefail

BUILDDIR="${1:?Usage: $0 <build-dir> [install-prefix [leechcraft-args...]]}"
PREFIX="${2:-$BUILDDIR/devrun}"
CONTENTS="$PREFIX/leechcraft.app/Contents"

cmake --build "$BUILDDIR" -j "$(sysctl -n hw.ncpu)"
# start fresh so that plugins removed or disabled since the last run don't linger
rm -rf "$PREFIX/leechcraft.app"
cmake --install "$BUILDDIR" --prefix "$PREFIX" > /dev/null
# what bundle.sh adds to the install: the icon theme and the app icon
mkdir "$CONTENTS/Resources/icons"
ln -s "$(brew --prefix oxygen-icons)/share/icons/oxygen" "$CONTENTS/Resources/icons/"
"$(dirname "$0")/appicon.sh" "$CONTENTS/Resources/leechcraft.icns"

export LC_BUNDLE_DIRECT_LOAD=1
exec "$CONTENTS/MacOS/leechcraft" "${@:3}"
