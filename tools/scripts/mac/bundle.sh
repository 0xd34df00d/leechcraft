#!/bin/bash
# Builds a self-contained leechcraft.app out of a built CMake build directory,
# with all dependencies taken from Homebrew.
#
#   bundle.sh <build-dir> [install-prefix]    (default prefix: <build-dir>/bundle)
set -euo pipefail

BUILDDIR="${1:?Usage: $0 <build-dir> [install-prefix]}"
PREFIX="${2:-$BUILDDIR/bundle}"
SCRIPTS="$(cd "$(dirname "$0")" && pwd)"
BREW="$(brew --prefix)"

APP="$PREFIX/leechcraft.app"
CONTENTS="$APP/Contents"
RESOURCES="$CONTENTS/Resources"

# GStreamer plugins LMP needs: its own elements, playbin's machinery, macOS audio output
# and the formats/streams people actually play. All ~275 plugins with their dependencies
# would take roughly another 400 MB. videoconvertscale is for files with video:
# playbin gets stuck on them without it, even though there is nothing to show the video.
GST_PLUGINS=(
	coreelements playback autodetect typefindfunctions audioconvert audioresample volume videoconvertscale
	osxaudio replaygain debug equalizer
	ogg vorbis
	soup icydemux
	flac mpg123 faad opus opusparse matroska isomp4 mpegpsdemux wavparse aiff asf auparse
	audioparsers id3demux apetag alaw mulaw realmedia speex
	libav
)
# the kinds of plugins the Qt modules LeechCraft uses have
QT_PLUGINS=(platforms styles iconengines imageformats tls networkinformation sqldrivers position)

step () { echo "==> $*"; }

step "Installing into $APP"
rm -rf "$APP"
cmake --install "$BUILDDIR" --prefix "$PREFIX" > /dev/null

step "Adding Qt plugins and translations"
for kind in "${QT_PLUGINS[@]}"; do
	mkdir "$CONTENTS/PlugIns/$kind"
	cp "$BREW/share/qt/plugins/$kind"/*.dylib "$CONTENTS/PlugIns/$kind/"
done
cp "$BREW"/share/qt/translations/{qt,qtbase,qtmultimedia}_*.qm "$RESOURCES/translations/"
rm "$RESOURCES"/translations/qt_help_*.qm
printf '[Paths]\nPlugins = PlugIns\nQmlImports = Resources/qml\n' > "$RESOURCES/qt.conf"

step "Adding GStreamer"
mkdir "$CONTENTS/PlugIns"/{gstreamer,gio-modules}
for name in "${GST_PLUGINS[@]}"; do
	cp "$BREW/lib/gstreamer-1.0/libgst$name.dylib" "$CONTENTS/PlugIns/gstreamer/"
done
cp "$BREW/opt/gstreamer/libexec/gstreamer-1.0/gst-plugin-scanner" "$CONTENTS/MacOS/"
# for HTTP(S): the soup plugin dlopen()s libsoup, so nothing links to it
cp "$BREW/lib/libsoup-3.0.0.dylib" "$CONTENTS/Frameworks/"
cp "$BREW/lib/gio/modules/libgiognutls.so" "$CONTENTS/PlugIns/gio-modules/"
cp "$BREW/share/ca-certificates/cacert.pem" "$RESOURCES/ca-certificates.pem"

step "Adding ffmpeg and flac"
# LMP transcodes with ffmpeg and Graffiti splits CUE images with flac, running them by name:
# LeechCraft puts Contents/Helpers first in its PATH
mkdir "$CONTENTS/Helpers"
cp "$BREW"/bin/{ffmpeg,flac} "$CONTENTS/Helpers/"

step "Adding icons"
# LeechCraft's default icon set, which Linux gets from the distro; Qt scales other sizes from these
OXYGEN="$BREW/opt/oxygen-icons"
mkdir -p "$RESOURCES/icons/oxygen/base"
cp -R "$OXYGEN"/share/icons/oxygen/base/{16x16,22x22,32x32,48x48,64x64,128x128,256x256} "$RESOURCES/icons/oxygen/base/"
cp "$OXYGEN/share/icons/oxygen/index.theme" "$OXYGEN/COPYING" "$RESOURCES/icons/oxygen/"
"$SCRIPTS/appicon.sh" "$RESOURCES/leechcraft.icns"

step "Adding what poppler needs for fonts PDFs don't embed"
# LeechCraft points FONTCONFIG_PATH to the former, and the tap's poppler-qt6 looks for the latter here first
mkdir "$RESOURCES/fontconfig"
cp -RL "$BREW/etc/fonts/conf.d" "$RESOURCES/fontconfig/"
grep -v "<cachedir>$BREW/" "$BREW/etc/fonts/fonts.conf" > "$RESOURCES/fontconfig/fonts.conf"
cp -R "$BREW/opt/poppler-qt6/share/poppler" "$RESOURCES/poppler"

step "Adding QML modules and libraries"
# macdeployqt would take minutes, running install_name_tool for every binary and library separately
python3 "$SCRIPTS/machofix.py" "$APP" "$BREW"

step "Signing ad hoc"
codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict "$APP"

step "Done: $APP ($(du -sh "$APP" | cut -f1))"
