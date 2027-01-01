**EightyOne+ 1.41.000** is EightyOne 1.41, the Sinclair ZX80 / ZX81 / ZX Spectrum
emulator by Michael D Wynne, Charlie Robson and Paul Farrow, as a native
64-bit program for Linux, macOS and Windows, on Intel/AMD and ARM
processors.  It is not an official release of EightyOne.  See the
[README](https://github.com/antonioleal/EightyOnePlus#readme) for what it does.

This is the first release: EightyOne 1.41 with its fixes and the port's
(see [UPSTREAM.md](https://github.com/antonioleal/EightyOnePlus/blob/main/UPSTREAM.md)).

## Which file

- **Linux, x86_64** (most distributions from 2021 on: Ubuntu 22.04,
  Debian 12, Fedora 34, Slackware 15.0, Mint 21, Arch and later):
  `EightyOnePlus-1.41.000-x86_64.AppImage`.  Make it executable and run it
  (`chmod +x`, then `./EightyOnePlus-1.41.000-x86_64.AppImage`).
  [More](https://github.com/antonioleal/EightyOnePlus/blob/main/packages/AppImage/README)
- **macOS 11 or later, Apple Silicon and Intel**: `EightyOnePlus-1.41.000.dmg`.
  Open it and drag EightyOne+ to Applications.
- **Windows 10 or 11, x86_64**: `EightyOnePlus-1.41.000-windows-x64.msi`
  (installer) or `EightyOnePlus-1.41.000-windows-x64.zip` (portable: unpack
  anywhere, run EightyOnePlus.exe).
- **Windows 11, ARM64**: the same as `-windows-arm64.msi` and `-windows-arm64.zip`.
- **Linux ARM64** (Raspberry Pi OS and others), and the packages for
  Debian, Ubuntu, Mint, Arch and Slackware: built from the source, see the
  README's "Building" and "Installing".

`SHA256SUMS` holds the files' checksums (`sha256sum -c SHA256SUMS`).

## Not signed

I have no Apple Developer ID or Windows code-signing certificate, so the
first start asks once:

- **macOS**: Gatekeeper refuses it at first ("Apple could not verify...").
  On macOS 15 or later: try to open it once, then System Settings >
  Privacy & Security > "Open Anyway".  On macOS 11 to 14: right-click
  EightyOne+ in Applications, choose Open, and confirm.
  [More](https://github.com/antonioleal/EightyOnePlus/blob/main/packages/macOS/README)
- **Windows**: SmartScreen shows "Windows protected your PC": click "More
  info", then "Run anyway".  Smart App Control (Windows 11), when on,
  refuses unsigned programs.
  [More](https://github.com/antonioleal/EightyOnePlus/blob/main/packages/Windows/README)
