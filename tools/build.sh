#!/bin/bash
#
# tools/build.sh - configure and compile EightyOne on Linux or macOS.
#
# Usage: tools/build.sh [options]   (from any folder)
#
#   -c, --clean     remove the build directory first (full rebuild)
#   -x, --distclean remove everything generated (build directories, caches,
#                   unpacked example disk images, the wxWidgets, SDL3 and
#                   CMake builds in deps/ but not their downloads) and stop: leaves
#                   only what is needed to build from source
#   -d, --debug     Debug build (default: RelWithDebInfo)
#   -r, --release   Release build
#   -t, --test      run the test suite after building
#   -w, --all-warnings  every compiler warning (-Wall -Wextra, none left
#                   out), for an audit, e.g. before a release
#   -j N            parallel jobs (default: number of CPUs)
#   -h, --help      show this help
#
# Output goes to build/ in the source tree: the emulator (eightyoneplus on Linux, EightyOnePlus.app on
# macOS), eightyoneplus-headless and eo-core-tests.  On macOS the first build
# also builds wxWidgets and SDL3 into deps/ (tools/macos/build-deps.sh;
# once, ~15 minutes); on Linux they come from the distribution.

set -euo pipefail

# The script's own path, whole (usage reads it after the cd), then the
# source tree, one level up from tools/.  readlink -f: the real tree when
# the script is run through a link (older macOS has no -f: there, the
# directory as given).
SELF=$(readlink -f "$0" 2>/dev/null || echo "$0")
SELF="$(cd "$(dirname "$SELF")" && pwd)/$(basename "$SELF")"
cd "$(dirname "$SELF")/.."

MACOS=0
[ "$(uname -s)" = Darwin ] && MACOS=1

BUILD_DIR=build
BUILD_TYPE=RelWithDebInfo
JOBS=$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 2)
CLEAN=0
DISTCLEAN=0
TEST=0
ALL_WARNINGS=OFF

usage() {
        sed -n '3,23p' "$SELF" | sed 's/^# \{0,1\}//'
}

while [ $# -gt 0 ]; do
        case "$1" in
        -c|--clean)   CLEAN=1 ;;
        -x|--distclean) DISTCLEAN=1 ;;
        -d|--debug)   BUILD_TYPE=Debug ;;
        -r|--release) BUILD_TYPE=Release ;;
        -t|--test)    TEST=1 ;;
        -w|--all-warnings) ALL_WARNINGS=ON ;;
        -j)           shift; JOBS=${1:?-j needs a number} ;;
        -j*)          JOBS=${1#-j} ;;
        -h|--help)    usage; exit 0 ;;
        *)            echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
        esac
        shift
done

# Everything the build and the tools generate; files of your own that are
# not in git (release archives, test programs ...) are kept and listed.
if [ "$DISTCLEAN" = 1 ]; then
        echo "==> Removing generated files"
        removed=0
        while IFS= read -r -d '' path; do
                echo "    $path"
                rm -rf -- "$path"
                removed=1
        done < <(find . -path ./.git -prune -o \( \
                        \( -path "./$BUILD_DIR" -o -path ./build-release -o -path ./.cache -o -name __pycache__ -o \
                           -path ./deps/macos -o -path ./deps/src -o -path ./deps/build -o -path ./deps/cmake \) -prune -print0 \) -o \
                        \( -type f \( -name '*.o' -o -name '*.ppm' \) -print0 \))
        # Example disk images unpacked from <image>.tar.xz by older builds
        while IFS= read -r -d '' archive; do
                image=${archive%.tar.xz}
                if [ -f "$image" ]; then
                        echo "    $image"
                        rm -f -- "$image"
                        removed=1
                fi
        done < <(find ./src/Examples -name '*.tar.xz' -print0 2>/dev/null)
        [ "$removed" = 1 ] || echo "    (nothing to remove)"
        if command -v git >/dev/null && [ -d .git ]; then
                others=$(git status --porcelain --ignored --untracked-files=normal | sed -n 's/^\(??\|!!\) //p')
                if [ -n "$others" ]; then
                        echo "==> Kept (not in git, not generated):"
                        echo "$others" | sed 's/^/    /'
                fi
        fi
        exit 0
fi

TOOLS="make c++"
[ "$MACOS" = 1 ] || TOOLS="cmake make g++"
for tool in $TOOLS; do
        command -v "$tool" >/dev/null || { echo "Missing required tool: $tool" >&2; exit 1; }
done

if [ "$CLEAN" = 1 ]; then
        echo "==> Removing $BUILD_DIR"
        rm -rf "$BUILD_DIR"
fi

# The build directory records the tree's absolute location (CMake cache,
# makefiles): after the tree was moved or copied, start afresh.
if [ -f "$BUILD_DIR/CMakeCache.txt" ] &&
   ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$PWD" "$BUILD_DIR/CMakeCache.txt"; then
        echo "==> Source tree moved, removing the old $BUILD_DIR"
        rm -rf "$BUILD_DIR"
fi

# Reconfigure when the build type changes.
if [ -f "$BUILD_DIR/CMakeCache.txt" ] &&
   ! grep -q "^CMAKE_BUILD_TYPE:STRING=$BUILD_TYPE\$" "$BUILD_DIR/CMakeCache.txt"; then
        echo "==> Build type changed, reconfiguring"
        rm -f "$BUILD_DIR/CMakeCache.txt"
fi

# macOS: CMake is the installed one, else downloaded into deps/cmake.  Then
# wxWidgets and SDL3 (the configure step would build them too, silently).
# Linux: the distribution's.
if [ "$MACOS" = 1 ]; then
        CMAKE=$(tools/macos/get-cmake.sh)
        export CMAKE
        tools/macos/build-deps.sh -j"$JOBS"
        CTEST="$(dirname "$CMAKE")/ctest"
else
        CMAKE=cmake
        CTEST=ctest
fi

if [ "$ALL_WARNINGS" = ON ]; then
        echo "==> Configuring ($BUILD_TYPE, all warnings)"
else
        echo "==> Configuring ($BUILD_TYPE)"
fi
"$CMAKE" -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE="$BUILD_TYPE" -DEO_ALL_WARNINGS="$ALL_WARNINGS" >/dev/null

echo "==> Compiling with $JOBS jobs"
"$CMAKE" --build "$BUILD_DIR" -- -j"$JOBS"

if [ "$TEST" = 1 ]; then
        echo "==> Running tests"
        (cd "$BUILD_DIR" && "$CTEST" --output-on-failure)
fi

if [ -d "$BUILD_DIR/EightyOnePlus.app" ]; then
        echo "==> Done: open $BUILD_DIR/EightyOnePlus.app"
elif [ -x "$BUILD_DIR/eightyoneplus" ]; then
        echo "==> Done: run $BUILD_DIR/eightyoneplus"
else
        echo "==> Done: $BUILD_DIR/eightyoneplus-headless (GUI not built)"
fi
