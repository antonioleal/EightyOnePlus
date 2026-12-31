/* EightyOne+ - emulator control API used by the front ends.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_EMULATOR_H
#define EO_EMULATOR_H

#include <string>

namespace eo {

// A path relative to the running program's directory made absolute
// (absolute paths are returned unchanged).  The programs keep their data
// directory relative to themselves, so the tree can be moved.
std::string FromProgramDir(const std::string& path);

// The running program's absolute path ("" if unknown).
std::string ProgramPath();

// The screen's size, for the display settings' resolution list (call
// before Initialise).
void SetScreenSize(int width, int height);

// Full screen as set in Options > Display Settings (FullScreen.cpp):
// stretched to the screen, or letterboxed with black or white bars.
struct FullScreenOptions
{
        bool stretch;
        bool whiteLetterbox;
};
FullScreenOptions GetFullScreenOptions();

// The main window's position and size, in the forms' units (dialogs place
// themselves relative to it, e.g. the memory block dialog).
void SetMainWindowGeometry(int left, int top, int width, int height);

// Fire the forms' timers that are due (TTimer).  Call often (every few ms).
void ServiceTimers();

// The host's game controllers changed (one plugged in or removed, see
// EO_SetJoystick): the joysticks are read again and the Control menu's
// controller lists rebuilt.
void JoysticksChanged();

// One-time start-up (TForm1 constructor + FormCreate upstream).
//   dataDir   - directory holding ROMs/, Examples/ ... (read-only is fine)
//   configDir - per-user directory for the INI file and NV memory
bool Initialise(const std::string& dataDir, const std::string& configDir);
// The splash screen shown while Initialise created the windows (unless
// View > Show Splash Screen is off); the GUI closes it a moment later.
bool SplashShown();
void CloseSplash();

// Select and power on a machine (MACHINE* / SPECCY* constants from
// zx81config.h).  An empty 'rom' selects the machine's default ROM.
bool SelectMachine(int machineType, int spectrumModel = 0, const std::string& rom = "");

// Reset button (TForm1::ResetZX811Click): Z80 and machine reset, memory
// kept.  PowerCycle() is Control > Hard Reset (TForm1::HardReset1Click):
// the machine re-initialised as if switched on, the sound devices (the
// AY) silenced too.
void Reset();
void PowerCycle();

// Emulate one video frame (TForm1::RunFrame upstream).  Calls
// IHost::FrameReady / AudioFrame as frames and sound become available.
void RunFrame();

// PC keyboard input, as Windows virtual-key codes (VK_* in
// port/compat/vkcodes.h; letters and digits are their ASCII upper-case
// codes).  The front end translates its toolkit's key events and should
// report Shift, Ctrl and Alt as their left/right codes (VK_LSHIFT ...).
void KeyDown(int vk);
void KeyUp(int vk);
void AllKeysUp();

// Emulated frames per second of the current machine (50 or 60).
int FramesPerSecond();

// Current machine (MACHINE* / SPECCY* constants from zx81config.h) and its
// display name as the hardware form reports it (e.g. "ZX81", "48K Spectrum").
int CurrentMachine();
int CurrentSpectrumModel();
std::string MachineName();

// Upstream's "Beeper Sound" option (F4): on the ZX80/ZX81 family the
// sound made by the video sync, as heard through a TV.
bool BeeperSound();
void SetBeeperSound(bool on);

// Visible border around the picture: BORDERNONE ... BORDERFULL
// (zx81config.h).  Changes the size of the frames passed to FrameReady.
int BorderSize();
void SetBorderSize(int size);

// Saves every form's settings to the INI file (unless they were just reset
// to the defaults) and stops the machine and the sound.
void Shutdown();

/* --------------------------------------------------------- option forms */

// Upstream's option windows (Options menu).  Showing one calls
// IHost::ShowForm with the form; the GUI presents it.
enum OptionsForm { FormHardware, FormKeyboard, FormSound, FormTapeManager };
void ToggleOptionsForm(OptionsForm form);

/* ------------------------------------------------------------- snapshots */

// .z81 (ZX80/ZX81 family), .ace (Jupiter Ace), .z80/.sna (Spectrum).
// Loading may switch the machine type.
bool LoadSnapshot(const std::string& path);
bool SaveSnapshot(const std::string& path);

/* ------------------------------------------------------------------ tape */

// Insert a tape image or program: .tzx .tap .p .o .81 .p81 .80 .t81 .a83
// (TZX deck), .wav .csw (WAV deck), or a BASIC listing .b80 .b81 .b82
// .bas .txt.  With auto-load on, the machine is reset and LOAD "" typed.
// A .p program's symbols come too, from <name>.p.sym or .p.map beside it.
bool InsertTape(const std::string& path);

// A .zip archive: extract the program, tape, listing or snapshot in it to
// the temporary folder and return its path ("" if there is none or the
// user cancelled the choice between several; TZipFile::ExpandZIP).
std::string ExpandZip(const std::string& path);

/* ---------------------------------------------------------------- drives */

// A disk image (.dsk .mgt .img .opd .opu .trd .lar) into floppy drive A, a
// microdrive cartridge (.mdr .mdv) into microdrive 1, or a hard disk image
// (.hdf .vhd) into hard disk 0: what upstream's main window does with a
// dropped file.  The machine must have that kind of drive (Options >
// Hardware).  'readOnly' for a floppy taken out of a zip (as the Drives
// window does).  (RZX recordings, which upstream also opens when dropped,
// are left out: upstream hides their menu, its playback being unfinished.)
enum DriveResult { DriveInserted, DriveNotADisk, DriveUnreadable, DriveNone };
DriveResult InsertDrive(const std::string& path, bool readOnly = false);

// A symbol file for the debugger, replacing the program's symbols: .sym
// ("hhhh NAME" lines: the address in hex, then the name) or .map (z88dk: "NAME = $xxxx ;
// ..."), as when dropped on upstream's main window.  False if it is
// neither or cannot be read.
bool LoadSymbols(const std::string& path);

// Empty TZX deck (and stop the WAV deck).
void EjectTape();

// Save the TZX deck (format chosen by extension: .tzx .tap .p .o .p81
// .t81), or the WAV deck if the extension is .wav.
bool SaveTape(const std::string& path);

// The TZX deck's (or, if active, the WAV deck's) buttons.
void TapePlay();
void TapeStop();
void TapeRewind();      // to the first block

struct TapeOptions
{
        bool flashLoad;   // ROM-trap loading/saving (instant)
        bool autoStart;   // start/stop the deck from the ROM's LOAD/SAVE
        bool autoLoad;    // reset and type LOAD "" when a tape is inserted
        bool sound;       // hear the tape
};
TapeOptions GetTapeOptions();
void SetTapeOptions(const TapeOptions& options);

struct TapeStatus
{
        bool wavDeck;         // the WAV deck is the active input
        bool playing;
        bool recording;
        int block;            // current TZX block (0-based)
        int blocks;           // number of TZX blocks
        std::string fileName;
};
TapeStatus GetTapeStatus();
// A TZX block's description as the tape manager lists it ("" if none).
std::string TapeBlockName(int block);

}

#endif
