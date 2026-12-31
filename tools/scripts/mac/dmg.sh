#!/bin/bash
# Packs the app built by bundle.sh into a disk image, as small as hdiutil can make it.
#
#   dmg.sh <app> [image]    (default image: leechcraft.dmg next to the app)
set -euo pipefail

APP="${1:?Usage: $0 <app> [image]}"
IMAGE="${2:-$(dirname "$APP")/leechcraft.dmg}"

# with a broken signature, the app would still start here, but not on the Macs it's downloaded to
codesign --verify --deep --strict "$APP"

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

mkdir "$TMP/contents"
cp -cR "$APP" "$TMP/contents/leechcraft.app"
ln -s /Applications "$TMP/contents/"

echo "==> Packing $APP"
# in two steps, as create would compress on a single core; HFS+ ends up slightly smaller than APFS
hdiutil create -volname LeechCraft -srcfolder "$TMP/contents" -fs HFS+ -format UDRO "$TMP/plain.dmg" > /dev/null
# LZMA compresses each chunk on its own: 64 MB chunks instead of the default 1 MB ones save 6%,
# and bigger ones hardly anything more. The key isn't documented, its unit is 512-byte sectors.
hdiutil convert "$TMP/plain.dmg" -format ULMO -tgtimagekey udif-chunk-size=131072 -ov -o "$IMAGE" > /dev/null

echo "==> Done: $IMAGE ($(du -Ah "$IMAGE" | cut -f1))"
