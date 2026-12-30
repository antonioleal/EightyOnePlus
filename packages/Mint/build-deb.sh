#!/bin/sh
# Build the EightyOne+ Debian package for Linux Mint 27 "Adrien" (Ubuntu
# 26.04 "resolute" base) or later: wxWidgets 3.2 and SDL3 come from apt.
#
#   sudo apt install build-essential devscripts equivs
#   packages/Mint/build-deb.sh            # installs the build dependencies
#                                         # (sudo), then builds the .deb
#   sudo apt install /tmp/eightyoneplus_1.41.000-2~mint27_amd64.deb
#
# The source is the local source tree the script lives in (../..).
# OUTPUT (default /tmp) receives the .deb; TMP (default /tmp/deb-eightyoneplus)
# is the build directory.
set -e
cd "$(dirname "$0")"; CWD=$(pwd)
NAME=eightyoneplus
VERSION=$(sed -n 's/^project(EightyOne VERSION \([0-9.]*\).*/\1/p' ../../CMakeLists.txt)   # e.g. 1.41.000
# The changelog's first entry is the package's version: it must be this one.
CHANGELOG=$(sed -n '1s/^[^(]*(\([^-]*\)-.*/\1/p' debian/changelog)
[ "$CHANGELOG" = "$VERSION" ] || { echo "debian/changelog is at $CHANGELOG, CMakeLists.txt at $VERSION: add a changelog entry" >&2; exit 1; }
TMP=${TMP:-/tmp/deb-eightyoneplus}
OUTPUT=${OUTPUT:-/tmp}

# SDL3 from an earlier EightyOne+ package for Mint 22 (version ...~mint1)
# sorts above Mint 27's own and is kept on upgrade: say how to replace it.
for p in libsdl3-dev libsdl3-0; do
  v=$(dpkg-query -W -f='${Version}' $p 2>/dev/null || true)
  case "$v" in
    *~mint*) echo "Note: $p $v is EightyOne+'s old SDL3 package for Mint 22; Mint's own replaces it with:" >&2
             echo "    sudo apt install --allow-downgrades libsdl3-0/resolute libsdl3-dev/resolute" >&2 ;;
  esac
done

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
