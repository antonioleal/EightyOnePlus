# EightyOne+

**EightyOne+** is EightyOne 1.41, the Sinclair ZX80 / ZX81 / ZX Spectrum emulator by
Michael D Wynne, Charlie Robson and Paul Farrow, as a native 64-bit program
for Linux, the Raspberry Pi, macOS and Windows, on Intel/AMD and ARM
processors. It is not an official release of EightyOne.

The original is a 32-bit Windows program written with Borland C++ Builder
and the VCL. EightyOne+ builds the original emulator sources with GCC,
Clang or Visual Studio and CMake, and runs them in a wxWidgets 3.2 window
(GTK 3 on Linux, Cocoa on macOS, Win32 on Windows) with SDL3 for sound and
game controllers. EightyOne+ is not a rewrite. The upstream code (the Z80 core, the
machines, the tape and disk systems, and the dialogs and tools) is compiled
nearly unchanged. A small compatibility layer stands in for the parts of
Windows and the VCL that it uses.

| System | Processors | Download or build |
|---|---|---|
| Linux: Debian 13, Ubuntu 26.04, Linux Mint 27, Arch, Slackware 15.0 | x86_64, ARM64 | a package for each distribution |
| Linux: most distributions from 2021 on (Slackware 15.0, Ubuntu 22.04, Debian 12, Fedora 34 ...) | x86_64 | an AppImage |
| Linux: distributions as new as the one it is built on (e.g. Raspberry Pi OS "trixie") | ARM64 | an AppImage, built yourself |
| Raspberry Pi OS "trixie", 64-bit (Pi 4, Pi 400, Pi 5) | ARM64 | the Debian package |
| macOS 11 (Big Sur) or later | Apple Silicon and Intel (one universal app) | a disk image |
| Windows 10 or 11 | x86_64 | a portable zip or an installer (MSI) |
| Windows 11 | ARM64 | a portable zip or an installer (MSI) |

Tests are made mainly on a Slackware 15.0 machine, an old Intel Mac running Sonoma, a Windows 11 x86_64 and a Raspberry Pi 400 with "trixie".
Additionally, every change is built and tested by GitHub's CI on the other systems of the table, ARM ones included (Debian 13 on ARM64 standing for the Pi, Apple Silicon Macs): the same test screens must come
out pixel for pixel on every system.

## Downloads

