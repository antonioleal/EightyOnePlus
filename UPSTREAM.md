# Upstream

EightyOne+ shares most of its code with EightyOne 1.41, so the issues
reported for EightyOne
([github.com/charlierobson/EightyOne/issues](https://github.com/charlierobson/EightyOne/issues))
may apply to it as well, and the pull requests sent to it may hold fixes
for EightyOne+ too.  I go through them one by one.  For each issue I
first check whether it really is a fault in EightyOne+, then I decide
what to do.  This file records each issue, its labels on GitHub (bug,
enhancement, ZX81, Spectrum, ...; the newer issues have none) and the
decision, and each pull request I considered and what I took from it.

When I started on 2026-12-10, upstream had 48 issues, numbered 1 to 137
(open and closed).

## Issues reviewed

### #137 ZXPand+ emulation error

<https://github.com/charlierobson/EightyOne/issues/137> (open, 2026-06-23)

**Labels:** none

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

### #136 Z80 Immediate Reads Fail in ZX81 Upper Memory

<https://github.com/charlierobson/EightyOne/issues/136> (open, 2026-04-27)

**Labels:** none

**The issue:** the Z80 core reads an instruction's immediate data (the
`n` of `ADD A,n`, the `nn` of `LD HL,nn`, an index offset `d`) with the
same function as the opcode itself, `opcode_fetch`.  On the ZX81 that
function also does the display trick of code run above 32K: a byte with
bit 6 clear is shown on the screen and the Z80 is given a NOP (0)
instead.  The real hardware does that only to opcode fetches (M1
cycles), not to the reads after them, so in a program running above 32K
an immediate value with bit 6 clear turns into 0.  Found by dr beep
(sinclairzxworld.com forum).  The suggested fix: read every byte that
is not an M1 fetch as data.

**In EightyOne+:** the same.  I ran small programs on the emulated ZX81
from the core tests:

| Program | Run at | A after (it was 1) | Right |
|---|---|---|---|
| `ADD A,05h` | 4100h (below 32K) | 06h | yes |
| `ADD A,05h` | C100h (above 32K) | 01h: 0 was added | **no** |
| `ADD A,45h` (bit 6 set) | C100h | 46h | yes |

In the code: `src/z80/z80_ops.c` and `src/z80/z80_ddfd.c` call
`opcode_fetch` 67 times; 5 of them are opcode fetches (the opcode, and
the second opcode after a CB, DD, ED or FD prefix), the other 62 read
operands.  Upstream has not fixed it (2026-12-12).

For the Spectrum and the Jupiter Ace the two functions are the same
(`spec48_opcode_fetch` and `spec48_readoperandbyte`, and the Ace's, both
just read memory), so the change does nothing there; the T-states are
counted apart from these functions.  Only the ZX81 family's
`zx81_opcode_fetch` differs.

**Decision:** fixed (2026-12-12).  The 62 operand reads use
`readoperandbyte` (as `CALL`, `JP` and `JR` already do); the 5 opcode
fetches stay.  That includes the last byte of DD CB d op and FD CB d op,
which the Z80 also reads as data.  The core tests run immediate
loads and maths above 32K on the ZX81 (`zx81-upper-operands`).

### #135 Spectrum Snapshot items missing

<https://github.com/charlierobson/EightyOne/issues/135> (open, 2026-04-05)

**Labels:** none

**The issue:** a Spectrum snapshot does not keep the SpecDrum setting,
and perhaps other things; the reporter asks for an analysis.

**In EightyOne+:** the same.  From the core tests I turned on the
SpecDrum and the uSpeech on a Spectrum 48K, saved a .z80 and a .sna,
turned both off and loaded: both stayed off, in both formats.

The .z80 format (version 3, which EightyOne writes) has fields for some
of the hardware, and EightyOne uses them; the rest has no place in it.
The .sna format keeps only the memory and the Z80's registers.

| Kept in a .z80 | Not kept |
|---|---|
| the model (16K, 48K, 128K, +2, +2A, +3, TC2048, TC2068, TS2068) | SpecDrum |
| ZX Interface 1 (and whether its ROM is paged in), DISCiPLE, +D | uSpeech |
| AY sound (Sinclair 128K or Fuller Box) and its registers | Kempston mouse |
| the joystick interface, and a programmable one's keys | the hard disk interfaces (divIDE, ZXCF, ...) |
| keyboard issue 2 | the 128 keypad |
| the 128K, +3 and Timex paging | the ZX Printer |
| SPECTRA (a zxsp extension of the format) and the Multiface's RAM | |

When a snapshot is loaded, the settings that are not kept stay as they
are, unless the snapshot is for another model: then the model's setup
in the hardware dialog turns the SpecDrum and the uSpeech off.

**Decision:** no change (2026-12-12).  It is the format's limit, not a
fault in the code: the .z80 has no field for these, and an EightyOne-only
field would make files that other emulators may misread.  Keeping them
would need another format, such as .szx, which has blocks for more of
this hardware: a larger piece of work, for later if wanted.

### #132 There is no sound with EightyOne version 1.41 under Windows 11

<https://github.com/charlierobson/EightyOne/issues/132> (open, 2026-03-19)

**Labels:** none

**The issue:** on every Spectrum model, most games and demos play no
music in EightyOne 1.41 (the tape noise is heard; 1.40 and the real
Spectrum play the music).  Not Windows 11 after all: upstream traced it
to the Spectrum's I/O ports ending in FDh (the 128K's AY sound chip at
FFFDh and BFFDh, the paging at 7FFDh, the +3's 1FFDh, its disk drive and
printer).  EightyOne decodes the whole high byte of the address, the
real hardware only some of its lines.  Music routines that write to the
AY with `OUTI` or `OTIR` (the Z80 decrements B before the output, so
`LD BC,FFFDh` + `OUTI` goes to port FEFDh) miss the AY.  Upstream's fix
is in pull request
[#133](https://github.com/charlierobson/EightyOne/pull/133) (open, not
merged): only A15-A12 of the high byte are decoded for these ports.  The
same pull request also changes the Z80's HALT and interrupt timing and
the ZX81 video, which are not part of this issue.

