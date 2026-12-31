/* EightyOne+ - emulator start-up, machine selection and the frame
 * loop.
 *
 * Start-up follows TForm1::TForm1 / TForm1::FormCreate (main_.cpp) and then
 * creates the upstream forms (port/forms); the hardware form (HW_.cpp,
 * compiled unchanged) configures and powers on the machine.  RunFrame() is
 * TForm1::RunFrame.  The eo:: functions are described in emulator.h.
 *
 * Based on main_.cpp and HW_.cpp, Copyright (C) 2003-2025 Michael D Wynne.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "emulator.h"

#include <ctype.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <dirent.h>
#ifndef _WIN32
#include <spawn.h>
#include <sys/wait.h>
#endif
#include <vector>

#ifndef _WIN32
extern "C" char** environ;
#endif

#include "vcl_model.h"
#include "zx81config.h"
#include "zx81.h"
#include "z80/Z80.H"
#include "Spectrum/spec48.h"
#include "Ace/ace.h"
#include "sound/sound.h"
#include "kbstatus.h"
#include "ide/ide.h"
#include "Digitalker/Digitalkdrv.h"
#include "RomCartridge/IF2RomCartridge.h"
#include "rompatch.h"
#include "HW_.h"
#include "main_.h"
#include "kb_.h"
#include "ZipFile_.h"
#include "FullScreen.h"
#include "WavFile.h"
#include "forms.h"
#include "tzx/TZXMan.h"
#include "TZXFILE.h"
#include "wavload_.h"
#include "rzx/rzx.h"
#include "Chroma/Chroma.h"
#include "Spectra/Spectra.h"
#include "display.h"
#include "Joystick/Joystick.h"
#include "snap.h"
#include "Utils.h"
#include "BasicLister/BasicLister_.h"
#include "Plus3Drives.h"
#include "Interface1.h"
#include "floppy.h"
#include "symbolstore.h"
#include "SymBrowse.h"
#include <unistd.h>
#include "host.h"

extern TWavFile Wav;           // the WAV deck's tape (wavload_.cpp)
extern int frametstates;       // T-states run in the current frame (zx81.cpp, spec48.cpp ...)
extern void HWSetMachine(int machine, int speccy);
extern void spec_load_z80(char *fname);
extern void spec_load_sna(char *fname);
extern void spec_save_z80(char *fname);
extern void spec_save_sna(char *fname);
extern TTZXFile TZXFile;
extern void DoAutoLoad(void);
extern void loadFileSymbolsProxy(const char* path);     // symbolstore.cpp
extern int AutoLoadCount;

namespace eo {

// The scan line the machines draw into, one at a time (do_scanline), and
// that AccurateDraw then copies to the frame buffer.
static SCANLINE Video;
static SCANLINE* BuildLine = &Video;
static bool initialised = false;       // Initialise succeeded, Shutdown not yet called

// 'dir' with a trailing '/' ("./" for an empty one).
static std::string withSlash(const std::string& dir)
{
        if (dir.empty()) return "./";
        return dir[dir.size() - 1] == '/' ? dir : dir + "/";
}

// Copy a folder tree (files and subfolders); false if anything failed.
static bool copyTree(const std::string& from, const std::string& to)
{
        DIR* d = opendir(from.c_str());
        if (!d) return false;
        mkdir(to.c_str(), 0755);
        bool ok = true;
        while (dirent* e = readdir(d))
        {
                std::string name = e->d_name;
                if (name == "." || name == "..") continue;
                std::string src = from + "/" + name, dst = to + "/" + name;
                struct stat st;
                if (stat(src.c_str(), &st) != 0) continue;
                // An image kept as <image>.tar.xz: the archive is copied
                // (and unpacked by the caller), not an unpacked copy.
                struct stat archive;
                if (stat((src + ".tar.xz").c_str(), &archive) == 0) continue;
                if (S_ISDIR(st.st_mode)) { ok = copyTree(src, dst) && ok; continue; }
                FILE* in = fopen(src.c_str(), "rb");
                FILE* out = in ? fopen(dst.c_str(), "wb") : NULL;
                char buf[65536];
                size_t n;
                while (in && out && (n = fread(buf, 1, sizeof(buf), in)) > 0)
                        ok = fwrite(buf, 1, n, out) == n && ok;
                if (!in || !out) ok = false;
                if (in) fclose(in);
                if (out) fclose(out);
        }
        closedir(d);
        return ok;
}

// Unpack every <image>.tar.xz under 'dir' next to itself with tar (GNU tar
// keeps the mostly empty disk images sparse), removing the archive.
static void unpackArchives(const std::string& dir)
{
        DIR* d = opendir(dir.c_str());
        if (!d) return;
        std::vector<std::string> folders, archives;
        while (dirent* e = readdir(d))
        {
                std::string name = e->d_name;
                if (name == "." || name == "..") continue;
                std::string path = dir + "/" + name;
                struct stat st;
                if (stat(path.c_str(), &st) != 0) continue;
                if (S_ISDIR(st.st_mode)) folders.push_back(path);
                else if (name.size() > 7 && name.compare(name.size() - 7, 7, ".tar.xz") == 0) archives.push_back(path);
        }
        closedir(d);
        for (const std::string& archive : archives)
        {
#ifdef _WIN32
                // Windows 10 and 11 have bsdtar, which reads .tar.xz; by its
                // full path (another tar, e.g. Git's, reads "D:/..." as a host).
                const char* root = getenv("SystemRoot");
                std::string tar = std::string(root && *root ? root : "C:\\Windows") + "\\System32\\tar.exe";
                if (_spawnl(_P_WAIT, tar.c_str(), "tar", "-xJf", ("\"" + archive + "\"").c_str(),
                            "-C", ("\"" + dir + "\"").c_str(), NULL) == 0)
                        remove(archive.c_str());
#else
                const char* argv[] = { "tar", "-xJf", archive.c_str(), "-C", dir.c_str(), NULL };
                pid_t pid;
                int status = 0;
                if (posix_spawnp(&pid, "tar", NULL, NULL, (char* const*)argv, environ) == 0 &&
                    waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0)
                        remove(archive.c_str());
#endif
        }
        for (const std::string& folder : folders) unpackArchives(folder);
}

// Folders the emulator writes to (non-volatile memory images, the ZXpand's
// SD card) and the examples (Help > Interface Utilities/Examples; their
// disk images are written to) live in the user's configuration directory,
// so the program's data can be read-only (an installed package).  The first
// run copies the shipped ones from the data directory; large example disk
// images come as <image>.tar.xz and are unpacked there.
static void seedUserFolders(const std::string& data, const std::string& config)
{
        for (const char* folder : { "NV_Memory", "ZXpand_SD_Card", "Examples" })
        {
                struct stat st;
                std::string user = config + folder;
                if (stat(user.c_str(), &st) == 0) continue;     // already there
                if (!copyTree(data + folder, user)) mkdir(user.c_str(), 0755);
                unpackArchives(user);
        }
}

// Copies 'src' into one of the emulator's path fields (EMULATOR's cwd,
// temppath, inipath and configpath are char[256]), cut short if longer.
static void copyPath(char* dst, const std::string& src)
{
        strncpy(dst, src.c_str(), 255);
        dst[255] = '\0';
}

void SetMainWindowGeometry(int left, int top, int width, int height)
{
        if (!Form1) return;
        Form1->Left = left;
        Form1->Top = top;
        Form1->Width = width;
        Form1->Height = height;
}

void JoysticksChanged()
{
        InitialiseJoysticks();
        if (Form1) Form1->BuildMenuJoystickSelection();
}

void ServiceTimers()
{
        TTimer::Service(GetTickCount());
}

void SetScreenSize(int width, int height)
{
        EO_SetScreenSize(width, height);
        Screen->Width = width;
        Screen->Height = height;
}

FullScreenOptions GetFullScreenOptions()
{
        FullScreenOptions o;
        o.stretch = FScreen.Stretch;
        o.whiteLetterbox = FScreen.WhiteLetterbox;
        return o;
}

// Windows' paths with '/' between folders, as everywhere in the port
// (Windows accepts both).
static std::string forwardSlashes(std::string path)
{
        for (char& c : path) if (c == '\\') c = '/';
        return path;
}

// "/..." (or "C:/..." on Windows).
static bool isAbsolute(const std::string& path)
{
        if (!path.empty() && (path[0] == '/' || path[0] == '\\')) return true;
#ifdef _WIN32
        if (path.size() >= 2 && isalpha((unsigned char)path[0]) && path[1] == ':') return true;
#endif
        return false;
}

std::string ProgramPath()
{
        char exe[4096];
        DWORD n = GetModuleFileName(NULL, exe, sizeof(exe));
        return n ? forwardSlashes(std::string(exe, n)) : std::string();
}

std::string FromProgramDir(const std::string& path)
{
        if (isAbsolute(path)) return path;
        std::string dir = ProgramPath();
        if (dir.empty()) return path;           // relative to the current directory
        dir.erase(dir.rfind('/') + 1);
        std::string result = dir + path;
        // Tidy "build/../src/" to ".../src/" when it exists.
        char real[4096];
        if (realpath(result.c_str(), real))
        {
                std::string tidy = forwardSlashes(real);
                if (!path.empty() && path[path.size() - 1] == '/') tidy += '/';
                return tidy;
        }
        return result;
}

bool Initialise(const std::string& dataDir, const std::string& configDir)
{
        std::string data = withSlash(dataDir);
        std::string config = withSlash(configDir);

        // The paths go into char[256] fields (copyPath), and upstream
        // appends file and folder names to them in buffers of that size.
        if (data.size() > 200 || config.size() > 200)
        {
                GetHost()->ShowMessage("EightyOne", "Installation or configuration path is too long.", HostError);
                return false;
        }

        ForceDirectories(config.c_str());

#ifdef _WIN32
        // The user's folder as $HOME, as on Linux and macOS (the serial
        // port's default output file, libdsk), with '/'.
        const char* home = getenv("HOME");
        const char* profile = getenv("USERPROFILE");
        if (!(home && *home) && profile && *profile)
                _putenv_s("HOME", forwardSlashes(profile).c_str());

        // The temporary folder (zip archives are expanded there).
        const char* tmp = getenv("TEMP");
        std::string temp = withSlash(forwardSlashes(tmp && *tmp ? tmp : "C:/Windows/Temp")) + temporaryFolder;
#else
        const char* tmp = getenv("TMPDIR");
        std::string temp = withSlash(tmp && *tmp ? tmp : "/tmp") + temporaryFolder;
#endif
        ForceDirectories(temp.c_str());

        // As upstream: paths first, load_config() derives others from cwd.
        copyPath(emulator.cwd, data);
        copyPath(emulator.temppath, temp);
        copyPath(emulator.configpath, config);
        copyPath(emulator.inipath, config + "EightyOne.ini");
        seedUserFolders(data, config);

        // TForm1::FormCreate
        ATA_Init();
        load_config();
        PCKbInit();
        Digitalker.Init(emulator.ROMSPEECHPATH);

        // Sound: the window handle only has to be non-NULL.  The sound form
        // selects 16-bit stereo at 44.1 kHz (SoundForm.cpp).
        Sound.Initialise((HWND)1, machine.fps ? machine.fps : 50, 16, 44100, 2);

        // All upstream forms, in upstream order.  The hardware form loads
        // its settings and configures and powers on the machine.
        CreateForms();

        // (The TZX deck and the listing options load theirs on creation.)
        TIniFile ini(emulator.inipath);
        Form1->LoadSettings(&ini);
        // Upstream loads the main window's settings before the keyboard
        // form, which then works out the joysticks' state.
        Kb->LoadSettings(&ini);
        Form1->BuildConfigMenu();

        initialised = true;
        return true;
}

/* --------------------------------------------------- machine selection */

