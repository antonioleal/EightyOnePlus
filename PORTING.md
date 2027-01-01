# EightyOne+ – EightyOne 1.41 for Linux, macOS and Windows

Linux: Slackware64 15.0, Debian 13, Ubuntu 26.04, Linux Mint 27, Arch
Linux, Raspberry Pi OS "trixie", and most other distributions through the
AppImage.  macOS: 11 or later, Apple Silicon and Intel.  Windows: 10 or
11 on x86_64, 11 on ARM64.

Stack: **CMake + GCC, Clang or Visual Studio, wxWidgets 3.2 (GUI; GTK 3
on Linux, Cocoa on macOS, Win32 on Windows), SDL3 (sound and game
controllers)**.  On macOS and Windows, and in the AppImage, wxWidgets and
SDL3 are built by the project and linked statically (on macOS into a
universal, arm64 + x86_64, `EightyOnePlus.app`); the sections "macOS
port" and "Windows port" list what differs there, and the rest of this
document holds for all.  The emulation core and almost all of the original's
forms are compiled from the Borland C++ Builder / VCL code base against a
headless VCL (`port/compat`), and shown by a wxWidgets front end.  Every
menu item of the Windows version is available.

## Status

| Part | State |
|---|---|
| Z80 core; ZX80, ZX81, TS1000/TS1500, Lambda, R470, TK85, ZX97 Lite, Spectrum 16/48/128/+2/+3/TC/TS, Jupiter Ace | working; ZX80, ZX81, Spectrum 48 and 128 covered by the tests |
| Video: scan lines → 32-bit frame buffer (`port/core/display.cpp`, port of `AccDraw_.cpp`) | working: zoom 100-400 %, full screen (Display Settings: stretch or letterbox), border sizes, TV emulation, display annotations; each picture is painted before the next frame is made (on the Raspberry Pi a flash load, slower than real time there, otherwise showed nothing until it ended) |
| Sound (beeper, AY, SP0256, Digitalker, SpecDrum) | working: upstream `sound/SoundForm.cpp`, played through SDL3 (`port/gui/audio_sdl.cpp`), emulation paced by the sound card (a device that stops playing, as the Raspberry Pi's did while a file dialog was open, is not waited for); MIDI output not implemented |
| Keyboard (`kbstatus.cpp`), keyboard maps (F1), 128 keypad | working, fed with Windows VK codes |
| Joysticks | winmm API emulated, fed by SDL3 game controllers (`port/gui/gamepads.cpp`) or the number pad |
| Tapes: TZX deck = upstream Tape Manager (.tzx .tap .p .o .81 .p81 .80 .t81 .a83), WAV deck and WAV loader (.wav .csw), BASIC listings (.b80 .b81 .b82 .bas .txt), tape block editors | working: flash and real-time loading, flash saving, auto-load, saving the deck in every format |
| Snapshots (.z81 .ace .z80 .sna), ZIP archives | working (snapshots tested: saved and reloaded unchanged) |
| Hardware dialog (`HW_.cpp`, compiled unchanged), keyboard, sound, speed, ZX97 options; configurations | working; settings kept in `EightyOne.ini`, named configurations saved, loaded, deleted, reset |
| Drives window: +3 / +D / DISCiPLE / Opus / Beta / ZX1541 / Larken floppies, Interface 1 microdrives, IDE .hdf/.vhd images, new images (MakeHDF), ZXpand SD | working (microdrive and new .hdf covered by the tests); images also inserted by dropping them on the window or on the command line (test "dropped-files"); physical drives not supported |
| Interface 1 RS232 (serial device or TCP), TS2050, Centronics port, ZX Printer | working: output to a file, TCP or a serial device (termios, or Windows' COM ports); ZX Printer paper on screen, saved as .bmp |
| Debugger: registers, breakpoints, step/run, history, symbols, profiler and plot, memory viewer, live memory overview | working |
| Tools: BASIC lister, sound output, WAV loader, screenshots, memory blocks | working |
| Upstream forms in the GUI (`port/gui/formview.cpp`) | generic: any headless form is shown as a wx dialog built from its .dfm (scaled to the GTK or Cocoa font); input drives the upstream event handlers and the widgets follow the model; menus, grids, list views, tool bars, glyphs, canvases (GDI emulation), question boxes |
| Help: documentation, examples, release history, About, splash screen | working |
| Packages | Slackware (`packages/Slackware`, used; also built on -current), Debian 13 (`packages/Debian`), Linux Mint 27 (`packages/Mint`) and Arch Linux (`packages/Arch`): I ran first tests on each; the AppImage (`packages/AppImage`), x86_64 built on Slackware 15.0 and started on Ubuntu 22.04, Debian 13 and Fedora, ARM64 built and run on the Pi 400 |
| macOS app and disk image | `EightyOnePlus.app` (universal), `packages/macOS/make-dmg.sh`; checked on an Intel iMac (macOS 14): ZX81 typing, menus, Hardware and debugger windows, Spectrum games, sound (Automania's music), a USB joystick; built and tested on Apple Silicon by GitHub Actions (`.github/workflows/build.yml`) |
| Windows program, zips and installers | `EightyOnePlus.exe` (x64 and ARM64), `packages/Windows/make-zip.ps1` and `make-msi.ps1`; used on my Windows 11 x86_64 PC (the MSI installed for all users and for one), ARM64 tested by GitHub Actions and by ikjordan on an ARM64 PC |

Continuous integration: `.github/workflows/build.yml` runs on every push
(see the Actions tab on GitHub).  Linux: Debian 13 (x86-64 and 64-bit ARM,
the latter standing for Raspberry Pi OS "trixie"), Ubuntu 26.04 LTS and
Arch Linux containers (GitHub's Ubuntu 24.04 has no SDL3) build with `tools/build.sh -t`,
draw the ZX81 and Spectrum 48K test screens with `eightyoneplus-headless` and
compare them with the Mac's (same SHA-256), run the program for 15 seconds
under Xvfb (no crash log allowed), make the form gallery (below), and
build and install their own package (`eightyoneplus`, kept as a download
with the screens).  Linux Mint 27, in Linux Mint's own image
(`linuxmintd/mint27-amd64`): `packages/Mint/build-deb.sh` builds
EightyOne+'s package, it is installed, the tests run and the installed
program starts.  macOS: the same on GitHub's Apple Silicon Macs (macOS
15 and 26), plus a check that the program is universal, and the disk
image.  Windows (x64 and ARM64): the build, the tests, the test screens,
the portable zip, whose program is started and makes the form gallery,
and the MSI, installed for all users and for one, started and
uninstalled.  The AppImage: built in `aclemons/slackware:15.0-full` and
started on bare Ubuntu 22.04, Debian 13 and Fedora.

Tests: `ctest` in the build directory runs `eo-core-tests` (one test per
feature, 41: Z80 core, machines booting, tapes and listings,
snapshots, hardware and sound settings, the AY's volumes, inverse video, Interface 1, ZX Printer, ports,
game controllers, debugger, memory viewer, menus, question boxes ...)
and `eo-gamepad-tests` (SDL3 virtual gamepads).

## macOS port

The Linux code built on macOS almost as it was: the emulation core needed four
small fixes, the front end a handful of `__APPLE__` / `__WXOSX__` branches,
and the build and packaging were redone for an app bundle.

### Case-insensitive file names

Upstream includes `<Windows.h>`, while the port's header is
`port/compat/windows.h`.  Linux needs an alias for that spelling, but
macOS's default (case-insensitive) file system cannot hold two names that
differ only in case: a clone keeps whichever was written last (the alias,
which then included itself).  So the alias lives apart, in
`port/compat/case-aliases/`, which CMakeLists.txt adds to the include path
only when not building for Apple or Windows (they find the real header by
either spelling).  No two files in the tree may have names that differ only in
case (`git ls-files | sort -f | uniq -di` lists none).

### The emulation core

- `src/libdsk/config.h` chose its Linux configuration on `__linux__` only;
  any other system got its Windows one (`<windows.h>`, `winioctl.h`).
  Now `__linux__ || __APPLE__`.
- `src/SP0256/types.h` defined the `<stdint.h>` types itself for C
  (`uint64_t` as `unsigned long`), which matches glibc but clashes with
  macOS (`unsigned long long`).  C and macOS now include `<stdint.h>`.
- `port/compat/comms.cpp`: `<linux/serial.h>` and the line error counters
  (`TIOCGICOUNT`) only where they exist, so on macOS the RS232 frame,
  overrun, parity and break events are not reported (data and modem
  lines work); sockets are made non-blocking with `fcntl` (no
  `SOCK_NONBLOCK`) and ignore `SIGPIPE` with `SO_NOSIGPIPE` (no
  `MSG_NOSIGNAL`).  Serial ports are listed from `/dev/cu.*` (the
  call-out devices, which do not wait for a carrier), without
  `cu.Bluetooth-Incoming-Port` and `cu.debug-console`.
- `port/tests/core_tests.cpp`: `bind()` resolved to `std::bind` with
  libc++; now `::bind`.
- The About box credit says "for macOS" on a Mac (`AddPortCredit`).

### Host calls

- The program's own path: `GetModuleFileName` (`win32_compat.c`) uses
  `_NSGetExecutablePath` (resolved with `realpath`) instead of
  `/proc/self/exe`.  `eo::ProgramPath()` (emulator.h) wraps it for
  `FromProgramDir` and for the restart after "Reset to Default Settings"
  (`app.cpp`), which read `/proc/self/exe` themselves before.
- `ShellExecute` (documents, folders, web links) runs `/usr/bin/open`
  instead of `xdg-open`.
- Settings: `~/Library/Application Support/EightyOnePlus/` instead of
  `~/.config/EightyOnePlus/` (`$XDG_CONFIG_HOME` is still honoured when set).
  The headless runner keeps `~/.config/eightyoneplus-headless`.
- Crash reports (`crashhandler.cpp`): there is no `/proc/self/maps`, so
  `crash.log` gives the program's load address instead; addresses turn
  into source lines with
  `atos -o EightyOnePlus.app/Contents/MacOS/EightyOnePlus -l LOADADDRESS ADDRESS`.

### The front end on Cocoa

- **Keys** (`keymap.cpp`): wxOSX reports macOS virtual key codes
  (`kVK_...`) as raw codes, not X11 keysyms, and calls the Command key
  `WXK_CONTROL` and the Control key `WXK_RAW_CONTROL`.  Control is the
  emulator's Ctrl (left/right told apart), Option its Alt, and Command is
  never passed to the emulated machine: `DisplayPanel::OnKey` leaves
  presses with Command to the menus.  Forms see Control as `ssCtrl`
  (`RawControlDown`, the same as `ControlDown` elsewhere).  Menu shortcuts
  written Ctrl+... are Command+... on a Mac (wx does this).  F1-F12 may
  need the fn key on Mac keyboards.
- **Menus** (`menubar.cpp`): File > Exit (`Exit1`) and Help > About
  EightyOne (`AboutEightyOne1`) get `wxID_EXIT` / `wxID_ABOUT`, so macOS
  shows them as Quit (Command-Q) and About in the application menu.
- **Files from the Finder** (`app.cpp`): `MacOpenFiles` loads files opened
  with EightyOne or dropped on its Dock icon (kept until the main window
  exists if they come during start-up).
- **Form controls** (`formview.cpp`, `CompactStyle`): Cocoa's small
  control variant (`wxWINDOW_VARIANT_SMALL`, the form's font kept) stands
  in for the GTK CSS that makes text boxes and buttons as compact as the
  Windows ones.  Radio buttons each get `wxRB_GROUP` (wxOSX ignores
  `wxRB_SINGLE` and joins a button to the previous one's group, so a
  group box's buttons turned each other off); the model groups them.
- **Pictures and icons**: all are the project's own PNGs
  (`port/resources/`), the same on Linux and macOS; none come from the
  desktop's icon theme.

### wxWidgets and SDL3

`tools/macos/build-deps.sh` downloads the release archives of
**wxWidgets 3.2.12** and **SDL3 3.4.22** (the SlackBuilds.org versions),
checks their SHA-256 (the digests GitHub publishes for the release
assets), and builds both with CMake as static universal libraries
(`CMAKE_OSX_ARCHITECTURES=arm64;x86_64`, deployment target 11.0) into
`deps/macos`.  wxWidgets uses the system zlib (shared with the core) and
its own copies of libpng, libjpeg, libtiff, expat and PCRE2; WebView, STC,
media, OpenGL, AUI, ribbon, property grid, rich text and XRC are left out.
`deps/macos/.stamp` records versions and architectures: the script does
nothing when they match, and rebuilds when a version changes.
`deps/downloads` keeps the archives (put them there to build offline);
`tools/build.sh -x` removes the rest of `deps/`.

CMake runs the script at configure time when the GUI is built, then finds
wxWidgets through `deps/macos/bin/wx-config --static=yes` and SDL3 through
its CMake package.  `tools/build.sh` runs it first, so its progress shows (about
15 minutes on an Intel iMac, once).  The program links only to system
libraries and frameworks (`otool -L`).

### The app bundle

On macOS the `eightyoneplus` target is `EightyOnePlus.app` (`MACOSX_BUNDLE`,
`OUTPUT_NAME EightyOne`):

- `Info.plist` from `port/resources/macos/Info.plist.in`: bundle id
  `io.github.antonioleal.EightyOnePlus` (`EO_BUNDLE_ID`; a cache variable,
  so a build directory made before keeps the old id: `tools/build.sh -c`),
  name "EightyOne+", version from
  `project()`, minimum macOS, Retina capable, and document types for the
  tape, snapshot and listing extensions with `LSHandlerRank` Alternate (it
  offers to open them, never becomes their default application, e.g. for
  .zip, .wav or .txt).
- `EightyOne.icns`, made at build time with `sips` and `iconutil`, in all
  sizes up to 1024 pixels, from `port/resources/zx81.png`, the same icon
  as on Linux and Windows (scaled up above its 128 pixels).
- The data (`ROMs/`, `ROM Cartridges/`, `Documentation/`, `Examples/`,
  `NV_Memory/`, `ZXpand_SD_Card/`, `Release history.txt`) is kept up to
  date in `Contents/Resources` by the `eightyoneplus-data` target at every
  build (`rsync --delete` per folder, without unpacked example disk
  images), and `EO_DEFAULT_DATADIR` is `../Resources/` (relative to
  `Contents/MacOS`).  The app is self-contained and can be moved anywhere.
- `cmake --install` puts the app in `<prefix>/Applications`; the Linux
  install rules (desktop entry, `/usr/share/eightyoneplus`) are skipped.

`-DCMAKE_OSX_ARCHITECTURES=arm64` (or `x86_64`) builds for one kind of Mac;
`deps/` must then be built for it too (edit `ARCHS` in `build-deps.sh`).
The headless runner and the tests are universal too, and run from the
source tree as on Linux.

### Disk image

`packages/macOS/make-dmg.sh` is the macOS counterpart of the Linux packages: it builds a
Release app in `build-release/`, runs the tests, checks that the program
is universal (`lipo -verify_arch`), adds `LICENSES.txt` and the GPL to the
app, signs it, and makes `EightyOnePlus-1.41.000.dmg` (the app, a link to
/Applications and the licences).  Signing is ad hoc by default, so
Gatekeeper asks on the first launch (right-click > Open); with
`CODESIGN_IDENTITY` (a Developer ID) it signs with the hardened runtime,
and with `NOTARY_PROFILE` also notarises and staples the disk image.

### Building on macOS

```sh
tools/build.sh -t          # wxWidgets/SDL3 if needed, configure, compile, run the tests
open build/EightyOnePlus.app   # the emulator
open -a EightyOne FILE     # with a tape, program, listing or snapshot
```

Requirements: Xcode or its command line tools (`xcode-select --install`:
Clang, make, git, Python 3, the macOS SDK with zlib; Python generates the
form code at build time).  Nothing else: the scripts set up the rest in
`deps/`.  `tools/macos/get-cmake.sh` prints the cmake to use: the installed
one if it is 3.16 or later, else Kitware's universal CMake 4.4.5 (pinned
and SHA-256-checked like the libraries; a patch release over a month old
when pinned), downloaded once into `deps/cmake`.  `tools/build.sh`,
`build-deps.sh` and `make-dmg.sh` use it (as `$CMAKE`; CMakeLists.txt
passes its own `CMAKE_COMMAND` to `build-deps.sh`).  wxWidgets and SDL3
come from `tools/macos/build-deps.sh` (above).  `-DEO_BUILD_GUI=OFF` builds
without the GUI (and without wx/SDL3, so without building `deps/`).
`tools/build.sh` tells the systems apart with `uname -s` (Darwin: get-cmake.sh and
build-deps.sh first), counts CPUs with `sysctl` where there is no `nproc`,
and falls back to the path as given where `readlink -f` is missing (before
macOS 12.3).

At run time the app finds its ROMs in its own `Contents/Resources`, or in
`$EIGHTYONE_DATADIR`, and keeps its settings and its copies of the user's
folders in `~/Library/Application Support/EightyOnePlus/` (`$XDG_CONFIG_HOME`
if set).  A debugger is run as `lldb` from `build/`.

## Names

The project is **EightyOne+** (GitHub: `antonioleal/EightyOnePlus`).  The
name shows in
the window title ("EightyOne+ - ZX81"), the desktop entry, the macOS app's
menu (`CFBundleName`), the About box (its title, "EightyOne+", set in
`About_.cpp`: this port is the original program plus improvements of its
own; and "© 2026-2027 Antonio Leal (EightyOne+ for Linux)", "for macOS" or
"for Windows") and the disk image.  Where a `+` is not
allowed or awkward it is written `EightyOnePlus` / `eightyoneplus`
(packages, bundle id, file names).

**Version.**  EightyOne+'s version is EightyOne's followed by a counter of
its own in three digits: 1.41.000 is EightyOne 1.41, EightyOne+'s first.
A release of EightyOne+ raises the counter (1.41.001, ...); a new
EightyOne release brought in starts it again at 000.  The one source is
`project(EightyOne VERSION 1.41.000)` in CMakeLists.txt: the About box
("Version 1.41.000"), the Windows resources (1,41,0,0; the counter as a
number), the macOS Info.plist, the MSI (1.41.0: an MSI counts three
numbers), and the names of the dmg, the zips, the MSIs, the AppImage and
the Debian, Mint and Arch packages follow it.  Raising it also takes a new
entry in `packages/Debian/debian/changelog` and
`packages/Mint/debian/changelog` (`1.41.001-1`, `1.41.001-1~mint27`),
`pkgver` in `packages/Arch/PKGBUILD` (with `pkgrel=1`), and `VERSION` in
Slackware's `EightyOnePlus.info` and `EightyOnePlus.SlackBuild`; the
Debian, Mint and Arch scripts stop when theirs differs from CMakeLists.txt.
dpkg and pacman see 1.41.000 as later than the earlier 1.41-2 packages.

The programs carry the new name too: the command `eightyoneplus` (and
`eightyoneplus-headless`), `EightyOnePlus.exe`, `EightyOnePlus.app`, the
settings folder (`~/.config/EightyOnePlus`, `~/Library/Application
Support/EightyOnePlus`, `%APPDATA%\EightyOnePlus`), the data directory
`/usr/share/eightyoneplus` and the desktop entry `eightyoneplus.desktop`.
What keeps upstream's name: `EightyOne.ini`, the settings file inside that
folder, and the `EO_LINUX_PORT` guards in `src/` (on macOS too).

## Building

```sh
tools/build.sh -t        # configure, compile and run the tests (-c clean, -d debug, -h help)
build/eightyoneplus [FILE]   # the emulator; FILE = tape, program, listing or snapshot

# or by hand:
cmake -S . -B build
make -C build -j$(nproc)
(cd build && ctest --output-on-failure)
build/eightyoneplus-headless --machine zx81 --frames 250 --type "p2+2|" --ppm out.ppm
build/eightyoneplus-headless --load game.p --frames 600 --ppm out.ppm   # auto-loads
```

Requirements on Slackware 15.0: gcc, cmake, zlib, python3 (all stock; Python
generates the form code at build time) and wxWidgets 3.2 (SBo `wxWidgets`;
wx-config is pinned to 3.2 if wxGTK3 3.0 is installed too) and SDL3 (SBo `SDL3`,
sound only). `-DEO_BUILD_GUI=OFF` builds without the GUI (and without wx/SDL3).

At run time the emulator finds its ROMs in `EO_DATADIR` or
`$EIGHTYONE_DATADIR`, and keeps its settings in
`~/.config/EightyOnePlus/EightyOne.ini` (`$XDG_CONFIG_HOME`).
`EO_DATADIR` (CMake cache variable) points to the directory containing `ROMs/`.
It defaults to the tree's `src/`, compiled in *relative to the programs*
(`build/` -> `../src/`, resolved at run time from `/proc/self/exe`); an
install sets an absolute path, e.g. `-DEO_DATADIR=/usr/share/eightyoneplus`,
or one relative to the install prefix (`share/eightyoneplus`, the
AppImage's), compiled in relative to the program.

The tree is relocatable: it can be moved or copied anywhere, with or without
`build/`.  Already-built programs keep working (their data directory is
relative), and `tools/build.sh` notices that `build/` belongs to another location
(its CMake cache) and starts it afresh.  Nothing records the tree's absolute
path: generated form code includes headers relatively, and
`-ffile-prefix-map` (plus DWARF 4, as GCC 11's DWARF 5 line tables store the
build directory anyway) keeps it out of the programs' debug information,
where sources appear relative to `build/` (`../src/...`, generated forms
`./forms/...`): run gdb from `build/`.

`tools/build.sh -x` (`--distclean`) removes everything generated (the build
directory, editor and Python caches, stray `.o`/`.ppm` files) and stops,
leaving only what is needed to build from source; untracked files of your
own (release archives, `test/`) are kept and listed.

If the emulator crashes it writes `~/.config/EightyOnePlus/crash.log` (signal,
faulting address, backtrace, code mappings; `port/gui/crashhandler.cpp`) and
says so on stderr.  Addresses in the program itself turn into source lines
with `addr2line -f -C -e eightyoneplus ADDRESS` run in `build/`.

## Layout

```
src/                 upstream sources (LF line endings, includes fixed, minimal patches)
port/compat/         VCL/Win32 stand-ins: vcl4.h (AnsiString, TIniFile, SysUtils),
                     vcl_model.h (headless VCL controls with VCL property semantics),
                     windows.h, io.h, dir.h, direct.h, mmsystem.h, winioctl.h
port/facade/         replacements for form headers (main_.h, TZXMan.h, Speed_.h ...)
port/forms/          forms.cpp      creates all forms in upstream order; facade
                                    methods ported from upstream; peripheral stubs
port/core/           emulator.cpp   start-up, machine selection, RunFrame, tape API
                     tape.cpp       TZX and WAV decks, auto-load (from TZXMan/wavload_/main_)
                     display.cpp    scanline renderer + TV palette
port/host/           IHost interface (messages, frames, audio), DirectSound and
                     ZXpand-directory replacements
port/gui/            wxWidgets front end: app.cpp, mainframe.cpp (menus, timing,
                     IHost), displaypanel.cpp, keymap.cpp (wx keys -> VK codes),
                     audio_sdl.cpp (SDL3 audio stream), formview.cpp (wx dialogs
                     for upstream forms)
port/headless/       command-line runner
port/tests/          CTest regression tests
tools/build.sh               configure, compile, test (Linux, macOS); tools\build.ps1 on Windows
tools/release.sh             tags v<version>: CI makes a draft GitHub Release (packages/release-notes.md)
tools/fix-includes.py        include rewriter (case + '\' → '/')
tools/dfm2cpp.py             .dfm (text or binary) → C++ that creates a form's controls
tools/keyboards/             keyboard scans and photos, kbtrace.py and the other scripts → port/resources/keyboards/*.png
tools/macos/build-deps.sh    downloads and builds wxWidgets and SDL3 into deps/ (macOS)
tools/linux/build-deps.sh    the same, static for GTK 3, for the AppImage (deps/linux-ARCH)
tools/macos/get-cmake.sh     the installed cmake, or downloads CMake into deps/ (macOS)
tools/windows/               get-toolchain.ps1 (Visual Studio, Python, Git), build-deps.ps1 (zlib, wxWidgets, SDL3), vsenv.ps1
port/compat/case-aliases/    Windows.h: the other spelling, Linux only
port/resources/macos/        Info.plist.in
packages/Slackware/, Debian/, Mint/, Arch/   the Linux packages (see "Installing and the Slackware package")
packages/macOS/              make-dmg.sh (disk image), LICENSES.txt, README
packages/AppImage/           make-appimage.sh (AppImage), README
packages/Windows/            make-zip.ps1 (portable zip), make-msi.ps1 + EightyOnePlus.wxs + installer-*.png (MSI), test-msi.ps1, README
deps/                        wxWidgets and SDL3 on macOS, Windows and for the AppImage, WiX (generated, not in git)
build/forms/                 generated form code and build copies of HW_.cpp, kb_.cpp
build/EightyOnePlus.app      the emulator on macOS (build/eightyoneplus on Linux, build-x64\EightyOnePlus.exe on Windows)
```

## How the port works

1. **Include paths.** `tools/fix-includes.py` rewrote 82 files so that every
   `#include "x\Y.h"` matches the real file name on a case-sensitive file system,
   using the Borland `INCLUDEPATH` search order. The CMake include order puts
   `port/facade` and `port/compat` first.

2. **VCL without VCL.** The core uses only a small part of the VCL. `AnsiString`
   (1-based, writable `c_str()`), `TIniFile`, `StringReplace` and the SysUtils
   helpers are re-implemented in `port/compat`.

3. **Forms as data.** Upstream keeps configuration *inside* VCL controls, and
   the core reads them directly (`HW->RomBox->Text`, `Form1->Sound1->Checked`,
   `TZX->PlayBtn->Down`). The facade headers declare the same objects, built
   from plain-data controls (`vcl_model.h`), so the core compiles unchanged.
   The wx GUI will bind real widgets to these models.

4. **Upstream forms compiled unchanged.** `vcl_model.h` reproduces the VCL
   behaviour the form code relies on: setting `ItemIndex` updates `Text`,
   `Text` selects the matching item, changing a checkbox's `Checked` fires
   `OnClick`, `Text` is a `TControl` property (so `((TEdit*)combo)->Text`
   works), combo-box items read out of range return `''` like Win32. At
   build time `tools/dfm2cpp.py` turns each form's `.dfm` into code that
   creates its controls with their initial state and binds their events,
   called where the VCL would stream the `.dfm` (one guarded line in each
   constructor). `HW_.cpp` and `kb_.cpp` are compiled this way; CMake
   compiles copies from the build tree so their includes of other forms
   resolve to the facades.

5. **Win32 at the edges.** Keyboard state (`GetKeyState`), the winmm joystick
   API, Win32 file handles (IDE images), `LoadLibrary` (always "not found", so
   the built-in FDC emulation is used) and `_fullpath` are implemented on POSIX
   in `port/compat/win32_compat.c`.

6. **64-bit fixes.** `DWORD` is `uint32_t` (it was `unsigned long`, which is 64-bit
   on x86_64). `rzx_u32` is `uint32_t`. The ZXpand file descriptor ↔ pointer
   casts go through `intptr_t`.

7. **Paths.** Folder constants use `/` under `EO_LINUX_PORT`. The path-splitting
   helpers accept both separators (`IS_PATHSEP`), so old INI files and snapshots
   still work.

## Changes to upstream files (besides `#include` lines)

All changes are guarded by `EO_LINUX_PORT` or are harmless on Windows:
`configuration.h` (32-bit `DWORD`, path separators), `zx81config.cpp` (folder
constants, `PrependFolder`), `Utils.cpp` (path splitting), `libdsk/config.h`
and `lib765/config.h` (Linux configuration), `rzx/rzx.h`, `zxpand/ff.cpp`
(64-bit; SD card names matched ignoring case, see below), `Utils.cpp` (`EnumeratePorts`: Linux serial ports),
`memoryWindow.h` (`__property BaseAddress`),
`Parallel.cpp`/`SerialPort.cpp` (fixes above),
`Interface1.cpp`/`MakeHDF.cpp` (fixes above), `tzx/tzxevent.cpp` (stop at the end of the tape when the
selected block is past the last one, instead of running off the block table),
`sound/SoundForm.cpp`, `tzx/TZXMan.cpp`, `BasicLoader/BasicLoaderOptions_.cpp`
(one guarded line creating the controls), `floppy.c`,
`wavtape/WavCInterface.cpp` (facade include), `BasicLoader/IBasicLoader.cpp`
(C++11 stream test), `sound/sound.cpp` (double `delete` on
re-initialisation), `tzx/tzxsave.cpp` (saving a `.p` from a deck without a
program read past the block table), `HW_.cpp` (computed the RAM size with the
*previous* machine's base RAM when switching machine type; `vector` iterators
used as pointers; the ZXpand "SD Card..." button turned the path's '/'
into '\', and had no SD card root before the ZXpand was applied: it now
opens the user's `ZXpand_SD_Card` folder; the ZXpand "i" opened a
`ZXpand readme.txt` that is not in the release: it now opens the ZXpand
manual), `HW_.cpp`/`kb_.cpp`/`About_.cpp`/`Artifacts_.cpp`/`Speed_.cpp`/`zx97Config.cpp`/
`tzx/tzxEdit*.cpp`/`Interface1.cpp`/`Plus3Drives.cpp`/`MakeHDF.cpp`/
`zxprinter/zxprinter.cpp`/`memoryWindow.cpp`/`SoundOP.cpp`/`SplashScreen.cpp`/BasicLister forms (one guarded line creating the controls; `About_.cpp` also guards its Win32
version-resource code and names the program EightyOne+), the Z80 core including `configuration.h` instead of a stray
`config.h`, and fixes for compiler warnings that are real bugs:
`BasicLister/IBasicLister.cpp` (a line's length read with two `++` in one
expression: the byte order was up to the compiler), `Keypad/keypad.cpp`
(returned an uninitialised value when Right Ctrl was not held),
`BasicLoader/IBasicLoader.h` (virtual destructor: loaders are deleted through
the base class), `zxpand/zxpandcom.cpp` (`%ld` with a 32-bit `DWORD` on
64-bit Linux), `zx81/zx81.cpp`, `Spectrum/spec48.cpp` and
`lib765/765fdc.c` (`x = (++x) & n` and a double assignment, rewritten with
the same meaning), `1772/1770disk.c` (`return NULL` from an `int` function).

The remaining warnings are harmless and left in upstream's code:
`-Wmaybe-uninitialized` (switches covering every case), `-Wconversion-null`
(`NULL` passed as the integer 0), `-Wstringop-truncation` (4-byte WAV chunk
IDs and a zero-filled RZX name, deliberately unterminated),
`-Wint-in-bool-context` (`scale * single_step ? 1 : 500` in spec48.cpp:
`scale` is 1 or 2, so it means what it says) and `-Wtrigraphs` (a `???=` in a
ZX80 token table, meant literally).

The git history keeps these layers apart: the first commit is the pristine
import, the second the mechanical include rewrite, and later commits the port.
`git diff <import-commit> -- src` shows every upstream change.

## Help: documentation and examples

Help > Interface Manuals/Technical Details and the two Interface
Utilities/Examples submenus are built at start-up from the data directory's
`Documentation/` and `Examples/` folders, as upstream does
(`TForm1::BuildDocumentationMenu` etc., ported in forms.cpp; items open with
`xdg-open`: a document's `.txt`/`.pdf`, the URL in a `.web` file, the file
a `.ref` points to, or an example's folder).  The source release has neither
folder: `src/Documentation/` (2.2 MB of text) and `src/Release history.txt`
and `src/Examples/` (134 programs, tapes and disk images: 275 MB on disk,
mostly empty disk-image space, ~5 MB compressed) come from the Windows 1.41
binary release, `EightyOne V1.41.zip`, whose file names are in the DOS code
page (`unzip -O CP437` gives `µSpeech`/`µSource`).

## Screenshots and memory blocks

File > Save Screenshot is main_.cpp's handler: a 24-bit `.bmp` of the
visible picture (`SaveScreenShot` in `port/core/display.cpp`, as
AccDraw_.cpp wrote it) or, on the Spectrum, the 6912-byte `.scr`.  File >
Load/Save Memory Block is upstream's `MemSave_.cpp`, compiled unchanged
(addresses and sizes in decimal or `$hex`).  The main form's
Left/Top/Width/Height follow the main window (`eo::SetMainWindowGeometry`)
for dialogs that place themselves relative to it.

## Keyboard map and display settings

Help > Keyboard Map (F1) is upstream's `Keyboard_.cpp` with its companions
`KeyboardFunctions_.cpp` (the ZX80's integral functions) and `Keypad_.cpp`
(the Spectrum 128 keypad), compiled unchanged; the pictures come from the
.dfm (7 MB of bitmaps).  For them the headless VCL gained timers
(`TTimer`, fired from the GUI's clock through `eo::ServiceTimers`), forms
hidden until shown (as in the VCL) with the GUI showing or hiding a form's
window when its code sets `Visible`, form positions kept in step with the
windows (so the companions stay beside the keyboard: a position is
converted to pixels and back with rounding, so it reads back as set;
truncated, the keyboard and its companion crept a pixel at a time, moving
on their own; and on a Wayland desktop the program asks GTK for X11 first,
through XWayland, since Wayland lets no program know or set where its
windows are: on Raspberry Pi OS neither window followed the other),
`AutoSize` forms,
the form's colour, double-click on pictures (double size) and key events
for forms that handle them (typing into the keyboard map reaches the
machine).

The keyboard pictures are upstream's only artwork (505x223 pixel art, 3
to 13 flat colours, letters 7 pixels high; the KBPics folder of the
source release holds the same bitmaps), shown at the toolkit's font
scale and twice that when large.  Smooth scaling blurred them, so
FormView enlarges a stretched .dfm picture with Scale2x (EPX: each pixel
doubled, corners rounded where neighbours meet diagonally) until it is
at least 1.5 times its size, then averages it down: sharp edges and
smooth letters at any scale.  The port's PNG pictures are scaled
smoothly.

Every keyboard picture is now one of the port's PNGs, about 2000 pixels
wide, in `port/resources/keyboards` (a copy of each in
`tools/keyboards/png`, to edit by hand).  Upstream's bitmaps are enlarged
four times with that Scale2x by `tools/bmp2png.py`; others are
traced from scans or are photos.  `tools/keyboards/kbtrace.py NAME`
traces `tools/keyboards/scans/NAME.png` with potrace into an SVG (a
temporary file), drawn as the PNG with rsvg-convert: clean keys where the scan's are, every
legend as printed (no font), the ZX81 graphics blocks as upstream's exact
patterns, upstream's colours, and black margins giving it the 505x223
shape it is stretched to (see `tools/keyboards/README`).  The ZX81 scan
is of a later membrane (DELETE, ENTER): those two legends are replaced
by RUBOUT and NEW LINE set from letters printed elsewhere on the scan.
The same scan makes the ZX81 with ZXpand's picture (`zx81zxpandkb`),
whose S, G and Z carry the ZXpand's legends (ZXPAND, CONFIG, CAT/COPY),
and the TS1000's (`ts1000kb`, `ts1000zxpandkb`): the TS1000 has the
scanned membrane's DELETE and ENTER.  The ZX97 Lite's (`zx97kb`) is the
ZX81's with the words under its number keys (DIR, HLOAD, HSAVE, F4 ... F0)
set from the scan's letters, the number row moved up to make room.
The TS1500 (`ts1500kb`) is a picture I made by hand: its keycaps on the
brushed plate, in the proportions of the 505x223 box, so nothing is
squeezed; its silver squares and keycaps made even (the photo's light fell
off to the left: the right-hand squares' silver and the right-hand keys'
grey used for all), then retouched by hand.  The TS1500 with ZXpand (`ts1500zxpandkb`) is the same picture
with the ZXpand's legends, as upstream's ZXpand picture has them, added
by `tools/keyboards/ts1500zxpand.py`: ZXPAND over LPRINT and CONFIG over
LLIST (stacked, smaller), CAT/COPY above Z, in Liberation Sans (the
picture's Arial).  The R470 (`r470kb`) is also a picture I made by hand:
its six grey graphics blocks (8, I, A, S, D, F) drawn chequered as the
ZX81's, and the case extended above and below to the box's proportions.
The TS2068 (`ts2068kb`, also shown for the TC2068) is a picture I made by
hand too: levelled (it was turned about 0.2 degrees), with the symbols
the machine prints (! @ <= ; : , and \ under D) where it differed, and
the case extended above and below with the plate's own grey.  With the
TimeWord word processor cartridge, the TC2068 shows TimeWord's overlay
card (`tc2068kbTimeWord`): the black V1.2 card, made from that picture
(its keys, and the card's words as photos of the real card show them);
the black, silver and gold cards are kept as masters in
`tools/keyboards/png` (`tc2068kbTimeWord_black.png` and so on), and
`tc2068kbTimeWord.png` there is a copy of the one installed.
The Jupiter Ace (`acekb`) is
its photo used as it is, turned 0.55 degrees so the rows of keys are
level, as a PNG (`style="photo"`).  The ZX
Spectrum 48K (`spec48kb`) is a photo used as it is: cropped and corrected
by hand (Q <=, E >=, K, the graphics blocks), with margins added, as a
PNG (`style="photo"`);
the Nordic 48K's (`spec48kbNordic`) is that photo with the Nordic ROM's
letters added (tools/keyboards/nordic.py), and the 16K's (`spec16kb`) is
that photo with light grey keys (tools/keyboards/spec16.py), the only way
upstream's 16K picture differs from its 48K one.  The TC2048
(`tc2048kb`) is its keyboard cut from a photo of the whole computer, the
photo's slight turn and perspective corrected, retouched by hand, and
the photo's reflections taken off so the black is even.  The ZX80's
(`zx80kb`) is a photo of a ZX80 4K overlay card on a table, its
perspective corrected (the card's real proportions worked out from its
corners), the reflection taken off, the keys sharpened, the black made
even and extended to the box's proportions, then retouched by hand; its
keys are then redrawn by `tools/keyboards/zx80keys.py` as clean rounded
rectangles in one even blue, with the print laid back on top.  The
ZX80 with ZXpand (`zx80zxpandkb`) is the same picture with the ZXpand's
DELETE above P, CONFIG above L and CAT above Z, added by
`tools/keyboards/zx80zxpand.py` from letters of the card's own words.
The TK85's (`tk85kb`) is rebuilt by `tools/keyboards/tk85keys.py` from
a photo of the real keyboard: each key a clean rounded rectangle where it
is in the photo, the print from the photo's own letters enlarged twice
and sharpened, one colour per letter, and the ZX81 graphics on the keys
drawn exactly.  The Lambda 8300's (`lambdakb`) is a photo of the real
computer made into the map by `tools/keyboards/lambda8300.py`: its slight
turn and keystone corrected, cut with the cream case around the keyboard,
the dust removed.  The Spectrum 128's (`spec128kb`) and the Spanish
128's (`spec128kbSpanish`) are likewise photos of the real computers,
straightened, cut and made darker by `tools/keyboards/spec128.py`; the
Arabic 128's (`spec128kbArabic`) is the English one with the red Arabic
letters drawn on it in a font, where the real stickers have them (the
stickers in the photos too worn to cut out).  The Spectrum +2's
(`specPlus2kb`) is a photo of the real computer cut the same way, with
more of the case around the keys, then retouched by hand; the Spanish
+2's (`specPlus2kbSpanish`) likewise, from a photo of the real Spanish
computer, both evened out left to right; the Arabic +2's
(`specPlus2kbArabic`) is the English +2 with the cream Arabic legends
drawn on it in a font, where a photo of the real computer has them.  The
Spectrum +3's (`specPlus3kb`, the +2A's too) is likewise a photo of the
real computer, with the +2's border and tint, and the Spanish +3's
(`specPlus3kbSpanish`) likewise; the Arabic +3's (`specPlus3kbArabic`) is
the English +3 with the Arabic legends drawn on it in yellow, as the real
computer's stickers have them.  The Spanish 128's keypad (`KeypadSpanish`)
is a photo of the real keypad, straightened, levelled and cut to
upstream's 600x892 by `tools/keyboards/keypad.py`, then evened, retouched
and darkened like the 128's by hand, its orange arrows copies of its
white ones, then given its 128's key shape, finish and grey, with the case
above and below its keys (`keypad.py finish`); the UK keypad's (`KeypadUk`) is the same with
the UK words, made of the keypad's own letters (`keypad.py KeypadUk`).
CMake embeds
every PNG of that folder and generates a table of them
(`port_pictures.cpp`); `UsePortPictures` (port/forms/forms.cpp)
gives each keyboard, keypad and ZX80 functions picture of that name the
PNG instead of its bitmap, which FormView scales smoothly.  The .dfm is
unchanged.  Test: all 31 pictures are PNGs, and the Ace's is the one
shown for the Ace.

The other pictures the port shows are PNGs the same way:
`port/resources/pictures/FORM.NAME.png` (copies in `tools/pictures`)
replaces the picture or button glyph NAME of form FORM: the hardware
dialog's machine buttons, the tape manager's and wave loader's buttons
(new drawings, `tools/pictures/tape_icons.py`: upstream's glyphs redrawn
clean, same subjects and sizes), the TV Emulation (Artifacts)
dialog's icons and the splash screen.  Those six icons are new drawings
(`tools/pictures/tv_icons.py`: brightness, contrast, colour, noise,
ghosting and scan lines on a small TV's screen), shown at upstream's 28
pixels (no longer at half size as the old ones were).  `tools/bmp2png.py` makes them from the
.dfm, four times enlarged with Scale2x, the glyphs' transparent colour
(the bottom-left pixel's, as in Delphi) made an alpha channel.  The
table is the same (`portPictures`); `UsePortPictures` is called for every
form as it is created (`CreateForm`).  A picture that is not stretched is
shown at its bitmap's size: `TBitmap::DataScale` is the PNG's width over
the bitmap's (4), and FormView scales the PNG down to that size times
the font scale, sharper than the bitmap enlarged.  Not converted: the
About box's picture and the ZXpand "i" (the port's own `zx81.png` and
`info.png`), and what the port never loads (image lists, form icons, a
button's down or disabled glyph); `src/ROMs/*.bmp` are character sets
(data) and stay.

Options > Display Settings (F5) is upstream's `Fullscreen.cpp`: the
resolution list shows the current screen (`EnumDisplaySettings`; the
port does not switch modes) and Stretch / Letterbox / White Letterbox
decide how the picture fills the screen in full screen (Esc).  The
Windows renderer choice is hidden.

PC keys on the ZX80 (upstream's table in `kbstatus.cpp`): PC Shift is the
ZX80 SHIFT, PC symbol keys type the same ZX80 symbol (`;` = SHIFT+X, `[`
= `(`, Backspace = RUBOUT, Ctrl = EDIT, ...).  Upstream sent SHIFT+K
(`+`) for the PC `-` key; a guarded line sends SHIFT+J (`-`), as the
numeric pad's `-` already did.  Test: the key matrix after PC `-`.

## WAV loader

`wavtape/wavload_.cpp` (Tools > Wav Loader, Ctrl+F10) is upstream's,
compiled unchanged; it replaced the port's rewrite of the deck.  Its window
draws the waveform on the form, so the headless VCL has a form canvas
(`TCanvas`: pen, brush, `MoveTo`/`LineTo`/`FillRect`/`Clear` into a buffer
of `TColor`s) which FormView paints as the dialog's background, together
with the form's bevels.  As on Windows, showing or resizing a form erases
the canvas and runs `OnResize` then `OnPaint`; dragging on the form calls
`OnMouseMove` (the loading threshold).  FormView also shows scroll bars
(not on forms with a grid, which scrolls itself) and form status bars,
kept along the bottom by `TForm::AlignStatusBars`; `dfm2cpp.py` reads
collections such as the status bar's panels.  `AnsiString += number`
appends digits, as in the VCL.

## ZIP archives

`ZipFile_.cpp` is upstream's, compiled unchanged with the minizip copy in
`src/zlib/minizip` (`unzip.c`, `ioapi.c`) against the system zlib.  Opening
a `.zip` (File > Open Tape, Load Snapshot, the Tape Manager, drag-and-drop
and the command line through `eo::ExpandZip`, which also takes the disk
images drag-and-drop inserts) extracts the archive's program
to the temporary folder, or first asks which one when there are several
(the form's list box: `TListBox` in the headless VCL, a `wxListBox` in
FormView).  Disk and cartridge images in archives wait for their devices.

## TV emulation and speed

`Artifacts_.cpp` (TV Emulation, F10) and `Speed_.cpp` (Speed, F9) are
upstream's, compiled unchanged: the TV form computes the palette and the
sync tolerances (`TArtifacts::TrackBarChange`), which the port's display
code used to duplicate.  Their `[ARTIFACTS]`/`[SPEED]` settings and the open
state (`DisplayArt`, `Speed1`) persist as upstream.  Not ported: upstream's
automatic frame-skip adjustment (TForm1's fps timer), so "Enable Frame Skip"
just draws every frame (skip 0) as when it is off.

## Menus and About box

The main window's menu bar is upstream's: `tools/dfm2cpp.py` creates every
item of `main_.dfm` (TMainMenu, captions, shortcuts, check marks) and
`port/gui/menubar.cpp` shows them as a wx menu bar, rebuilding a menu when
items are shown/hidden and syncing checks and enabled states from the model.
Each item runs its upstream handler, ported in `port/forms/forms.cpp`; items
whose handler the facade (`port/facade/main_.h`) doesn't declare call
`TForm1::NotPorted`, which names the item in a message.  The handlers change
the model only (zoom checks, `FullScreen`, `StatusBar1->Visible`,
`emulation_stop`, `CloseRequested`) and the window follows
(`MainFrame::ApplyWindowState`).  The `[MAIN]` ini section is read and
written as upstream (`TForm1::LoadSettings/SaveSettings`, ported subset).
Checked against the Windows original under Wine.
Deliberate differences: Help > Check For Updates is hidden (the port is not
released through upstream's SourceForge page); the TV emulation form's slider
icons are shown at half size (`TImage::DisplayScale`, a port-only property
set in forms.cpp); the About box shows the port's ZX81 picture
(`port/resources/zx81.png`, 128x128, compiled into the program by
`tools/bin2c.py`) instead of upstream's drawing, and not the "info" icon by
the dedication.  The same picture is the program's icon (main window and
dialogs, `port/gui/appicon.cpp`); upstream's `icons/zx81.ico` was removed.
View > Zoom has a port-only **300%** item (`N3001`, Ctrl+F3 - the key left
free by upstream's Ctrl+F1/F2/F4), created in the `TForm1` constructor
between 200% and 400% and saved as `N3001` in `[MAIN]` (upstream ignores the
key).  The Tape Manager's and the Wave Loader's buttons show the
port's own icons (see "Pictures" above: upstream's small glyphs redrawn
as vector drawings by `tools/pictures/tape_icons.py`), not the desktop's
icon theme: every picture the program shows is in the project.

Tooltips: every form control with a `Hint` shows it on hover.  FormView
sets a widget's tooltip only when the text changes - setting it on each
sync (many times a second) restarted GTK's hover timer, so none appeared.

Note that desktops such as KDE Plasma and Fluxbox bind Ctrl+F1..F4 to
switching virtual desktops, so those shortcuts may not reach the program;
the menu always works.

The About box is upstream's `About_.cpp` (compiled with `GetVersionNumber`
from forms.cpp instead of Win32 version resources), with its pictures
(`TImage` `Picture.Data`), bold/underlined/coloured labels and the clickable
link, plus the port's additions (`AddPortCredit` in forms.cpp): one line
under the last copyright line, "© 2026-2027 Antonio Leal (EightyOne+ for
Linux)" (or "for macOS", "for Windows"); EightyOne+'s version; and a
second link, to EightyOne+ on GitHub, under upstream's to SourceForge and
drawn like it.

## ZX97 options and the tape block editors

The ZX97 Lite options (Hardware > Advanced Settings > More..., upstream
`zx97Config.cpp`) and the Tape Manager's six block editors (`tzx/tzxEdit*.cpp`:
pause, text/group, archive info, hardware info, general data, standard/turbo
data; Edit... or a double-click on a block) are compiled from upstream.  The
model gained `TMemo` (with `TStrings::Text`, lines ending in CR LF as in the
VCL), `TShape` (painted under the form's group boxes, as the opaque VCL
windows hide them), `TScreen::Monitors`/`Forms::TMonitor` for
`TTZXFile::FindMonitor`, `TForm::ActiveControl` (focused on show) and
`Font.Name` (Fixedsys/Courier memos use a fixed-width font).

GTK's text and combo boxes are ~34 pixels high, but the forms were laid out
for Windows' 21; FormView gives them less padding through a CSS class
(`CompactStyle`, wxGTK only), so rows of them (the archive editor, the
hardware form's tabs) no longer overlap.

Fix found while testing: selecting the empty row after the last block while a
tape plays set `CurBlock == Blocks`, and the player then stepped through the
whole block table and beyond (SIGSEGV in `TTZXFile::StateChange`).  A guarded
check in `tzx/tzxevent.cpp` stops the tape instead.

## Interface 1 and the Drives window

Upstream's `Interface1.cpp` (microdrives and the RS232 port; Options >
Ports > ZX Interface 1 RS232), `Plus3Drives.cpp` (File > Drives...: floppy
disks, microdrive cartridges, IDE hard disk images) and `MakeHDF.cpp` (a
new .hdf image) are compiled from upstream.  Windows-only pieces:

- `port/compat/CPort.hpp`/`comms.cpp`: the ComPort library's `TComPort` on
  a POSIX serial device (termios; received bytes announced through
  `OnRxChar` by a 10 ms timer).  Upstream's `EnumeratePorts` (Utils.cpp,
  guarded) lists the serial ports present as `COMn (/dev/ttyS0)`,
  `/dev/ttyUSB*`, `/dev/ttyACM*` (so upstream's "COM" checks work); opening
  one needs membership of the `dialout` group, else upstream's "Could not
  open port" message appears.  Printer ports (LPT) are not listed.  (On
  Windows: the system's COM ports; see "Serial ports and sockets" under
  "Windows port".)
- `port/compat/ScktComp.hpp`: the VCL's `TClientSocket`, a non-blocking
  TCP connection (the RS232 "TCP/IP..." choice).
- Physical drives (`DetectPhysDrives`) are Windows device paths and are not
  found; .hdf/.vhd image files work.

Model additions: `TUpDown` (its own class: Increment, Wrap, Orientation,
`OnClick(Sender, TUDBtnType)`; a GTK spin button), `TProgressBar` (a
gauge), zero-filled allocation of every `TObject` (`operator new`, as the
VCL's `InitInstance`: Interface1.cpp relies on its FILE* members starting
NULL), and form sizes that follow form code: `Width`/`Height` are always
the client size plus an 8x27 frame, and changing either the client or the
outer size (the Drives window fits its `Height` to the drive groups shown)
resizes the window and moves anchored controls.  Form buttons use GTK's
exact-fit size with compact padding, so the .dfm widths hold.

Upstream fixes: `MDVLoadFile` cleared a full cartridge's worth of memory in
a buffer the size of a shorter non-.mdr file (heap overflow);
`TCreateHDF::OKClick` carried on writing when the image could not be
created.  Tests: FORMAT, SAVE * and CAT 1 on a microdrive of a 48K Spectrum
(keys given to the ROM through LAST_K), the Drives window's microdrive
group, a TCP connection to a local server, and a new .hdf image.

## Large example disk images

Three example hard disk images in `src/Examples` are 16-134 MB (mostly
empty), too large for GitHub (100 MB per file).  They are kept in git, and
installed, as `<image>.tar.xz` (GNU tar `--sparse`, xz: 724 bytes to
265 KB); each user's copy of the examples (below) has them unpacked by
`tar`, sparse (about 1 MB on disk).  To add another large file:
`tar -C <dir> --sparse --owner=0 --group=0 -cJf <file>.tar.xz <file>`.
(Earlier builds unpacked them in the source tree; `tools/build.sh -x` removes
those copies, and `.gitignore` lists them.)

## Installing and the Slackware package

`make install` installs `eightyoneplus`, a desktop entry
(`port/resources/eightyoneplus.desktop`) and its icon, and with
`-DEO_DATADIR=<dir>` (the packages use `/usr/share/eightyoneplus`) the data it
reads there: `ROMs/`, `ROM Cartridges/`, `Documentation/`, `Examples/`,
`NV_Memory/`, `ZXpand_SD_Card/` and `Release history.txt`.  The emulator
writes to some of these, so on first run each user gets copies in
`~/.config/EightyOnePlus/` (`seedUserFolders`, port/core/emulator.cpp): the
non-volatile memory images (divIDE, ZXCF, ZX1541, ZX97, ZXpand EEPROM:
guarded `emulator.configpath` instead of `emulator.cwd` in HW_.cpp,
zx97Config.cpp and zxpand/smbsd.cpp), the ZXpand's SD card
(`dirGetExeLocation`, port/host/zxpand_dirlib.cpp) and the examples (the
Help menus open them; their disk images can be written to).  `NV_Memory/`
and `ZXpand_SD_Card/` come from the Windows release (`ZX1541.nv` renamed
`zx1541.nv`, the name the code uses).

The ZXpand asks for its files in upper case (`LOAD "GAME"` opens
`GAME.P`, the boot program is `MENU.P`), which Windows finds whatever the
case of the names on the card.  `createFullPath` (zxpand/ff.cpp, guarded)
passes every SD card path through `dirMatchCase` (zxpand_dirlib.cpp): a
component that does not exist as spelt is replaced by a directory entry
that matches it ignoring case; new files keep the name given.  Test: upper-case
names find `MENU.p` and a file in a mixed-case folder.

`packages/Slackware/` holds the SlackBuild of the EightyOnePlus package
(`EightyOnePlus.SlackBuild`,
`slack-desc`, `EightyOnePlus.info`, `README`, `doinst.sh`; SBo template,
`EightyOnePlus-1.41.000-x86_64-1_SBo.tgz`, about 4 MB).  Package names are
written without the `+` (SlackBuilds, GitHub and file names).  It builds the
source tree it lives in (`../..`, as it is on disk), as do the Debian, Mint
and Arch scripts: all four copy it with the same `tar` exclusions (git data,
build output, `packages/`, the top-level upstream zips, the files
`.gitignore` keeps out), so no source tarball is used.  Requires wxWidgets 3.2 and SDL3
(SBo).  The other packages: see "Debian package", "Linux Mint package",
"Arch Linux package", "AppImage", "The macOS disk image, end to end"
and "Windows port".

## Game controllers

Upstream reads controllers through the Windows multimedia joystick API
(`Joystick/Joystick.cpp`: `joyGetPosEx`, X/Y and Z/R axes, 10 buttons any
of which is fire), emulated in `port/compat/win32_compat.c` with 16 slots.
`port/gui/gamepads.cpp` fills them from SDL3 every frame: a known gamepad
gives its left stick or D-pad as X/Y, its right stick as Z/R (upstream
reads both as directions), and A/B/X/Y, the shoulders, Back, Start and the
two triggers as the buttons; any other joystick its first four axes, its
first hat and its buttons.  Controllers keep their slot ("Game Controller
N") while plugged in; plugging one in or out calls `eo::JoysticksChanged`
(InitialiseJoysticks + the menus).  The GUI looks for controllers before
the machine starts, so a saved Joystick1Controller survives (upstream drops
a choice whose controller is missing at start-up).

Control > Select Joystick 1/2 Game Controller is upstream's
`BuildMenuJoystickSelection`, keeping a fixed set of items (the menu bar
holds on to them) instead of clearing and re-adding them, and naming the
controller: "Game Controller 1 (Xbox 360 Controller)".  The port's
`UpdateJoystickMenuOptions` had lost upstream's `SetJoystick1/2Controller`
calls, so a chosen controller was never read; restored.

Tests: `eo-core-tests` publishes a controller, selects it in the menu and
reads directions and fire through upstream's ReadJoystick1, then unplugs
it; `eo-gamepad-tests` drives an SDL virtual gamepad through
`gamepads.cpp` (`--list` prints the real controllers SDL finds).

By hand: on Slackware, on Windows 11 (x64), on the Pi 400 and on macOS
(14, Intel, in qemu, the joystick passed through), a Competition Pro USB
joystick as a Kempston joystick on the Spectrum (Jetpac) plays well.

## ZX Printer, Centronics and TS2050 ports

Upstream's `zxprinter/zxprinter.cpp` (View > ZX Printer: the paper with
Save, Clear, Feed and the carriage/feed speed options), `Parallel.cpp`
(Options > Ports > Centronics Printer Port: to a file, TCP/IP or a serial
device) and `SerialPort.cpp` (Options > Ports > Timex TS2050: the 8251
serial port, to a file, TCP/IP or a serial device) are compiled from
upstream; their stubs are gone.  Model additions: bitmaps with a canvas
(`Graphics::TBitmap`: `Width`/`Height` resize it keeping the drawing,
`Canvas->Pixels[x][y]`, `CopyRect`, `SaveToFile` as a 24-bit .bmp), a
`TImage`'s `Canvas` (its picture's bitmap, as in the VCL; FormView shows
it as it changes), `clLtGray`/`clDkGray`, and `OnMouseDown`/`OnMouseUp`
(the Feed button feeds while held).  `TComPort` gained what the 8251 uses:
`BeginUpdate`/`EndUpdate`, `StrToBaudRate`, DTR/RTS/break control, and
`OnCTSChange`/`OnDSRChange`/`OnBreak`/`OnError` from the modem lines and
the driver's error counters (polled with the received bytes).

Upstream fixes: `Parallel.cpp`'s `OKClick` named the chosen port `Port`,
hiding the member of that name, so a serial device was never selected as
the printer port's output; `SerialPort.cpp`'s default output file is
`~/rs232.txt` instead of `c:\rs232.txt` (guarded).  `floppy.c` includes
the real `Parallel.h` again (it is C-safe).  Tests: COPY on a ZX81 prints
the screen; the printer and TS2050 ports write to a file and, through a
pseudo-terminal, to and from a serial device.

## The debugger (phase A) and snapshot tests

Tools > Debug Window is upstream's `DebugWin/`: the debugger (registers,
stack, I/O ports, disassembly with symbols, execute/read/write/I/O
breakpoints with hit counts, Step/Over/Out/Run, continuous update, the
display generation state), its dialogs (edit value and flags, set
breakpoint, search sequence), the CPU history (`Hist.cpp`), the symbol
browser (`SymBrowse.cpp`) and the profiler with its sample editor and
plot.  The memory viewer (`memoryWindow.cpp`) and the live memory overview
(`LiveMemoryWindow_.cpp`) draw with GDI text and DIB sections; they were
ported later (see the memory viewer and live memory sections below).

Model additions: `TRichEdit` (a memo), `TToolBar`/`TToolButton` (laid out
left to right by `Arrange`; check buttons toggle `Down`), `TListView`
(report rows and columns, `OnSelectItem`), owner-drawn grids (`OnDrawCell`
picks a row's text colour: disabled breakpoints in grey), canvas `Font`,
`TextRect`/`TextOut`/`TextExtent` (text drawn later: see the memory viewer), grid
`Selection`/`MouseToCell`, `PopupMenu->Items->Items[i]`, menus of another
form (`Dbg.MemDumpPopup`, `FindFormComponent`), `ScreenToClient` on
controls, `OnKeyPress`, Delphi `Format`/`ARRAYOFCONST`, `CompareText`,
`AnsiCompareIC`, `Clipboard()` (through `IHost::SetClipboardText`).
FormView gives every control `OnMouseDown`/`OnMouseUp` and, on a right
click, `OnContextPopup` and its `PopupMenu` (the debugger's register
labels); grids without fixed rows have no header.

Forms are created as the VCL's `Application->CreateForm` does
(`CreateForm` in forms.cpp): the global pointer is set before the
constructor runs (TDbg's uses `Dbg`), on zero-filled memory.

Found on the way: SDL's event subsystem (started with the game
controllers) caught SIGINT/SIGTERM, so the program could not be killed or
logged out of (`SDL_HINT_NO_SIGNAL_HANDLERS` in gamepads.cpp, tested in
eo-gamepad-tests); changes made in a non-modal window gave the keyboard to
the emulator after each keystroke, so only the first character reached
its text box (`MainFrame::OnModelChanged(false)` for forms).

Tests: an execute breakpoint stops the ZX81 at the ROM's KEYBOARD
routine, Step runs one instruction, Run resumes; snapshots (.z81, 48K
.z80 and .sna, 128K .z80) restore RAM and the registers after the machine
is scrambled (a .sna loads the interrupt flip-flops as 4, which the Z80
core reads as on).

## The memory viewer and the GDI emulation

The debugger's Memory button (and the symbol browser's Show Memory) opens
upstream's `memoryWindow.cpp`: hex/word/binary/decimal views or hex with
the machine's characters, changed bytes in red with first/previous/next/
last change buttons in the status bar, the byte under the pointer
highlighted, a click edits it (when stopped), the right button's menu
(views, jump to the word under the pointer, find, clear highlights), the
mouse wheel and the address arrows scroll.

It draws with Win32 GDI, which `port/compat/gdi.cpp` emulates on the
model's canvases: device contexts (`Canvas->Handle`, `CreateCompatibleDC`),
`CreateCompatibleBitmap`/`CreateDIBSection`, `SelectObject`, `BitBlt`,
`StretchBlt`, `FillRect` (system colour brushes), `GetPixel`/`SetPixelV`,
`SetTextColor`/`SetBkColor`/`SetBkMode`, `TextOut`, `GetClientRect` (a
form's `Handle` is the form).  System colours stay symbolic (the GUI
resolves them from the theme).  Text, on GDI DCs and `TCanvas`
(`TextOut`/`TextRect`), uses a built-in 8x13 font, `port/compat/font8x13.inc`,
generated once by `tools/pcf2c.py` from X11's public-domain misc-fixed
`8x13` font, so the core needs no font renderer.  A `TBitmap` loaded from a
.bmp (the machine's character set, `machine.cset`) is decoded when its
`Handle` is used.

Also for it: `Invalidate`/`Repaint` make FormView run the form's `OnPaint`
again; forms get `OnClick`, `OnMouseDown`/`Up`, `OnMouseWheel` and their own
`PopupMenu`; `OnMouseMove` is reported on every move with the buttons held
(VCL); `TStatusBar::Perform(SB_GETRECT)`; message maps
(`BEGIN_MESSAGE_MAP`...) compile to nothing; `TUpDown::OnChangingEx`, and
up/down arrows drawn as two small buttons in the .dfm's size.  The
position of track bars, scroll bars and up/downs is now a property as in
the VCL: setting it keeps it within Min..Max and fires `OnChange` when it
changes (the viewer scrolls through its scroll bar's `OnChange`).  In
`memoryWindow.h` a guarded small class stands for C++Builder's
`__property int BaseAddress`.  Test: the viewer's canvas shows the address
column, unchanged bytes in the text colour, a changed one in red, and the
ZX81 characters.

Fix (my report: a crash scrolling the memory viewer on a Spectrum):
at the end of the scroll range the last rows run past $FFFF; upstream's
character column read those addresses before checking them, and the word
view read $10000 for the word at $FFFF.  The Spectrum's paging indexes
its banks with them and crashed.  Two guarded lines in `memoryWindow.cpp`
keep the reads within $0000-$FFFF.  Test: every view painted at the end
of a Spectrum's memory reads no address outside it.

## The live memory overview

Tools > Live Memory View is upstream's `LiveMemoryWindow_.cpp`: the whole
memory (or a range from its Range menu) as a picture, 256 addresses per
row, reads in red, writes in blue, executed code fading, the address under
the pointer in the status bar.  It draws into a DIB section stretched onto
the form, both from the GDI emulation.  Its menu bar (a VCL `TMainMenu`
on a non-main form) is shown by FormView as a strip of buttons above the
form, each opening its menu; controls, the canvas and mouse positions sit
below it.  dfm2cpp now also passes components' `Tag` (the Range items carry
their size in it; the debugger's Break On Read/Write items their
breakpoint type, which were silently adding execute breakpoints).  Tests:
the overview shows the ZX81 ROM's reads in red and RAM writes in blue;
Break On Write adds a write breakpoint.

## The last menu items

- **View > Annotations**: the ZX81 display's timing colours (sync pulses,
  NMI/INT routines, wait states...), which the core already drew
  (`emulator.Colourise*`).  Each item shows its colour as a menu picture
  with a tick when on, as upstream's image list does: the model's
  `TMenuItem::ImageIndex`, drawn by the form's `MenuImage` function and
  shown as a plain item with a bitmap (GTK 3 shows pictures only when
  told to, and not on check items).  Saved in the settings; off and
  disabled for machines without them (`EnableAnnotationOptions`).
- **View > Gather Windows / Bring Windows to Front**: the open windows
  20 pixels apart from the middle of the main window (which the port does
  not move), or raised (`TForm::BringToFront`, done by FormView).
- **Options > Configuration**: saved configurations are .ini files in the
  settings folder, listed to load and to delete (`BuildConfigMenu`);
  loading one applies every window's settings and hard-resets.  Reset To
  Default Settings deletes EightyOne.ini and starts the program again
  without saving (`Restart`, `execv` of /proc/self/exe after the wx main
  loop).
- **Tools > Sound Output**: upstream's `SoundOP.cpp`, the sound wave of
  each frame drawn on its canvas.
- **Tools > BASIC Listing**: upstream's `BasicLister_.cpp`,
  `BasicListerOptions_.cpp` and `BasicListingFormatInfo_.cpp`: the
  program in the machine's own font (GDI emulation), 100% or 200%, line
  ends, a click selects a line and shows its addresses, save as text or
  .bmp.

For these, the model and FormView gained `Align` (alTop/Bottom/Left/
Right/Client for a form's controls, VCL order; tool bars default to the
top, status bars to the bottom), tool buttons with `AutoSize` sized to
their captions, a check tool button whose handler toggles `Down` itself
(upstream does both), an editable combo box as wide as its widest item,
`TScreen::Cursor`, `TOpenDialog::Options`, `TBitmap::ReleaseHandle`
(saving a GDI bitmap), and dfm2cpp only expects a form's `__published`
members in its .dfm.

Not ported, as upstream hides them: Control > RZX (playback; `Visible =
false` in main_.dfm), Help > Help Topics (a .chm), and Check For Updates
(upstream's SourceForge page, hidden in the port).

## The splash screen

Upstream's `SplashScreen.cpp` (the keyboard picture, "Initialising ..."
and a progress bar) is shown while the windows are created, one step per
form with upstream's captions (`splashImpl.cpp`; in `CreateForms` a table
keyed by each form's global pointer), unless View > Show Splash Screen is
off (`ShowSplash` in the settings).  The GUI draws it in between through
`IHost::UpdateForms` (UI events only, so no input reaches the half-started
emulator).  A `bsNone` form is a borderless, stay-on-top window centred on
the screen.  The port creates its windows in a few milliseconds, so the
splash then stays up for 1.5 seconds over the running emulator (a click
closes it sooner) instead of vanishing at once.  It is shown at 75% of
its design size (my request; guarded lines in the constructor scale the
controls and the label font and stretch the picture; FormView now also
scales fonts smaller than the default -11 down).  Test: the progress
reaches the last step, the machine.

## Memory window font

The forms' canvases are drawn at .dfm size and scaled up by the GUI
(e.g. 1.23), which made the memory viewer's 8x13 bitmap text blocky and
uneven.  Opaque text (`TCanvas::TextOut`/`TextRect`, GDI `TextOut`) is now
also recorded on the canvas as a text run (cells, text, colours and a hash
of the pixels it covers); GDI `BitBlt` carries the runs along with the
pixels (the viewer draws offscreen first).  FormView paints the scaled
pixels, then draws every run whose pixels are unchanged again with a real
monospace font fitted to the scaled 8x13 cells, character by character on
its background.  The pixels keep the built-in font, so anything else that
reads them is unaffected; a run drawn over fails its hash and is left as
pixels.  Test: the address is an intact run; a pixel drawn over it
invalidates it.

The machine's characters (the memory viewer's character column, the BASIC
lister) are images copied from `machine.cset` with GDI `BitBlt`/
`StretchBlt`, which marks the destination canvas `PixelArt`.  FormView
scales such a canvas to a whole multiple with sharp pixels, then averages
it down to the window's scale (e.g. x2 then to x1.23), so every ZX pixel
ends up the same size instead of some rows and columns doubled.  Test: the
viewer's canvas is marked.

## Unneeded files removed

Files the Linux build, its tests and its installation do not use were
removed (the list came from the build's dependency files plus every
`${SRC}/...` path in CMakeLists.txt and the installed data directories):
C++ Builder project files (`*.bpr`/`*.bpg`/`*.bpf`), prebuilt `*.lib`,
Windows resources (`*.res`/`*.rc`/`*.manifest`), the artwork sources
(`*.psd`, `src/icons/`, `src/KBPics/`: the forms' pictures live in the
.dfm files), the bundled zlib except the minizip files used (the system
zlib is linked) and libdsk's DOS/Windows/JNI drivers.  Kept on purpose:
upstream sources the port does not compile (`main_.cpp`, the reference
for `port/forms/forms.cpp`, and the other Windows-only units), so `src/`
stays comparable with upstream releases, and the licence texts.  The
port stays in `port/`, separate from upstream's `src/` (the facade
headers `main_.h`, `AccDraw_.h`, `SoundDX.h` must not share a directory
with upstream's).

## Debian package

`packages/Debian/` holds a `debian/` directory (debhelper 13, CMake
build system, `-DEO_DATADIR=/usr/share/eightyoneplus`) and `build-deb.sh`,
which copies the local source tree (`../..`) to a build directory, adds `debian/`, installs the build dependencies with
`mk-build-deps` and runs `dpkg-buildpackage -b`.  Build dependencies:
cmake, pkgconf, python3, zlib1g-dev, libwxgtk3.2-dev, libgtk-3-dev,
libsdl3-dev, so Debian 13 "trixie" or later, or Ubuntu 26.04 LTS (SDL3);
the CI builds and installs it on both.  The Debian package
name is lowercase, `eightyoneplus` (the Slackware one is
`EightyOnePlus`); the command is `eightyoneplus`.  The package's tests are
skipped (the core tests need the installed data directory); desktop and
icon caches are updated by dpkg's triggers.  Not built here (no dpkg on
Slackware): I build and test it on Debian 13.

## Linux Mint package

`packages/Mint/` is the Debian packaging for Linux Mint 27 "Adrien"
(Ubuntu 26.04 "resolute" base): its `debian/` differs from Debian's only in
the changelog (`1.41.000-2~mint27`, resolute) and the description.  Mint 27
has wxWidgets 3.2 and SDL3 (3.4.2) in apt, so `build-deb.sh` is Debian's
with a note added: until 2026-12-29 the package was for Mint 22, which has
no SDL3, and came with SDL3 packages of my own (`libsdl3-0`, `libsdl3-dev`,
3.4.22-0~mint1, built from `packages/Mint/sdl3`, now gone).  Their version
sorts above Mint 27's 3.4.2, so apt keeps them after an upgrade; the script
says how to replace them with Mint's (`packages/Mint/README`).  CI builds
and installs the package on every push (`mint-27` in the Linux job's
matrix, in Linux Mint's `linuxmintd/mint27-amd64` image, with the same
build, tests, screens, program start and form gallery as the other
distributions).

## Arch Linux package

`packages/Arch/` holds a `PKGBUILD` (Arch's own `wxwidgets-gtk3` and
`sdl3`), `ROMs-license.txt` and `build-pkg.sh`, which copies the source
tree to `eightyoneplus-<version>/` next to the PKGBUILD in a build directory
and runs `makepkg --syncdeps` (and `--install`, unless `--noinstall`).  The
PKGBUILD builds from that copy (`$startdir`), so its only source entry is
the licence file (its SHA-256 is in the PKGBUILD: update it when the file
changes).  The licences go to `/usr/share/licenses/eightyoneplus`,
the rest of the layout is as in the other packages.  Tests skipped as in
Debian.

## AppImage

`packages/AppImage/make-appimage.sh` builds one `EightyOnePlus-<version>-<arch>.AppImage`
for every distribution: CMake with `-DEO_STATIC_DEPS=ON` links wxWidgets
and SDL3 statically, built by `tools/linux/build-deps.sh` into
`deps/linux-<arch>` (the macOS script's versions, GTK 3, every optional
library wxWidgets would find on the build machine turned off; SDL3 loads
its sound and display back ends at run time), and libstdc++ and libgcc
too, with `--as-needed`.  The program then needs only GTK 3, X11,
xkbcommon, zlib and the C library.  `-DEO_DATADIR=share/eightyoneplus`, a
path relative to the install prefix, is compiled in relative to the
program (`../share/eightyoneplus`), so the installed tree can be moved;
`EO_DATADIR` is a string, not a path, so that CMake keeps it relative.
The script installs into an AppDir and makes the AppImage with
appimagetool and the type 2 runtime, both pinned and checked by SHA-256.
I build it on Slackware 15.0 (glibc 2.33, so it runs on Ubuntu 22.04
and later too); the CI builds it in `aclemons/slackware:15.0-full` and
starts it on bare Ubuntu 22.04, Debian 13 and Fedora with only GTK 3
added.  On ARM64 the same script makes an `aarch64` AppImage (built
and run on the Pi 400 with "trixie"); with no Slackware 15.0 for ARM64 it
reaches only as far back as the system it is built on, and the CI does
not build it.

## Releases on GitHub

A release is a tag `v<version>` (the version in CMakeLists.txt), made and
pushed by `tools/release.sh`.  The tag runs the whole CI (GitHub does not
apply `paths-ignore` to tags), and at the end the `release` job, when
every other job passed (macos-26, which often gets no runner, is not
waited for), makes a **draft** GitHub Release: the x86_64 AppImage, the
dmg (from macos-15), the Windows x64 and ARM64 zips and MSIs, and
`SHA256SUMS`, the text from `packages/release-notes.md`.  The job checks
that the tag names CMakeLists.txt's version, that the notes name it, and
that every file is there; only it may write to the repository
(`contents: write`).  I look at the draft and publish it myself.  The
binaries all come from CI; the distribution packages and the ARM64
AppImage are left out (each distribution's package is built from the
source, the ARM64 AppImage reaches only as far back as its build system).

Making a release: raise the version (see "Version" above) and write
`packages/release-notes.md`, commit, push, wait for CI to be green, then
`tools/release.sh --watch`.  Before tagging it checks that the tree is
clean, on main and equal to origin/main, that the tag and its release do
not exist yet, that the notes name the version, and that the last CI run
of main passed for this commit (or for an earlier one with only
documentation or `tools/release.sh` changed since, files CI ignores; a macOS job that got no runner is let
through, the tag's run builds it again), and asks.  `--dry-run` only
checks; `--test` tags `v<version>-test<date>`, a draft pre-release to try
the job out; `--retry` reruns a tag's failed jobs (the release job runs
again after them); `--delete TAG` removes a release and its tag, on GitHub
and here.  A published release is better left and followed by the next
version than deleted.  The repository's "immutable releases" setting is
off (checked 2027-01-01), so a tag can be deleted and made again.

## Fixes from the first builds on other distributions

- Newer GCC (16) deleted the `memset` in `TObject::operator new` that gives
  upstream forms their zero-filled start (an object's storage is undefined
  until its constructor runs), so `TParallelPort::OKClick` `fclose()`d a
  garbage `OutFile` at start-up.  CMakeLists.txt adds
  `-fno-lifetime-dse` to the C++ flags when the compiler has it.
- Closing a modal form from its own handler (the About box's OK:
  `TForm::Close()`) hid the wx dialog, which in wxGTK already ends the
  modal loop, then `AfterUserAction` called `EndModal` again ("EndModal
  called twice" assertion).  `FormView::FormHidden()` now ends the loop
  once with the form's result; `AfterUserAction` checks `IsModal()`.
- `floppy.c` saved the Larken disk with `open(O_CREAT)` and no mode
  (random permissions; a compile error with `_FORTIFY_SOURCE`): now
  `O_CREAT | O_TRUNC`, mode 0644.

## Word-wrapped labels

`TLabel::WordWrap` (passed by dfm2cpp) wraps a label's caption to its
width, so the BASIC lister's Info window (long notes in fixed-width
labels) fits instead of running off the right edge.  Only labels laid
out for more than one line (taller than 19 .dfm pixels) wrap: a one-line
label keeps its line, as it fitted in the VCL (the About box's credits
would otherwise break, the toolkit's font being a little wider).
FormView's sync ignores `Wrap()`'s line breaks when comparing the shown
text with the caption.  Test: the Info notes are multi-line wrapped
labels.

## Compiler warnings (port)

The port's own code (`port/`, the generated `_dfm.cpp` files) compiles
without warnings, also with `-Wextra` and none of the build's `-Wno-...`
options.  The whole build compiles without warnings with GCC (Linux),
Clang (macOS) and MSVC (Windows): upstream's real faults were fixed in
`src/`, and what is only the style of upstream's code (constants such as
0xff in a `char`, C++Builder's pragmas, unused variables and private
fields, the bundled minizip's old-style C) is left out by the flags in
CMakeLists.txt.  CI's builds see more than mine:
newer compilers (Ubuntu's GCC 15), the packages' hardening and link-time
optimisation, and Xcode's newer linker found a false alarm in
`TObject`'s inlined `new`/`delete` (now in `vcl_model.cpp`), a
declaration of `SpectrumMem` with the wrong size, and upstream's large C
globals as common symbols, which Apple's linker had to realign (C is now
compiled with `-fno-common` there, as GCC does).  The CMake option `EO_ALL_WARNINGS` (`tools/build.sh -w`,
`tools\build.ps1 -AllWarnings`) leaves nothing out and adds `-Wextra` (MSVC:
level 4), for an occasional audit, e.g. before a release; only the
bundled libdsk and minizip stay quiet, and Clang about the Latin-1 bytes.
When I added it (2026-12-08), an audit showed 1024 warnings on Linux,
2298 on macOS and about 1300 on Windows, mostly unused parameters (from
`-Wextra`) and C++Builder's pragmas.

The audit again (2026-12-31): the normal builds have no warnings on any
system, the CI's 13 jobs included (their logs read, not only their
results), nor has a local build with the packages' hardening (`-O2
-D_FORTIFY_SOURCE=2 -fstack-protector-strong -flto=auto`).  With all
warnings on: 1024 on Linux (GCC 11), 2296 on macOS (Clang) and 1296 on
Windows (MSVC level 4), as before, all in upstream's code once the port's
last few were fixed: Clang's deprecated implicit copy of `Element`
(`vcl_model.h`), three serial error counters unused on macOS (`CPort.hpp`:
read on Linux only), and MSVC's names hiding others (`display.cpp`,
`forms.cpp`, `formview.cpp`) and a conversion to `char` (`forms.cpp`).
In upstream's code, the warnings that can hide a fault were read one by
one: missing initialisers, unused variables, misleading indentation, a
`|` without parentheses, MSVC's "potentially uninitialised" (all false
alarms) are harmless; of the switch cases that fall through, two were
faults, now fixed (a `break` after each case; see UPSTREAM.md, "Faults
found in EightyOne+"; test "ace-port-reads"): reading an Interface port
that is not fitted went on to the next case.  On the Jupiter Ace
(`ace.cpp`, `ReadInputPort`, called by `ace_readport`), reading port 73h or 77h without a TS2050,
DDh without the ACE User AY or FBh without a ZX Printer returned, if
fitted, a later port's device (the AY's register, the ZX Printer's
state) instead of the idle bus; on the ZX81 family (`zx81.cpp`,
`zx81_readport`), reading 73h, 77h without a TS2050 or BFh without a
ZX1541 toggled the Lambda's beeper (port F5h).

Upstream's file loaders ignored what `fread`, `read`, `write` and `fgets`
return in 42 places, which GCC reports when glibc's `_FORTIFY_SOURCE` is
on (the packages, Ubuntu).  They are all checked now, so a file cut short
is refused, or keeps what it holds, instead of being read as garbage:

- **TZX** drops the block the end of the file cuts (the blocks before it
  load); **T81** the same; a header cut short is refused.
- **WAV** keeps the samples a recording cut short holds; one with no
  samples, or with 0 bytes a sample (a division by zero), is refused.
  **CSW** ends at the last whole pulse.  Two more faults there: the
  second pass wrote one byte past the samples, and rates above 32767 Hz
  (44100) came out negative (the rate's bytes are `char`).
- **RZX** refuses a file cut short; a block's length is now checked
  against the 512-byte buffer it is read into (an external snapshot's
  name could overflow it, and so could an embedded one's extension, read
  without its end).  A recording's input count above the 32K buffer is
  refused.
- **IDE** refuses an HDF cut inside its identity block; **ZXpand**'s SD
  card reads past its end as an error; **Timex dock** cartridges cut
  short are refused (the file is closed on every refusal now).
- A **Larken** disk image shorter than the disk is blank after its end,
  as before, but one that cannot be read stays out, and its file is
  closed after reading (it never was); a failed save says so on standard
  error.
- A short **Digitalker** ROM is silent (all 0), the **ZXpand** EEPROM
  is erased (255) after a short file's end; the saved memory of divIDE, ZXCF,
  ZX1541 and ZX97 keeps what it had, as when there is no file.

`eo-core-tests` loads cut copies of a TZX, a WAV, a CSW and an RZX
(`short-reads`).

One came from the port's choice of the system zlib: minizip's decryption
keeps zlib's CRC table as `unsigned long`, the system zlib's is 32-bit
`z_crc_t`; `unzip.c` is now compiled with `NOUNCRYPT` (`ZipFile_.cpp`
never opens password-protected entries).

## Code comments

The port's code is commented (my request): each file says what it
replaces or does; each function its purpose, inputs and outputs where not
obvious (a function emulating a Win32/VCL call names it and notes only the
differences); non-obvious members and constants a short note.  Done:
all of `port/` (compat, gui, core, host, forms, facade, headless,
tests) and `tools/` (Python docstrings).

## Question boxes

Upstream's `MessageBox` questions (MB_OKCANCEL, MB_YESNO, MB_YESNOCANCEL)
used to be shown as plain messages and answered OK / Yes.  They now go to
`IHost::AskQuestion`, which the GUI shows as a modal dialog with those
buttons and the icon asked for (Esc or closing it: Cancel, or No without
a Cancel button); the answer returns to the caller as IDOK / IDCANCEL /
IDYES / IDNO.  The headless default still answers OK / Yes.  Affected: the
profiler's "delete this entry?", the hardware dialog's ZXpand+ facilities
question, and the hard disk picker's "create it?" (Plus3Drives.cpp).
Test: questions reach the host with their buttons and icon, and its
answer comes back.

The hard disk picker (`TP3Drive::SelectHardDiskImage`) returned NULL as
its file name when cancelled, which the port's AnsiString makes "0"
(g++'s NULL is an integer); its callers compared with NULL, so it worked
only because a chosen file always ends in .hdf/.vhd.  Guarded lines make
it return an empty name and the callers test IsEmpty().  Test: cancelling
the dialog, or the "create it?" question, attaches nothing.

## The ZXpand "i"

The hardware dialog's "i" next to the ZXpand box was upstream's 15x15
bitmap, blurred when the dialog is scaled to the toolkit's font.
`SharpenZXpandInfo` (port/forms/forms.cpp) replaces it with the port's
64x64 picture (`port/resources/info.png`, compiled in), stretched to the
control.  A click opens the ZXpand online manual, the URL of
`Documentation/Storage (Removable)/ZXpand+ (Charlie Robson).web` (guarded
lines in HW_.cpp).  FormView now passes a single click on a picture to
its OnClick, with a hand cursor, as the VCL does; besides the "i", the 128
keypad's picture has one (it toggles the keyboard map's size, as on
Windows).  Test: the picture is replaced and the manual's URL is there.

## The macOS disk image, end to end

`packages/macOS/make-dmg.sh` works end to end on my Mac (macOS 14, Intel,
in qemu): EightyOnePlus-1.41.dmg (28 MB) holds the app (arm64 and x86_64,
macOS 11 or later, no library outside macOS's own, ad hoc signature
valid), a link to Applications and the licences.  Marked as downloaded,
Gatekeeper refuses it until allowed, as packages/macOS/README explains
(since macOS 15 only Privacy & Security > Open Anyway lets it through, no
longer right-click > Open).  I installed it from the disk image by
dragging it to Applications, and it works.

## The form gallery

`eightyoneplus --form-gallery DIR` (`port/gui/gallery.cpp`) makes a picture of
every form: the main window first, then each form opened in turn as its
menu would (the form's `Show()`, so upstream's OnShow runs), one picture
per tab sheet if it has page controls (the hardware dialog gives 8), then
hidden again without its OnClose (which may apply settings or report to
the form that opened it: the profiler's entry dialog calls back the
profiler).  DIR gets `<form>[-<tab sheet>].png` and `index.html`, which
shows them all with their titles; 52 pictures in about 40 seconds.  The
settings are the defaults, in `DIR/EightyOnePlus-gallery-settings` (removed
afterwards; the gallery refuses to start if it is there).  The exit code
is 1 if a picture failed.  The gallery waits 2 seconds first, until the
start-up splash screen has gone (its timer would close the gallery's).

The program draws its own windows (`port/gui/capture.cpp`: GTK draws the
window into a cairo image; `capture_mac.mm`: AppKit draws the content
view into a bitmap, over the window's background colour, which its frame
draws), so no screen-recording permission is needed (macOS refuses a
program started over SSH a screen grab; Wayland too), other windows on
top don't matter, and it works under Xvfb.  The CI runs it on every job
(the `gallery-*` artifacts), so the forms can be compared on GTK and
Cocoa after any layout change.

What the first galleries showed (Linux here, my Mac, my Pi 400 under
Wayland), and the fixes:

- **The scale** (`FormView::DfmScale`): forms were scaled by text height
  alone (MS Sans Serif 8pt: 13-pixel lines).  The Mac's font is
  relatively wider (16-pixel lines, 7.8 pixels an average character,
  against 19 and 7.7 here), so its text overran labels and buttons: the
  About box's longest line, the CPU history's "48K-64K", the profiler
  entry's note, overlapping word-wrapped paragraphs.  The scale is now the
  larger of height/13 and average width/6 (Windows' dialog base units for
  that font): unchanged on GTK, where the height wins, 5% larger forms on
  the Mac.
- **Controls wider than the .dfm** (`FitControls`): editable combos (room
  for the button: 52 pixels on GTK, 30 on Cocoa) and tool bar buttons
  that reach past the form's right edge widen the form by as much, and it
  stays at least that wide (`minClientWidth_`) even when the form's code
  sets its width (the BASIC lister fits its listing; its "Info" button
  was cut off on the Mac).  The BASIC loader options' increment box was
  cut off on both.
- **The hardware dialog's machine buttons** (`WidenCaptionButtons`): the
  65-unit buttons were made for Windows' old 8-point font, and each
  caption that did not fit was shrunk on its own (`FitLabel`), so the
  captions came in two or three sizes on Windows and the Mac ("48K
  Spectrum+" alone on GTK).  Now every picture button with a caption gets
  the width the widest caption needs in the normal font, each row is
  spaced out again with its gap, and the form widens when a row outgrows
  its page (the page controls are anchored to the right).  Upstream
  anchors Apply to the left though it sits right of OK and Cancel, which
  follow the right edge; on a wider form they covered it, so the port
  anchors it to the right too (`port/forms/forms.cpp`).  On Windows the
  machines' pictures stayed at their 32 pixels (the form's scale, about
  1.17, is under the 1.2 from which pictures are enlarged), at the top
  edge of the button, far from the caption: there a captioned picture
  button's picture is 60% of the button's height, as on GTK (the ZX81's
  drawing 28 pixels across, 29 on GTK), scaled from the full-size PNG,
  with a margin over and under it.
- **Radio buttons on the Mac**: see "Form controls" above (the hardware
  information editor showed one selection in the whole form, the full
  screen settings none).
- **Right-justified and centred labels** (`AlignLabel`): `dfm2cpp.py`
  dropped a label's `Alignment`, so every caption was left-aligned.  A
  right-justified label now ends at its right edge (with `AutoSize` too:
  the VCL keeps that edge), a centred one without `AutoSize` is centred
  in its box; a caption wider than the box grows to the left (or both
  ways).  The hardware information editor's labels ran into their
  connecting lines; captions such as "Title:", "Sound:" and the
  debugger's register names now sit next to their fields, as on Windows.
  (GTK takes the alignment only when the label is created.)
- **GTK text boxes**: 4 pixels on each side instead of the theme's 8
  (Windows has 2-3): the HDF dialog's "512Mb" showed "512Mt".
- The Pi 400 needed none of these (a larger font: forms 1.21 times as
  large as here).  The About box's two bold lines show in normal weight
  there: Raspberry Pi OS's own GTK build (3.24.49-3+rpt9) ignores fonts
  set through CSS, which is how wxWidgets sets them, even in a plain GTK
  program; Pango markup (`<b>`) still works.  Not worth a workaround for
  two labels.  Its buttons look a little greyed out, as in other GTK
  programs there (I compared with Geany): that is the theme (PiXtrix).

## Windows port

Upstream's EightyOne is a 32-bit Windows program (C++Builder, which cannot
make ARM64 programs); people have asked me for x86_64 and ARM builds.  The
plan: EightyOne+ itself, 64-bit, for Windows 11 on x86_64 and ARM64 (and
Windows 10 on x86_64, which costs nothing), wxWidgets drawing with real
Win32 controls.  I build on my Windows 11 x86_64 PC with Visual Studio 2022
(its Build Tools, x64 and ARM64 compilers); GitHub's CI builds both and
runs the ARM64 one on real ARM64 Windows.

The design point: the emulator core (`eo_core`: upstream's sources and
`port/compat`) is the only part that sees our own `windows.h` and VCL
headers; the front end (wxWidgets, SDL3) sees only the emulator's API.  So
on Windows the core keeps our compatibility layer, as on Linux and macOS,
rather than going back to the real Win32 API: the same emulation code
everywhere, which the test screens' SHA-256 confirms.  The real
`windows.h` (wxWidgets', SDL3's) and ours must never meet in one file;
Windows, like macOS, does not tell upper from lower case in file names, so
`port/compat/case-aliases` is left out.

1. **Dependencies and build.**  `tools/windows/build-deps.ps1`, as
   `tools/macos/build-deps.sh`: static wxWidgets 3.2.12 (wxMSW), SDL3
   3.4.22 and zlib, the Mac's versions, downloads checked against their
   SHA-256, one set per architecture in `deps/windows-x64` and
   `deps/windows-arm64`, rebuilt only when the versions change.
   `CMakeLists.txt` gets a Windows branch: MSVC with the static runtime
   (no Visual C++ redistributable needed), the Latin-1 sources read as
   Windows-1252, no GTK parts.  `tools\build.ps1` does what `tools/build.sh` does
   (`-Arch x64|arm64`, `-Test`, `-Clean`, `-Debug`, `-Release`, and
   `-NoGui` for the core and tests alone), into `build-x64` or
   `build-arm64`.  *Done:* zlib 1.4, SDL3 and wxWidgets build in about
   three minutes for each architecture on my PC (ARM64 cross-compiled),
   every library with the static runtime (`LIBCMT`), the ARM64 ones ARM64
   code (though wxWidgets names their folder `vc_x64_lib`); the port
   configures.  Its first compile stops at phase 2: the compatibility
   layer's `unistd.h`, `strings.h` and `dirent.h`, and `DWORD` (an
   `unsigned long`) where a `uint32_t` is expected.
2. **Compile and run.**  Windows versions of the compatibility layer's
   Unix calls (`unistd.h`, `fork`/`wait`, sockets, serial ports, file
   attributes: `win32_compat.c`, `comms.cpp`, `io.h`, `dir.h`,
   `vcl_compat.cpp`, `port/core/emulator.cpp`); whatever MSVC refuses that
   GCC and Clang accept (Visual Studio's `clang-cl` as a fallback); a
   resource file (icon, version) and a manifest (per-monitor DPI, modern
   controls, UTF-8); settings in `%APPDATA%\EightyOnePlus`, ROMs beside the
   program; the crash handler with structured exceptions; a Win32 capture
   for the form gallery.  x64 first, then ARM64.  *Done, the core:*
   `eo_core`, `eightyoneplus-headless` and the core tests build for x64 and
   ARM64, and every core test passes on x64.  `port/compat/win` holds the
   few POSIX names the core uses (`unistd.h`, `strings.h`, `dirent.h`,
   `eo_posix.h`, which every core file includes first), with the Win32
   calls behind them in `eo_win.c`, the only file built with the real
   `windows.h`; `io.h` and `direct.h` moved to `port/compat/posix`, as
   Windows has its own.  Example disk images are unpacked with Windows'
   own `tar` (bsdtar reads `.tar.xz`); libdsk uses its portable drivers,
   as on Linux.  A manifest makes file names UTF-8, as elsewhere.  What
   Visual Studio refused that GCC accepted was mostly upstream's: C++
   variables used from C without `extern "C"` (Visual Studio decorates
   C++ variables, GCC does not), declarations not matching their
   definitions (two were real bugs: `globalIndex` defined as a `BYTE` and
   counted as a `WORD`, `shift_store` read as a `char` but an `int`),
   Borland's `void _stdcall (*f)()`, `__attribute__((constructor))`.  The
   compatibility layer's `Sleep`, `ReadFile` and four more are named
   `EO_...` on Windows, as kernel32 has them too.  Serial ports and TCP
   sockets (`comms.cpp`) were stand-ins at this stage (done since: see
   "Serial ports and sockets" below), and a few Unix-only checks (sparse
   files) are skipped.  *Done, the program:* `EightyOnePlus.exe` builds for x64, the
   core and game-controller tests pass, and it runs: the ZX81 starts at
   50 fps in a Win32 window, and the form gallery saves all 52 forms with
   Windows' own controls.  The three GUI files that show the VCL forms
   (`formview.cpp`, `menubar.cpp`, `gallery.cpp`) see both `windows.h`:
   on Windows our types are Windows' own (`DWORD` an `unsigned long`,
   `HWND` a `struct HWND__*` ...), and when the real header came first
   ours adds only what it lacks (`port/compat/windows_overlay.h`); those
   files get the other compatibility headers through forwarding ones, so
   wxWidgets finds the system's `windows.h`, `dos.h` and `mmsystem.h`.
   Twenty more of our functions are `EO_...` on Windows, as user32, gdi32
   and winmm have them (`port/compat/eo_win_names.h`).  Settings in
   `%APPDATA%\EightyOnePlus`; crash reports (`crashhandler_win.cpp`) as
   `crash.log` with "module+offset" addresses and a `crash.dmp`
   minidump; `port/resources/windows`: the icon (`zx81.png`, as everywhere), version and a
   manifest (Common Controls 6, per-monitor DPI, UTF-8).  Programs started
   over SSH run in a hidden session: I start them in the desktop session
   with a scheduled task, and a minimised or closed remote session draws
   nothing (every capture black).  Next: ARM64, then sound, keyboard and
   game controllers by hand.
3. **Tests.**  Over SSH: the core and game-controller tests and
   `eightyoneplus-headless`'s test screens.  The program and the form gallery
   started on the desktop (a scheduled task, as a program started over SSH
   is not shown), compared with the GTK and Cocoa galleries.  By hand:
   sound, keyboard, game controllers.  *Done so far:* the test screens'
   SHA-256 are the same as on Linux and macOS; the gallery, compared form
   by form with GTK's, showed three faults, fixed: the controls on panels
   and tool bars were hidden (Windows draws a panel over sibling
   controls: there they are its children), the up/down arrows were "?"
   (the GUI's strings are now UTF-8; only the core's are Windows-1252),
   and `$HOME` (the serial port's default file) is `%USERPROFILE%`.  A
   label's own background colour is now used everywhere (the splash
   screen's black status line was white).  The live memory overview's
   menu strip shows as buttons (a Windows dialog has no menu bar).
   By hand on my PC (x64): sound and the keyboard work; game controllers
   are still to try.
4. **CI.**  `windows-x64` (`windows-latest`) and `windows-arm64`
   (GitHub's ARM64 Windows runner): build, tests, test screens, the
   program for 15 seconds, the form gallery, the programs uploaded.
   *Done:* the `windows` job in `.github/workflows/build.yml`; the
   ARM64 one builds natively on ARM64 Windows 11 (no cross-compiling)
   and runs everything there.  zlib, SDL3 and wxWidgets are kept in the
   cache until `build-deps.ps1` changes.  Each program's machine code is
   checked in its header (x64 or ARM64); since phase 5 the job uploads
   the zips.  On my PC the steps
   up to the test screens pass; the program and the form gallery run
   only on the runner's desktop.  The first run was green on both
   (Windows Server 2025 and Windows 11 ARM64, with Visual Studio 2026).
5. **Packaging.**  I chose a portable zip per architecture, no installer,
   and no code signing: the README explains SmartScreen's warning, as it
   does Gatekeeper's on macOS.  `packages/Windows/make-zip.ps1` builds a
   Release program in `build-release-ARCH`, runs the tests when the
   machine can, and makes `EightyOnePlus-<version>-windows-ARCH.zip`: one
   folder with `EightyOnePlus.exe`, the ROMs, ROM cartridges, documentation,
   examples, NV memory and ZXpand card (as the Linux packages install
   them), `Release history.txt`, `GPL-2.txt`, `Licences.txt`
   (`packages/Windows/LICENSES.txt`) and `Read me.txt`
   (`packages/Windows/README`).  The zip holds the same program as a
   development build: on Windows `EightyOnePlus.exe` uses its own folder as
   the data directory when it holds `ROMs`, and the tree's `src` folder
   otherwise.  Settings stay in `%APPDATA%\EightyOnePlus`.  The CI makes
   both zips, unpacks each, starts that program and makes its form
   gallery, and uploads the zips.  Afterwards: the program's icon in
   Explorer was wxWidgets' (Windows takes the first icon in the
   resources, named ones first, by name: ours is now `aaaa`, as in
   wxWidgets' samples); the About box says "EightyOne+ for Windows".
6. **Installer (MSI).**  Later, beside the zips, `packages/Windows/make-msi.ps1`
   makes `EightyOnePlus-<version>-windows-ARCH.msi` from the folder
   `make-zip.ps1` gathers, with the WiX Toolset 7
   (`packages/Windows/EightyOnePlus.wxs`).  WiX's command-line tools are
   downloaded (pinned by SHA-256) and unpacked from their own MSI with
   `msiexec /a` into `deps\wix-VERSION`, so nothing is installed in
   Windows; the UI extension comes from NuGet.  WiX's binaries are under
   the Open Source Maintenance Fee EULA, a fee only for revenue-generating
   use, which the script accepts with `-acceptEula wix7`.  One package
   serves both scopes (`Scope="perUserOrMachine"`): the installer asks
   "all users" (`C:\Program Files\EightyOne+`, administrator) or "just for
   you" (`%LOCALAPPDATA%\Programs\EightyOne+`), with the WixUI_Advanced
   folder actions copied into the `.wxs` and "Programs" in place of its
   "Apps", in a page order of our own: welcome, the GPL-2 licence (an RTF
   made from `src/gpl.txt`), scope, folder, a desktop shortcut check box
   (off), ready.  WiX's red picture and CD-ROM are replaced by ours
   (`packages/Windows/installer-dialog.png`: the 1981 ZX81 advert on the
   welcome and finish pages, 173 pixels wide, as far as the text starts at
   180; `installer-banner.png`: the program's icon at the top of the
   other pages), turned into BMP by the script, since Windows Installer
   shows no PNG.  The Start menu shortcut, the desktop one and the
   registry go to the machine's or the user's places (`HKMU`).  Explorer's
   "Open with" lists EightyOne+ for the macOS app's file types
   (`OpenWithProgids`, never the default program; the program opens the
   files on its command line).  A fixed UpgradeCode with `MajorUpgrade`:
   a newer MSI replaces an older one.  The MSI version is 1.41.0 (an MSI
   counts three numbers).  Uninstalling leaves `%APPDATA%\EightyOnePlus`.
   `packages/Windows/test-msi.ps1` installs it silently both ways
   (`ALLUSERS=1`, `MSIINSTALLPERUSER=1`), checks the files, shortcuts,
   "Open with" and Settings > Apps, starts the program, uninstalls and
   checks that all of it is gone; the CI runs it on both architectures
   and uploads the MSIs.

**Serial ports and sockets.**  `comms.cpp` sees our `windows.h`, so its
Windows branch calls `port/compat/win/eo_comms_win.c`, which is built
into the `eo_win` library with the real one and Winsock (`ws2_32`).  A
COM port is opened as `\\.\COMn`, configured with `SetCommState` (any
rate the driver takes, else the nearest standard one; mark and space
parity and 1.5 stop bits, which Windows has, though 1.5 only with five
data bits, two otherwise as on Linux), with reads that return at once and
writes that give up 100 ms after the time their bytes need.  The same
10 ms timer as on Linux polls `ClearCommError` and `GetCommModemStatus`
for arrived bytes, drained output, CTS/DSR and the frame, overrun, parity
and break errors; DTR, RTS and break go through `EscapeCommFunction`.
The ports listed are those in `HKLM\HARDWARE\DEVICEMAP\SERIALCOMM`
(built-in, USB adapters, modems, virtual ports) under their own names
("COM3"), in number order; LPT ports are not listed.  A port that cannot
be opened says why in the system's words.  The TCP client is
non-blocking Winsock (a failed connect shows in `select`'s "except" set;
`OnError` gets Winsock's codes).  Tests: the socket test runs on Windows
against a local server (`port/tests/loopback_win.c`, the real Winsock
again; a refused connection takes Windows about a second to report); the
serial test lists the ports and checks that a missing one cannot be
opened, and leaves the real ones alone (opening one changes its DTR and
RTS lines).  There are no pseudo-terminals to stand in for a device, so
the TS2050 and printer port tests that use one stay Linux and macOS
only.  On my PC (whose only port, COM3, is Intel AMT's serial-over-LAN)
a small program opened COM3, set 9600 8N1, 4800 7E2 and 31250 baud,
read the modem lines and wrote four bytes.

## Next steps

- **Windows 11, x86_64 and ARM64**: see "Windows port" above;
  done: the build, the program, the tests, the CI on x64 and ARM64, a
  portable zip and an MSI installer for each, serial ports and sockets;
  no code signing (not planned: the README explains Windows' warnings).
  I build and test on my
  Windows 11 x86_64 PC; ARM64 is tested in CI, and ikjordan (GitHub)
  built it on an ARM64 PC (2026-12): it works just like the x64 version.
  ikjordan also found two faults in `tools\windows\get-toolchain.ps1`, now fixed:
  with Visual Studio already installed, its `setup.exe` refused `--wait`;
  with two Visual Studios installed, the script mixed them up (Windows
  PowerShell 5.1 reads vswhere's list as one object).  And on Windows
  (x64 and ARM64) an open drop-down list jumped back to its old item
  every 1/4 s, when the program brought the dialog up to date: now an
  open list is left alone, and the selection is set only when it
  differs (`port/gui/formview.cpp`).
- **Raspberry Pi OS "trixie", 64-bit ARM** (Debian 13 for the Pi): I
  cloned the tree on a Pi 400 and followed the Debian instructions; I
  only had to install `devscripts` besides the listed packages (for
  `packages/Debian/build-deb.sh`).  The CI builds, tests and packages it
  on arm64 (the `debian-13-arm64` job).  On the Pi 400, sound and the
  keyboard work, and the emulation has room to spare: with no window,
  125 frames a second for the ZX81 and 159-184 for the Spectrums (50 are
  needed), on one of its four cores; the program at 50 frames a second
  uses about half a core.  A USB joystick works too (see "Game
  controllers").

- **Windows MSI package**: as well as the portable zips, an MSI
  installer (x64 and ARM64): see "Windows port", step 6.  Done.

- **A complete revision of the code**: go through the port's code
  (`port/`, `tools/`, `packages/`, `CMakeLists.txt`) and the port's changes to
  upstream's, for faults, dead code and what can be simpler, with better
  comments on functions, classes and variables.  Done (2026-12-31):
  comments added or corrected everywhere (stale ones fixed, e.g. the
  window title, libdsk's config.h, Windows' install), dead sections and
  a stray brace block removed, key codes by name in the headless program;
  no fault found that changes what the program does.

- **Dropped disk files**: dropping a disk image, microdrive cartridge,
  hard disk image or symbol file on the main window (or giving it on the
  command line) opens it, as upstream does (its main window's
  WM_DROPFILES).  Done (2026-12-31): `eo::InsertDrive` puts a floppy in
  drive A (as the Drives window does after its file chooser: upstream's
  drop opens the chooser instead), a cartridge in microdrive 1, a hard
  disk image in hard disk 0, when the machine has such a drive (else a
  message points to Options > Hardware); a floppy from a .zip is
  read-only, as in the Drives window.  `eo::LoadSymbols` loads .sym and
  .map files; a dropped .p brings its .p.sym / .p.map too.  Test
  "dropped-files".  RZX recordings are left out: upstream hides its RZX
  menu, its playback being unfinished (e.g. the IRB callback sets the
  frame's T-states to the frame count).

- **Downloads on GitHub**: plan how the AppImages, the macOS dmg and the
  Windows MSIs (and zips) can be offered on GitHub, so that people can
  download the program and run it, and how that can be set up as part of
  a release (e.g. a tag starting a workflow that builds them and attaches
  them to a GitHub Release).  Done (2027-01-01): see "Releases on GitHub"
  (`tools/release.sh`, the CI's release job); the first release not made
  yet.

- **Compiler warnings**: check the builds' warnings on every system (the
  CI's logs too) and make an audit with all warnings on (`tools/build.sh -w`,
  `.\tools\build.ps1 -AllWarnings`).  Done (2026-12-31): see "Compiler
  warnings (port)", the audit again.

- **The documentation brought up to date**: recheck README.md, PORTING.md,
  UPSTREAM.md, the packages' READMEs, `Release history.txt` and the other
  text files for anything the latest work (keypads, About box, icons, the
  AppImage, the MSI ...) left out of date.  Done (2026-12-31).

- **Upstream's reported issues**: look through the issues reported for
  EightyOne (github.com/charlierobson/EightyOne/issues) and see which
  apply to EightyOne+ (in upstream's code, which the port shares, or in
  what the port replaced).  Done: every issue reviewed, see UPSTREAM.md.

Deferred (I said "forget it for now"):

- **External ROMs?** load the ROM files from
  outside the program's data directory instead of only `EO_DATADIR/ROMs`
  (e.g. a user folder such as `~/.config/EightyOnePlus/ROMs` searched first, or
  a package that installs no ROMs), so ROM images can be added or replaced
  without touching the installation.
