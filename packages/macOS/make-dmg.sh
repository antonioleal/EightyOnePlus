#!/bin/bash
#
# make-dmg.sh - build EightyOnePlus.app (universal: Apple Silicon and Intel) and
# put it on a disk image, EightyOnePlus-<version>.dmg.
#
# Usage: packages/macOS/make-dmg.sh [-o DIR]
#
#   -o DIR   where the disk image goes (default: the top of the source tree)
#
# The app is built in build-release/ from this source tree as it is on
# disk; wxWidgets and SDL3 are built into deps/ first if needed.
#
# Signing: by default the app is signed "ad hoc", which lets it run but
# makes Gatekeeper refuse its first launch when downloaded (System Settings
# > Privacy & Security > Open Anyway; right-click > Open before macOS 15;
# see README).  With an Apple Developer ID:
#
#   CODESIGN_IDENTITY="Developer ID Application: Name (TEAMID)" \
#   NOTARY_PROFILE=<notarytool keychain profile> packages/macOS/make-dmg.sh
#
# signs it with the hardened runtime and has the disk image notarised
# (NOTARY_PROFILE is optional; see "xcrun notarytool store-credentials").

set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$HERE/../.." && pwd)
OUT=$TOP
BUILD=$TOP/build-release

while [ $# -gt 0 ]; do
        case "$1" in
        -o) shift; OUT=$(cd "${1:?-o needs a directory}" && pwd) ;;
        -h|--help) sed -n '3,22p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *)  echo "Unknown option: $1" >&2; exit 2 ;;
        esac
        shift
done

JOBS=$(sysctl -n hw.ncpu)
VERSION=$(sed -n 's/^project(EightyOne VERSION \([0-9.]*\).*/\1/p' "$TOP/CMakeLists.txt")
APP=$BUILD/EightyOnePlus.app
DMG=$OUT/EightyOnePlus-$VERSION.dmg

CMAKE=$("$TOP/tools/macos/get-cmake.sh")
export CMAKE
"$TOP/tools/macos/build-deps.sh" -j"$JOBS"

echo "==> Building EightyOne+ $VERSION (Release, arm64 + x86_64)"
rm -rf "$APP"
"$CMAKE" -S "$TOP" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release >/dev/null
"$CMAKE" --build "$BUILD" -j"$JOBS"

echo "==> Testing"
(cd "$BUILD" && "$(dirname "$CMAKE")/ctest" --output-on-failure)

lipo "$APP/Contents/MacOS/EightyOnePlus" -verify_arch arm64 x86_64 ||
        { echo "EightyOnePlus.app is not universal" >&2; exit 1; }
cp "$HERE/LICENSES.txt" "$APP/Contents/Resources/"
cp "$TOP/src/gpl.txt" "$APP/Contents/Resources/GPL-2.txt"

echo "==> Signing"
if [ -n "${CODESIGN_IDENTITY:-}" ]; then
        codesign --force --options runtime --timestamp \
                 --sign "$CODESIGN_IDENTITY" "$APP"
else
        codesign --force --sign - "$APP"
fi
codesign --verify --strict "$APP"

echo "==> Making $(basename "$DMG")"
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Applications"
cp "$HERE/LICENSES.txt" "$STAGE/Licences.txt"
rm -f "$DMG"
hdiutil create -volname "EightyOne+ $VERSION" -srcfolder "$STAGE" \
               -fs HFS+ -format UDZO -ov "$DMG" >/dev/null

if [ -n "${CODESIGN_IDENTITY:-}" ]; then
        codesign --force --timestamp --sign "$CODESIGN_IDENTITY" "$DMG"
        if [ -n "${NOTARY_PROFILE:-}" ]; then
                echo "==> Notarising (this can take a few minutes)"
                xcrun notarytool submit "$DMG" --keychain-profile "$NOTARY_PROFILE" --wait
                xcrun stapler staple "$DMG"
        fi
fi

echo "==> Done: $DMG"