bool SelectMachine(int machineType, int spectrumModel, const std::string& rom)
{
        if (!initialised) return false;

        // The hardware form's machine buttons + Apply (HW_.cpp).
        HWSetMachine(machineType, spectrumModel);

        if (!rom.empty())
        {
                HW->RomBox->Text = rom.c_str();
                HW->RomBoxChange(NULL);
                HW->UpdateHardwareSettings(false);
        }
        return emulator.machine == machineType;
}

void Reset()
{
        int initialStopState = emulation_stop;

        rzx_close();
        PCAllKeysUp();
        emulation_stop = 1;
        z80_reset();
        if (machine.aytype == AY_TYPE_SINCLAIR) Sound.AYReset();
        InitialiseChroma();
        DisableSpectra();
        if (machine.reset) machine.reset();
        emulation_stop = initialStopState;
}

void PowerCycle()
{
        PCAllKeysUp();
        Form1->HardReset1Click(NULL);   // as Control > Hard Reset: also the Z80, display and sound devices
}

/* ------------------------------------------------------------- snapshots */

// The file's extension with the dot, upper case (".TZX"); "" if none.
static std::string upperExt(const std::string& path)
{
        std::string::size_type dot = path.find_last_of('.');
        std::string::size_type slash = path.find_last_of('/');
        if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
        std::string e = path.substr(dot);
        for (char& c : e) c = (char)toupper((unsigned char)c);
        return e;
}