**In EightyOne+:** the same.  On a Spectrum 128K, from the core tests:

| Program | AY register selected | Right |
|---|---|---|
| `LD A,0Ah` `LD BC,FFFDh` `OUT (C),A` (port FFFDh) | 0Ah | yes |
| `LD BC,FFFDh` `LD HL,8100h` `OUTI` with 0Ah at 8100h (port FEFDh) | none (00h) | **no** |

**Decision:** fixed (2026-12-12), with only the port part of upstream's fix (its
commit 9f0efab, `src/Spectrum/spec48.cpp`): for ports ending in FDh,
the high byte is matched on A15-A12 (`& 0xF0`), when writing and when
reading.  Not the HALT and interrupt changes from the same pull request:
upstream has not merged them, and they change the ZX81's picture; they
can be reviewed on their own.  The core tests
(`spectrum-ay-ports`) select an AY register and write it with `OUTI`
(ports FEFDh and BEFDh) on the Spectrum 128K.

## Issues still to review

#1-#34, #36-#41, #43, #51, #130, #131.

## Pull requests considered

### #133 Relaxed IO port decoding of high-byte for 0xFD low-byte

<https://github.com/charlierobson/EightyOne/pull/133> (open, not merged,
2026-03-21)

**What it holds:** three commits.  9f0efab: the Spectrum's ports ending
in FDh decode only A15-A12 of the high byte (issue #132).  5fb84c5: the
Z80's HALT and interrupt timing (the PC after a HALT is fetched while
halted; no interrupt after a DD or FD prefix or an EI), the Spectrum
48K's interrupt position, and the ZX81's video to match.  69f0552: data
types in that ZX81 code.

**Taken:** 9f0efab only, for issue #132 (2026-12-12).  **Not taken:**
5fb84c5 and 69f0552: not part of issue #132, not merged upstream, and
they change the ZX81's picture; they can be reviewed on their own.

## Pull requests still to consider

- Merged upstream after the 1.41 release (2 March 2025), and apparently
  not in EightyOne+, which starts from that release:
  #124 Added Automatic Fullscreen mode selection,
  #125 Removed redundant sound initialization call,
  #126 Improved FullScreen window coverage and consistency,
  #127 Fixed fast load/save patch settings for Lambda 8300,
  #128 Fixed stuck keys when application loses focus.
- Open: #129 Fixed possible infinite loop when using DirectDraw video,
  #134 Frame improvements for Ace and Speccy.