The AppImage (Linux x86_64), the disk image (macOS) and the installers and
portable zips (Windows x64 and ARM64) of each version are on the
[Releases](https://github.com/antonioleal/EightyOnePlus/releases) page, built
and tested by GitHub's CI. They are not signed, so macOS and Windows ask once
before the first start (see the release's notes). The distribution packages
and the ARM64 AppImage are built from the source (see "Building" and
"Installing").

## Features

- **Machines:**
  - Sinclair ZX80, ZX81 and ZX Spectrum (16K, 48K, 128K, +2, +3 and others)
  - Timex TS1000, TS1500 and TS2068
  - Lambda 8300, TK85, ZX97 Lite, Jupiter Ace and more
- **Tapes:**
  - The TZX deck (Tape Manager) reads .tzx .tap .p .o .81 .p81 .80 .t81 .a83.
  - The WAV deck reads .wav and .csw.
  - BASIC listings (.b80 .b81 .b82 .bas .txt) are tokenised and loaded.
  - Loading can be instant (flash) or real-time, with auto-load.
  - Tapes can be saved as .tzx .tap .p .o .p81 .t81 .wav.
- **Snapshots:** .z81, .ace, .z80 and .sna. Programs can also be loaded
  straight from .zip archives.
- **Peripherals:**
  - Disk drives (+3, +D, DISCiPLE, Opus Discovery, Beta Disk 128, ZX1541, Larken), IDE / CF hard disk images and
    the ZXpand SD card
  - Interface 1 with microdrives, RS232 and network
  - ZX Printer, Centronics and TS2050 ports
  - Many sound, speech, colour and hi-res graphics interfaces
- **Input:**
  - The PC keyboard is mapped to each machine's keyboard, with a picture of
    the keyboard (F1).
  - Joysticks can be driven by any game controller SDL3 knows, or by the
    number pad.
- **Tools:**
  - The Z80 debugger, with breakpoints, history, symbols and a profiler
  - A memory viewer and a live memory overview
  - The BASIC lister, the WAV loader, sound output and TV emulation
    settings
- **Display:**
  - Zoom from 100 to 400 %, and full screen.
  - Border sizes from none to the full frame.
  - Display annotations (colourised sync and interrupt timing) on the ZX80
    and ZX81.
- **Settings:** kept per user in `~/.config/EightyOnePlus` (macOS:
  `~/Library/Application Support/EightyOnePlus`; Windows:
  `%APPDATA%\EightyOnePlus`). Saved configurations can be loaded from the
  Options menu.

## Requirements

### Linux

- GCC (C++14), CMake 3.16 or later, Python 3, zlib
- wxWidgets 3.2 (GTK 3)
- SDL3

**Slackware 15.0:** the compiler, CMake, Python and zlib are stock. wxWidgets
3.2 and SDL3 are available from SlackBuilds.org.

**Debian:** Debian 13 "trixie" or later, because SDL3 is needed:

```sh
sudo apt install build-essential cmake pkgconf python3 zlib1g-dev \
                 libwxgtk3.2-dev libgtk-3-dev libsdl3-dev
```

**Raspberry Pi OS "trixie"** (64-bit; Pi 4, Pi 400, Pi 5): as Debian.
On a Pi 400 the build takes about 12 minutes; the emulator then runs at
full speed on about half of one core, with sound.

**Ubuntu 26.04:** as Debian.

**Linux Mint 27 "Adrien"** (Ubuntu 26.04 base): as Debian.  Linux Mint 22
has no SDL3 and is not supported.

**Arch Linux:**

```sh
sudo pacman -S --needed base-devel cmake python pkgconf wxwidgets-gtk3 sdl3
```

### macOS

- **To run:** macOS 11 (Big Sur) or later, on Apple Silicon or Intel. The
  app is universal (arm64 + x86_64) and needs nothing installed.
- **To build:** only **Xcode**, from the App Store, or just its command
  line tools:

  ```sh
  xcode-select --install
  ```

  With the full Xcode, start it once (or run
  `sudo xcodebuild -license accept`) so that its licence is accepted
  before building. Xcode provides the compiler, `make`, `git`, Python 3
  and the macOS SDK.

> **Note:** install nothing else. Everything else the build needs is
> downloaded and set up by the build script itself, into `deps/` in the
> source tree, checked against SHA-256 digests:
>
> - **CMake 4.4.5**, when no CMake 3.16 or later is installed
>   (`tools/macos/get-cmake.sh`)
> - **wxWidgets 3.2.12** and **SDL3 3.4.22**, the versions of
>   SlackBuilds.org, built as static universal libraries and linked into
>   the app (`tools/macos/build-deps.sh`; about 15 minutes, once)
>
> Nothing is installed outside the source tree: no Homebrew, no
> `/usr/local`, no admin password. `tools/build.sh -x` removes what was built
> there and keeps the downloads, so a later build works offline.

### Windows

- **To run:** Windows 10 or 11 on x86_64 (64-bit), or Windows 11 on ARM64.
  The program needs nothing installed (no Visual C++ redistributable).
- **To build:** Visual Studio 2022 or later (any edition, or the free
  Build Tools) with its C++ tools for x64 and ARM64 and its C++ CMake
  tools, Python 3, and Git. The script `tools\windows\get-toolchain.ps1`
  installs whatever of these is missing, as described below.

Setting up a Windows PC to build EightyOne+, step by step:

1. **Open PowerShell:** right-click the Start button and choose
   *Terminal* (Windows 11) or *Windows PowerShell* (Windows 10). There is
   no need to run it as administrator.
2. **Get the source.** With Git already installed:

   ```powershell
   cd $HOME\Documents
   git clone https://github.com/antonioleal/EightyOnePlus.git
   ```

   Without Git: on the GitHub page choose *Code > Download ZIP*, and
   unpack the zip into your Documents folder (rename the unpacked
   `EightyOnePlus-main` folder to `EightyOnePlus` to match the steps
   below). The script installs Git for later.
3. **Go to the source folder:**

   ```powershell
   cd $HOME\Documents\EightyOnePlus
   ```

4. **Run the toolchain script:**

   ```powershell
   powershell -ExecutionPolicy Bypass -File tools\windows\get-toolchain.ps1
   ```

   (`-ExecutionPolicy Bypass` lets this one command run a script that
   Windows would otherwise refuse as downloaded; it changes no setting.)
   The script lists what it found, for example:

   ```text
   ==> Found
       Visual Studio 2022 or later: MISSING
       Python 3: MISSING
       Git: git version 2.56.1.windows.2
   ==> To install:
       the Build Tools for Visual Studio 2026 with the C++ tools above (a few GB)
       Python 3 (Python.Python.3.14)
   Install these now? [y/N]:
   ```

   Type `y` and press Enter. Everything is installed with `winget`
   (part of Windows 10 and 11; if it is missing, install *App Installer*
   from the Microsoft Store first):
   - **Visual Studio:** when none is installed, the free Build Tools for
     Visual Studio 2026 with only the C++ tools; when one is installed,
     only the missing components are added to it. Windows asks once for
     administrator rights (click *Yes*), and Visual Studio's installer
     shows its progress in a window of its own. It downloads a few GB and
     can take 10 to 30 minutes.
   - **Python 3** (for your user only) and **Git**, if missing.

   At the end the script checks again and prints
   `==> Done.  Open a new PowerShell window, then run .\tools\build.ps1 in the source folder.`
   When everything is already there it says so and installs nothing.
   `-Check` only reports what is missing (and installs nothing); `-Yes`
   installs without asking.
5. **Close PowerShell and open a new window** (only a new window sees
   the newly installed Python and Git), go to the source folder again
   and build, as in [Building](#building):

   ```powershell
   cd $HOME\Documents\EightyOnePlus
   powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Test
   ```

   The first build also downloads and builds zlib, wxWidgets and SDL3
   (a few minutes, once per architecture). The emulator is then
   `build-x64\EightyOnePlus.exe` (on an ARM64 PC, `build-arm64\EightyOnePlus.exe`).

> **Note:** to install the tools by hand instead: in the Visual Studio
> Installer, the workload *Desktop development with C++* (in the Build
> Tools, *C++ build tools*) with the individual components *MSVC ... x64/x86
> build tools*, *MSVC ... ARM64/ARM64EC build tools* and *C++ CMake tools
> for Windows*; then Python 3 from python.org and Git for Windows. As on
> macOS, zlib 1.4, wxWidgets 3.2.12 and SDL3 3.4.22 are not installed:
> the build downloads them (checked against SHA-256 digests) and builds
> them as static libraries into `deps\` in the source tree
> (`tools\windows\build-deps.ps1`).

## Building

```sh
tools/build.sh      # configure and compile into build/
tools/build.sh -t   # ... and run the test suite
build/eightyoneplus     # Linux: run the emulator from the source tree
open build/EightyOnePlus.app    # macOS
```

On macOS, `tools/build.sh` first sets up CMake, wxWidgets and SDL3 if needed.

On Windows, in PowerShell:

```powershell
.\tools\build.ps1 -Test          # build into build-x64 (or build-arm64) and test
.\build-x64\EightyOnePlus.exe        # run the emulator from the source tree
.\tools\build.ps1 -Arch arm64    # ARM64, cross-compiled on an x64 PC
```

`Get-Help .\tools\build.ps1` lists the options. If scripts are not allowed to run,
use `powershell -ExecutionPolicy Bypass -File tools\build.ps1 ...`.

`tools/build.sh -h` lists the options: clean, debug or release build, jobs,
distclean, and all warnings.

The build is normally quiet: the compiler warnings that upstream's style
produces by the hundred are left out.  For an audit, e.g. before a
release, `tools/build.sh -w` (Windows: `.\tools\build.ps1 -AllWarnings`; by hand:
`-DEO_ALL_WARNINGS=ON`) shows every warning, with `-Wextra` (MSVC: `/W4`);
the next build without it is quiet again.

By hand:

```sh
cmake -S . -B build
cmake --build build -j"$(nproc)"
(cd build && ctest --output-on-failure)
```

On macOS use an installed CMake (or the one `tools/macos/get-cmake.sh`
prints); the configure step also builds wxWidgets and SDL3 if needed, and
`sysctl -n hw.ncpu` gives the number of jobs.

`-DEO_BUILD_GUI=OFF` builds only the emulation core, the headless runner
and the tests, without wxWidgets or SDL3.
`-DCMAKE_OSX_ARCHITECTURES=arm64` (or `x86_64`) builds for one kind of Mac
only.

The build tree is relocatable. A program built in `build/` (or
`build-x64\`) finds its ROMs and other data in the tree's `src/` folder,
wherever the tree is moved to. `EightyOnePlus.app` is self-contained: the ROMs, examples and documentation
are kept up to date in its `Contents/Resources` at each build.

## Installing

### Linux

Packages are the preferred way to install:

- **Slackware:** `packages/Slackware/EightyOnePlus.SlackBuild` builds an
  `EightyOnePlus` package (see `packages/Slackware/README`).
- **Debian**, **Ubuntu** and **Raspberry Pi OS:** `packages/Debian/build-deb.sh`
  builds an `eightyoneplus` .deb (see `packages/Debian/README`).
  It also needs `sudo apt install devscripts equivs`, as does the Mint
  script.
- **Linux Mint 27:** `packages/Mint/build-deb.sh` builds an `eightyoneplus`
  .deb (see `packages/Mint/README`).
- **Arch Linux:** `packages/Arch/build-pkg.sh` builds and installs an
  `eightyoneplus` package with makepkg (see `packages/Arch/README`).

Each script builds the source tree it lives in, as it is on disk; no
source tarball is needed. All of them install the program as `/usr/bin/eightyoneplus`. Its ROMs, documentation
and examples go to `/usr/share/eightyoneplus`, and a desktop menu entry with an
icon is added.

Or, without installing anything, `packages/AppImage/make-appimage.sh`
builds `EightyOnePlus-1.41.000-x86_64.AppImage`, one file with wxWidgets
and SDL3 linked in, that runs on most distributions; on ARM64 it builds
`EightyOnePlus-1.41.000-aarch64.AppImage`, which runs on distributions as new
as the one it was built on (see `packages/AppImage/README`).

To install without a package:

```sh
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr -DEO_DATADIR=/usr/share/eightyoneplus
cmake --build build -j"$(nproc)"
sudo cmake --install build
```

### macOS

`packages/macOS/make-dmg.sh` builds a release `EightyOnePlus-1.41.000.dmg`;
open it and drag EightyOne+ to Applications (see `packages/macOS/README`,
also for signing). Or copy `build/EightyOnePlus.app` to `/Applications`.

### Windows

`packages\Windows\make-zip.ps1` builds a release
`EightyOnePlus-1.41.000-windows-x64.zip` (`-Arch arm64`: `...-windows-arm64.zip`),
a portable folder with `EightyOnePlus.exe` and its ROMs, examples and
documentation. Unpack it anywhere and run `EightyOnePlus.exe`; nothing
needs installing. Or `packages\Windows\make-msi.ps1` builds
`EightyOnePlus-1.41.000-windows-x64.msi` (or `-arm64`), an installer that asks
whether to install for all users or just for you, adds a Start menu entry
(and, if you like, a desktop one) and can be uninstalled from Settings > Apps.
See `packages/Windows/README`.

The program and the installer are not signed, so the first time a downloaded copy is run,
SmartScreen warns "Windows protected your PC": click **More info**, then
**Run anyway**. Or, before unpacking, right-click the zip, choose
Properties, tick **Unblock** and click OK. On Windows 11 with Smart App
Control on, unsigned programs are refused outright; it can be turned off
in Windows Security > App & browser control.

## Running

```sh
eightyoneplus [FILE ...]
```

`FILE` can be a tape, program, BASIC listing, snapshot, disk image
(floppy drive A), microdrive cartridge (microdrive 1), hard disk image
(hard disk 0), debugger symbol file (.sym, .map) or .zip archive; a disk
needs a machine with that kind of drive (Options > Hardware). You can
also drop files on the window. The menus and keyboard shortcuts are
those of the original EightyOne. Esc toggles full screen.

On Windows, run `EightyOnePlus.exe`, or drop files on its window; from a
command prompt: `EightyOnePlus.exe FILE ...`.

On macOS, open EightyOne+ from Applications, or drop files on its window or
Dock icon; from a terminal: `open -a EightyOnePlus FILE ...`. The Mac
differences:

- **Keys:** the Control key is the emulator's Ctrl and Option its Alt.
  Command is kept for menu shortcuts. On laptops, F1-F12 may need the fn
  key.
- **Menus:** Quit (Command-Q) and About EightyOne are in the EightyOne+
  application menu.

Other details:

- **Settings:** `~/.config/EightyOnePlus/EightyOne.ini`, on macOS
  `~/Library/Application Support/EightyOnePlus/EightyOne.ini`, on Windows
  `%APPDATA%\EightyOnePlus\EightyOne.ini`
  (`$XDG_CONFIG_HOME` is honoured when set). The first run also puts writable copies of the example programs
  there, along with the non-volatile memory images and the ZXpand SD card.
- **Data directory:** set `$EIGHTYONE_DATADIR` to use ROMs from another
  directory (one containing `ROMs/`).
- **Serial ports** (Interface 1 or TS2050 RS232): on Linux your user must
  be in the `dialout` group; on macOS the `/dev/cu.*` devices are offered,
  e.g. USB serial adapters; on Windows the COM ports. The Interface 1
  network (TCP) works on all of them.
- **Wayland** (Linux): the program runs through XWayland, because Wayland
  does not let a program place its windows (the keyboard map's companion
  windows follow it); a `GDK_BACKEND` of your own is kept.
- **Crashes:** if the emulator crashes, it writes a report, `crash.log`, to
  the settings directory (on Windows also a minidump, `crash.dmp`).

There is also a GUI-less runner, used for testing:

```sh
build/eightyoneplus-headless --machine zx81 --frames 250 --type "p2+2|" --ppm out.ppm
```

## Source layout

| Path | Contents |
|---|---|
| `src/` | The upstream EightyOne 1.41 sources, nearly unchanged. Port-only edits are marked `#ifdef EO_LINUX_PORT` (on macOS too); macOS-only code uses `__APPLE__` / `__WXOSX__`. Also holds the ROMs, documentation and examples. |
| `port/compat/` | A minimal VCL and Win32 for the upstream code: controls as plain data, GDI drawing, INI files, serial ports and sockets. `case-aliases/` holds headers upstream includes with another case (Linux only); `win/` the few POSIX calls the core needs on Windows. |
| `port/gui/` | The wxWidgets front end: the main window, the display, menus, the window for each upstream form, SDL3 sound and game controllers |
| `port/core/` | Emulator start-up, the frame loop, display rendering and tape helpers |
| `port/forms/`, `port/facade/` | The ported main-window menu handlers, and headers that stand in for upstream ones |
| `port/host/` | The interface between the emulation core and its front end |
| `port/tests/` | The regression tests run by `ctest` |
| `tools/` | Build-time generators. `dfm2cpp.py` turns the forms' .dfm files into C++. `keyboards/` holds the scans and photos of real keyboards and the scripts that made the keyboard map's pictures (`port/resources/keyboards/`, PNG). |
| `tools/linux/` | `build-deps.sh` builds wxWidgets and SDL3 as static libraries into `deps/` for the AppImage |
| `tools/macos/` | `build-deps.sh` builds wxWidgets and SDL3 into `deps/`; `get-cmake.sh` finds or downloads CMake |
| `tools/windows/` | `get-toolchain.ps1` installs Visual Studio's C++ tools, Python and Git; `build-deps.ps1` builds zlib, wxWidgets and SDL3 into `deps\`; `vsenv.ps1` sets up Visual Studio's compiler |
| `packages/` | Slackware, Debian (and Ubuntu, Raspberry Pi OS), Linux Mint and Arch Linux packaging; the AppImage (`packages/AppImage/make-appimage.sh`); the macOS disk image (`packages/macOS/make-dmg.sh`); the Windows zips and installers (`packages/Windows/make-zip.ps1`, `make-msi.ps1`); licences |
| `.github/workflows/` | The CI: every push built and tested on Linux (x86_64, ARM64), macOS and Windows (x64, ARM64) |

[PORTING.md](PORTING.md) describes the port in detail, feature by feature,
with its design decisions and what is still missing.

## Status

Every menu item of the original EightyOne is available. Known gaps:

- No MIDI output.
- Physical drives can't be passed through to the IDE interfaces; image
  files work.
- Display modes are not switched for full screen; the picture is scaled
  instead.

## License

EightyOne is free software under the **GNU General Public License, version 2
or later** (see `src/gpl.txt`). The port is under the same licence. On
macOS and Windows, and in the AppImage, wxWidgets (wxWindows Library Licence)
and SDL3 (zlib licence) are linked into the program; see
`packages/macOS/LICENSES.txt` (also in the AppImage) and
`packages/Windows/LICENSES.txt`.

- EightyOne: © 2003-2008 Michael D Wynne, © 2011-2025 Charlie Robson and Paul
  Farrow. Upstream: <https://sourceforge.net/projects/eightyone-sinclair-emulator>
- Bundled third-party code keeps its own licence. This includes libdsk and
  lib765 by John Elliott, the Z80 core from Fuse by Philip Kendall, and the
  AY code from Z81 by Russell Marks.
- The ROM images are those distributed with EightyOne. Their copyright stays
  with their owners.
- The port to Linux, macOS and Windows: © 2026-2027 Antonio Leal.