// TForm1::LoadSnapshot1Click
bool LoadSnapshot(const std::string& path)
{
        std::string ext = upperExt(path);
        if (ext != ".Z81" && ext != ".ACE" && ext != ".Z80" && ext != ".SNA") return false;
        if (access(path.c_str(), R_OK) != 0) return false;

        int stopped = emulation_stop;
        emulation_stop = 1;
        PCAllKeysUp();
        Sound.InitDevices();
        if (BasicLister->ListerAvailable()) BasicLister->Clear();

        char* file = const_cast<char*>(path.c_str());
        if (ext == ".Z81" || ext == ".ACE") load_snap(file);
        if (ext == ".Z80") spec_load_z80(file);
        if (ext == ".SNA") spec_load_sna(file);

        emulation_stop = stopped;
        return true;
}

// TForm1::SaveSnapshot1Click
bool SaveSnapshot(const std::string& path)
{
        std::string ext = upperExt(path);
        char* file = const_cast<char*>(path.c_str());
        int stopped = emulation_stop;
        emulation_stop = 1;
        bool ok = true;
        if (ext == ".Z81" || ext == ".ACE") ok = save_snap(file) == 0;
        else if (ext == ".Z80") spec_save_z80(file);
        else if (ext == ".SNA") spec_save_sna(file);
        else ok = false;
        emulation_stop = stopped;
        return ok && access(path.c_str(), F_OK) == 0;
}

