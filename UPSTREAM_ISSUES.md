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

### #136 Z80 Immediate Reads Fail in ZX81 Upper Memory

<https://github.com/charlierobson/EightyOne/issues/136> (open, 2026-04-27)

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

## Still to review

#1-#34, #36-#41, #43, #51, #130-#132, #135.
