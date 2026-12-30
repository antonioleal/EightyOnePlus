#!/bin/sh
# Build (and install) the EightyOne+ package for Arch Linux.
#
#   sudo pacman -S --needed base-devel
#   packages/Arch/build-pkg.sh             # builds the package, installs
#                                          # its dependencies and it (sudo)
#   packages/Arch/build-pkg.sh --noinstall # only build it
#
# The source is the local source tree the script lives in (../..), copied
# next to the PKGBUILD into TMP (default /tmp/pkg-eightyoneplus), the build
# directory.  OUTPUT (default /tmp) receives the package.  Run it as a normal user
# (makepkg refuses root).
set -e
cd "$(dirname "$0")"; CWD=$(pwd)
NAME=eightyoneplus
VERSION=$(sed -n 's/^project(EightyOne VERSION \([0-9.]*\).*/\1/p' ../../CMakeLists.txt)   # e.g. 1.41.000
PKGVER=$(sed -n 's/^pkgver=//p' PKGBUILD)
[ "$PKGVER" = "$VERSION" ] || { echo "PKGBUILD's pkgver is $PKGVER, CMakeLists.txt's version $VERSION: change pkgver (pkgrel=1)" >&2; exit 1; }
TMP=${TMP:-/tmp/pkg-eightyoneplus}
OUTPUT=${OUTPUT:-/tmp}
INSTALL=yes
[ "$1" = "--noinstall" ] && INSTALL=

rm -rf "$TMP"
mkdir -p "$TMP" "$OUTPUT"
# The source: the EightyOne+ source tree this script lives in
# (packages/Arch, so ../..), as it is on disk, edits included.  Left
# out: git data, build output, the packaging itself, the upstream release
# zips in the top directory and the files .gitignore keeps out.  (No
# wildcard here matches a "/", so ./*.zip is the top directory only.)
SRCTREE=$(cd "$CWD/../.." && pwd)
if [ ! -f "$SRCTREE/CMakeLists.txt" ] || [ ! -d "$SRCTREE/src" ] || [ ! -d "$SRCTREE/port" ]; then
  echo "No EightyOne+ source tree in $SRCTREE: run this script from its place in the tree (packages/Arch)" >&2
  exit 1
fi
mkdir -p "$TMP/$NAME-$VERSION"
tar cf - -C "$SRCTREE" --no-wildcards-match-slash \
  --exclude=./.git --exclude=./build --exclude=./test --exclude=./.cache \
  --exclude=./packages --exclude='./*.zip' \
  --exclude='*.o' --exclude='*.ppm' --exclude=__pycache__ \
  --exclude=divIDETest.hdf --exclude=ZXCFTest.hdf --exclude=FatTest.vhd \
  . | tar xf - -C "$TMP/$NAME-$VERSION"
cp "$CWD/PKGBUILD" "$CWD/ROMs-license.txt" "$TMP"/
cd "$TMP"

# --syncdeps: install the dependencies with pacman (sudo); --install: then
# the package itself.
PKGDEST="$OUTPUT" makepkg --force --cleanbuild --syncdeps --needed \
  ${INSTALL:+--install}
ls -l "$OUTPUT"/$NAME-$VERSION-*.pkg.tar.*
if [ -z "$INSTALL" ]; then
  echo
  echo "Install with:"
  echo "    sudo pacman -U $(ls "$OUTPUT"/$NAME-$VERSION-*.pkg.tar.* | grep -v -- -debug-)"
fi