/* ------------------------------------------------------------------ tape */

std::string ExpandZip(const std::string& path)
{
        // The kinds of file OpenFile loads (main_.cpp's list for dropped
        // files, less RZX recordings: see InsertDrive).
        static const char* filter = "*.tzx;*.tap;*.t81;*.p;*.p81;*.o;*.81;*.80;*.a83;*.wav;*.csw;"
                                    "*.b80;*.b81;*.b82;*.bas;*.txt;*.z81;*.ace;*.z80;*.sna;"
                                    "*.mdr;*.mdv;*.hdf;*.vhd;*.dsk;*.mgt;*.img;*.opd;*.opu;*.trd;*.lar";
        PCAllKeysUp();
        AnsiString file = ZipFile->ExpandZIP(path.c_str(), filter);
        return file.c_str();
}

bool InsertTape(const std::string& path)
{
        std::string ext = upperExt(path);
        if (ext == ".WAV" || ext == ".CSW")
        {
                TZX->StopBtnClick(NULL);
                if (access(path.c_str(), R_OK) != 0) return false;
                WavLoad->LoadFile(path.c_str());        // reports problems itself
                return Wav.NoSamples > 0;
        }
        WavLoad->StopBtnClick(NULL);
        // As TForm1's open-tape menu and drag-and-drop (main_.cpp).
        // TTZX::LoadFile reports problems itself and returns nothing; on
        // success it titles the deck "<file> - Tape".
        TZX->StopBtnClick(NULL);
        TZX->OpenDialog->FileName = path.c_str();
        TZX->Caption = "";
        TZX->LoadFile(path.c_str(), false);
        TZX->UpdateTable(true);
        if (TZX->Caption.IsEmpty()) return false;
        Form1->InTZXManagerClick(NULL);
        Form1->OutTZXManagerClick(NULL);
        // Converted BASIC listings leave no file name: name the tape.
        if (TZXFile.FileName.IsEmpty()) TZXFile.FileName = path.c_str();
        // A program's symbols, from <name>.p.sym or <name>.p.map beside it.
        loadFileSymbolsProxy(path.c_str());
        return true;
}

