# Upstream issues

EightyOne+ shares most of its code with EightyOne 1.41, so the issues
reported for EightyOne
([github.com/charlierobson/EightyOne/issues](https://github.com/charlierobson/EightyOne/issues))
may apply to it as well.  I go through them one by one.  For each issue I
first check whether it really is a fault in EightyOne+, then I decide
what to do.  This file records each issue and the decision.

When I started on 2026-12-10, upstream had 48 issues, numbered 1 to 137
(open and closed).

## Reviewed

### #137 ZXPand+ emulation error

<https://github.com/charlierobson/EightyOne/issues/137> (open, 2026-06-23)

**The issue:** when the ZX81 asks the emulated ZXpand to delete a file or
an empty folder on the SD card (ZXpand Commander, or the API call
`api_fileop` with A=1), EightyOne answers with error 0x47, "access
denied".  The real ZXpand+ deletes it.  Upstream's comment puts it down
to `f_unlink` in `src/zxpand/ff.cpp`: it calls the POSIX `stat`, which
does not work well with their older compiler on newer versions of
Windows.  They saw the error only for an empty folder.

**In EightyOne+:** I called the ZXpand's own `f_unlink` from the core
tests, the same path the ZX81's request takes, on Linux, macOS and
Windows 11 x64.  The results were the same on all three:

| Deleting | Result | What is left |
|---|---|---|
| a file | 0, done | the file is gone |
| an empty folder | 0, done | the folder is gone |
| a folder with a file in it | 7 (0x47 to the ZX81), "denied" | the folder is kept, as a FAT card also refuses it |

The fault is in upstream's Windows build (C++Builder and its `stat`), not
in the code we share: EightyOne+ is built with today's compilers (GCC,
Clang, MSVC 2022), and deleting works.

**Decision:** no change.

## Still to review

#1-#34, #36-#41, #43, #51, #130-#132, #135, #136.
