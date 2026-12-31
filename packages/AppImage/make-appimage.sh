#!/bin/bash
#
# make-appimage.sh - build EightyOne+ as an AppImage,
# EightyOnePlus-<version>-<arch>.AppImage: one file that runs on most Linux
# distributions without installing anything.
#
# Usage: packages/AppImage/make-appimage.sh [-o DIR] [-j N]
#
#   -o DIR   where the AppImage goes (default: the top of the source tree)
#   -j N     parallel jobs (default: number of CPUs)
#
# The program is built in build-appimage/ from this source tree as it is on
# disk, with wxWidgets, SDL3 and the C++ runtime linked in
# (-DEO_STATIC_DEPS=ON; wxWidgets and SDL3 are built into deps/ first if
# needed, tools/linux/build-deps.sh).  It needs only GTK 3 and the C
# library of the system it runs on, no older than those of the system it
# was built on: built on Slackware 15.0 (glibc 2.33), as the CI does, it
# runs on Slackware 15.0, Ubuntu 22.04, Debian 12, Fedora 34 and later.
#
# appimagetool and the AppImage runtime are downloaded into deps/downloads
# (checked against a SHA-256 below).

set -euo pipefail

APPIMAGETOOL_VERSION=1.9.1
RUNTIME_VERSION=20251108
declare -A APPIMAGETOOL_SHA256=(
        [x86_64]=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
        [aarch64]=f0837e7448a0c1e4e650a93bb3e85802546e60654ef287576f46c71c126a9158
)
declare -A RUNTIME_SHA256=(
        [x86_64]=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
        [aarch64]=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444
)

HERE=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$HERE/../.." && pwd)
OUT=$TOP
BUILD=$TOP/build-appimage
JOBS=$(nproc 2>/dev/null || echo 2)

while [ $# -gt 0 ]; do
        case "$1" in
        -o)  shift; OUT=$(cd "${1:?-o needs a directory}" && pwd) ;;
        -j)  shift; JOBS=${1:?-j needs a number} ;;
        -j*) JOBS=${1#-j} ;;
        -h|--help) sed -n '3,22p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *)   echo "Unknown option: $1" >&2; exit 2 ;;
        esac
        shift
done

ARCH=$(uname -m)
[ -n "${APPIMAGETOOL_SHA256[$ARCH]:-}" ] || { echo "No AppImage tools for $ARCH" >&2; exit 1; }
for tool in cmake curl sha256sum; do
        command -v "$tool" >/dev/null || { echo "Missing required tool: $tool" >&2; exit 1; }
done
VERSION=$(sed -n 's/^project(EightyOne VERSION \([0-9.]*\).*/\1/p' "$TOP/CMakeLists.txt")
IMAGE=$OUT/EightyOnePlus-$VERSION-$ARCH.AppImage
APPDIR=$BUILD/AppDir
DOWNLOADS=$TOP/deps/downloads

# fetch <url> <file> <sha256>
fetch() {
        local file=$DOWNLOADS/$2
        mkdir -p "$DOWNLOADS"
        if [ ! -f "$file" ]; then
                echo "==> Downloading $2"
                curl -fL --retry 3 -o "$file.part" "$1"
                mv "$file.part" "$file"
        fi
        if ! echo "$3  $file" | sha256sum -c - >/dev/null; then
                echo "Checksum mismatch for $file (delete it to download again)" >&2
                exit 1
        fi
}

TOOL=appimagetool-$APPIMAGETOOL_VERSION-$ARCH.AppImage
RUNTIME=appimage-runtime-$RUNTIME_VERSION-$ARCH
fetch "https://github.com/AppImage/appimagetool/releases/download/$APPIMAGETOOL_VERSION/appimagetool-$ARCH.AppImage" \
      "$TOOL" "${APPIMAGETOOL_SHA256[$ARCH]}"
fetch "https://github.com/AppImage/type2-runtime/releases/download/$RUNTIME_VERSION/runtime-$ARCH" \
      "$RUNTIME" "${RUNTIME_SHA256[$ARCH]}"
chmod +x "$DOWNLOADS/$TOOL"

echo "==> Building EightyOne+ $VERSION (Release, $ARCH, static wxWidgets and SDL3)"
cmake -S "$TOP" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DEO_STATIC_DEPS=ON \
      -DCMAKE_INSTALL_PREFIX=/usr -DEO_DATADIR=share/eightyoneplus >/dev/null
cmake --build "$BUILD" -j"$JOBS"

echo "==> Testing"
(cd "$BUILD" && ctest --output-on-failure)

# Only GTK 3, X11 and the C library may be left to the system.
if readelf -d "$BUILD/eightyoneplus" | grep -E 'NEEDED.*(libwx_|libSDL|libstdc\+\+|libgcc_s)'; then
        echo "eightyoneplus is linked to a library the AppImage does not carry" >&2
        exit 1
fi

echo "==> Making $(basename "$IMAGE")"
rm -rf "$APPDIR"
DESTDIR=$APPDIR cmake --install "$BUILD" >/dev/null
mkdir -p "$APPDIR/usr/share/doc/eightyoneplus"
cp "$TOP/packages/macOS/LICENSES.txt" "$APPDIR/usr/share/doc/eightyoneplus/LICENSES.txt"
cp "$TOP/src/gpl.txt" "$APPDIR/usr/share/doc/eightyoneplus/GPL-2.txt"
# The AppImage's entry point, desktop entry and icon, at the top of the AppDir.
ln -s usr/bin/eightyoneplus "$APPDIR/AppRun"
cp "$APPDIR/usr/share/applications/eightyoneplus.desktop" "$APPDIR/"
cp "$APPDIR/usr/share/icons/hicolor/128x128/apps/eightyoneplus.png" "$APPDIR/"
ln -s eightyoneplus.png "$APPDIR/.DirIcon"

rm -f "$IMAGE"
# --appimage-extract-and-run: no FUSE needed to run appimagetool itself.
ARCH=$ARCH "$DOWNLOADS/$TOOL" --appimage-extract-and-run --no-appstream \
        --runtime-file "$DOWNLOADS/$RUNTIME" "$APPDIR" "$IMAGE" >/dev/null
echo "==> Done: $IMAGE"
