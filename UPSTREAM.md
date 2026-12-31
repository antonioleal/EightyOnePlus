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
(open and closed).  The two newer ones, #138 and #140, are my own reports
of faults found here (see "Faults found in EightyOne+" and #31).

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

### #131 User unable to get joysticks to work on v1.41

<https://github.com/charlierobson/EightyOne/issues/131> (open, 2026-03-19)

**Labels:** none

**The issue:** a user (Spinnetti, in the
[forum thread](https://www.sinclairzxworld.com/viewtopic.php?p=62139#p62139)
the issue points to) cannot use his game pad in EightyOne on a new
Windows PC: Windows sees the pad and its buttons, EightyOne reacts to
nothing, with every joystick option of 1.41 tried.  Not 1.41 after all:
1.40, with a fresh .ini, fails the same way on the new PC, while 1.40
works on his old laptop (a ZX81 with WRX and ZONX, his own game).

**In EightyOne+:** I read the code; I could not test his pad.  Upstream
(1.40 and 1.41 alike, `src/Joystick/Joystick.cpp`) reads controllers
with the old Windows multimedia joystick API (`joyGetPosEx`).  Three
things there can make a pad that Windows sees look dead or stuck:

| In upstream | Effect |
|---|---|
| The POV hat is not read (no `JOY_RETURNPOV`) | a D-pad that the pad reports as a hat, as many modern pads do, moves nothing; only the sticks and buttons count |
| The second stick's axes (Z, R) are read as directions too | on a pad without them, both limits work out as 0, and a reading of 0 would hold left and right (or up and down) at once (not confirmed) |
| 1.40 reads only the first two joystick numbers | a pad Windows numbers higher is not seen (1.41 offers 16) |

None of this is in EightyOne+: on Linux, macOS and Windows,
`port/gui/gamepads.cpp` reads controllers through SDL3 and gives them to
upstream's code in the old API's form.  A known gamepad's D-pad counts
as directions (any other joystick's first hat too), a missing axis reads
as centred, controllers are numbered as SDL finds them, plugging one in
or out updates the menus, and a saved choice of controller survives a
restart.  (1.41 also keeps "no controller" as -1 in a plain `char`;
EightyOne+ compiles with signed `char` everywhere, so that holds on ARM
Linux too.)  The core tests read a controller through upstream's
ReadJoystick1, `eo-gamepad-tests` drives an SDL virtual gamepad (its
D-pad included), and a USB joystick (Competition Pro) works by hand on
all four systems.  A pad whose D-pad is a hat I have not tried by hand.

**Decision:** no change (2026-12-13).  The fault is in upstream's Windows
joystick code since before 1.41; EightyOne+ reads controllers through
SDL3.

### #130 Provide ability to map joystick controls to emulator inputs

<https://github.com/charlierobson/EightyOne/issues/130> (open, 2025-07-23)

**Labels:** none

**The issue:** a feature request: let the user choose which button of a
game controller does what, as other emulators (Spectaculator) do, for
example for a Mega Drive pad on a USB adapter.  Today any of the first
ten buttons is fire, and the sticks and D-pad are the directions.

**In EightyOne+:** the same as in EightyOne 1.41; not a fault.

**Decision:** no change (2026-12-13).  A feature request: I wait for the
feature to appear in EightyOne upstream, then take it from there.

### #51 Inaccurate AY sound noise emulation

<https://github.com/charlierobson/EightyOne/issues/51> (closed, 2024-12-31)

**Labels:** bug, Spectrum 128K

**The issue:** two faults of the AY sound chip, with a test program:
an AY channel at volume 1, 2 or 3 is silent; and noise is heard on a
channel whose noise is switched off in the mixer (register 7).  Upstream
closed it on 2025-01-22.

**In EightyOne+:** the second fault was fixed before 1.41 (upstream pull
request [#67](https://github.com/charlierobson/EightyOne/pull/67),
commit 2c86b42: noise generated apart from the tones): all of it is in
our sources.  The first was not.  The 16 volume levels, 3 dB apart on a
scale of 0 to 31, were rounded to whole numbers: volumes 1 to 3 came out as 0, and 4 to 6
the same.  Measured in the core tests, on a Spectrum 128K, a tone on
channel A (peak to peak, at the host):

| AY volume | 0 | 1 | 2 | 3 | 4 | 15 |
|---|---|---|---|---|---|---|
| Before | 0 | 0 | 0 | 0 | 0 | 7680 |
| After | 0 | 60 | 86 | 120 | 170 | 7680 |

Upstream fixed it in pull request
[#123](https://github.com/charlierobson/EightyOne/pull/123), merged on
2025-03-04, the day after the 1.41 release.

**Decision:** fixed (2026-12-13), with pull request #123's three commits
(below), applied unchanged to `src/sound/sound.cpp` and `sound.h`: the
AY's levels kept as fractions, its output scaled to 16 bits.  The
beeper, speech and SpecDrum sound as before (the same arithmetic,
rearranged).  The core tests (`ay-volume`) play a tone at volumes 0 to 4
and 15 and check each is louder than the one before.

### #41 ZX80/ZX81 Inverse Video mode is dull white on black, not bright white on black

<https://github.com/charlierobson/EightyOne/issues/41> (open, 2021-07-21)

**Labels:** bug, ZX80, ZX81

**The issue:** with View > Inverse Video, a ZX80 or ZX81 shows dull
white on black; it should be bright white on black.  The Spectrum should
stay dull white on black.

**In EightyOne+:** the same.  The ZX80 and ZX81 draw black ink (colour
0) on bright white paper (colour 15).  Inverse Video (`src/Artifacts_.cpp`)
swaps black and white but keeps each colour's brightness, so the ink
became white (7), not bright white.  The Spectrum's paper is white (7),
so its inverse is right.  Measured in the core tests (the screen's
colours, paper / ink):

| Machine | Normal | Inverse before | Inverse after |
|---|---|---|---|
| ZX81 | FFFFFF / 000000 | 000000 / C3C3C3 | 000000 / FFFFFF |
| ZX80 | FFFFFF / 000000 | 000000 / C3C3C3 | 000000 / FFFFFF |
| Spectrum 48K | C3C3C3 / 000000 | 000000 / C3C3C3 | 000000 / C3C3C3 |

Upstream's code is unchanged.

**Decision:** fixed (2026-12-13), in `src/Artifacts_.cpp`: under Inverse
Video, black becomes bright white on the ZX80, ZX81 and the machines
built on them (TS1000, TS1500, Lambda, ZX97 Lite, R470, TK85); the
Spectrum and the Jupiter Ace keep upstream's rule.  The Vibrant colours
now take their brightness from the inverted colour (the same as before
for every other colour).  On the Lambda, which draws white on black,
the inverse paper is now bright white.  The core tests
(`inverse-video`) check that paper and ink swap on the ZX81, ZX80 and
Spectrum 48K.

### #40 Strange Microdrive behaviour

<https://github.com/charlierobson/EightyOne/issues/40> (closed, 2021-07-20)

**Labels:** bug, Spectrum, Spectrum 128K

**The issue:** on a Spectrum with the Interface 1, a program that formats
a cartridge and copies files from tape to it fails, with a tape in the
Tape Manager.  The closing comment (2021-09-02) names two faults: the
cartridge grew when written back to its `.mdr` file (junk blocks were
added; fixed then, only valid blocks are written), and reading a
Microdrive could start the Tape Manager when auto start/stop is on (the
workaround given: switch auto start/stop and flash loading off).

**In EightyOne+:** the first is fixed (`MDVSaveFile`, `src/Interface1.cpp`).
The second was not, in 1.41 or since.  Upstream's tape detector
(`SPECLoadCheck`, `src/Spectrum/spec48.cpp`) starts the tape when the
Spectrum loops reading the keyboard port with one register counting, as
the ROM's tape loader does; the Interface 1 ROM's microdrive routines
have such a loop (at 1642h).  Measured in the core tests on a Spectrum
48K (FORMAT, SAVE * and CAT, a tape in the deck):

| Tape Manager | Tape after FORMAT and SAVE * |
|---|---|
| flash load, auto start/stop | played to the end |
| real-time load, auto start/stop | moved on three blocks (1 to 4 of 12) |
| flash load, no auto start/stop | not moved |

**Decision:** fixed (2026-12-13), in `SPECLoadCheck`: the tape is not
started while the Interface 1 ROM is paged in (the tape is always loaded
by the Spectrum's own ROM).  The core tests (`interface1`) now FORMAT,
SAVE * and CAT with a tape in the deck (flash load, auto start/stop on),
check the tape has not moved and the cartridge file keeps its size, then
LOAD "" from the tape.

### #38 Auto-load for the ZX81 does not work if 60Hz frame rate is selected

<https://github.com/charlierobson/EightyOne/issues/38> (closed, 2019-02-19)

**Labels:** bug, ZX81

**The issue:** with the ZX81 set to 60 Hz, auto-load (inserting a tape
with auto-load on) did not load the program.  Closed upstream in 2021:
"Fixed some revisions ago".

**In EightyOne+:** fixed, as in EightyOne 1.41: its auto-load
(port/core/tape.cpp, upstream's TForm1::DoAutoLoad) steps once a frame at
60 Hz and every other frame at 50 Hz.  Checked: at 60 Hz the ZX81 is
reset, LOAD "" is typed, the program loads (flash and real-time) and the
tape stops; then I typed RUN and other keys by hand, and they work as
usual.

**Decision:** no change (2026-12-13).

### #39 Application icon is corrupted

<https://github.com/charlierobson/EightyOne/issues/39> (closed, 2021-01-26)

**Labels:** none

**The issue:** the icon's author reports that EightyOne's application
icon (Source/icons/zx81.ico) got corrupted, the white and transparent
areas mixed up so the keyboard lacks its white keys, and attaches the
original.

**In EightyOne+:** not used.  EightyOne+ has its own application icon,
one of the project's PNGs (port/resources/).

**Decision:** no change (2026-12-13).

### #36 Timex 2048 Hi-Color Mode Displaying Incorrectly

<https://github.com/charlierobson/EightyOne/issues/36> (closed, 2018-08-11)

**Labels:** bug

**The issue:** someone writing a TC2048 game saw the hi-colour mode show
every colour as BRIGHT 1, never the darker shades.  Closed upstream the
next day as not a bug: the shades are there, but the TV brightness has to
be set low to tell them apart, and Vibrant Colours makes that worse.

**In EightyOne+:** not a fault.  Hi-colour mode reads the BRIGHT bit of
each 8x1 colour byte just as normal mode reads it from the attributes
(src/Spectrum/spec48.cpp).  In the core tests, on a TC2048 with the
default TV settings, I switched hi-colour on with OUT (255),2, gave the
32 columns papers 0 to 7, BRIGHT 0 and BRIGHT 1 in turn, and read the
picture: the dark shades come out at C3h, the bright ones at FFh, and
the colours are the same as in normal mode with the same attributes.

**Decision:** no change (2026-12-29).

### #31 Inaccurate timing of audio

<https://github.com/charlierobson/EightyOne/issues/31> (closed, 2018-02-17)

**Labels:** bug, Spectrum, Spectrum 128K

**The issue:** "The inaccuracy of the emulator's timing can result in
distortion of audio output from the Spectrum."  No program or steps.
Closed upstream: "This issue was resolved by Mike."

**In EightyOne+:** the pitch is right, but a steady beeper tone jumped
about once a second.  In the core tests a 48K program turned the speaker
over every 3358 T-states (520 Hz), and an AY tone played on the 128K
(439.8 Hz); I measured each period of the sound (44100 samples a second):

| Tone | Expected | Mean | Periods |
|---|---|---|---|
| Beeper, before | 84.76 samples | 84.78 | 81.9 to 87.9 (8 of 2600 off by 3) |
| Beeper, after | 84.76 samples | 84.78 | 84.2 to 85.0 |
| AY | 100.27 samples | 100.27 | 99.9 to 101.1 |

(The beeper's mean is a little long because OUT waits for the ULA.)  The
odd periods all crossed from one frame into the next.  At the end of
each Spectrum frame, `spec48_do_scanline` (`src/Spectrum/spec48.cpp`)
dropped the T-states the last instruction had run past it, so the
Spectrum's frames were a few T-states longer than 69888 and drifted
against the emulator's 50 frames a second.  About every 37 frames one of
those ran a scanline (224 T-states) short or long.  The sound takes 882
samples a frame and places the beeper's changes by T-state, so that
frame's sound was stretched or squeezed by 3 samples (68 µs), heard as a
faint tick on a held note.  The AY keeps its own time and was not
affected.  Upstream's code is unchanged.

**Decision:** fixed (2026-12-29), in `src/Spectrum/spec48.cpp`: the new
frame starts with the T-states already run into it, as on the real
machine, where every frame is exactly 69888 T-states (the interrupt is
flagged there, as `fts` is no longer 0).  It applies to every Spectrum
model.  The pictures CI checks are unchanged.  The core tests
(`audio-pitch`) check both tones' pitch and that every period is steady.

**Reported** upstream as issue #140 (2026-12-30).  Upstream's open pull
request #129 reworks the Spectrum's frame timing (2a203d5): to be
rechecked when it is merged.

### #29 Cannot save to or load from Tape Manager from ZX80 running the ZX81 ROM

<https://github.com/charlierobson/EightyOne/issues/29> (closed, 2018-02-17)

**Labels:** bug, ZX80

**The issue:** a ZX80 could be upgraded with the ZX81 ROM, but with that
ROM fitted, SAVE and LOAD did not use the Tape Manager.  Closed upstream:
"Fixed some revisions ago".

**In EightyOne+:** works.  The tape traps (`InitPatches`,
`src/zx81/rompatch.cpp`) give a ZX80 fitted with any of the three ZX81
ROM editions the ZX81's traps, and they are set up after the machine
has started and the ROM's CRC is known (`src/HW_.cpp`).  In the core
tests, on a ZX80 with `zx81.edition3.rom`, I typed `10 PRINT 42` and
`SAVE "T"`: the program was recorded in the Tape Manager's deck and
written out as a .p file.  After a power cycle, the .p file loaded back
(auto-load) both with flash load and in real time, and RUN printed 42
with report 0/10.

**Decision:** no change (2026-12-30).

### #27 Shadowing of RAM/ROM not implemented correctly

<https://github.com/charlierobson/EightyOne/issues/27> (closed, 2018-02-17)

**Labels:** bug, ZX80, ZX81

**The issue:** reported on the Sinclair ZX World forum: with the
H4th/Tree-Forth ROM, `MEM .` reported 31344 bytes free where it should
be 14976, perhaps because the RAM's mirrors in the unused parts of the
memory map were wrong.  Closed upstream: "Fixed some revisions ago".

**In EightyOne+:** works.  With the 16K RAM pack, `src/zx81/zx81.cpp`
mirrors the RAM at 48-64K and the ROM at 32-48K, as on the real ZX81,
so the free RAM the Forth finds ends at 32K.  In the core tests, on a
ZX81 with the default 16K RAM pack, I started both Forth ROMs in
`src/ROMs/Replacement Operating Systems` (`zx81-forth.rom`, ZX81-Forth
by David Husband, and `tree-forth.rom`, Tree-Forth by Tree Systems),
typed `MEM .` and read the screen: both print `14976 OK`.

**Decision:** no change (2026-12-30).

### #23 QL emulation is incomplete and non-operational

<https://github.com/charlierobson/EightyOne/issues/23> (closed, 2018-02-17)

**Labels:** bug, question, QL

**The issue:** the Sinclair QL emulation did not work (the author of
ZEsarUX tried to reuse it and gave up), and the QL should perhaps be
hidden in the Hardware window until it did.  Closed upstream after the
QL option was removed, "although the faulty emulation code still
remains".

**In EightyOne+:** nothing to do.  There is no QL here: no QL machine
in the Hardware window, and no QL or 68000 code in the sources (I
searched the whole tree).  Upstream's current tree has none left either.

**Decision:** no change (2026-12-30).

### #10 Reset does not occur after change hardware settings if another tab switched to

<https://github.com/charlierobson/EightyOne/issues/10> (closed, 2018-02-17)

**Labels:** bug

**The issue:** after changing the machine in the Hardware window, then
switching to another tab and changing something there, the new machine
was not reset.  Closed upstream: could not be reproduced, "no defect
found".

**In EightyOne+:** works.  Switching tabs has no handler of its own in
the Hardware window (`src/HW_.cpp`), and the flag that asks for the
reset only ever gets set by later changes (`UpdateApplyButton`), never
cleared, until OK or Apply has done it (or the window is opened again,
or Restore is pressed).  In the core tests, starting on a ZX81, I
opened the window, chose the Spectrum 48K on the Sinclair tab, switched
to the Timex tab, then changed Protect ROM on the Advanced Settings tab
and pressed OK; and the same with the Protect ROM change made first.
Both times the machine became a Spectrum and started its ROM, and the
Protect ROM change was kept.

**Decision:** no change (2026-12-30).

### #9 Prevent creation of a RS232 output file for non-Spectrum configurations

<https://github.com/charlierobson/EightyOne/issues/9> (open, 2018-02-17)

**Labels:** bug

**The issue:** with the Interface 1's RS232 set to write to a file,
EightyOne writes that file each time it starts, even when the machine
is no longer a Spectrum.  Upstream noted that fixing it would take some
restructuring: the Interface 1 settings are loaded before the machine
type, and setting up the Interface 1 creates the file.

**In EightyOne+:** the same fault, and worse than it sounds: the file
is opened with "wb", so each start emptied it, and a previous session's
RS232 output was lost just by starting the program, on any machine.
In the core tests, on a ZX81 with the RS232 set to a file holding 10
bytes, the file was empty after a restart.  The cause is in
`src/Interface1.cpp`: at start-up `LoadSettings` applies the settings
through `OKClick`, which opened the output file straight away.

**Decision:** fixed (2026-12-30), in `src/Interface1.cpp` and
`src/Interface1.h`, without the restructuring: applying the settings
only remembers the output file's name, and the file is created (afresh,
as before) when the Interface 1 sends its first byte.  So a ZX81, or a
Spectrum that never uses the RS232, leaves the file alone.  The same
for the LPT ports, which use the same file code.  The input file is
still opened at once, as reading it changes nothing.  The core tests
(`if1-output-file`) check that start-up and OK leave the file as it was,
and that the first bytes sent start it afresh.

### #7 An exception can be thrown when closing the emulator while loading is in progress

<https://github.com/charlierobson/EightyOne/issues/7> (open, 2018-02-17)

**Labels:** bug

**The issue:** closing the emulator while a program is loading can
sometimes throw an exception.  No steps.  A comment in 2026: not seen
since before version 1.40.

**In EightyOne+:** not seen.  Closing the main window stops the
emulation's timer first and then shuts the machine down
(`port/gui/mainframe.cpp`, `OnClose`), all on the one thread that runs
the emulation, so no frame can run half-way through the shutdown, and
the sound is pushed to SDL from that thread (no callback reaches into
the emulator).  In the core tests, I closed (the shutdown the window
does) in the middle of real-time loads of a ZX81 .p, a Spectrum .tap
and a ZX81 .wav, three times each at different points, and started
again each time: no failure, and AddressSanitizer saw nothing in the
shutdown.  (It did find a few small memory faults elsewhere, in the tape
player and the ZX81's display, that have nothing to do with closing.)

**Decision:** no change (2026-12-30).

### #4 Emulator sometimes locks up while debugging

<https://github.com/charlierobson/EightyOne/issues/4> (open, 2018-02-17)

**Labels:** bug

**The issue:** after a lot of stepping, mostly with Skip NMI and Skip
INT both ticked, the emulator stops responding to the debugger's Run
button and only recovers when the Debug window is closed.

**In EightyOne+:** the same, and reproduced in the core tests on a
ZX81 in SLOW mode with both boxes ticked: of 3000 steps, about two
thirds stopped in the display file (8000h and up) rather than in the
program, a step could take 2750 frames (nearly a minute) with nothing
shown, and Run seemed to do nothing.  The causes, in
`src/DebugWin/Debug.cpp`:

- A skip ends when the PC gets back to the return address saved at
  0066h or 0038h.  The ZX81's display NMI waits at a HALT that the next
  NMI interrupts, and that NMI replaced the saved return address, so
  the skip ended inside the NMI routine.
- The ZX81's last display INT of a frame drops its return address
  (`POP HL`) and returns elsewhere (`RET Z`).  The saved address was
  never reached, so everything until the next frame's display ran
  unseen, and the step ended in the display file.
- A step skipping an interrupt ran at single-step pace, one instruction
  a frame, so skipping one display took minutes.
- During such a step the window still showed Run.  Clicking it stopped
  the emulation but left the step pending, so the next click ran one
  instruction and stopped again.  Closing the window clears the single
  step, which is why that recovered.

**Decision:** fixed (2026-12-30), in `src/DebugWin/Debug.cpp` and
`src/DebugWin/Debug.h`: an NMI or INT during a skip keeps the first
one's return address; a skip also ends once the stack has gone past
that address (the SP is saved with it); a step that is skipping runs at
full speed; and Run drops a pending step and sets the single step back
to what Continuous says.  The core tests (`debugger`) step 3000 times
with both boxes ticked: no step stops in the display file, each ends
within 3 frames, and Run works at the first click during a step.

### #2 Performing a reset does not always turn off AY sound

<https://github.com/charlierobson/EightyOne/issues/2> (closed, 2018-02-17)

**Labels:** bug

**The issue:** a reset doesn't always stop the AY if it was playing.
Upstream closed it in 2018: the sound now stops on a hard reset.

**In EightyOne+:** checked in the core tests (a tone on the AY, then
the Control menu's own reset handlers) for the Spectrum 128, TS2068,
Spectrum 48 with ZonX and Fuller, ZX81 with Quicksilva and ZonX, and
the Ace's user AY.  Hard Reset (`HardReset1Click`, through
`Sound.InitDevices()`) silences every one.  Soft Reset silences only
the Spectrum 128's own AY, as upstream's code means it to (`if
(machine.aytype==AY_TYPE_SINCLAIR) Sound.AYReset();`): it is the RESET
line, and the ZX81's edge connector has no reset line for its add-ons.
Whether the TS2068's own AY should also go quiet on its RESET line, I
haven't been able to confirm, so I left it as upstream has it.

**Decision:** no change.

### #1 Load a ROM changes the keyboard

<https://github.com/charlierobson/EightyOne/issues/1> (closed, 2018-02-17)

**Labels:** bug

**The issue:** a report from a discussion group: sometimes loading a
ROM changes the keyboard, although the machine chosen is the ZX81.
Upstream closed it in 2019 as intended: a ZX80 given the ZX81 ROM (the
8K ROM upgrade) shows the ZX81 keyboard, as the keyboard should
reflect the ROM.

**In EightyOne+:** the same.  Help > Keyboard Map chooses the picture
from the ROM's CRC first (`src/Keyboard_.cpp`), and the machine only
for a ROM it doesn't know; the PC key mapping (`src/kb_.cpp`) follows
the machine.  Checked in the core tests: a ZX80 with the ZX81 ROM shows
the ZX81 keyboard without the ZX80's integral functions, and a ZX81
with the edition 1, 2 or 3 ROM shows the ZX81 keyboard.

**Decision:** no change.

## Issues still to review

Issues labelled enhancement are not reviewed.  None left (2026-12-30).

## Faults found in EightyOne+

Faults in the code EightyOne+ shares with EightyOne, found here; each
says whether and how I reported it upstream.

### EX (SP),HL with SP at FFFFh reads and writes past the end of memory

Found 2026-12-13.  EX (SP),HL, EX (SP),IX and EX (SP),IY exchange the
register with the two bytes at SP and SP+1.  Upstream's Z80 core
(`src/z80/z80_ops.c`, `src/z80/z80_ddfd.c`) passes `SP+1` as an int, so
with SP at FFFFh the second byte is read from and written to 10000h,
past the end of the 64K, instead of 0000h (a real Z80 wraps round; POP,
RET and the 16-bit loads do wrap here).  On the Spectrum the read uses a
fifth, missing, memory bank: a 48K Spectrum with the 128K's ROM chosen
(the Hardware dialog's Browse... accepts any ROM) runs into it within a
second and crashes; the write can overwrite other memory.

**Fixed** (2026-12-13): `(WORD)(SP+1)`.  The core tests
(`z80-stack-wrap`) run the three instructions with SP at FFFFh on a 48K
Spectrum: the low byte comes from FFFFh, the high one from 0000h.

**Reported** upstream as issue #138 (2026-12-13); upstream's open pull
request #129 says it fixes it too.

### Reads past the ends of tape buffers, and an overlapping copy

Found 2026-12-30, by running the core tests under AddressSanitizer
(while checking issue #7).  None had a visible effect here, but reading
outside a buffer can crash, and a `memcpy` whose source and destination
overlap may copy garbage, depending on the system:

- `src/tzx/tzxEventGeneral.cpp` (the player for TZX "generalized data"
  blocks, which .p files load through): in real time, the first byte
  was read together with the byte before the block (`data` starts one
  byte early; that byte's value was never used); each pulse list was
  read one entry past its end before its count was checked; and the
  byte after the block's last was read before the end was noticed.
- `src/tzx/tzxEventTurbo.cpp` (standard, turbo and pure data blocks):
  the byte after the block's last was read before the end was noticed.
- `src/tzx/tzxEditGeneral.cpp` (Tape Manager > Edit Block, generalized
  data): the pulse after each symbol's last was read.
- `src/zx81/zx81.cpp`: when a VSync pulse ends before the line's HSync,
  the line's pixels are moved along it with `memcpy`, and the two
  ranges overlap.

**Fixed** (2026-12-30): each read only where there is data (the count
or the end checked first), and `memmove` for the overlapping copy.  The
tapes load as before: the core tests pass, the pictures CI checks are
unchanged, and under AddressSanitizer the whole core test suite now
runs clean.  I sent the same fixes upstream as PR #139
(https://github.com/charlierobson/EightyOne/pull/139).

### Port reads fall through to the next port's device (Jupiter Ace, ZX81)

Found 2026-12-31, while auditing the compiler's warnings (GCC's
`-Wimplicit-fallthrough`).  In the switches on the port's low byte, the
cases for an Interface that may not be fitted end in `if (fitted)
return ...;` with no `break`, so reading the port without the Interface
runs the next case:

- `src/Ace/ace.cpp`, `ReadInputPort` (upstream
  `Source/Ace/ace.cpp`, lines 327-340): 73h and 77h (TS2050), DDh (ACE
  User AY) and FBh (ZX Printer).  Port 73h without a TS2050 returns the
  AY's register when the ACE User AY or the Boldfield AY is fitted, or
  the ZX Printer's state, instead of the idle bus.
- `src/zx81/zx81.cpp`, `zx81_readport` (upstream `Source/zx81/zx81.cpp`,
  lines 1448-1466): 73h and 77h (TS2050) and BFh (ZX1541) fall into F5h,
  which toggles the beeper (heard on the Lambda with Beeper Sound on).

**Fixed** (2026-12-31): a `break` after each of those cases, as the
other cases there have.  Test "ace-port-reads": with the ACE User AY
fitted and no TS2050 or ZX Printer, ports 73h, 77h and FBh read the idle
bus (it fails without the fix).

Upstream's open PR #129 does not fix it: it turns the `return`s in the
Ace's switch into assignments to `data`, still without `break`s, so a
fitted TS2050's value at 73h would then be overwritten by a later
case's fitted device.

**Not reported yet** (draft ready, waiting for my OK).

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

### #123 Increased amplitude dynamic range of AY sound devices

<https://github.com/charlierobson/EightyOne/pull/123> (merged upstream,
2025-03-04, after the 1.41 release)

**What it holds:** three commits.  0e28e2d: the AY's volume levels as
fractions (no longer rounded), its output scaled to 16 bits.  7d5241f
and ae8d8a2: the beeper, speech and SpecDrum adjusted to that (at
7d5241f alone upstream does not compile; ae8d8a2 completes it).

**Taken:** all three, for issue #51 (2026-12-13).

## Pull requests still to consider

On hold (2026-12-30): none is taken for now.

- Merged upstream after the 1.41 release (2 March 2025), and apparently
  not in EightyOne+, which starts from that release:
  #124 Added Automatic Fullscreen mode selection,
  #125 Removed redundant sound initialization call,
  #126 Improved FullScreen window coverage and consistency,
  #127 Fixed fast load/save patch settings for Lambda 8300,
  #128 Fixed stuck keys when application loses focus.
- Open: #129 Fixed possible infinite loop when using DirectDraw video,
  #134 Frame improvements for Ace and Speccy.