/* ---------------------------------------------------------------- drives */

DriveResult InsertDrive(const std::string& path, bool readOnly)
{
        std::string ext = upperExt(path);
        bool cartridge = ext == ".MDR" || ext == ".MDV";
        bool hardDisk = ext == ".HDF" || ext == ".VHD";
        bool floppy = ext == ".DSK" || ext == ".MGT" || ext == ".IMG" || ext == ".OPD"
                   || ext == ".OPU" || ext == ".TRD" || ext == ".LAR";
        if (!cartridge && !hardDisk && !floppy) return DriveNotADisk;
        if (access(path.c_str(), R_OK) != 0) return DriveUnreadable;

        // The drives the machine has, as the Drives window shows them
        // (TP3Drive's Configure...Group).
        if (cartridge && !(machine.floppytype == FLOPPYIF1 && IF1->MDVNoDrives > 0)) return DriveNone;
        if (hardDisk && machine.HDType == HDNONE) return DriveNone;
        if (floppy && (machine.floppytype == FLOPPYNONE || machine.floppytype == FLOPPYIF1
                       || (machine.floppytype == FLOPPYPLUS3 && machine.driveatype == DRIVENONE)))
                return DriveNone;

        PCAllKeysUp();
        if (floppy)
        {
                // Drive A, as the Drives window's open button does once its
                // file chooser is closed (DriveAFSBtnClick; for a dropped
                // floppy, upstream's InsertFile opens the chooser instead).
                P3Drive->DriveAText->Text = path.c_str();
                strcpy(machine.driveaimg, path.c_str());        // < 256: see copyPath
                floppy_setimage(0, machine.driveaimg, readOnly ? 1 : 0);
        }
        else
                P3Drive->InsertFile(path.c_str());      // microdrive 1, hard disk 0
        return DriveInserted;
}

bool LoadSymbols(const std::string& path)
{
        std::string ext = upperExt(path);
        if (ext != ".SYM" && ext != ".MAP") return false;
        if (access(path.c_str(), R_OK) != 0) return false;
        char* file = const_cast<char*>(path.c_str());
        bool ok = ext == ".SYM" ? symbolstore::loadSymFileSymbols(file) : symbolstore::loadZ88FileSymbols(file);
        SymbolBrowser->RefreshContent();
        return ok;
}

void EjectTape()
{
        TZX->StopBtnClick(NULL);
        TZX->NewTZXClick(NULL);
        WavLoad->StopBtnClick(NULL);
        Form1->InTZXManagerClick(NULL);
        Form1->OutTZXManagerClick(NULL);
}

bool SaveTape(const std::string& path)
{
        if (upperExt(path) == ".WAV") return Wav.SaveFile(path.c_str());
        TZX->StopBtnClick(NULL);
        return TZXFile.SaveFile(path.c_str());
}

