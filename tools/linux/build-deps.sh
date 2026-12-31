#!/bin/bash
#
# build-deps.sh - download and build wxWidgets and SDL3 as static libraries
# for a Linux build that does not need them installed (cmake
# -DEO_STATIC_DEPS=ON, used by packages/AppImage/make-appimage.sh).  The
# versions are those of tools/macos/build-deps.sh (SlackBuilds.org).
#
# Usage: tools/linux/build-deps.sh [-f] [-j N]
#
#   -f      rebuild even if the libraries are already built
#   -j N    parallel jobs (default: number of CPUs)
#
# Everything goes to deps/ at the top of the source tree (not in git):
#   deps/downloads         the release archives (checked against a SHA-256
#                          below; put them there by hand to build offline)
#   deps/src, deps/build   unpacked sources and build trees (removed after)
#   deps/linux-ARCH        the installed libraries: CMakeLists.txt finds
#                          them here
#
# wxWidgets is built for GTK 3, which stays the system's (with GLib, Pango,
# Cairo and X11): every desktop has it.  (No session management, which
# would need libSM and libICE.)  Everything wxWidgets would pick up
# only because it happens to be installed on the build machine (WebKit,
# GStreamer, libnotify, libsecret, gspell, libmspack, OpenGL ...) is turned
# off, so the program needs no more than GTK 3 wherever it was built.
# SDL3 loads its sound and display back ends (PipeWire, PulseAudio, ALSA,
# X11, Wayland) when it runs, so none of them is needed either.
#
# CMakeLists.txt runs this script when -DEO_STATIC_DEPS=ON is given, so it
# does not normally need to be run by hand.

set -euo pipefail

WX_VERSION=3.2.12
WX_ARCHIVE=wxWidgets-$WX_VERSION.tar.bz2
WX_URL=https://github.com/wxWidgets/wxWidgets/releases/download/v$WX_VERSION/$WX_ARCHIVE
WX_SHA256=a62719bb5e1dcc41c1a6fc1eecd499c7ee8521f70402c7b1bb3342a1e16344e0

SDL_VERSION=3.4.22
SDL_ARCHIVE=SDL3-$SDL_VERSION.tar.gz
SDL_URL=https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/$SDL_ARCHIVE
SDL_SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427

TOP=$(cd "$(dirname "$0")/../.." && pwd)
DEPS=$TOP/deps
ARCH=$(uname -m)
PREFIX=$DEPS/linux-$ARCH
# (the script's own checksum too: a change of options builds them again)
STAMP_TEXT="wxWidgets $WX_VERSION, SDL3 $SDL_VERSION, $ARCH, static, GTK 3, $(sha256sum "$0" | cut -c1-16)"
JOBS=$(nproc 2>/dev/null || echo 2)
FORCE=0

while [ $# -gt 0 ]; do
        case "$1" in
        -f)  FORCE=1 ;;
        -j)  shift; JOBS=${1:?-j needs a number} ;;
        -j*) JOBS=${1#-j} ;;
        -h|--help) sed -n '3,30p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *)   echo "Unknown option: $1" >&2; exit 2 ;;
        esac
        shift
done

if [ "$FORCE" = 0 ] && [ -f "$PREFIX/.stamp" ] && [ "$(cat "$PREFIX/.stamp")" = "$STAMP_TEXT" ]; then
        echo "==> wxWidgets $WX_VERSION and SDL3 $SDL_VERSION are already built in deps/linux-$ARCH"
        exit 0
fi

for tool in make curl sha256sum tar pkg-config; do
        command -v "$tool" >/dev/null || { echo "Missing required tool: $tool" >&2; exit 1; }
done
pkg-config --exists gtk+-3.0 || { echo "GTK 3's development files are missing (gtk+-3.0.pc)" >&2; exit 1; }
CMAKE=${CMAKE:-cmake}

