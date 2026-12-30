#!/bin/bash
# Renders LeechCraft's SVG logo into the app's .icns, fitted to the macOS icon grid:
# an 824 px rounded square in a 1024 px canvas. macOS 26 shows icons that don't fill it,
# and gray-only ones, shrunk on a gray tile.
#
#   appicon.sh <output.icns>
set -euo pipefail

OUT="${1:?Usage: $0 <output.icns>}"
LOGO="$(cd "$(dirname "$0")/../../.." && pwd)/src/core/resources/images/leechcraft.svg"
RSVG="$(brew --prefix librsvg)/bin/rsvg-convert"

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# librsvg only loads images from the directory of the SVG referencing them
cp "$LOGO" "$TMP/logo.svg"
# the logo's frame spans 6..90 of its 96 units; its corners are clipped to the grid's (185.4 px in Apple's template)
cat > "$TMP/icon.svg" <<'EOF'
<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024">
	<clipPath id="grid">
		<rect x="100" y="100" width="824" height="824" rx="185.4"/>
	</clipPath>
	<g clip-path="url(#grid)">
		<svg x="100" y="100" width="824" height="824" viewBox="6 6 84 84">
			<image width="96" height="96" href="logo.svg"/>
		</svg>
	</g>
</svg>
EOF

ICONSET="$TMP/leechcraft.iconset"
mkdir "$ICONSET"
for size in 16 32 128 256 512; do
	"$RSVG" -w $size -h $size "$TMP/icon.svg" -o "$ICONSET/icon_${size}x$size.png"
	"$RSVG" -w $((size * 2)) -h $((size * 2)) "$TMP/icon.svg" -o "$ICONSET/icon_${size}x${size}@2x.png"
done
iconutil -c icns "$ICONSET" -o "$OUT"