void TapePlay()
{
        if (emulator.TZXin) TZX->PlayBtnClick(NULL);
        else WavLoad->PlayBtnClick(NULL);
}

void TapeStop()
{
        TZX->StopBtnClick(NULL);
        WavLoad->StopBtnClick(NULL);
}

void TapeRewind()
{
        TapeStop();
        TZX->RewEndClick(NULL);
        WavLoad->RewStartClick(NULL);
}

TapeOptions GetTapeOptions()
{
        TapeOptions o;
        o.flashLoad = TZX->FlashLoadBtn->Down;
        o.autoStart = TZX->AutoStartBtn->Down;
        o.autoLoad = TZX->AutoLoadBtn->Down;
        o.sound = TZX->SoundOn->Down;
        return o;
}

void SetTapeOptions(const TapeOptions& o)
{
        TZX->FlashLoadBtn->Down = o.flashLoad;
        TZX->AutoStartBtn->Down = o.autoStart;
        TZX->AutoLoadBtn->Down = o.autoLoad;
        TZX->SoundOn->Down = o.sound;
        TZXFile.FlashLoad = o.flashLoad;
        TZXFile.AutoStart = o.autoStart;

        WavLoad->AutoStartStop1->Down = o.autoStart;
        WavLoad->AutoloadonInsert1->Down = o.autoLoad;
        WavLoad->SoundOn->Down = o.sound;
}

TapeStatus GetTapeStatus()
{
        TapeStatus s;
        s.wavDeck = !emulator.TZXin;
        if (s.wavDeck)
        {
                s.playing = WavLoad->Playing;
                s.recording = WavLoad->Recording;
                // TWavLoad::DoCaption titles the deck "<file> - Wave".
                std::string title = WavLoad->Caption.c_str();
                size_t end = title.rfind(" - Wave");
                if (end != std::string::npos && title.compare(0, end, "Untitled") != 0)
                        s.fileName = title.substr(0, end);
        }
        else
        {
                s.playing = TZXFile.Playing;
                s.recording = TZX->RecState != REC_STOP;
                s.fileName = TZXFile.FileName.c_str();
        }
        s.block = TZXFile.CurBlock;
        s.blocks = TZXFile.Blocks;
        return s;
}

std::string TapeBlockName(int block)
{
        if (block < 0 || block >= TZXFile.Blocks) return "";
        return TZXFile.GetBlockName(block).c_str();
}

// Left/right modifier codes -> the generic code upstream's FormKeyDown gets.
// With "use right Shift" (Spectrum/Ace symbol shift) the Shift keys are
// polled every frame instead (RunFrame), as upstream does.
static int GenericKey(int vk, bool& polled)
{
        polled = false;
        switch (vk)
        {
        case VK_LSHIFT: case VK_RSHIFT:
                polled = emulator.UseRShift;
                return VK_SHIFT;
        case VK_LCONTROL: case VK_RCONTROL:
                return VK_CONTROL;
        case VK_LMENU: case VK_RMENU:
                return VK_MENU;
        }
        return vk;
}

// TForm1::FormKeyDown / FormKeyUp
void KeyDown(int vk)
{
        EO_SetKeyState(vk, 1);
        bool polled;
        int key = GenericKey(vk, polled);
        if (key != vk) EO_SetKeyState(key, 1);
        if (polled || key == VK_ESCAPE) return;
        if ((key == VK_SHIFT) && emulator.UseRShift) return;
        PCKeyDown((WORD)key);
}

void KeyUp(int vk)
{
        EO_SetKeyState(vk, 0);
        bool polled;
        int key = GenericKey(vk, polled);
        if (polled) return;
        if ((key == VK_SHIFT) && emulator.UseRShift) return;
        PCKeyUp((WORD)key);
}