# fetch <url> <file> <sha256>
fetch() {
        local file=$DEPS/downloads/$2
        mkdir -p "$DEPS/downloads"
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

# unpack <archive> <directory name inside it>
unpack() {
        rm -rf "$DEPS/src/$2"
        mkdir -p "$DEPS/src"
        tar -xf "$DEPS/downloads/$1" -C "$DEPS/src"
}

COMMON=(
        -DCMAKE_BUILD_TYPE=Release
        -DCMAKE_INSTALL_PREFIX="$PREFIX"
        -DCMAKE_INSTALL_LIBDIR=lib
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON
)

fetch "$SDL_URL" "$SDL_ARCHIVE" "$SDL_SHA256"
fetch "$WX_URL" "$WX_ARCHIVE" "$WX_SHA256"

rm -rf "$PREFIX" "$DEPS/build"

# ---------------------------------------------------------------- SDL3 ---
# Every back end loaded at run time (SDL's default where it can).
echo "==> Building SDL3 $SDL_VERSION"
unpack "$SDL_ARCHIVE" "SDL3-$SDL_VERSION"
"$CMAKE" -S "$DEPS/src/SDL3-$SDL_VERSION" -B "$DEPS/build/sdl3" "${COMMON[@]}" \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF \
        -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_INSTALL_DOCS=OFF \
        -DSDL_DEPS_SHARED=ON >/dev/null
"$CMAKE" --build "$DEPS/build/sdl3" -j"$JOBS"
"$CMAKE" --install "$DEPS/build/sdl3" >/dev/null

# ----------------------------------------------------------- wxWidgets ---
# Static, GTK 3, with its own copies of the image and regex libraries; zlib
# is the system's (the emulator core uses it too).  The parts EightyOne
# does not use, and the optional libraries, are left out.
echo "==> Building wxWidgets $WX_VERSION"
unpack "$WX_ARCHIVE" "wxWidgets-$WX_VERSION"
"$CMAKE" -S "$DEPS/src/wxWidgets-$WX_VERSION" -B "$DEPS/build/wx" "${COMMON[@]}" \
        -DwxBUILD_TOOLKIT=gtk3 \
        -DwxBUILD_SHARED=OFF -DwxBUILD_MONOLITHIC=OFF \
        -DwxBUILD_SAMPLES=OFF -DwxBUILD_TESTS=OFF -DwxBUILD_DEMOS=OFF \
        -DwxBUILD_BENCHMARKS=OFF -DwxBUILD_INSTALL=ON \
        -DwxUSE_ZLIB=sys -DwxUSE_LIBPNG=builtin -DwxUSE_LIBJPEG=builtin \
        -DwxUSE_LIBTIFF=builtin -DwxUSE_EXPAT=builtin -DwxUSE_REGEX=builtin \
        -DwxUSE_NANOSVG=builtin -DwxUSE_LIBLZMA=OFF \
        -DwxUSE_WEBVIEW=OFF -DwxUSE_STC=OFF -DwxUSE_MEDIACTRL=OFF \
        -DwxUSE_OPENGL=OFF -DwxUSE_GLCANVAS=OFF -DwxUSE_GLCANVAS_EGL=OFF \
        -DwxUSE_RIBBON=OFF -DwxUSE_PROPGRID=OFF -DwxUSE_RICHTEXT=OFF \
        -DwxUSE_AUI=OFF -DwxUSE_XRC=OFF \
        -DwxUSE_LIBNOTIFY=OFF -DwxUSE_SECRETSTORE=OFF -DwxUSE_SPELLCHECK=OFF \
        -DwxUSE_LIBMSPACK=OFF -DwxUSE_LIBGNOMEVFS=OFF -DwxUSE_LIBSDL=OFF \
        -DwxUSE_WEBREQUEST=OFF -DwxUSE_XTEST=OFF -DwxUSE_DETECT_SM=OFF >/dev/null
"$CMAKE" --build "$DEPS/build/wx" -j"$JOBS"
"$CMAKE" --install "$DEPS/build/wx" >/dev/null

echo "$STAMP_TEXT" > "$PREFIX/.stamp"
rm -rf "$DEPS/build" "$DEPS/src"
echo "==> Done: $PREFIX"
