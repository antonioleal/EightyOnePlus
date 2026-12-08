#!/bin/sh
# Build the EightyOne+ Debian package for Linux Mint 22 (Ubuntu 24.04
# base).  Mint 22 has wxWidgets 3.2 but no SDL3: unless SDL3 is installed
# or apt offers it, sdl3/build-sdl3-deb.sh first downloads SDL3, packages
# it (libsdl3-0, libsdl3-dev) and installs it.
#
#   sudo apt install build-essential devscripts equivs curl
#   packages/Mint/build-deb.sh            # installs the build dependencies
#                                         # (sudo), then builds the .deb
#   sudo apt install /tmp/libsdl3-0_*.deb /tmp/eightyoneplus_1.41.000-1~mint22_amd64.deb
#
# The source is the local source tree the script lives in (../..).
# OUTPUT (default /tmp) receives the .debs; TMP (default /tmp/deb-eightyone)
# is the build directory.
set -e
cd "$(dirname "$0")"; CWD=$(pwd)
NAME=eightyoneplus
VERSION=$(sed -n 's/^project(EightyOne VERSION \([0-9.]*\).*/\1/p' ../../CMakeLists.txt)   # e.g. 1.41.000
# The changelog's first entry is the package's version: it must be this one.
CHANGELOG=$(sed -n '1s/^[^(]*(\([^-]*\)-.*/\1/p' debian/changelog)
[ "$CHANGELOG" = "$VERSION" ] || { echo "debian/changelog is at $CHANGELOG, CMakeLists.txt at $VERSION: add a changelog entry" >&2; exit 1; }
TMP=${TMP:-/tmp/deb-eightyone}
OUTPUT=${OUTPUT:-/tmp}
export OUTPUT

# SDL3: from apt (a later Mint), or built here (sdl3/): when it is not
# installed and apt has none, or when an older build of ours is installed.
SDL3_VERSION=$(dpkg-parsechangelog -l "$CWD/sdl3/debian/changelog" -S Version)
SDL3_INSTALLED=
if dpkg-query -W -f='${Status}' libsdl3-dev 2>/dev/null | grep -q "ok installed"; then
  SDL3_INSTALLED=$(dpkg-query -W -f='${Version}' libsdl3-dev)
fi
BUILD_SDL3=
case "$SDL3_INSTALLED" in
  "")
    [ -n "$(apt-cache policy libsdl3-dev 2>/dev/null | sed -n 's/^ *Candidate: *//p' | grep -v '(none)')" ] ||
      BUILD_SDL3="SDL3 is not available from apt" ;;
  *~mint*)
    if dpkg --compare-versions "$SDL3_INSTALLED" lt "$SDL3_VERSION"; then
      BUILD_SDL3="SDL3 $SDL3_INSTALLED is an older build of ours"
    fi ;;
esac
if [ -n "$BUILD_SDL3" ]; then
  echo "$BUILD_SDL3: building SDL3 $SDL3_VERSION (sdl3/build-sdl3-deb.sh)"
  "$CWD/sdl3/build-sdl3-deb.sh"
fi

rm -rf "$TMP"
mkdir -p "$TMP" "$OUTPUT"
# The source: the EightyOne+ source tree this script lives in
# (packages/Mint, so ../..), as it is on disk, edits included.  Left
# out: git data, build output, the packaging itself, the upstream release
# zips in the top directory and the files .gitignore keeps out.  (No
# wildcard here matches a "/", so ./*.zip is the top directory only.)
SRCTREE=$(cd "$CWD/../.." && pwd)
if [ ! -f "$SRCTREE/CMakeLists.txt" ] || [ ! -d "$SRCTREE/src" ] || [ ! -d "$SRCTREE/port" ]; then
  echo "No EightyOne+ source tree in $SRCTREE: run this script from its place in the tree (packages/Mint)" >&2
  exit 1
fi
mkdir -p "$TMP/$NAME-$VERSION"
tar cf - -C "$SRCTREE" --no-wildcards-match-slash \
  --exclude=./.git --exclude=./build --exclude=./test --exclude=./.cache \
  --exclude=./packages --exclude='./*.zip' \
  --exclude='*.o' --exclude='*.ppm' --exclude=__pycache__ \
  --exclude=divIDETest.hdf --exclude=ZXCFTest.hdf --exclude=FatTest.vhd \
  . | tar xf - -C "$TMP/$NAME-$VERSION"
cd "$TMP/$NAME-$VERSION"
rm -rf debian
cp -a "$CWD/debian" .

# Build dependencies (a temporary eightyoneplus-build-deps package).
if ! dpkg-checkbuilddeps >/dev/null 2>&1; then
  sudo mk-build-deps --install --remove \
    --tool "apt-get -y --no-install-recommends" debian/control
  rm -f ./*build-deps*
fi

dpkg-buildpackage -us -uc -b
DEB=$(ls ../${NAME}_${VERSION}-*.deb)
mv $DEB "$OUTPUT"/
DEB="$OUTPUT/${DEB#../}"
ls -l "$DEB"
echo
echo "Install with:"
echo "    sudo apt install $DEB"