void AllKeysUp()
{
        for (int vk = 0; vk < 256; vk++) EO_SetKeyState(vk, 0);
        PCAllKeysUp();
}

int CurrentMachine()
{
        return emulator.machine;
}

int CurrentSpectrumModel()
{
        return spectrum.model;
}

std::string MachineName()
{
        return Form1->StatusBar1->Panels->Items[0]->Text.c_str();
}

void ToggleOptionsForm(OptionsForm form)
{
        switch (form)
        {
        case FormHardware: Form1->Hardware1Click(NULL); break;
        case FormKeyboard: Form1->Keyboard1Click(NULL); break;
        case FormSound:    Form1->Midi1Click(NULL); break;
        case FormTapeManager: Form1->TZXManClick(NULL); break;
        }
}

bool BeeperSound()
{
        return Form1->Sound1->Checked;
}

void SetBeeperSound(bool on)
{
        if (Form1->Sound1->Checked != on) Form1->Sound1Click(NULL);
}

int BorderSize()
{
        return emulator.bordersize;
}

// TForm1 border menu (None1Click ... FullImage1Click)
void SetBorderSize(int size)
{
        switch (size)
        {
        case BORDERNONE:  Form1->None1Click(NULL); break;
        case BORDERSMALL: Form1->Small1Click(NULL); break;
        case BORDERLARGE: Form1->Large1Click(NULL); break;
        case BORDERFULL:  Form1->FullImage1Click(NULL); break;
        default:          Form1->Normal1Click(NULL); break;
        }
}

int FramesPerSecond()
{
        return machine.fps ? machine.fps : 50;
}

// TForm1::RunFrame without its GUI parts (status bar, Kempston mouse):
// the Shift keys polled, the sound's frame, the pending auto-load keys,
// then scan lines until the frame's T-states are used up.
void RunFrame()
{
        // Minus the T-states the last frame's final scan line ran past its
        // end (0 or less): the next frame is that much shorter, as upstream.
        static int borrow = 0;
        static bool LShift = false, RShift = false;    // last polled state
        int j;          // T-states still to run in this frame

        if (emulator.UseRShift)
        {
                // Right Shift acts as the Spectrum/Ace symbol shift (CTRL).
                bool L = IsAsyncKeyPressed(VK_LSHIFT);
                bool R = IsAsyncKeyPressed(VK_RSHIFT);
                if (R != RShift)
                {
                        RShift = R;
                        if (R) PCKeyDown(VK_CONTROL); else PCKeyUp(VK_CONTROL);
                }
                if (L != LShift)
                {
                        LShift = L;
                        if (L) PCKeyDown(VK_SHIFT); else PCKeyUp(VK_SHIFT);
                }
        }

        Sound.Frame(emulation_stop || emulator.single_step);

        if (emulation_stop)
        {
                AccurateUpdateDisplay(false);
                return;
        }
        if (AutoLoadCount) DoAutoLoad();

        frametstates = 0;

        j = emulator.single_step ? 1 : (machine.tperframe + borrow);

        if (emulator.machine != MACHINESPECTRUM && j != 1 && !AutoLoadCount)
        {
                j += (emulator.speedup * machine.tperframe) / machine.tperscanline;
        }

        while (j > 0 && !emulation_stop)
        {
                j -= machine.do_scanline(BuildLine);
                AccurateDraw(BuildLine);
        }

        if (!emulation_stop) borrow = j;

        if (romcartridge.type == ROMCARTRIDGEZXC1)
        {
                RomCartridgeZXC1TimerTick();
        }
}

bool SplashShown() { return ::SplashShown(); }
void CloseSplash() { ::CloseSplash(); }

void Shutdown()
{
        if (!initialised) return;
        // TForm1::FormClose saves every form's settings (not when they were
        // reset: Options > Configuration).
        if (!Restart)
        {
                TIniFile ini(emulator.inipath);
                SaveFormSettings(&ini);
        }
        if (machine.exit) machine.exit();
        Sound.End();
        initialised = false;
}

}
