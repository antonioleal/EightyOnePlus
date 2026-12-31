/* EightyOne+ - emulation core regression tests (run by CTest).
 *
 * One testX() per feature, called in turn from main(); each prints its
 * name, then an "ok" or "FAIL" line per check (CHECK), and the program
 * exits non-zero if any check failed.  The first ones:
 *
 *   z80       : Z80 core sanity (block moves, loops, 16-bit maths, stack)
 *   zx81-boot : ZX81 reaches the K cursor with a full 16K display file
 *   zx81-basic: typing PRINT 2+2 <NEWLINE> prints 4 and report 0/0
 *   spectrum  : Spectrum 48K shows the Sinclair copyright message
 *   zx81-tape : a program SAVEd (flash save) to the TZX deck, written as a
 *               .p file, then auto-loaded after a power cycle, RUNs
 *   zx81-listing: a .b81 BASIC listing is tokenised, auto-loaded and RUN
 *   spectrum-tape: a .b82 listing auto-loads (LOAD ""), is written as .tap
 *               and the .tap auto-loads again
 *   hardware-settings: a hardware option set through the (upstream)
 *               hardware form takes effect and survives a restart
 *   sound     : Spectrum key clicks are audible; the ZX81 is silent unless
 *               "Beeper Sound" (video sync sound) is on
 *
 * The later tests (dialogs, tools, debugger, menus ...) are described at
 * their functions.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <cmath>

#include "windows.h"
#include "emulator.h"
#include "host.h"
#include "zx81config.h"
#include "zx81.h"
#include "kbstatus.h"
#include "z80/Z80.H"
#include "HW_.h"
#include "Artifacts_.h"
#include "Speed_.h"
#include "main_.h"
#include "wavload_.h"
#include "Keyboard_.h"
#include "KeyboardFunctions_.h"
#include "Keypad_.h"
#include "MemSave_.h"
#include "display.h"
#include "zx97Config.h"
#include "Interface1.h"
#include "Plus3Drives.h"
#include "symbolstore.h"
#include "MakeHDF.h"
#include "DebugWin/Debug.h"
#include "memoryWindow.h"
#include "LiveMemoryWindow_.h"
#include "tzx/TZXFILE.h"
#include "wavtape/WavFile.h"
#include "rzx/rzx.h"
#include "BasicLister/BasicListingFormatInfo_.h"
extern std::set<int> dirtyBird;        // memoryWindow.cpp
#include "zxprinter/zxprinter.h"
#include "SerialPort.h"
#include "Parallel.h"
#include <fcntl.h>
#ifndef _WIN32
#include <poll.h>
#include <termios.h>
#endif
#include "Joystick/Joystick.h"
#include "mmsystem.h"
#include "ScktComp.hpp"
#ifndef _WIN32
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#endif
#include <unistd.h>
#include "Spectrum/spec48.h"
#include "tzx/TZXFILE.h"
#include "tzx/TZXMan.h"
#include "tzx/tzxEditPause.h"
#include "tzx/tzxEditText.h"
#include "tzx/tzxEditArchive.h"
#include "tzx/tzxEditData.h"
#include "tzx/tzxEditGeneral.h"
#include "tzx/tzxEditHWInfo.h"
#include "forms.h"
#include "BasicLister/BasicLister_.h"
#include "sound/SoundOP.h"
#include "sound/sound.h"
#include "SplashScreen.h"
#include <functional>
#include <zlib.h>

static int failures = 0;        // failed checks so far (the exit status)

// One check: prints "ok"/"FAIL" and the description.
#define CHECK(cond, what) do { \
        if (cond) printf("  ok   %s\n", what); \
        else { printf("  FAIL %s\n", what); failures++; } } while (0)

// The tests' host: messages to stderr, the sound's level and the last
// frame recorded, modal dialogs answered OK (after onModal fills them in).
class QuietHost : public IHost
{
public:
        void ShowMessage(const char* title, const char* text, HostMessageKind) override
        {
                fprintf(stderr, "message: %s: %s\n", title, text);
        }
        // Questions: answered with 'answer' (0: the default host's OK / Yes).
        HostAnswer AskQuestion(const char* title, const char* text, HostButtons buttons,
                               HostMessageKind kind) override
        {
                lastQuestion = text ? text : "";
                lastButtons = buttons;
                lastKind = kind;
                if (answer) return answer;
                return IHost::AskQuestion(title, text, buttons, kind);
        }
        HostAnswer answer = (HostAnswer)0;
        // File dialogs: return 'chooseFile' (empty: cancelled, the default).
        bool FileDialog(bool, const char*, const char*, const char*, std::string& fileName) override
        {
                fileDialogs++;
                if (chooseFile.empty()) return false;
                fileName = chooseFile;
                return true;
        }
        std::string chooseFile;
        int fileDialogs = 0;
        std::string lastQuestion;
        HostButtons lastButtons = HostYesNo;
        HostMessageKind lastKind = HostInfo;
        void AudioFrame(const int16_t* samples, int frames, int channels) override
        {
                if (recording) for (int i = 0; i < frames; i++) recorded.push_back(samples[i * channels]);
                for (int i = 0; i < frames * channels; i++)
                {
                        if (samples[i] < audioLo) audioLo = samples[i];
                        if (samples[i] > audioHi) audioHi = samples[i];
                }
        }
        // Upstream dialogs (e.g. the BASIC listing options): press OK,
        // after letting a test fill the form in.
        int ShowModalForm(TForm* form) override
        {
                if (form->OnShow) form->OnShow(form);
                if (onModal) onModal(form);
                return 1; /* mrOk */
        }
        std::function<void(TForm*)> onModal;
        void ResetAudioLevel() { audioLo = 32767; audioHi = -32768; }
        int AudioLevel() const { return audioHi > audioLo ? audioHi - audioLo : 0; }
        int audioLo = 32767, audioHi = -32768;
        bool recording = false;                 // AudioFrame keeps the left channel
        std::vector<int16_t> recorded;

        void FrameReady(const uint32_t* pixels, int w, int h, int stride) override
        {
                screen.assign((size_t)w * h, 0);
                for (int y = 0; y < h; y++)
                        memcpy(&screen[(size_t)y * w], pixels + (size_t)y * stride, w * 4);
                width = w;
                height = h;
        }
        std::vector<uint32_t> screen;
        int width = 0, height = 0;
};

// Runs 'n' emulated frames.
static void frames(int n)
{
        for (int i = 0; i < n; i++) eo::RunFrame();
}

// Presses and releases a key (with Shift), 8 frames each.
static void press(int vk, bool shift = false)
{
        if (shift) eo::KeyDown(VK_SHIFT);
        eo::KeyDown(vk);
        frames(8);
        eo::KeyUp(vk);
        if (shift) eo::KeyUp(VK_SHIFT);
        frames(8);
}

/* ZX81 display file as text (upper case = normal, lower case = inverse). */
static std::vector<std::string> zx81Screen()
{
        static const char* cs = " ??????????\"$$:?()><=+-*/;,.0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        std::vector<std::string> lines(1);
        int d = memory[0x400c] | (memory[0x400d] << 8);
        for (int a = d + 1; a < 0x8000 && lines.size() <= 24; a++)
        {
                int c = memory[a];
                if (c == 0x76) { lines.push_back(""); continue; }
                int b = c & 0x3f;
                char ch = cs[b];
                lines.back() += (c & 0x80) ? (char)tolower(ch) : ch;
        }
        lines.resize(24);
        return lines;
}

// 's' without trailing spaces.
static std::string rtrim(std::string s)
{
        while (!s.empty() && s.back() == ' ') s.pop_back();
        return s;
}

// ZX81, code run above 32K (upstream issue 136): only opcode fetches see
// the display hardware (bit 6 clear: a NOP for the Z80); an instruction's
// immediate data and index offsets are read as they are.
static void testZX81UpperOperands()
{
        printf("zx81-upper-operands\n");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        // The code at 4100h, run there and from its echo at C100h.
        // Only opcodes with bit 6 set run up there (C6h, DDh 7Eh, DDh CBh);
        // their data bytes (05h) have it clear.
        auto run = [](int at, const std::vector<int>& code) {
                for (size_t i = 0; i < code.size(); i++) memory[0x4100 + i] = code[i];
                z80.af.b.h = 1; z80.ix.w = 0x5000; memory[0x5005] = 0x2A;
                z80.pc.w = at; z80.sp.w = 0x7000; z80.iff1 = z80.iff2 = 0; z80.halted = 0;
                for (int n = 0; !z80.halted && n < 20; n++) z80_do_opcode();
                return z80.halted != 0;
        };
        for (int at : { 0x4100, 0xC100 })
        {
                std::string where = at == 0x4100 ? " below 32K" : " above 32K";
                CHECK(run(at, {0xC6,0x05, 0x76}) && z80.af.b.h == 0x06,
                      ("ADD A,05h" + where).c_str());
                CHECK(run(at, {0xDD,0x7E,0x05, 0x76}) && z80.af.b.h == 0x2A,
                      ("LD A,(IX+05h)" + where).c_str());
                CHECK(run(at, {0xDD,0xCB,0x05,0xC6, 0x76}) && memory[0x5005] == 0x2B,
                      ("SET 0,(IX+05h)" + where).c_str());
        }
        // The programs went into the ZX81's RAM and left it halted: start
        // it again, so the tests after this one see a ZX81 as it boots.
        eo::Reset();
        frames(100);
}

// Small Z80 programs run to HALT: block moves, loops, 16-bit maths, stack.
static void testZ80()
{
        printf("z80\n");
        struct Case { const char* name; std::vector<int> code; };
        auto run = [](const std::vector<int>& code) {
                for (size_t i = 0; i < code.size(); i++) memory[0x5000 + i] = code[i];
                z80.pc.w = 0x5000; z80.sp.w = 0x7000; z80.iff1 = z80.iff2 = 0; z80.halted = 0;
                for (int n = 0; !z80.halted && n < 100000; n++) z80_do_opcode();
        };

        for (int i = 0; i < 16; i++) { memory[0x5100 + i] = 0xA0 + i; memory[0x5200 + i] = 0; memory[0x5300 + i] = 0; }

        run({0x21,0x00,0x51, 0x11,0x00,0x52, 0x01,0x10,0x00, 0xED,0xB0, 0x76});         // LDIR
        CHECK(!memcmp(&memory[0x5100], &memory[0x5200], 16) && z80.bc.w == 0 && z80.de.w == 0x5210, "LDIR");

        run({0x21,0x0F,0x51, 0x11,0x0F,0x53, 0x01,0x10,0x00, 0xED,0xB8, 0x76});         // LDDR
        CHECK(!memcmp(&memory[0x5100], &memory[0x5300], 16) && z80.de.w == 0x52FF, "LDDR");

        run({0x06,0x0A, 0xAF, 0x3C, 0x10,0xFD, 0x76});                                // DJNZ
        CHECK(z80.af.b.h == 10 && z80.bc.b.h == 0, "DJNZ");

        run({0x21,0x00,0x10, 0x11,0x01,0x00, 0xA7, 0xED,0x52, 0x76});                  // SBC HL,DE
        CHECK(z80.hl.w == 0x0FFF, "SBC HL,DE");

        run({0x21,0x00,0x80, 0x11,0x00,0x80, 0x19, 0x76});                             // ADD HL,DE
        CHECK(z80.hl.w == 0 && (z80.af.b.l & 1), "ADD HL,DE carry");

        run({0x01,0x34,0x12, 0xC5, 0xD1, 0xCD,0x09,0x50, 0x76, 0x3E,0x55, 0xC9});      // stack
        CHECK(z80.de.w == 0x1234 && z80.af.b.h == 0x55 && z80.sp.w == 0x7000, "PUSH/POP/CALL/RET");

        run({0x21,0x00,0x51, 0x01,0x10,0x00, 0x3E,0xA5, 0xED,0xB1, 0x76});             // CPIR
        CHECK(z80.hl.w == 0x5106 && z80.bc.w == 0x000A && (z80.af.b.l & 0x40), "CPIR");
}

/* Type on the ZX81 keyboard.  Lower case = plain key, upper case or one of
   the listed symbols = SHIFT + key, '|' = NEWLINE.  Keywords are produced
   by the key that carries them in K mode (e.g. 'p' = PRINT). */
static void typeZX81(const char* s)
{
        for (; *s; s++)
        {
                char c = *s;
                switch (c)
                {
                case '|': press(VK_RETURN); frames(100); break;   // let the ROM list/execute
                case ' ': press(VK_SPACE); break;
                case '"': press('P', true); break;
                case '+': press('K', true); break;
                default:
                        if (c >= 'a' && c <= 'z') press(c - 'a' + 'A');
                        else if (c >= 'A' && c <= 'Z') press(c, true);
                        else press(c);
                }
        }
}

// A program SAVEd to the TZX deck, written as .p, auto-loaded and RUN.
static void testZX81Tape(const std::string& dir)
{
        printf("zx81-tape\n");
        eo::SelectMachine(MACHINEZX81);
        frames(250);

        // 10 PRINT 42 / SAVE "T"
        typeZX81("10p42|");
        typeZX81("s\"t\"|");
        frames(150);
        eo::TapeStatus st = eo::GetTapeStatus();
        CHECK(st.blocks >= 2, "SAVE recorded a block in the TZX deck");

        std::string p = dir + "/test.p";
        CHECK(eo::SaveTape(p), "deck written as .p file");

        struct stat sb;
        CHECK(stat(p.c_str(), &sb) == 0 && sb.st_size > 100 && sb.st_size < 1000, "plausible .p file size");

        for (int flash = 1; flash >= 0; flash--)
        {
                eo::TapeOptions o = eo::GetTapeOptions();
                o.flashLoad = flash;
                eo::SetTapeOptions(o);

                eo::PowerCycle();
                frames(250);
                typeZX81("l|");             // LIST: an empty program lists nothing
                CHECK(rtrim(zx81Screen()[0]).empty(), "power cycle cleared the program");

                CHECK(eo::InsertTape(p), flash ? "insert .p (auto-load, flash)" : "insert .p (auto-load, real time)");
                frames(flash ? 600 : 1500);
                typeZX81("r|");             // RUN
                std::vector<std::string> s = zx81Screen();
                CHECK(rtrim(s[0]) == "42", "loaded program prints 42");
                CHECK(rtrim(s[23]) == "0/10", "report 0/10");
        }

        eo::TapeOptions o = eo::GetTapeOptions();
        o.flashLoad = true;
        eo::SetTapeOptions(o);
}


// A .b81 BASIC listing tokenised, auto-loaded and RUN.
static void testZX81Listing(const std::string& dir)
{
        printf("zx81-listing\n");
        std::string b81 = dir + "/test.b81";
        FILE* f = fopen(b81.c_str(), "w");
        fprintf(f, "10 PRINT 6*7+81\n");
        fclose(f);

        eo::EjectTape();
        CHECK(eo::InsertTape(b81), "insert .b81 listing (auto-load)");
        frames(600);
        typeZX81("r|");
        frames(100);
        std::vector<std::string> s = zx81Screen();
        CHECK(rtrim(s[0]) == "123", "listing program prints 123");
}

/* Read emulated memory through the machine (the Spectrum is banked). */
static int peek(int addr) { return (*machine.getbyte)(addr); }
static int peek16(int addr) { return peek(addr) | (peek(addr + 1) << 8); }

// A .b82 listing auto-loaded on the Spectrum, saved as .tap, loaded again.
static void testSpectrumTape(const std::string& dir)
{
        printf("spectrum-tape\n");
        std::string b82 = dir + "/test.b82", tap = dir + "/test.tap";
        FILE* f = fopen(b82.c_str(), "w");
        fprintf(f, "10 PRINT 42\n");
        fclose(f);

        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        frames(150);
        eo::EjectTape();
        CHECK(eo::InsertTape(b82), "insert .b82 listing (auto-load)");
        frames(500);
        // The listing loads as a program; LOAD "" leaves the "0 OK" report
        // in the bottom rows and the screen above empty.
        CHECK(peek16(23635) != 0, "PROG system variable set");
        int progStart = peek16(23635);
        int varsStart = peek16(23627);
        CHECK(varsStart - progStart > 5, "program present after LOAD");

        CHECK(eo::SaveTape(tap), "deck written as .tap");
        struct stat sb;
        CHECK(stat(tap.c_str(), &sb) == 0 && sb.st_size > 20, "plausible .tap file size");

        eo::PowerCycle();
        frames(150);
        varsStart = peek16(23627);
        progStart = peek16(23635);
        CHECK(varsStart == progStart, "power cycle cleared the program");

        CHECK(eo::InsertTape(tap), "insert .tap (auto-load)");
        frames(500);
        progStart = peek16(23635);
        varsStart = peek16(23627);
        CHECK(varsStart - progStart > 5, "program present after loading the .tap");
        // the program line 10 PRINT 42: line number 0x000A big-endian, then PRINT token 0xF5
        CHECK(peek(progStart) == 0 && peek(progStart + 1) == 10 && peek(progStart + 4) == 0xF5,
              "program is 10 PRINT ...");
}

// A RAM pack change through the hardware form applies and survives a restart.
static void testHardwareSettings(const std::string& config)
{
        printf("hardware-settings\n");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        // (after a Spectrum: catches upstream's stale base-RAM ordering bug)
        CHECK(zx81.RAMTOP == 0x7FFF, "default 16K RAM pack");

        // What the GUI will do: change the control, fire its event, Apply.
        HW->RamPackBox->ItemIndex = HW->SelectEntry(HW->RamPackBox, "None");
        HW->RamPackBoxChange(HW->RamPackBox);
        HW->UpdateHardwareSettings(false);
        CHECK(zx81.RAMTOP == 0x43FF, "RAM pack 'None': 1K");
        eo::PowerCycle();
        frames(250);
        CHECK(memory[0x4004] == 0x00 && memory[0x4005] == 0x44, "ROM finds 1K (RAMTOP 0x4400)");

        eo::Shutdown();                         // writes EightyOne.ini
        CHECK(eo::Initialise(eo::FromProgramDir(EO_DEFAULT_DATADIR), config), "restart");
        CHECK(emulator.machine == MACHINEZX81 && zx81.RAMTOP == 0x43FF, "setting restored from EightyOne.ini");
        frames(250);
        CHECK(memory[0x4004] == 0x00 && memory[0x4005] == 0x44, "restarted machine has 1K");

        // The ZXpand "i": the port's sharp picture, fitted to the control,
        // and a click opens the ZXpand manual (the URL its .web file holds;
        // not clicked here, which would start a browser).
        TImage* info = HW->ZXpandEmulationInfo;
        const std::vector<unsigned char>& png = info->Picture->Bitmap->Data;
        CHECK(png.size() > 8 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G' && info->Stretch,
              "ZXpand info icon: the port's picture, stretched");
        char url[256] = "";
        std::string web = std::string(emulator.cwd) + "Documentation/Storage (Removable)/ZXpand+ (Charlie Robson).web";
        if (FILE* f = fopen(web.c_str(), "r"))
        {
                if (!fgets(url, sizeof(url), f)) url[0] = '\0';
                fclose(f);
        }
        CHECK(strncmp(url, "https://", 8) == 0 && info->OnClick, "... its click has the ZXpand manual to open");
}

// Spectrum key clicks are heard; the ZX81 only with Beeper Sound on.
static void testSound(QuietHost& host)
{
        printf("sound\n");
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        frames(150);
        host.ResetAudioLevel();
        frames(20);
        CHECK(host.AudioLevel() == 0, "Spectrum idle: silence");
        press('J');                             // LOAD: the ROM clicks
        CHECK(host.AudioLevel() > 1000, "Spectrum key click is audible");

        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        eo::SetBeeperSound(false);
        frames(250);
        host.ResetAudioLevel();
        press('P');
        CHECK(host.AudioLevel() == 0, "ZX81 without Beeper Sound: silence");
        eo::SetBeeperSound(true);
        host.ResetAudioLevel();
        frames(10);
        CHECK(host.AudioLevel() > 1000, "ZX81 with Beeper Sound: video sync is audible");
        eo::SetBeeperSound(false);
}

// The TV emulation and speed forms (upstream Artifacts_.cpp, Speed_.cpp).
static void testTvAndSpeed(QuietHost& host)
{
        printf("tv-speed\n");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        // The ZX81 boots: its picture settles after 20-30 frames (at 20 it
        // was sometimes still moving on macOS).
        frames(100);
        // An ink pixel (the K cursor): brightness sets the black level.
        uint32_t paper = host.screen[(size_t)120 * host.width + 160];
        size_t ink = 0;
        for (size_t i = 0; i < host.screen.size() && !ink; i++)
                if (host.screen[i] != paper) ink = i;
        CHECK(ink != 0, "found an ink pixel");
        uint32_t before = host.screen[ink];

        int saved = Artifacts->BrightTrack->Position;
        Artifacts->BrightTrack->Position = 0;       // level = Max - Position: brightest
        frames(2);
        uint32_t brighter = host.screen[ink];
        CHECK((brighter & 0xFF) > (before & 0xFF), "TV brightness slider raises the black level");
        Artifacts->BrightTrack->Position = saved;
        frames(2);
        CHECK(host.screen[ink] == before, "brightness restored");

        Speed->AccurateSpeed->Position = 50;
        CHECK(emulator.speedup == (machine.tperscanline * 50 * 32) / 100, "speed slider sets the speed-up");
        Speed->AccurateSpeed->Position = 0;
        CHECK(emulator.speedup == 0, "speed back to 1x");
}

// Help > Interface Manuals/Technical Details, built from Documentation/.
static int countMenuItems(TMenuItem* parent, const char* caption, bool* found)
{
        int n = 0;
        for (TComponent* c : Form1->Components)
        {
                TMenuItem* item = dynamic_cast<TMenuItem*>(c);
                if (!item || item->Parent != parent) continue;
                n++;
                if (item->Caption == caption) *found = true;
                n += countMenuItems(item, caption, found);
        }
        return n;
}

// Help menus filled from the Documentation folder (Latin-1 captions).
static void testHelpMenus()
{
        printf("help-menus\n");
        bool found = false;
        int n = countMenuItems(Form1->DocumentationMenuEntry, "\xB5Speech (Currah Computer Components)", &found);
        CHECK(n > 90, "documentation menu has the manuals and their folders");
        CHECK(found, "file names shown in Latin-1 (\"\xB5Speech\")");
}

// A one-member .zip archive (stored, no compression), written by hand.
static bool writeZip(const std::string& zip, const char* member, const std::vector<unsigned char>& data)
{
        FILE* f = fopen(zip.c_str(), "wb");
        if (!f) return false;
        auto u16 = [f](unsigned v) { fputc(v & 0xFF, f); fputc((v >> 8) & 0xFF, f); };
        auto u32 = [&u16](unsigned long v) { u16(v & 0xFFFF); u16((v >> 16) & 0xFFFF); };
        unsigned long crc = crc32(0L, data.data(), (uInt)data.size());
        unsigned nameLen = (unsigned)strlen(member), size = (unsigned)data.size();

        u32(0x04034b50); u16(10); u16(0); u16(0); u16(0); u16(0x21);   // local header
        u32(crc); u32(size); u32(size); u16(nameLen); u16(0);
        fwrite(member, 1, nameLen, f);
        fwrite(data.data(), 1, size, f);
        long central = ftell(f);
        u32(0x02014b50); u16(20); u16(10); u16(0); u16(0); u16(0); u16(0x21);
        u32(crc); u32(size); u32(size); u16(nameLen); u16(0); u16(0); u16(0); u16(0);
        u32(0); u32(0);                                                 // attributes, local header at 0
        fwrite(member, 1, nameLen, f);
        long end = ftell(f);
        u32(0x06054b50); u16(0); u16(0); u16(1); u16(1);                // end of central directory
        u32(end - central); u32(central); u16(0);
        return fclose(f) == 0;
}

// File > Open Tape / drag-and-drop of a .zip (TZipFile::ExpandZIP).
static void testZip(const std::string& dir)
{
        printf("zip\n");
        std::string p = dir + "/test.p";        // saved by testZX81Tape
        std::vector<unsigned char> program;
        if (FILE* f = fopen(p.c_str(), "rb"))
        {
                int c;
                while ((c = fgetc(f)) != EOF) program.push_back((unsigned char)c);
                fclose(f);
        }
        CHECK(!program.empty(), "program from the tape test");

        std::string zip = dir + "/test.zip";
        CHECK(writeZip(zip, "games/answer.p", program), "archive written");
        std::string extracted = eo::ExpandZip(zip);
        CHECK(extracted.size() > 9 && extracted.compare(extracted.size() - 9, 9, "/answer.p") == 0,
              "the program is extracted from the archive");

        eo::SelectMachine(MACHINEZX81);
        frames(250);
        CHECK(eo::InsertTape(extracted), "extracted program inserted (auto-load)");
        frames(600);
        typeZX81("r|");
        CHECK(rtrim(zx81Screen()[0]) == "42", "program from the archive prints 42");

        std::string other = dir + "/other.zip";
        CHECK(writeZip(other, "readme.doc", program), "archive without programs written");
        CHECK(eo::ExpandZip(other).empty(), "an archive without programs is refused");
}

// The WAV deck (upstream wavload_.cpp): SAVE records sound, which is
// written as a .wav file and loaded back in real time.
static void testWavDeck(const std::string& dir)
{
        printf("wav-deck\n");
        eo::SelectMachine(MACHINEZX81);
        frames(250);
        Form1->InWaveLoaderClick(NULL);
        Form1->OutWaveLoaderClick(NULL);
        WavLoad->NewWav1Click(NULL);
        WavLoad->AutoStartStop1->Down = true;
        WavLoad->AutoloadonInsert1->Down = true;

        typeZX81("10p42|");
        typeZX81("s\"t\"|");
        frames(1500);           // real time: about 24 s of emulated time
        CHECK(!WavLoad->Recording, "recording stopped after SAVE");
        CHECK(rtrim(zx81Screen()[23]) == "0/0", "SAVE finished (report 0/0)");

        std::string wav = dir + "/test.wav";
        CHECK(eo::SaveTape(wav), "deck written as .wav file");
        struct stat sb;
        CHECK(stat(wav.c_str(), &sb) == 0 && sb.st_size > 10000, "plausible .wav file size");

        eo::PowerCycle();
        frames(250);
        typeZX81("l|");
        CHECK(rtrim(zx81Screen()[0]).empty(), "power cycle cleared the program");
        CHECK(eo::InsertTape(wav), "insert .wav (auto-load)");
        frames(2500);
        typeZX81("r|");
        CHECK(rtrim(zx81Screen()[0]) == "42", "program loaded from the .wav prints 42");

        Form1->InTZXManagerClick(NULL);
        Form1->OutTZXManagerClick(NULL);
}

// A file's bytes (none when it cannot be read).
static std::vector<unsigned char> fileBytes(const std::string& path)
{
        std::vector<unsigned char> b;
        if (FILE* f = fopen(path.c_str(), "rb"))
        {
                unsigned char buf[4096];
                size_t n;
                while ((n = fread(buf, 1, sizeof(buf), f)) > 0) b.insert(b.end(), buf, buf + n);
                fclose(f);
        }
        return b;
}

// The first 'len' bytes of 'b' written to 'path'.
static void writeBytes(const std::string& path, const std::vector<unsigned char>& b, size_t len)
{
        FILE* f = fopen(path.c_str(), "wb");
        if (!f) return;
        if (len && fwrite(b.data(), 1, len, f) != len) printf("  (could not write %s)\n", path.c_str());
        fclose(f);
}

// Files cut short or damaged: the loaders refuse them, or keep what they
// hold, instead of reading garbage past their end.
static void testShortReads(const std::string& dir)
{
        printf("short-reads\n");
        std::string cut;

        // TZX: the ZX81 program saved as a .tzx, then cut inside its last
        // block (a tape of its own: the emulator's deck is left alone).
        TTZXFile* t = new TTZXFile();   // () zeroes it: the class has no constructor
        std::string tzx = dir + "/short.tzx";
        CHECK(t->LoadFile((dir + "/test.p").c_str(), false) && t->SaveFile(tzx.c_str()), ".p written as .tzx");
        std::vector<unsigned char> b = fileBytes(tzx);
        CHECK(t->LoadFile(tzx.c_str(), false) && t->Blocks >= 1, "whole .tzx loads");
        int blocks = t->Blocks;
        cut = dir + "/short-cut.tzx";
        writeBytes(cut, b, b.size() - 10);
        CHECK(t->LoadFile(cut.c_str(), false) && t->Blocks == blocks - 1, ".tzx cut short: its last block is dropped");
        writeBytes(cut, b, 5);
        CHECK(!t->LoadFile(cut.c_str(), false), ".tzx cut inside its header is refused");
        delete t;

        // WAV: the recording from wav-deck, cut in half, then without data.
        std::string wav = dir + "/test.wav";
        b = fileBytes(wav);
        TWavFile* w = new TWavFile;
        CHECK(w->LoadFile(wav.c_str()) && w->NoSamples > 0, "whole .wav loads");
        unsigned int samples = w->NoSamples;
        cut = dir + "/short-cut.wav";
        writeBytes(cut, b, b.size() / 2);
        CHECK(w->LoadFile(cut.c_str()) && w->NoSamples > 0 && w->NoSamples < samples, ".wav cut short keeps the samples it has");
        writeBytes(cut, b, 44);
        CHECK(!w->LoadFile(cut.c_str()), ".wav without samples is refused");
        std::vector<unsigned char> z = b;
        z[32] = z[33] = 0;              // fmt: 0 bytes a sample
        writeBytes(cut, z, z.size());
        CHECK(!w->LoadFile(cut.c_str()), ".wav with 0 bytes a sample is refused");

        // CSW 1.1 at 44100 Hz: pulses of 3, 5 (in the long form) and 2 samples.
        std::vector<unsigned char> c(32, 0);
        memcpy(c.data(), "Compressed Square Wave\x1a\x01\x01\x44\xac\x01", 28);
        const unsigned char pulses[] = { 3, 0, 5, 0, 0, 0, 2 };
        c.insert(c.end(), pulses, pulses + sizeof(pulses));
        cut = dir + "/short.csw";
        writeBytes(cut, c, c.size());
        CHECK(w->LoadFile(cut.c_str()) && w->NoSamples == 10, ".csw: 10 samples");
        CHECK(w->SampleRate == 44100, ".csw: 44100 Hz");
        writeBytes(cut, c, c.size() - 4);
        CHECK(w->LoadFile(cut.c_str()) && w->NoSamples == 3, ".csw cut inside a long pulse ends before it");
        delete w;

        // RZX: a header cut short, and a creator block cut short.
        cut = dir + "/short.rzx";
        std::vector<unsigned char> r = { 'R', 'Z', 'X', '!', 0, 12, 0, 0, 0, 0, 0x10, 29, 0, 0, 0, 'E', 'i', 'g' };
        writeBytes(cut, r, 5);
        CHECK(rzx_playback(cut.c_str()) != RZX_OK, ".rzx cut inside its header is refused");
        writeBytes(cut, r, r.size());
        CHECK(rzx_playback(cut.c_str()) != RZX_OK, ".rzx with a creator block cut short is refused");
}

// Help > Keyboard Map (Keyboard_.cpp): the picture follows the machine.
static void testKeyboardMap()
{
        printf("keyboard-map\n");
        CHECK(eo::SelectMachine(MACHINEZX80), "select ZX80");
        Form1->KeyboardMap1Click(NULL);
        if (getenv("EO_TEST_DEBUG"))
                for (TComponent* c : Keyboard->Components)
                        if (TImage* im = dynamic_cast<TImage*>(c)) if (im->Visible) printf("  visible: %s\n", im->Name.c_str());
        CHECK(Keyboard->Visible && Keyboard->zx80kb->Visible && !Keyboard->zx81kb->Visible, "ZX80 keyboard shown");
        CHECK(KeyboardFunctions->Visible, "ZX80 integral functions shown beside it");

        // The PC '-' key on the ZX80: SHIFT+J (row A14 bit 3, row A8 bit 0),
        // not upstream's SHIFT+K ('+').
        PCAllKeysUp();
        PCKeyDown(VK_OEM_MINUS);
        CHECK(ZXKeyboard[6] == 8 && (ZXKeyboard[0] & 1), "ZX80: PC '-' presses SHIFT+J");
        PCKeyUp(VK_OEM_MINUS);
        PCAllKeysUp();
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        CHECK(Keyboard->zx81kb->Visible && !Keyboard->zx80kb->Visible && !KeyboardFunctions->Visible, "ZX81 keyboard shown");
        // Keys typed in the keyboard map window: the left Shift (as the host
        // reports it) is the machine's SHIFT there too: SHIFT-L is '='.
        {
                bool rshift = emulator.UseRShift;
                emulator.UseRShift = false;
                eo::AllKeysUp();
                WORD k = VK_LSHIFT;
                Keyboard->FormKeyDown(Keyboard, k, TShiftState());
                k = 'L';
                Keyboard->FormKeyDown(Keyboard, k, TShiftState());
                CHECK((ZXKeyboard[0] & 1) && (ZXKeyboard[6] & 2), "keyboard map window: left Shift + L presses SHIFT+L");
                Keyboard->FormKeyUp(Keyboard, k, TShiftState());
                k = VK_LSHIFT;
                Keyboard->FormKeyUp(Keyboard, k, TShiftState());
                CHECK(!(ZXKeyboard[0] & 1) && !(ZXKeyboard[6] & 2), "keyboard map window: both released");
                eo::AllKeysUp();
                emulator.UseRShift = rshift;
        }
        CHECK(eo::SelectMachine(MACHINEACE), "select Jupiter Ace");
        if (getenv("EO_TEST_DEBUG"))
                for (TComponent* c : Keyboard->Components)
                        if (TImage* im = dynamic_cast<TImage*>(c)) if (im->Visible) printf("  visible: %s\n", im->Name.c_str());
        CHECK(Keyboard->acekb->Visible && !Keyboard->zx81kb->Visible, "Jupiter Ace keyboard shown");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81 again");
        Form1->KeyboardMap1Click(NULL);
        CHECK(!Keyboard->Visible, "keyboard map closed");

        // Every keyboard map picture is one of the port's PNGs
        // (port/resources/keyboards): traced, photographed or upstream's
        // bitmap enlarged; none is left a .bmp.
        int pictures = 0;
        for (TForm* form : { (TForm*)Keyboard, (TForm*)Keypad128, (TForm*)KeyboardFunctions })
                for (TComponent* c : form->Components)
                        if (TImage* im = dynamic_cast<TImage*>(c))
                        {
                                const std::vector<unsigned char>& d = im->Picture->Bitmap->Data;
                                bool png = d.size() > 1000 && d[1] == 'P' && d[2] == 'N' && d[3] == 'G';
                                if (!png) printf("  not a PNG: %s\n", im->Name.c_str());
                                pictures += png;
                        }
        CHECK(pictures == 31, "all 31 keyboard map pictures are PNGs");

        // The other pictures the port shows are PNGs too
        // (port/resources/pictures, upstream's bitmaps enlarged four
        // times), shown at their bitmaps' size (DataScale).
        auto png = [](const TBitmap* b) {
                return b->Data.size() > 100 && b->Data[1] == 'P' && b->Data[2] == 'N' && b->Data[3] == 'G';
        };
        CHECK(png(HW->ZX80Btn->Glyph) && HW->ZX80Btn->Glyph->DataScale == 4.0, "machine button: a PNG four times its size");
        CHECK(png(TZX->PlayBtn->Glyph) && png(WavLoad->RecordBtn->Glyph), "tape buttons: PNGs");
        CHECK(png(Artifacts->Image1->Picture->Bitmap) && png(Splash->Image1->Picture->Bitmap), "Artifacts and splash pictures: PNGs");
        CHECK(Keyboard->zx81kb->Picture->Bitmap->DataScale > 3.5, "keyboard map: an enlarged PNG");
}

// File > Save Screenshot (a .bmp of the picture) and Load/Save Memory
// Block (upstream MemSave_.cpp).
static void testScreenshotAndMemoryBlock(const std::string& dir)
{
        printf("screenshot-memory-block\n");
        eo::SelectMachine(MACHINEZX81);
        frames(100);

        std::string bmp = dir + "/shot.bmp";
        CHECK(SaveScreenShot(bmp.c_str()), "screenshot written");
        unsigned char h[54] = { 0 };
        if (FILE* f = fopen(bmp.c_str(), "rb")) { size_t n = fread(h, 1, 54, f); (void)n; fclose(f); }
        int w = h[18] | h[19] << 8, ht = h[22] | h[23] << 8, bits = h[28];
        struct stat sb;
        CHECK(h[0] == 'B' && h[1] == 'M' && bits == 24 && w == 320 && ht == 240, "24-bit 320x240 .bmp (normal border)");
        CHECK(stat(bmp.c_str(), &sb) == 0 && sb.st_size == 54 + 320 * 3 * 240, "file size matches");

        // Save 16 bytes of RAM, change them, load them back.
        std::string blk = dir + "/block.bin";
        for (int i = 0; i < 16; i++) memory[0x7000 + i] = (BYTE)(0xA0 + i);
        MemSave->SaveMem();             // headless: the dialog returns at once
        MemSave->Address->Text = "$7000";
        MemSave->Size->Text = "16";
        MemSave->Fname->Text = blk.c_str();
        MemSave->Save->Click();
        CHECK(stat(blk.c_str(), &sb) == 0 && sb.st_size == 16, "memory block saved (16 bytes)");
        for (int i = 0; i < 16; i++) memory[0x7000 + i] = 0;
        MemSave->LoadMem();
        MemSave->Address->Text = "28672";       // $7000
        MemSave->Fname->Text = blk.c_str();
        MemSave->Save->Click();
        bool same = true;
        for (int i = 0; i < 16; i++) same = same && memory[0x7000 + i] == (BYTE)(0xA0 + i);
        CHECK(same, "memory block loaded back");
}

// Interface 1 RS232 to a file (upstream issue 9): applying the settings,
// as start-up does for every machine, leaves the output file alone; the
// first byte the Interface 1 sends creates it afresh.
static void testIF1OutputFile(const std::string& config)
{
        printf("if1-output-file\n");
        std::string out = config + "/rs232-out.bin";
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        IF1->ComPortList->ItemIndex = 1;            // FILE...
        IF1->OutputFileEdit->Text = out.c_str();
        IF1->ComPortListChange(NULL);
        IF1->OKClick(NULL);
        eo::Shutdown();                             // writes EightyOne.ini
        if (FILE* f = fopen(out.c_str(), "wb")) { fputs("old output", f); fclose(f); }
        CHECK(eo::Initialise(eo::FromProgramDir(EO_DEFAULT_DATADIR), config), "restart (ZX81, RS232 to a file)");
        CHECK(emulator.machine == MACHINEZX81 && IF1->ComPortList->ItemIndex == 1, "... settings restored");
        CHECK(fileBytes(out).size() == 10, "start-up leaves the RS232 output file alone");
        IF1->OKClick(NULL);
        CHECK(fileBytes(out).size() == 10, "so does OK");

        IF1->SendSerialData('A', 9600);
        IF1->SendSerialData('B', 9600);
        IF1->OKClick(NULL);                         // closes the file
        std::vector<unsigned char> b = fileBytes(out);
        CHECK(b.size() == 2 && b[0] == 'A' && b[1] == 'B', "the first byte sent starts the file afresh");

        IF1->ComPortList->ItemIndex = 0;            // Nothing, for the tests after
        IF1->ComPortListChange(NULL);
        IF1->OKClick(NULL);
        remove(out.c_str());
}

// The ZX97 options and the TZX block editors (Tape Manager > Edit Block).
static void testZX97AndTapeEditors(QuietHost& host)
{
        printf("zx97-tzx-editors\n");
        ZX97 z;
        memset(&z, 0, sizeof(z));
        z.protectab = 1;
        z.bankswitch = 1;
        ZX97Dialog->UpdateFormSettings(z);
        CHECK(ZX97Dialog->ProtectAB->Checked && ZX97Dialog->SwapRAMROM->Checked &&
              !ZX97Dialog->Protect08->Checked, "ZX97 dialog shows the settings");
        ZX97Dialog->ProtectB0->Checked = true;
        ZX97Dialog->OKClick(NULL);
        ZX97 back;
        memset(&back, 0, sizeof(back));
        ZX97Dialog->RetrieveFormSettings(back);
        CHECK(back.protectb0 && back.protectab && !back.protect08, "ZX97 dialog OK keeps the changes");

        TZXFile.NewTZX();
        int pause = TZXFile.AddPauseBlock(100);
        host.onModal = [](TForm*) { EditPauseForm->Edit->Text = "250"; };
        TZXFile.EditBlock(pause, 100, 100);
        CHECK(TZXFile.Tape[pause].Pause == 250, "pause editor sets the pause");

        int text = TZXFile.AddTextBlock((char*)"Message");
        AnsiString shown;
        host.onModal = [&shown](TForm*) { shown = EditTextForm->Edit->Text; EditTextForm->Edit->Text = "Hello"; };
        TZXFile.EditBlock(text, 100, 100);
        CHECK(shown == "Message", "text editor shows the text");
        CHECK(TZXFile.Tape[text].Head.Text.TextLen == 5 &&
              !memcmp(TZXFile.Tape[text].Data.Data, "Hello", 5), "text editor sets the text");

        int archive = TZXFile.AddArchiveBlock((char*)"Title");
        host.onModal = [&shown](TForm*) {
                shown = EditArchiveInfo->Title->Text;
                EditArchiveInfo->Author->Text = "Me";
                EditArchiveInfo->Comments->Lines->Text = "one\ntwo";
        };
        TZXFile.EditBlock(archive, 100, 100);
        CHECK(shown == "Title", "archive editor shows the title");
        const unsigned char* a = TZXFile.Tape[archive].Data.Data;
        CHECK(TZXFile.Tape[archive].Head.Archive.NoStrings == 3, "archive info has title, author, comments");
        CHECK(a[0] == 0 && a[1] == 5 && a[7] == 2 && a[8] == 2 && !memcmp(a + 9, "Me", 2) &&
              a[11] == 0xFF && a[12] == 10 && !memcmp(a + 13, "one\r\ntwo\r\n", 10),
              "archive strings as upstream writes them (comment lines end in CR LF)");

        char bytes[20];
        for (int i = 0; i < 20; i++) bytes[i] = (char)(0x26 + i);   // ZX81 "A".."T"
        int rom = TZXFile.AddROMBlock(bytes, 20);
        int lines = 0;
        host.onModal = [&shown, &lines](TForm*) { lines = EditDataForm->Data->Lines->Count; shown = EditDataForm->Data->Lines->Strings[0]; };
        TZXFile.EditBlock(rom, 100, 100);
        CHECK(lines == 2 && shown.Pos("0000: 26 27 28") == 1 && shown.Pos(": ABCDEFGHIJKLMNOP"),
              "data editor shows a hex and ZX81 text dump");

        int general = TZXFile.AddGeneralBlock(bytes, 4);
        host.onModal = [&lines](TForm*) { lines = EditGeneralForm->SymDefD->Lines->Count; EditGeneralForm->Pause->Text = "1234"; };
        TZXFile.EditBlock(general, 100, 100);
        CHECK(lines == 2 && TZXFile.Tape[general].Pause == 1234, "general block editor: symbols and pause");

        int hw = TZXFile.AddHWTypeBlock(0, 0x0C);
        bool checked = false;
        host.onModal = [&checked](TForm*) { checked = EditHWInfoForm->RadioButton3->Checked; EditHWInfoForm->RadioButton1->Checked = true; };
        TZXFile.EditBlock(hw, 100, 100);
        CHECK(checked, "hardware editor shows 'runs' for the ZX81 entry");
        CHECK(TZXFile.Tape[hw].Head.HWType.NoTypes == 1 && TZXFile.Tape[hw].Data.HWTypes[0].Information == 3,
              "hardware editor sets 'uses special features'");
        host.onModal = nullptr;

        // The empty row after the last block selected while the tape plays:
        // the player used to run off the end of the block table (SIGSEGV).
        TZXFile.Playing = false;
        TZXFile.CurBlock = 0;
        CHECK(TZXFile.Start(), "tape starts");
        for (int b = TZXFile.Blocks; b < TZX_MAX_BLOCKS; b++) TZXFile.Tape[b].BlockID = 0;   // unused entries
        TZXFile.CurBlock = TZXFile.Blocks;
        for (int i = 0; i < 100 && TZXFile.Playing; i++) TZXFile.ClockTick(machine.clockspeed);
        CHECK(!TZXFile.Playing && TZXFile.CurBlock <= TZXFile.Blocks,
              "playing past the last block stops the tape");
        TZXFile.NewTZX();
}

// View > Zoom > 300% (port-only): between 200% and 400%, exclusive, saved.
static void testZoom300(const std::string& dir)
{
        printf("zoom-300\n");
        std::vector<TMenuItem*> zoom;
        for (TComponent* c : Form1->Components)
        {
                TMenuItem* item = dynamic_cast<TMenuItem*>(c);
                if (item && item->Parent == Form1->N2001->Parent) zoom.push_back(item);
        }
        CHECK(zoom.size() >= 4 && zoom[1] == Form1->N2001 && zoom[2] == Form1->N3001 && zoom[3] == Form1->N4001,
              "300% sits between 200% and 400%");
        CHECK(Form1->N3001->ShortCut == 0x4072, "300% is Ctrl+F3");
        Form1->N3001->Click();
        CHECK(Form1->N3001->Checked && !Form1->N1001->Checked && !Form1->N2001->Checked && !Form1->N4001->Checked,
              "300% checks only itself");
        std::string file = dir + "/zoom.ini";
        remove(file.c_str());
        {
                TIniFile ini(file.c_str());
                Form1->SaveSettings(&ini);
                ini.UpdateFile();
        }
        Form1->N1001->Click();
        {
                TIniFile ini(file.c_str());
                Form1->LoadSettings(&ini);
        }
        CHECK(Form1->N3001->Checked && !Form1->N1001->Checked, "300% is saved and restored");
        Form1->N1001->Click();
}

// Interface 1: FORMAT a microdrive cartridge on a 48K Spectrum.  Keys are
// given to the ROM directly (LAST_K + FLAGS bit 5), so keyword tokens such
// as FORMAT (0xD0) need no keyboard-mode juggling.
static void specKey(int code)
{
        for (int i = 0; i < 50 && (spec48_getbyte(23611) & 0x20); i++) frames(1);
        spec48_setbyte(23560, code);
        spec48_setbyte(23611, spec48_getbyte(23611) | 0x20);
        frames(3);
}

// A Spectrum text line, matched against the ROM font (0x3D00).
static std::string specLine(int row)
{
        std::string text;
        for (int col = 0; col < 32; col++)
        {
                int base = 0x4000 + ((row & 0x18) << 8) + ((row & 7) << 5) + col;
                char found = '?';
                for (int ch = 32; ch < 128 && found == '?'; ch++)
                {
                        bool same = true;
                        for (int y = 0; y < 8 && same; y++)
                                same = spec48_getbyte(base + (y << 8)) == spec48_getbyte(0x3D00 + (ch - 32) * 8 + y);
                        if (same) found = (char)ch;
                }
                text += found;
        }
        return text;
}

// Interface 1 with a microdrive: FORMAT, SAVE * and CAT on a cartridge,
// and the menus that follow the interface.
static void testInterface1(const std::string& dir)
{
        printf("interface1\n");
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        HW->FDCBox->ItemIndex = HW->SelectEntry(HW->FDCBox, "ZX Interface 1");
        HW->FDCBoxChange(HW->FDCBox);
        HW->NoMicrodrivesComboBox->ItemIndex = 1;
        HW->NoMicrodrivesComboBox->Text = "1";
        HW->NoMicrodrivesComboBoxChange(HW->NoMicrodrivesComboBox);
        HW->UpdateHardwareSettings(false);
        CHECK(machine.floppytype == FLOPPYIF1 && IF1->MDVNoDrives == 1, "Interface 1 with one microdrive");
        CHECK(Form1->Interface1Ports->Enabled, "Options > Ports > Interface 1 enabled");

        // A new, blank cartridge as Drives > New... makes it (Plus3Drives.cpp).
        std::string cart = dir + "/test.mdr";
        FILE* blank = fopen(cart.c_str(), "wb");
        for (int i = 0; i < 254 * 543; i++) fputc(0xFC, blank);
        fputc(0x00, blank);
        fclose(blank);
        IF1->MDVSetFileName(0, (char*)cart.c_str());
        P3Drive->FormShow(NULL);
        CHECK(Form1->DiskDrives1->Enabled && P3Drive->MicrodriveGroup->Visible &&
              !P3Drive->FloppyDriveGroup->Visible && P3Drive->MDV0Text->Text == cart.c_str() &&
              P3Drive->MDV0Text->Visible && !P3Drive->MDV1Text->Visible,
              "Drives window: one microdrive, showing the cartridge");
        eo::PowerCycle();
        frames(150);

        // A tape in the deck, started and stopped by the ROM's LOAD: the
        // microdrive must not start it (upstream issue 40).
        eo::TapeOptions tapeWas = eo::GetTapeOptions(), tapeOpts = tapeWas;
        tapeOpts.flashLoad = true;
        tapeOpts.autoStart = true;
        tapeOpts.autoLoad = false;
        eo::SetTapeOptions(tapeOpts);
        CHECK(eo::InsertTape(dir + "/test.tap"), "a tape in the deck (flash load, auto start/stop)");

        const int line[] = { 0xD0, '"', 'm', '"', ';', '1', ';', '"', 'e', 'i', 'g', 'h', 't', 'y', '"', 13 };
        for (int c : line) specKey(c);
        for (int i = 0; i < 3000 && !IF1->MotorRunning(); i++) frames(1);
        CHECK(IF1->MotorRunning(), "FORMAT starts the microdrive motor");
        // FORMAT writes, then verifies (the motor stops in between): done
        // when it has been off for two seconds.
        int idle = 0;
        for (int i = 0; i < 20000 && idle < 100; i++)
        {
                frames(1);
                idle = IF1->MotorRunning() ? 0 : idle + 1;
        }
        CHECK(idle >= 100, "FORMAT finishes");
        CHECK(spec48_getbyte(23610) == 0xFF && specLine(23).find("0 OK") == 0, "FORMAT reports 0 OK");

        // SAVE *"m";1;"hello" then CAT 1: the program is read back.
        auto run = [](const std::vector<int>& keys) {
                for (int c : keys) specKey(c);
                int quiet = 0;
                for (int i = 0; i < 20000 && quiet < 100; i++)
                {
                        frames(1);
                        quiet = IF1->MotorRunning() ? 0 : quiet + 1;
                }
        };
        run({ 0xF8, '*', '"', 'm', '"', ';', '1', ';', '"', 'h', 'e', 'l', 'l', 'o', '"', 13 });
        CHECK(specLine(23).find("0 OK") == 0, "SAVE * to the microdrive reports 0 OK");
        run({ 0xCF, '1', 13 });
        bool name = false, file = false;
        for (int row = 0; row < 24; row++)
        {
                std::string text = specLine(row);
                if (text.find("eighty") == 0) name = true;
                if (text.find("hello") != std::string::npos) file = true;
        }
        CHECK(name && file, "CAT 1 lists the cartridge name and the saved program");

        IF1->MDVSetFileName(0, NULL);                   // eject: writes the file
        FILE* f = fopen(cart.c_str(), "rb");     // .mdr: 254 sectors of header + data
        std::vector<unsigned char> data;
        if (f)
        {
                int ch;
                while ((ch = fgetc(f)) != EOF) data.push_back((unsigned char)ch);
                fclose(f);
        }
        int names = 0;
        for (size_t i = 0; i + 10 <= data.size(); i++)
                if (!memcmp(&data[i], "eighty    ", 10)) names++;
        CHECK(names > 100, "the cartridge's sectors carry its name");
        CHECK(data.size() == 254 * 543 + 1, "the cartridge file keeps its size");
        eo::TapeStatus tape = eo::GetTapeStatus();
        CHECK(tape.block == 0 && !tape.playing, "the microdrive did not start the tape");
        // LOAD "" still starts it (the Spectrum's own ROM).
        for (int c : { 0xEF, (int)'"', (int)'"', 13 }) specKey(c);
        frames(300);
        CHECK(peek16(23627) - peek16(23635) > 5 && peek(peek16(23635) + 4) == 0xF5,
              "LOAD \"\" with the Interface 1: the tape starts and loads (10 PRINT ...)");
        eo::EjectTape();
        eo::SetTapeOptions(tapeWas);

        HW->FDCBox->ItemIndex = HW->SelectEntry(HW->FDCBox, "None");
        HW->FDCBoxChange(HW->FDCBox);
        HW->UpdateHardwareSettings(false);
        CHECK(!Form1->DiskDrives1->Enabled, "no drives: File > Drives... disabled");
}

// TClientSocket (Interface 1's TCP/IP serial link) against a local server
// (on Windows built with the real Winsock: port/tests/loopback_win.c).
#ifdef _WIN32
extern "C" {
intptr_t eo_test_listen(int* port);
intptr_t eo_test_accept(intptr_t server);
int eo_test_send(intptr_t s, const void* buffer, int count);
int eo_test_recv(intptr_t s, void* buffer, int count);
void eo_test_close(intptr_t s);
}
#else
// A server on 127.0.0.1, on a free port (*port); accept, send, receive and
// close on it.
static intptr_t eo_test_listen(int* port)
{
        int server = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t len = sizeof(addr);
        if (server < 0) return -1;
        if (::bind(server, (sockaddr*)&addr, sizeof(addr)) != 0 || listen(server, 1) != 0 ||
            getsockname(server, (sockaddr*)&addr, &len) != 0)
        {
                close(server);
                return -1;
        }
        *port = ntohs(addr.sin_port);
        return server;
}
static intptr_t eo_test_accept(intptr_t server) { return accept((int)server, NULL, NULL); }
static int eo_test_send(intptr_t s, const void* buffer, int count) { return (int)send((int)s, buffer, count, 0); }
static int eo_test_recv(intptr_t s, void* buffer, int count) { return (int)recv((int)s, buffer, count, 0); }
static void eo_test_close(intptr_t s) { close((int)s); }
#endif

static void testClientSocket()
{
        printf("client-socket\n");
        int port = 0;
        intptr_t server = eo_test_listen(&port);
        CHECK(server >= 0, "local test server");
        if (server < 0) return;

        TClientSocket client(NULL);
        bool failed = false;
        client.OnError = [&failed](TObject*, TCustomWinSocket*, TErrorEvent, int& code) { failed = true; code = 0; };
        client.Host = "127.0.0.1";
        client.Port = port;
        client.Open();
        intptr_t peer = eo_test_accept(server);
        unsigned char out = 0x5A;
        int sent = 0;
        for (int i = 0; i < 100 && !sent; i++) { sent = client.Socket->SendBuf(&out, 1); if (!sent) usleep(10000); }
        unsigned char got = 0;
        CHECK(!failed && sent == 1 && eo_test_recv(peer, &got, 1) == 1 && got == 0x5A, "byte sent to the server");
        unsigned char reply = 0xA5;
        eo_test_send(peer, &reply, 1);
        int waiting = 0;
        for (int i = 0; i < 100 && !waiting; i++) { waiting = client.Socket->ReceiveLength(); if (!waiting) usleep(10000); }
        unsigned char in = 0;
        CHECK(waiting == 1 && client.Socket->ReceiveBuf(&in, 1) == 1 && in == 0xA5, "byte received from the server");
        eo_test_close(peer);
        eo_test_close(server);

        TClientSocket refused(NULL);
        bool error = false;
        refused.OnError = [&error](TObject*, TCustomWinSocket*, TErrorEvent, int& code) { error = true; code = 0; };
        refused.Host = "127.0.0.1";
        refused.Port = port;                            // closed now
        refused.Open();
        // Windows retries a refused connection for about a second.
        for (int i = 0; i < 500 && !error; i++) { refused.Socket->ReceiveLength(); if (!error) usleep(10000); }
        CHECK(error, "a refused connection reports OnError");
}

#ifdef _WIN32
// Windows' COM ports: listed, and a port that is not there cannot be
// opened (the tests leave the machine's real ports alone: opening one
// changes its DTR and RTS lines).
static void testSerialPortsWindows()
{
        printf("serial-ports\n");
        TStringList ports;
        EO_EnumerateSerialPorts(&ports);
        bool named = true;
        for (int i = 0; i < ports.Count; i++)
        {
                AnsiString name = ports.Strings[i];
                printf("  %s\n", name.c_str());
                if (name.SubString(1, 3) != "COM") named = false;
        }
        CHECK(named, "serial ports listed by their COM names");
        TComPort port(NULL);
        port.Port = "COM255";
        AnsiString message;
        try { port.Open(); } catch (EComPort& e) { message = e.Message; }
        CHECK(!port.Connected && message.Pos("Could not open COM255: ") == 1,
              "a missing port cannot be opened, and says why");
}
#endif

// Drives > New hard disk: MakeHDF.cpp writes an RS-IDE .hdf image.
static void testMakeHDF(const std::string& dir)
{
        printf("make-hdf\n");
        std::string hdf = dir + "/new.hdf";
        remove(hdf.c_str());
        CreateHDF->FileName = hdf.c_str();
        CreateHDF->FormShow(NULL);
        CreateHDF->CylUpDown->Position = 10 - 32769;    // 10 cylinders (stored offset)
        CreateHDF->HeadUpDown->Position = 2;
        CreateHDF->SecUpDown->Position = 1;
        CreateHDF->SecUpDown->Click(btNext);            // 2 sectors, via the arrow
        CHECK(CreateHDF->SecUpDown->Position == 2 && CreateHDF->SecText->Text == "2",
              "up/down arrow raises the sector count and updates the text");
        CreateHDF->EightBit->Checked = false;
        CreateHDF->OKClick(NULL);
        struct stat st;
        CHECK(stat(hdf.c_str(), &st) == 0 && st.st_size == 512 + 16 + 10 * 2 * 2 * 512,
              "an image of header + 10x2x2 sectors of 512 bytes");
        FILE* f = fopen(hdf.c_str(), "rb");
        char magic[7] = { 0 };
        if (f) { if (fread(magic, 1, 6, f) != 6) magic[0] = 0; fclose(f); }
        CHECK(!strcmp(magic, "RS-IDE"), "RS-IDE header");
        CHECK(CreateHDF->Progress->Max == 20, "progress bar counts the tracks");
}

// Files dropped on the main window (eo::InsertDrive, eo::LoadSymbols):
// a floppy disk image into drive A, a cartridge into microdrive 1, a hard
// disk image into hard disk 0, only on a machine with such a drive; a
// symbol file into the debugger's symbols.
static void testDroppedFiles(const std::string& config)
{
        printf("dropped-files\n");
        std::string dsk = config + "/Examples/Spectrum Programs/Storage (Removable)/ZX Spectrum+3 (Amstrad)/"
                                   "Spectrum+3 Single-Sided 3 inch (180K) Blank Disk.dsk";
        std::string mdr = config + "/dropped.mdr", hdf = config + "/new.hdf";   // (testMakeHDF's)
        writeBytes(mdr, std::vector<unsigned char>(254 * 543 + 1, 0xFC), 254 * 543 + 1);

        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        CHECK(eo::InsertDrive(dsk) == eo::DriveNone, "48K, no disk interface: a .dsk is refused");
        CHECK(eo::InsertDrive(mdr) == eo::DriveNone, "48K, no Interface 1: a .mdr is refused");
        CHECK(eo::InsertDrive(hdf) == eo::DriveNone, "48K, no IDE interface: a .hdf is refused");
        CHECK(eo::InsertDrive(config + "/none.dsk") == eo::DriveUnreadable, "a missing .dsk is refused");
        CHECK(eo::InsertDrive(config + "/game.tap") == eo::DriveNotADisk, "a .tap is not a disk");

        HW->FDCBox->ItemIndex = HW->SelectEntry(HW->FDCBox, "ZX Interface 1");
        HW->FDCBoxChange(HW->FDCBox);
        HW->UpdateHardwareSettings(false);
        CHECK(eo::InsertDrive(mdr) == eo::DriveInserted && IF1->MDVGetFileName(0)
              && !strcmp(IF1->MDVGetFileName(0), mdr.c_str()) && P3Drive->MDV0Text->Text == mdr.c_str(),
              "Interface 1: the .mdr is in microdrive 1 (and the Drives window shows it)");
        IF1->MDVSetFileName(0, NULL);
        HW->FDCBox->ItemIndex = HW->SelectEntry(HW->FDCBox, "None");
        HW->FDCBoxChange(HW->FDCBox);
        HW->IDEBox->ItemIndex = HW->SelectEntry(HW->IDEBox, "divIDE 57 (R Gal)");
        HW->IDEBoxChange(HW->IDEBox);
        HW->UpdateHardwareSettings(false);
        CHECK(eo::InsertDrive(hdf) == eo::DriveInserted && P3Drive->HD0Text->Text == hdf.c_str(),
              "divIDE: the .hdf is hard disk 0");
        P3Drive->HD0EjectBtnClick(NULL);
        HW->IDEBox->ItemIndex = HW->SelectEntry(HW->IDEBox, "None");
        HW->IDEBoxChange(HW->IDEBox);
        HW->UpdateHardwareSettings(false);

        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCYPLUS3), "select Spectrum +3");
        CHECK(eo::InsertDrive(dsk, true) == eo::DriveInserted && !strcmp(machine.driveaimg, dsk.c_str())
              && P3Drive->DriveAText->Text == dsk.c_str(), "+3: the .dsk is in drive A");
        P3Drive->DriveAEjectBtnClick(NULL);
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "back to the Spectrum 48K");
        remove(mdr.c_str());

        std::string sym = config + "/dropped.sym";
        FILE* f = fopen(sym.c_str(), "w");
        if (f) { fputs("; symbols\n8000 START\n", f); fclose(f); }
        int address = 0;
        CHECK(eo::LoadSymbols(sym) && symbolstore::symbolToAddress("START", address) && address == 32768,
              ".sym (8000 START): START is 32768 for the debugger");
        CHECK(!eo::LoadSymbols(config + "/none.sym"), "a missing .sym is refused");
        remove(sym.c_str());
}

// Game controllers: what the GUI's SDL3 code publishes (EO_SetJoystick)
// appears under Control > Joystick 1 and drives the emulated joystick.
static TMenuItem* findEntry(TMenuItem* menu, const char* captionStart)
{
        for (TComponent* c : Form1->Components)
                if (TMenuItem* item = dynamic_cast<TMenuItem*>(c))
                        if (item->Parent == menu && item->Visible && item->Caption.Pos(captionStart) == 1) return item;
        return NULL;
}

// A plugged-in controller is listed in the Control menu, can be chosen
// for joystick 1 (not also 2), drives the Kempston joystick, and is
// dropped from the list when unplugged.
static void testGameControllers()
{
        printf("game-controllers\n");
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        HW->JoystickBox->ItemIndex = HW->SelectEntry(HW->JoystickBox, "Kempston");
        HW->JoystickBoxChange(HW->JoystickBox);
        HW->UpdateHardwareSettings(false);
        CHECK(machine.joystickInterfaceType == JOYSTICK_KEMPSTON, "Kempston interface");

        CHECK(findEntry(Form1->SelectJoystick1, "Game Controller") == NULL, "no controller listed before one is plugged in");
        EO_SetJoystick(2, 1, "Test Pad", 32767, 32767, 32767, 32767, 0);
        eo::JoysticksChanged();
        TMenuItem* entry = findEntry(Form1->SelectJoystick1, "Game Controller 3 (Test Pad)");
        CHECK(entry != NULL && Form1->SelectJoystick1->Enabled, "a plugged-in controller is listed by slot and name");
        if (!entry) return;
        entry->Click();
        CHECK(machine.joystick1Controller == 2 && entry->Checked, "choosing it maps joystick 1 to it");
        TMenuItem* other = findEntry(Form1->SelectJoystick2, "Game Controller 3");
        CHECK(other && !other->Enabled, "... and it can't also be joystick 2");

        CHECK(ReadJoystick1() == 0xFF, "centred, no button: nothing pressed");
        EO_SetJoystick(2, 1, "Test Pad", 0, 32767, 32767, 32767, 1);    // left + fire
        BYTE left = ReadJoystick1();
        CHECK(left == (0xFF & JoystickLeft1.Data & JoystickFire1.Data), "stick left and fire reach the joystick");
        EO_SetJoystick(2, 1, "Test Pad", 32767, 65535, 32767, 32767, 0);  // down
        CHECK(ReadJoystick1() == (0xFF & JoystickDown1.Data), "stick down");

        EO_SetJoystick(2, 0, NULL, 32767, 32767, 32767, 32767, 0);       // unplugged
        eo::JoysticksChanged();
        CHECK(machine.joystick1Controller == -1 && !findEntry(Form1->SelectJoystick1, "Game Controller"),
              "unplugging it removes it and unmaps joystick 1");
        CHECK(findEntry(Form1->SelectJoystick1, "None") && findEntry(Form1->SelectJoystick1, "None")->Checked,
              "joystick 1 back to None");

        HW->JoystickBox->ItemIndex = HW->SelectEntry(HW->JoystickBox, "None");
        HW->JoystickBoxChange(HW->JoystickBox);
        HW->UpdateHardwareSettings(false);
}

// ZX Printer: COPY on a ZX81 prints the screen on the paper (the printer
// window's picture).
static int darkPixels(TCanvas* canvas)
{
        int n = 0;
        for (TColor c : canvas->Surface())
                if (((c & 0xFF) + ((c >> 8) & 0xFF) + ((c >> 16) & 0xFF)) < 200) n++;
        return n;
}

// The ZX Printer prints COPY output on its paper and saves it as a .bmp.
static void testZXPrinter(const std::string& dir)
{
        printf("zx-printer\n");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        HW->ZXPrinter->Checked = true;
        HW->UpdateHardwareSettings(false);
        CHECK(machine.zxprinter, "ZX Printer connected");
        eo::PowerCycle();
        frames(250);

        ZXPrinter->ClearImageClick(NULL);
        TCanvas* paper = ZXPrinter->DisplayImage->Picture->Bitmap->Canvas;
        int before = darkPixels(paper);
        press('P');                     // PRINT "EIGHTYONE" ... then COPY
        press('P', true);               // "
        for (int k : { 'E', 'I', 'G', 'H', 'T', 'Y', 'O', 'N', 'E' }) press(k);
        press('P', true);
        press(VK_RETURN);
        frames(50);
        press('Z');                     // COPY
        press(VK_RETURN);
        frames(1500);
        int after = darkPixels(paper);
        CHECK(after > before + 100, "COPY prints ink on the paper");

        std::string bmp = dir + "/printout.bmp";
        remove(bmp.c_str());
        ZXPrinter->DisplayImage->Picture->Bitmap->SaveToFile(bmp.c_str());
        struct stat st;
        CHECK(stat(bmp.c_str(), &st) == 0 && st.st_size > 54, "the picture saves as a .bmp");

        HW->ZXPrinter->Checked = false;
        HW->UpdateHardwareSettings(false);
}

#ifndef _WIN32
// A pseudo-terminal standing in for a serial device: the emulator opens
// the slave side (as "COMn (/dev/pts/N)"), the test reads/writes the master.
static int openPty(std::string& slave)
{
        int master = posix_openpt(O_RDWR | O_NOCTTY);
        if (master < 0 || grantpt(master) != 0 || unlockpt(master) != 0) return -1;
        slave = ptsname(master);
        // raw, so bytes pass unchanged
        struct termios t;
        tcgetattr(master, &t);
        cfmakeraw(&t);
        tcsetattr(master, TCSANOW, &t);
        return master;
}

// What 'fd' has to read within 200 ms of quiet.
static std::string readAvailable(int fd)
{
        std::string got;
        struct pollfd p = { fd, POLLIN, 0 };
        while (poll(&p, 1, 200) > 0)
        {
                char buf[64];
                ssize_t n = read(fd, buf, sizeof(buf));
                if (n <= 0) break;
                got.append(buf, n);
        }
        return got;
}

#endif

// A whole file's contents ("" if it cannot be read).
static std::string fileText(const std::string& path)
{
        std::string text;
        if (FILE* f = fopen(path.c_str(), "rb"))
        {
                int c;
                while ((c = fgetc(f)) != EOF) text += (char)c;
                fclose(f);
        }
        return text;
}

// Centronics printer port (Parallel.cpp) and TS2050 serial port (8251,
// SerialPort.cpp): what the emulated machine sends reaches a file or a
// serial device.
static void testPorts(const std::string& dir)
{
        printf("ports\n");
        auto strobe = [](const char* text) {
                for (const char* c = text; *c; c++)
                {
                        PrinterWriteData((unsigned char)*c);
                        PrinterSetStrobe(1);
                        PrinterSetStrobe(0);
                }
        };

        std::string out = dir + "/printer.txt";
        remove(out.c_str());
        ParallelPort->ComPortList->ItemIndex = 1;               // FILE...
        ParallelPort->OutputFileEdit->Text = out.c_str();
        ParallelPort->OKClick(NULL);
        strobe("LPRINT");
        ParallelPort->ComPortList->ItemIndex = 0;               // Nothing (closes the file)
        ParallelPort->OKClick(NULL);
        CHECK(fileText(out) == "LPRINT", "printer port to a file");

#ifndef _WIN32  // Windows has no pseudo-terminals to stand in for a serial device
        std::string slave;
        int master = openPty(slave);
        CHECK(master >= 0, "pseudo-terminal for a serial device");
        if (master < 0) return;
        AnsiString device = AnsiString("COM9 (") + slave.c_str() + ")";
        ParallelPort->ComPortList->Items->Add(device);
        ParallelPort->ComPortList->ItemIndex = ParallelPort->ComPortList->Items->Count - 1;
        ParallelPort->OKClick(NULL);
        strobe("SERIAL");
        CHECK(readAvailable(master) == "SERIAL", "printer port to a serial device (upstream's hidden Port fixed)");
        ParallelPort->ComPortList->ItemIndex = 0;
        ParallelPort->OKClick(NULL);
#endif

        std::string rs232 = dir + "/ts2050.txt";
        remove(rs232.c_str());
        SerialConfig->ComPortList->ItemIndex = 0;               // FILE...
        SerialConfig->FileNameBox->Text = rs232.c_str();
        SerialConfig->Enabled->Checked = true;
        SerialConfig->OKClick(NULL);
        for (const char* c = "MODEM"; *c; c++) d8251writeDATA((BYTE)*c);
        SerialConfig->ComPortList->ItemIndex = 1;               // TCP/IP (closes the file)
        SerialConfig->TCPOutboundAddress->Text = "";
        SerialConfig->OKClick(NULL);
        CHECK(fileText(rs232) == "MODEM", "TS2050 serial port to a file");

#ifndef _WIN32
        SerialConfig->ComPortList->Items->Add(device);
        SerialConfig->ComPortList->ItemIndex = SerialConfig->ComPortList->Items->Count - 1;
        SerialConfig->Enabled->Checked = true;
        SerialConfig->OKClick(NULL);
        for (const char* c = "TX"; *c; c++) d8251writeDATA((BYTE)*c);
        CHECK(readAvailable(master) == "TX", "TS2050 serial port sends to a serial device");
        CHECK(write(master, "R", 1) == 1, "a byte arrives from the device");
        for (int i = 0; i < 20 && !(d8251readCTRL() & 2); i++)
        {
                usleep(20000);
                eo::ServiceTimers();                            // the port's polling timer
        }
        CHECK((d8251readCTRL() & 2) && d8251readDATA() == 'R', "... and the 8251 receives it");

        SerialConfig->Enabled->Checked = false;
        SerialConfig->ComPortList->ItemIndex = 0;
        SerialConfig->OKClick(NULL);
        close(master);
#else
        SerialConfig->Enabled->Checked = false;
        SerialConfig->ComPortList->ItemIndex = 0;
        SerialConfig->OKClick(NULL);
#endif
}

// First run: the folders the emulator writes to and the examples are copied
// to the user's configuration directory; large example disk images are
// unpacked there from their .tar.xz.
static void testUserFolders(const std::string& config)
{
        printf("user-folders\n");
        struct stat st;
        std::string vhd = config + "/Examples/ZX81 Programs/Storage (Non-Removable)/MWCFIde (Mike Wynne)/FatTest.vhd";
        CHECK(stat(vhd.c_str(), &st) == 0 && st.st_size == 134218240, "example disk image unpacked in the user's Examples");
#ifndef _WIN32  // Windows' stat has no st_blocks (and its tar writes the zeros)
        CHECK(stat(vhd.c_str(), &st) == 0 && st.st_blocks * 512 < 8 * 1024 * 1024, "... and kept sparse (little disk space)");
#endif
        CHECK(stat((vhd + ".tar.xz").c_str(), &st) != 0, "... its archive removed");
        CHECK(stat((config + "/NV_Memory/zx1541.nv").c_str(), &st) == 0 && st.st_size == 8192, "NV memory images copied");
        CHECK(stat((config + "/ZXpand_SD_Card/MENU.p").c_str(), &st) == 0, "ZXpand SD card copied");
        bool found = false;
        countMenuItems(Form1->ExampleZX81ProgramsMenuEntry, "Storage (Non-Removable)", &found);
        CHECK(found, "Help > examples menu lists the user's copy");
}

// Hardware > Defaults resets the dialog's controls (not applied until OK);
// upstream passed NULL to JoystickBoxChange, which reads Sender: a crash.
// Run last, as the controls are left at their defaults.
static void testHardwareDefaults()
{
        printf("hardware-defaults\n");
        HW->JoystickBox->ItemIndex = HW->SelectEntry(HW->JoystickBox, "Programmable");
        HW->JoystickBoxChange(HW->JoystickBox);
        CHECK(HW->JoystickUpBox->Text != "-", "programmable joystick: keys shown");
        HW->DefaultsButtonClick(HW->DefaultsButton);
        CHECK(HW->JoystickBox->ItemIndex == 0, "Defaults: no joystick interface");
        CHECK(HW->JoystickUpBox->Text == "-", "... and its keys cleared, no crash");
}

// ZXpand SD card: the ZX81 asks for upper-case names (LOAD "GAME" opens
// "GAME.P"); they find the card's files whatever their case, as on Windows.
extern void SetRoot(const char* root);
extern const char* createFullPath(const char* path);

static void testZXpandNames(const std::string& config)
{
        printf("zxpand-names\n");
        std::string card = config + "/ZXpand_SD_Card/";
        mkdir((card + "Games").c_str(), 0755);
        // The paths come back without "//" or "/./" (a $TMPDIR ending in
        // '/', as on macOS, puts one in 'config'): compare with the same.
        for (size_t i; (i = card.find("/./")) != std::string::npos; ) card.erase(i, 2);
        for (size_t i; (i = card.find("//")) != std::string::npos; ) card.erase(i, 1);
        FILE* f = fopen((card + "Games/PacMan.p").c_str(), "wb");
        if (f) fclose(f);

        // "Finds" means: the path given back is that file or folder.  A
        // case-insensitive file system (macOS's default) finds it as spelt,
        // so there the ZX81's spelling may come back unchanged.
        auto same = [](const char* a, const std::string& b) {
                struct stat sa, sb;
                return a && stat(a, &sa) == 0 && stat(b.c_str(), &sb) == 0 &&
                       sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
        };
        SetRoot("ZXpand_SD_Card");
        const char* p = createFullPath("MENU.P");
        CHECK(same(p, card + "MENU.p"), "MENU.P finds the card's MENU.p (boot program)");
        p = createFullPath("/GAMES/PACMAN.P");
        CHECK(same(p, card + "Games/PacMan.p"), "/GAMES/PACMAN.P finds Games/PacMan.p");
        p = createFullPath("GAMES");
        CHECK(same(p, card + "Games"), "GAMES finds the folder Games");
        p = createFullPath("NEW.P");
        CHECK(p && std::string(p) == card + "NEW.P", "a new file keeps the name given");
        p = createFullPath("/NOFOLDER/menu.p");
        CHECK(p && std::string(p) == card + "NOFOLDER/menu.p", "... also under a missing folder");
}

// Snapshots: save, scramble the machine, load, and compare RAM and the
// Z80's registers with what was saved.
struct MachineState
{
        std::vector<BYTE> ram;
        processor cpu;
};

// Memory from..to-1 and the Z80 registers now.
static MachineState captureState(int from, int to, bool spectrum)
{
        MachineState st;
        for (int a = from; a < to; a++) st.ram.push_back(spectrum ? spec48_getbyte(a) : memory[a]);
        st.cpu = z80;
        return st;
}

// Whether two register sets match (the ones snapshots keep).
static bool sameRegisters(const processor& a, const processor& b)
{
        return a.af.w == b.af.w && a.bc.w == b.bc.w && a.de.w == b.de.w && a.hl.w == b.hl.w &&
               a.af_.w == b.af_.w && a.bc_.w == b.bc_.w && a.de_.w == b.de_.w && a.hl_.w == b.hl_.w &&
               a.ix.w == b.ix.w && a.iy.w == b.iy.w && a.sp.w == b.sp.w && a.pc.w == b.pc.w &&
               a.i == b.i && a.im == b.im &&
               (a.iff1 != 0) == (b.iff1 != 0);        // .sna loads it as 4: any non-zero is on
}

// RAM equal, except (for .sna, which saves PC on the stack) the two bytes
// below SP.
static bool sameRam(const MachineState& a, const MachineState& b, int from, int ignoreAt = -1)
{
        if (a.ram.size() != b.ram.size()) return false;
        for (size_t i = 0; i < a.ram.size(); i++)
        {
                int addr = from + (int)i;
                if (ignoreAt >= 0 && (addr == ignoreAt || addr == ignoreAt + 1)) continue;
                if (a.ram[i] != b.ram[i]) return false;
        }
        return true;
}

// Overwrites memory from..to-1 and some registers (before loading a snapshot).
static void scramble(int from, int to, bool spectrum)
{
        for (int a = from; a < to; a++)
                if (spectrum) spec48_setbyte(a, (a * 7) & 0xFF);
                else memory[a] = (BYTE)((a * 7) & 0xFF);
        z80.pc.w ^= 0x1234;
        z80.sp.w ^= 0x0F0F;
        z80.hl.w ^= 0xFFFF;
        z80.ix.w ^= 0x5555;
}

// Snapshots (.z81, .z80, .sna) saved and loaded back give the same
// memory and registers.
// Spectrum 128K, the AY at ports FFFDh (register) and BFFDh (data): only
// A15-A12 of the high byte are decoded (upstream issue 132).  Music
// routines write with OUTI, which decrements B first: LD BC,FFFDh + OUTI
// goes to FEFDh, LD BC,BFFDh + OUTI to BEFDh.
extern BYTE SPECLastfffd;
// Jupiter Ace with the ACE User AY (ports DDh register, DFh data): reading
// a port whose device is not fitted gives the idle bus, not the next
// port's device (upstream's ace_readport fell through: port 73h without a
// TS2050 returned the AY's register).
#include "Ace/ace.h"
static void testAcePortReads()
{
        printf("ace-port-reads\n");
        CHECK(eo::SelectMachine(MACHINEACE), "select Jupiter Ace");
        HW->SoundCardBox->ItemIndex = HW->SelectEntry(HW->SoundCardBox, "Ace User");
        HW->SoundCardBoxChange(HW->SoundCardBox);
        HW->UpdateHardwareSettings(false);
        CHECK(machine.aytype == AY_TYPE_ACE_USER && !machine.ts2050 && !machine.zxprinter,
              "ACE User AY, no TS2050, no ZX Printer");
        int ts = 0;
        ace_writeport(0x00DD, 2, &ts);          // channel B's tone, fine (8 bits)
        ace_writeport(0x00DF, 0x5A, &ts);
        CHECK(ace_readport(0x00DD, &ts) == 0x5A, "port DDh reads the AY's register");
        BYTE p73 = ace_readport(0x0073, &ts);
        BYTE p77 = ace_readport(0x0077, &ts);
        BYTE pFB = ace_readport(0x00FB, &ts);
        CHECK(p73 == 0x20 && p77 == 0x20 && pFB == 0x20, "ports 73h, 77h and FBh read the idle bus (20h)");
        HW->SoundCardBox->ItemIndex = HW->SelectEntry(HW->SoundCardBox, "None");
        HW->SoundCardBoxChange(HW->SoundCardBox);
        HW->UpdateHardwareSettings(false);
}

static void testSpectrumAYPorts()
{
        printf("spectrum-ay-ports\n");
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY128), "select Spectrum 128K");
        frames(50);
        auto run = [](const std::vector<int>& code) {
                for (size_t i = 0; i < code.size(); i++) spec48_setbyte(0x8000 + i, code[i]);
                z80.pc.w = 0x8000; z80.sp.w = 0x9000; z80.iff1 = z80.iff2 = 0; z80.halted = 0;
                for (int n = 0; !z80.halted && n < 20; n++) z80_do_opcode();
        };
        spec48_setbyte(0x8100, 0x02);           // AY register 2 (tone B, fine)
        spec48_setbyte(0x8101, 0x5A);           // its value
        SPECLastfffd = 0; Sound.AYRegisterStore[2] = 0;
        run({0x01,0xFD,0xFF, 0x21,0x00,0x81, 0xED,0xA3, 0x76});        // LD BC,FFFDh; LD HL,8100h; OUTI
        CHECK(SPECLastfffd == 0x02, "OUTI to FEFDh selects an AY register");
        run({0x01,0xFD,0xBF, 0x21,0x01,0x81, 0xED,0xA3, 0x76});        // LD BC,BFFDh; LD HL,8101h; OUTI
        CHECK(Sound.AYRegisterStore[2] == 0x5A, "OUTI to BEFDh writes it");
        // The program went into RAM and left the Z80 halted: start again.
        eo::Reset();
        frames(50);
}

// EX (SP),HL / IX / IY with SP at FFFFh: the second byte is at 0000h (the
// address wraps round, as on a real Z80), not at 10000h, past the end of
// memory (a 48K Spectrum with the 128K's ROM crashed this way).
static void testZ80StackWrap()
{
        printf("z80-stack-wrap\n");
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        frames(50);
        int rom0 = spec48_getbyte(0x0000);
        struct { std::vector<int> code; const char* name; WORD* reg; } cases[] = {
                { {0x31,0xFF,0xFF, 0x21,0x34,0x12, 0xE3, 0x76}, "EX (SP),HL", &z80.hl.w },
                { {0x31,0xFF,0xFF, 0xDD,0x21,0x34,0x12, 0xDD,0xE3, 0x76}, "EX (SP),IX", &z80.ix.w },
                { {0x31,0xFF,0xFF, 0xFD,0x21,0x34,0x12, 0xFD,0xE3, 0x76}, "EX (SP),IY", &z80.iy.w } };
        for (auto& c : cases)
        {
                spec48_setbyte(0xFFFF, 0xAB);
                for (size_t i = 0; i < c.code.size(); i++) spec48_setbyte(0x8000 + i, c.code[i]);
                z80.pc.w = 0x8000; z80.iff1 = z80.iff2 = 0; z80.halted = 0;
                for (int n = 0; !z80.halted && n < 20; n++) z80_do_opcode();
                CHECK(*c.reg == ((rom0 << 8) | 0xAB) && spec48_getbyte(0xFFFF) == 0x34 && spec48_getbyte(0x0000) == rom0,
                      (std::string(c.name) + " with SP FFFFh: bytes from FFFFh and 0000h").c_str());
        }
        eo::Reset();
        frames(50);
}

// The AY's quiet volumes (upstream issue 51): a tone on channel A at
// volumes 0 to 4, and 15, of 15, 3 dB apart on the chip.  The levels were
// rounded to whole steps, so the quiet ones were silent; upstream's pull
// request 123 (0e28e2d, 7d5241f, ae8d8a2) keeps them as fractions.
static void testAYVolume(QuietHost& host)
{
        printf("ay-volume\n");
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY128), "select Spectrum 128K");
        frames(50);
        int level[5];
        for (int v = 0; v <= 4; v++)
        {
                Sound.AYWrite(7, 0x3E, 0);      // tone A only, no noise
                Sound.AYWrite(0, 0x40, 0);      // tone A period 40h (about 1.7 kHz)
                Sound.AYWrite(1, 0x00, 0);
                Sound.AYWrite(8, v, 0);         // channel A volume
                frames(3);
                host.ResetAudioLevel();
                frames(5);
                level[v] = host.AudioLevel();
        }
        Sound.AYWrite(8, 15, 0);
        frames(3);
        host.ResetAudioLevel();
        frames(5);
        int full = host.AudioLevel();
        printf("  level at volume 15: %d\n", full);
        printf("  levels at volumes 0-4: %d %d %d %d %d\n", level[0], level[1], level[2], level[3], level[4]);
        CHECK(level[0] == 0, "AY volume 0: silence");
        CHECK(level[1] > 0, "AY volume 1 is audible");
        CHECK(level[1] < level[2] && level[2] < level[3] && level[3] < level[4],
              "AY volumes 1 to 4 each louder than the one before");
        CHECK(full > 20 * level[4], "AY volume 15 much louder still (33 dB above 4)");

        // Switching off and on (Hard Reset) silences the AY (upstream issue 2).
        eo::PowerCycle();
        frames(3);
        host.ResetAudioLevel();
        frames(20);
        CHECK(host.AudioLevel() == 0, "AY silent after a power cycle");
        Sound.AYWrite(8, 0, 0);
        Sound.AYWrite(7, 0x3F, 0);
        eo::Reset();
        frames(50);
}

// The pitch of a steady tone (upstream issue 31): the beeper on the 48K
// and the AY on the 128K.  Each period of the sound, in samples, measured
// between rising crossings of the middle level over 'n' frames: their
// mean, and the shortest and longest.
static void tonePeriods(QuietHost& host, int n, double& mean, double& shortest, double& longest)
{
        host.recorded.clear();
        host.recording = true;
        frames(n);
        host.recording = false;
        const std::vector<int16_t>& r = host.recorded;
        int lo = 32767, hi = -32768;
        for (int16_t v : r) { lo = std::min(lo, (int)v); hi = std::max(hi, (int)v); }
        double mid = (lo + hi) / 2.0;
        std::vector<double> up;
        for (size_t i = 1; i < r.size(); i++)
                if (r[i - 1] < mid && r[i] >= mid)
                        up.push_back((double)(i - 1) + (mid - r[i - 1]) / (double)(r[i] - r[i - 1]));
        mean = shortest = longest = 0;
        if (up.size() < 3) return;
        mean = (up.back() - up.front()) / (double)(up.size() - 1);
        shortest = 1e9;
        for (size_t i = 1; i < up.size(); i++)
        {
                shortest = std::min(shortest, up[i] - up[i - 1]);
                longest = std::max(longest, up[i] - up[i - 1]);
        }
}

// The beeper: the T-states the last instruction of a Spectrum frame ran
// over were dropped, so its frames drifted against the emulator's (50 a
// second, 882 samples each); about once a second one ran a scanline short
// or long, and a steady tone jumped by 3 samples.
static void testAudioPitch(QuietHost& host)
{
        printf("audio-pitch\n");
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        frames(150);
        // DI; LD A,0; loop: XOR 10h; OUT (FEh),A; LD B,0; DJNZ $; JP loop:
        // the speaker turns over every 7+11+7+(255*13+8)+10 = 3358 T-states.
        std::vector<int> code = { 0xF3, 0x3E,0x00, 0xEE,0x10, 0xD3,0xFE, 0x06,0x00, 0x10,0xFE, 0xC3,0x03,0x80 };
        for (size_t i = 0; i < code.size(); i++) spec48_setbyte(0x8000 + i, code[i]);
        z80.pc.w = 0x8000; z80.sp.w = 0x9000; z80.halted = 0;
        frames(10);
        double expect = 2 * 3358 * 882.0 / machine.tperframe;     // 84.76 samples (520 Hz)
        double mean, shortest, longest;
        tonePeriods(host, 250, mean, shortest, longest);
        printf("  beeper: period %.3f samples (expected %.3f, OUT waits for the ULA), %.3f to %.3f\n",
               mean, expect, shortest, longest);
        CHECK(mean > expect && mean < expect * 1.001, "beeper: the tone's pitch");
        CHECK(shortest > expect - 1.5 && longest < expect + 1.5, "beeper: every period steady (no jump at frame ends)");
        eo::Reset();
        frames(50);

        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY128), "select Spectrum 128K");
        frames(50);
        Sound.AYWrite(7, 0x3E, 0);      // tone A only
        Sound.AYWrite(0, 252, 0);       // period 252: 1773400 / (16 * 252) = 439.8 Hz
        Sound.AYWrite(1, 0, 0);
        Sound.AYWrite(8, 15, 0);
        frames(5);
        expect = 44100 * 16 * 252 / 1773400.0;                    // 100.27 samples
        tonePeriods(host, 100, mean, shortest, longest);
        printf("  AY: period %.3f samples (expected %.3f), %.3f to %.3f\n", mean, expect, shortest, longest);
        CHECK(std::fabs(mean - expect) < 0.01, "AY: the tone's pitch");
        CHECK(shortest > expect - 1.5 && longest < expect + 1.5, "AY: every period steady");
        Sound.AYWrite(8, 0, 0);
        Sound.AYWrite(7, 0x3F, 0);
        eo::Reset();
        frames(50);
}

// Inverse Video (upstream issue 41): the ZX80 and ZX81 turn bright white
// paper and black ink into black paper and bright white ink; the
// Spectrum's ink becomes its (not bright) white paper.
static void testInverseVideo(QuietHost& host)
{
        printf("inverse-video\n");
        // The screen's two colours: paper (the commonest) and ink.
        auto colours = [&](uint32_t& paper, uint32_t& ink) {
                std::map<uint32_t, int> n;
                for (uint32_t p : host.screen) n[p & 0xFFFFFF]++;
                paper = ink = 0;
                int np = -1, ni = -1;
                for (auto& kv : n)
                        if (kv.second > np) { ink = paper; ni = np; paper = kv.first; np = kv.second; }
                        else if (kv.second > ni) { ink = kv.first; ni = kv.second; }
        };
        struct { int machine, model; const char* name; bool bright; } ms[] = {
                { MACHINEZX81, 0, "ZX81", true }, { MACHINEZX80, 0, "ZX80", true },
                { MACHINESPECTRUM, SPECCY48, "Spectrum 48K", false } };
        for (auto& m : ms)
        {
                CHECK(eo::SelectMachine(m.machine, m.model), (std::string("select ") + m.name).c_str());
                frames(200);
                uint32_t paper, ink, invPaper, invInk;
                colours(paper, ink);
                Form1->InverseVideoClick(Form1);
                frames(5);
                colours(invPaper, invInk);
                Form1->InverseVideoClick(Form1);
                frames(5);
                printf("  %s: paper %06X ink %06X, inverse: paper %06X ink %06X\n", m.name, paper, ink, invPaper, invInk);
                CHECK(invPaper == ink && invInk == paper,
                      (std::string(m.name) + " inverse: paper and ink swapped" + (m.bright ? " (ink bright white)" : "")).c_str());
        }
}

// Snapshots saved and loaded again: the ZX81's .z81 and the Spectrum's
// formats bring back the RAM and the Z80's registers, and the machine
// runs on from where it was.
static void testSnapshots(const std::string& dir)
{
        printf("snapshots\n");

        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        frames(250);
        press('P');
        for (int k : { '1', '2', '3' }) press(k);
        press(VK_RETURN);
        frames(50);
        std::string z81 = dir + "/snap.z81";
        remove(z81.c_str());
        MachineState zx81 = captureState(0x4000, 0x8000, false);
        CHECK(eo::SaveSnapshot(z81), "ZX81: saved .z81");
        scramble(0x4000, 0x8000, false);
        CHECK(eo::LoadSnapshot(z81), "ZX81: loaded .z81");
        CHECK(sameRam(zx81, captureState(0x4000, 0x8000, false), 0x4000), "ZX81 .z81: RAM restored");
        CHECK(sameRegisters(zx81.cpu, z80), "ZX81 .z81: Z80 registers restored");
        frames(20);
        CHECK(rtrim(zx81Screen()[0]) == "123", "ZX81 .z81: runs on (the screen still shows 123)");

        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        frames(150);
        for (int a = 0x8000; a < 0x8100; a++) spec48_setbyte(a, a & 0xFF);     // a marker
        for (const char* ext : { ".z80", ".sna" })
        {
                std::string file = dir + "/snap48" + ext;
                remove(file.c_str());
                MachineState st = captureState(0x4000, 0x10000, true);
                std::string what = std::string("Spectrum 48K ") + ext;
                CHECK(eo::SaveSnapshot(file), (what + ": saved").c_str());
                scramble(0x4000, 0x10000, true);
                CHECK(eo::LoadSnapshot(file), (what + ": loaded").c_str());
                bool sna = std::string(ext) == ".sna";
                CHECK(sameRam(st, captureState(0x4000, 0x10000, true), 0x4000, sna ? st.cpu.sp.w - 2 : -1),
                      (what + ": RAM restored").c_str());
        }

        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY128), "select Spectrum 128K");
        frames(200);
        std::string z80file = dir + "/snap128.z80";
        remove(z80file.c_str());
        MachineState st128 = captureState(0x4000, 0x10000, true);
        CHECK(eo::SaveSnapshot(z80file), "Spectrum 128K .z80: saved");
        scramble(0x4000, 0x10000, true);
        CHECK(eo::LoadSnapshot(z80file), "Spectrum 128K .z80: loaded");
        CHECK(sameRam(st128, captureState(0x4000, 0x10000, true), 0x4000) && sameRegisters(st128.cpu, z80),
              "Spectrum 128K .z80: paged-in RAM and registers restored");
        frames(100);
        CHECK(z80.pc.w != 0 || z80.sp.w != 0, "Spectrum 128K: runs on after loading");

        CHECK(eo::SelectMachine(MACHINEZX81), "back to the ZX81");
}

// The debugger: an execute breakpoint stops the emulation at its address;
// stepping runs one instruction.
static void testDebugger()
{
        printf("debugger\n");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        frames(100);
        const int keyScan = 0x02BB;             // ZX81 ROM KEYBOARD routine, called every frame
        breakpoint bp(keyScan, BP_EXE);
        CHECK(Dbg->AddBreakPoint(bp), "execute breakpoint added");
        for (int i = 0; i < 10 && !emulation_stop; i++) frames(1);
        CHECK(emulation_stop && z80.pc.w == keyScan, "the emulation stops at the breakpoint");
        CHECK(Dbg->BPList->Cells[0][0].Pos("$02BB") > 0, "breakpoint list shows it");

        int pc = z80.pc.w;
        Dbg->SingleStepClick(NULL);
        frames(1);
        CHECK(z80.pc.w != pc && emulation_stop, "Step: one instruction on, still stopped");

        Dbg->DelBreakPoint(0);

        // Skip NMI and Skip INT (upstream issue #4): in SLOW mode the ZX81's
        // display is drawn by NMIs and INTs that nest or return elsewhere.
        // Stepping must still come back to the program (not to the display
        // file, at 8000h and up), each step soon, and Run must work at once
        // while a step is still skipping.
        Dbg->SkipNMIBtn->Checked = true;
        Dbg->SkipINTBtn->Checked = true;
        int longest = 0, inDisplay = 0, pending = -1;
        for (int st = 0; st < 3000; st++)
        {
                int n = 0;
                Dbg->SingleStepClick(NULL);
                while (n < 5000 && !(emulation_stop && !Dbg->DoNext)) { frames(1); n++; }
                if (n > longest) longest = n;
                if (z80.pc.w >= 0x8000) inDisplay++;
                if (n > 1 && pending < 0) pending = st;
        }
        printf("  (3000 steps skipping: longest %d frames, %d in the display file)\n", longest, inDisplay);
        CHECK(pending >= 0, "skipping: some steps run through the display");
        CHECK(inDisplay == 0, "skipping: no step stops in the display file");
        CHECK(longest <= 3, "skipping: every step ends within 3 frames");

        bool caught = false;
        for (int st = 0; st < 3000 && !caught; st++)
        {
                Dbg->SingleStepClick(NULL);
                frames(1);
                if (emulation_stop && !Dbg->DoNext) continue;   // a step that ended
                caught = true;
                Dbg->RunStopClick(NULL);                        // the button still says Run
                CHECK(emulation_stop && !Dbg->DoNext, "Run during a skipping step: stopped, the step dropped");
                Dbg->RunStopClick(NULL);
                frames(20);
                CHECK(!emulation_stop && emulator.single_step == 0, "Run during a skipping step: runs on the next click");
                Dbg->RunStopClick(NULL);                        // stop again
        }
        CHECK(caught, "a step still skipping was caught");
        Dbg->SkipNMIBtn->Checked = false;
        Dbg->SkipINTBtn->Checked = false;
        CHECK(emulation_stop, "stopped again");

        // The register menu's "Break On Write": a write breakpoint (the
        // breakpoint type is the menu item's Tag, from the .dfm).
        Dbg->MemDumpPopup->Tag = 0x4100;
        Dbg->OnWrite1->Click();
        CHECK(Dbg->BPList->Cells[0][0].Pos("WR") == 1, "Break On Write adds a write breakpoint");
        Dbg->DelBreakPoint(0);

        Dbg->RunStopClick(NULL);                // run
        frames(20);
        CHECK(!emulation_stop, "Run: going again with the breakpoint removed");
}

// The memory viewer draws through the GDI emulation (gdi.cpp) onto its
// form's canvas: address column, bytes in the built-in font (a changed
// byte in red) and, in the "traditional" view, the machine's characters.
static bool cellHasGlyph(TCanvas* c, int x, int y, char ch, TColor ink)
{
        // compare with the font: a pixel is ink where the glyph has a bit
        TBitmap probe;
        probe.Width = 8;
        probe.Height = 13;
        EO_DrawText(probe.Canvas, 0, 0, &ch, 1, 0x000001, 0xFFFFFF, true, nullptr);
        int w = c->SurfaceWidth();
        const std::vector<TColor>& px = c->Surface();
        for (int row = 0; row < 13; row++)
                for (int col = 0; col < 8; col++)
                {
                        bool bit = probe.Canvas->Surface()[row * 8 + col] == 0x000001;
                        bool drawn = px[(size_t)(y + row) * w + x + col] == ink;
                        if (bit != drawn) return false;
                }
        return true;
}

// The memory viewer: addresses, bytes (changed ones in red), the machine's
// characters, text runs, and no reads outside memory at its end.
static void testMemoryViewer()
{
        printf("memory-viewer\n");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        frames(100);
        TMemoryWindow* mw = MemoryWindow;
        mw->ClearChanges();
        mw->BaseAddress = 0x4000;
        dirtyBird.insert(0x4001);               // as if the program wrote it
        mw->UpdateChanges();
        mw->OnPaint(mw);
        TCanvas* c = mw->Canvas;
        CHECK(c->SurfaceWidth() == mw->ClientWidth && c->SurfaceHeight() == mw->ClientHeight,
              "the viewer paints its whole client area");

        // Rows start below the column headings (1.5 text lines).
        int rowY = 13 + 13 / 2;
        TColor text = (TColor)GetSysColor(COLOR_WINDOWTEXT);
        bool address = cellHasGlyph(c, 0, rowY, '4', text) && cellHasGlyph(c, 8, rowY, '0', text) &&
                       cellHasGlyph(c, 16, rowY, '0', text) && cellHasGlyph(c, 24, rowY, '0', text);
        CHECK(address, "first row's address reads 4000");

        // Byte cells: 3 characters wide after a 6-character margin, text
        // inset half a character; $4001 (the second cell) is the changed one.
        char hex[3];
        snprintf(hex, sizeof(hex), "%02X", memory[0x4001]);
        int x = 6 * 8 + 1 * 24 + 4;
        CHECK(cellHasGlyph(c, x, rowY, hex[0], (TColor)RGB(200, 0, 0)) &&
              cellHasGlyph(c, x + 8, rowY, hex[1], (TColor)RGB(200, 0, 0)),
              "a changed byte is shown in red");
        snprintf(hex, sizeof(hex), "%02X", memory[0x4000]);
        x = 6 * 8 + 4;
        CHECK(cellHasGlyph(c, x, rowY, hex[0], text) && cellHasGlyph(c, x + 8, rowY, hex[1], text),
              "an unchanged byte is shown in the text colour");

        // The character column: the ZX81 character set (black on white).
        int black = 0, white = 0;
        int w = c->SurfaceWidth();
        for (int y = rowY + 3; y < rowY + 11; y++)
                for (int xx = w / 2; xx < w - 24; xx++)
                {
                        TColor p = c->Surface()[(size_t)y * w + xx];
                        if (p == (TColor)RGB(0, 0, 0)) black++;
                        if (p == (TColor)RGB(255, 255, 255)) white++;
                }
        CHECK(black > 0 && white > 0, "characters from the ZX81 character set");
        CHECK(c->PixelArt, "the copied characters mark the canvas for even scaling");

        // The text also reaches the form's canvas as runs (for the GUI's
        // real font), intact until something draws over them.
        const TCanvas::TextRun* run = nullptr;
        for (const TCanvas::TextRun& r : c->TextRuns())
                if (r.x == 0 && r.y == rowY && r.text == "4000") run = &r;
        CHECK(run && c->TextRunIntact(*run), "the address is a text run on the form's canvas");
        if (run)
        {
                TCanvas::TextRun copy = *run;
                c->Pixels[1][rowY + 1] = (TColor)RGB(1, 2, 3);
                CHECK(!c->TextRunIntact(copy), "a run drawn over is no longer intact");
        }

        // Scrolled to the end of memory on a Spectrum (the scroll bar's
        // end): the last rows go past $FFFF, which upstream read, and the
        // Spectrum's paging crashed on it.
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        static BYTE (*realGetbyte)(int) = nullptr;
        static int outOfRange = 0;
        realGetbyte = machine.getbyte;
        outOfRange = 0;
        machine.getbyte = [](int a) -> BYTE {
                if (a < 0 || a > 0xFFFF) { outOfRange++; return 0; }
                return realGetbyte(a);
        };
        int modes[] = { TMemoryWindow::MWVM_TRADITIONAL, TMemoryWindow::MWVM_WORD, TMemoryWindow::MWVM_BYTE,
                        TMemoryWindow::MWVM_BINARY, TMemoryWindow::MWVM_DECIMAL };
        for (int mode : modes)
        {
                mw->SetViewMode(mode);
                mw->OnPaint(mw);                        // the scroll range for this view
                mw->BaseAddress = 0xFFFF;               // its end
                mw->OnPaint(mw);
        }
        machine.getbyte = realGetbyte;
        CHECK(outOfRange == 0, "the viewer reads no address outside $0000-$FFFF at the end of memory");
        mw->SetViewMode(TMemoryWindow::MWVM_TRADITIONAL);
        mw->BaseAddress = 0;
        CHECK(eo::SelectMachine(MACHINEZX81), "ZX81 again");
        mw->ClearChanges();
}

// The live memory overview: 256 addresses per row of a 256 x 256 picture
// (CreateDIBSection), reads in red, writes in blue, stretched onto the
// form (StretchBlt).  0-64K: the ZX81 ROM's 8K is the top eighth.
static void testLiveMemory()
{
        printf("live-memory\n");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        LiveMemoryWindow->Show();
        LiveMemoryWindow->Reset();
        frames(50);
        LiveMemoryWindow->OnPaint(LiveMemoryWindow);
        TCanvas* c = LiveMemoryWindow->Canvas;
        int w = c->SurfaceWidth(), h = c->SurfaceHeight();
        int romReads = 0, ramWrites = 0;
        for (int y = 0; y < 256 && y < h; y++)
                for (int x = 0; x < 512 && x < w; x++)
                {
                        TColor p = c->Surface()[(size_t)y * w + x];
                        if (p & 0xFF000000) continue;
                        if (y < 32 && (p & 0xFF)) romReads++;                   // red
                        if (y >= 64 && y < 128 && ((p >> 16) & 0xFF)) ramWrites++; // blue, 16-32K
                }
        CHECK(romReads > 100, "reads of the ROM shown in red");
        CHECK(ramWrites > 0, "writes to RAM shown in blue");
        LiveMemoryWindow->Close();
}

// The menu items ported last: View > Annotations, Options > Configuration,
// Tools > BASIC Listing and Sound Output.
static TMenuItem* menuChild(TMenuItem* parent, const char* caption)
{
        for (TComponent* c : Form1->Components)
        {
                TMenuItem* m = dynamic_cast<TMenuItem*>(c);
                if (m && m->Parent == parent && m->Visible && m->Caption == caption) return m;
        }
        return NULL;
}

// The last menu items: annotations, gather windows, configurations,
// Sound Output, BASIC Lister.
static void testMenuItems(const std::string& config)
{
        printf("menu-items\n");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");

        // Annotations: all on, the emulator told, the menu pictures ticked.
        Form1->SelectAllColourisations->Click();
        CHECK(emulator.ColouriseHorizontalSyncPulse && emulator.ColouriseBackPorch &&
              emulator.ColouriseUserProgramInstructionStartPositions, "Select All: the emulator colours them");
        CHECK(Form1->HorizontalSyncPulse->ImageIndex == (1 | 16), "horizontal sync: blue, ticked");
        unsigned int pixels[256];
        CHECK(MenuImage && MenuImage(Form1->HorizontalSyncPulse, pixels) && pixels[3 * 16 + 3] == 0x0000C0,
              "its menu picture is blue");
        Form1->HorizontalSyncPulse->Click();
        CHECK(!emulator.ColouriseHorizontalSyncPulse && Form1->HorizontalSyncPulse->ImageIndex == 1,
              "one item off: emulator and tick follow");
        Form1->DeselectAllColourisations->Click();
        CHECK(!emulator.ColouriseVerticalSyncPulse && !emulator.ColouriseBackPorch, "Deselect All");

        // The Spectrum has none (HW_.cpp -> EnableAnnotationOptions).
        Form1->VerticalSyncPulse->Click();
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        CHECK(!Form1->VerticalSyncPulse->Enabled && !Form1->VerticalSyncPulse->Checked &&
              !emulator.ColouriseVerticalSyncPulse, "Spectrum: annotations off and disabled");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        CHECK(Form1->VerticalSyncPulse->Enabled, "ZX81: annotations enabled again");

        // Configurations: saved settings listed, loaded and deleted.
        Form1->VerticalSyncPulse->Click();
        std::string ini = config + "/mytest.ini";
        {
                TIniFile f(ini.c_str());
                SaveFormSettings(&f);
        }
        Form1->BuildConfigMenu();
        TMenuItem* item = menuChild(Form1->Config1, "mytest");
        CHECK(item != NULL, "configuration listed in Options > Configuration");
        CHECK(menuChild(Form1->DeleteConfigurations, "mytest") != NULL && Form1->DeleteAll->Enabled,
              "... and under Delete Configurations");
        Form1->DeselectAllColourisations->Click();
        if (item) item->Click();
        CHECK(Form1->VerticalSyncPulse->Checked && emulator.ColouriseVerticalSyncPulse,
              "loading it restores its settings");
        if (TMenuItem* del = menuChild(Form1->DeleteConfigurations, "mytest")) del->Click();
        struct stat st;
        CHECK(stat(ini.c_str(), &st) != 0 && !menuChild(Form1->Config1, "mytest"), "deleted: file and menu item gone");
        Form1->DeselectAllColourisations->Click();

        // BASIC listing of a typed program; a click on a line selects it.
        frames(250);
        typeZX81("10p42|");
        typeZX81("20p7|");
        frames(50);
        Form1->BasicListerOption->Click();
        CHECK(BasicLister->Visible, "Tools > BASIC Listing shows the lister");
        AnsiString lines = BasicLister->StatusBar->Panels->Items[0]->Text;
        CHECK(lines.Pos("Lines 2") == 1, "status: 2 lines");
        BasicLister->OnPaint(BasicLister);
        TCanvas* c = BasicLister->Canvas;
        int ink = 0;
        for (int y = BasicLister->ToolBar->Height; y < BasicLister->ToolBar->Height + 8; y++)
                for (int x = 0; x < 64 && x < c->SurfaceWidth(); x++)
                        ink += (c->Surface()[(size_t)y * c->SurfaceWidth() + x] & 0xFFFFFF) == 0;
        CHECK(ink > 10, "first line drawn in the ZX81 font");
        BasicLister->OnMouseDown(BasicLister, mbLeft, TShiftState(), 20, BasicLister->ToolBar->Height + 10);
        CHECK(BasicLister->StatusBar->Panels->Items[1]->Text.Pos("Line 20: $") == 1, "click on line 20 selects it");
        // Info: the format notes, word-wrapped labels (WordWrap from the .dfm).
        CHECK(BasicListingFormatInfoForm->Label26->WordWrap && BasicListingFormatInfoForm->Label26->Height > 19,
              "Info's format notes are multi-line word-wrapped labels");
        Form1->BasicListerOption->Click();
        CHECK(!BasicLister->Visible, "and closes it");

        // Sound output: the video sound's wave drawn off the centre line.
        Form1->SoundOutput1->Click();
        CHECK(SoundOutput->Visible, "Tools > Sound Output shows its window");
        bool vsync = zx81.vsyncsound;
        zx81.vsyncsound = 1;
        frames(10);
        TCanvas* sc = SoundOutput->Canvas;
        int w = sc->SurfaceWidth(), h = sc->SurfaceHeight(), off = 0;
        for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                        if (std::abs(y - h / 2) > 3 && (sc->Surface()[(size_t)y * w + x] & 0xFFFFFF) == 0) off++;
        CHECK(off > 20, "the wave is drawn");
        zx81.vsyncsound = vsync;
        Form1->SoundOutput1->Click();
        CHECK(!SoundOutput->Visible, "and closes it");
}

// The start-up splash (splashImpl.cpp): shown while the forms were created,
// one progress step per form, then closed by the GUI.
static void testSplash()
{
        printf("splash\n");
        CHECK(eo::SplashShown(), "splash shown at start-up (Show Splash Screen on)");
        CHECK(Splash->Progress->Position == Splash->Progress->Max, "progress: one step per form, complete");
        CHECK(Splash->Action->Caption == "Initialising Machine Emulation...", "last step: the machine");
        CHECK(Form1->EnableSplashScreen->Checked, "View > Show Splash Screen ticked");
        eo::CloseSplash();
        CHECK(!eo::SplashShown(), "closed");
}

// Upstream's MessageBox questions reach the host with their buttons and
// icon, and its answer comes back to the caller.
static void testQuestions(QuietHost& host)
{
        printf("questions\n");
        host.answer = HostNo;
        int r = Application->MessageBox("Delete it?", "Test", MB_YESNO | MB_ICONQUESTION);
        CHECK(r == IDNO && host.lastQuestion == "Delete it?" && host.lastButtons == HostYesNo &&
              host.lastKind == HostQuestion, "a Yes/No question answered No returns IDNO");
        host.answer = HostCancel;
        r = MessageBox(NULL, "Create it?", "Test", MB_OKCANCEL | MB_ICONQUESTION);
        CHECK(r == IDCANCEL && host.lastButtons == HostOkCancel, "OK/Cancel (Win32 MessageBox) answered Cancel");
        host.answer = HostYes;
        r = Application->MessageBox("Again?", "Test", MB_YESNOCANCEL | MB_ICONWARNING);
        CHECK(r == IDYES && host.lastButtons == HostYesNoCancel && host.lastKind == HostWarning,
              "Yes/No/Cancel with a warning icon answered Yes");
        host.lastQuestion.clear();
        Application->MessageBox("Just so you know", "Test", MB_OK);
        CHECK(host.lastQuestion.empty(), "an OK box is a message, not a question");

        // The hard disk picker (Drives window): cancelling the file dialog,
        // or declining to create a missing image, attaches nothing.
        AnsiString before = P3Drive->HD0Text->Text;
        int dialogs = host.fileDialogs;
        P3Drive->HD0FSBtnClick(P3Drive);
        CHECK(host.fileDialogs == dialogs + 1 && P3Drive->HD0Text->Text == before,
              "hard disk picker cancelled: no image attached");
        host.chooseFile = "/nonexistent-eightyoneplus-test/disk";
        host.answer = HostCancel;
        host.lastQuestion.clear();
        P3Drive->HD0FSBtnClick(P3Drive);
        CHECK(host.lastQuestion.find("disk.hdf does not exist") != std::string::npos &&
              P3Drive->HD0Text->Text == before, "missing image, \"create it?\" cancelled: nothing attached");
        host.chooseFile.clear();
        host.answer = (HostAnswer)0;
}

// Sets up a scratch configuration directory, starts the emulator with the
// QuietHost and runs every test; exits 1 if any check failed.
int main()
{
        setvbuf(stdout, NULL, _IONBF, 0);
        QuietHost host;
        SetHost(&host);

#ifdef _WIN32
        const char* tmp = getenv("TEMP");
        std::string config = std::string(tmp && *tmp ? tmp : "C:\\Windows\\Temp") + "\\eightyoneplus-tests";
        for (char& c : config) if (c == '\\') c = '/';
#else
        const char* tmp = getenv("TMPDIR");
        std::string config = std::string(tmp && *tmp ? tmp : "/tmp") + "/eightyoneplus-tests";
#endif
        // Start from upstream defaults, not a previous run's settings.
        remove((config + "/EightyOne.ini").c_str());
        // ... and a first run's copies of the user folders (testUserFolders)
        for (const char* folder : { "Examples", "NV_Memory", "ZXpand_SD_Card" })
        {
#ifdef _WIN32
                std::string path = config + "\\" + folder;
                for (char& c : path) if (c == '/') c = '\\';
                if (system(("if exist \"" + path + "\" rmdir /s /q \"" + path + "\"").c_str()) != 0) return 1;
#else
                if (system(("rm -rf '" + config + "/" + folder + "'").c_str()) != 0) return 1;
#endif
        }
        if (!eo::Initialise(eo::FromProgramDir(EO_DEFAULT_DATADIR), config)) return 1;

        testSplash();

        printf("zx81-boot\n");
        CHECK(eo::SelectMachine(MACHINEZX81), "select ZX81");
        CHECK(emulator.romcrc == CRCZX81_ED3, "edition 3 ROM loaded");
        frames(250);
        std::vector<std::string> s = zx81Screen();
        CHECK(memory[0x4004] == 0x00 && memory[0x4005] == 0x80, "RAMTOP = 0x8000 (16K)");
        CHECK((memory[0x4010] | (memory[0x4011] << 8)) == 0x4396, "full 793-byte display file");
        CHECK(rtrim(s[23]) == "k", "K cursor on the bottom line");

        printf("zx81-basic\n");
        press('P');
        press('2');
        press('K', true);       // SHIFT+K = '+'
        press('2');
        press(VK_RETURN);
        frames(100);
        s = zx81Screen();
        CHECK(rtrim(s[0]) == "4", "PRINT 2+2 prints 4");
        CHECK(rtrim(s[23]) == "0/0", "report 0/0");

        testZ80();
        testZX81UpperOperands();

        printf("spectrum\n");
        CHECK(eo::SelectMachine(MACHINESPECTRUM, SPECCY48), "select Spectrum 48K");
        frames(150);
        // The copyright line sits in the bottom character row: look for ink
        // pixels there and a clean paper area above it.
        int inkBottom = 0, inkTop = 0;
        uint32_t paper = host.screen.empty() ? 0 : host.screen[(size_t)120 * host.width + 160];
        for (int y = 0; y < host.height; y++)
                for (int x = 0; x < host.width; x++)
                {
                        bool ink = host.screen[(size_t)y * host.width + x] != paper;
                        if (y >= 200 && y < 216 && x >= 32 && x < 288) inkBottom += ink;
                        if (y >= 40 && y < 190 && x >= 32 && x < 288) inkTop += ink;
                }
        CHECK(inkBottom > 200 && inkTop == 0, "copyright message on an empty screen");

        testZX81Tape(config);
        testZip(config);
        testWavDeck(config);
        testShortReads(config);
        testZX81Listing(config);
        testSpectrumTape(config);
        testSound(host);
        testHardwareSettings(config);
        testIF1OutputFile(config);
        testTvAndSpeed(host);
        testHelpMenus();
        testKeyboardMap();
        testScreenshotAndMemoryBlock(config);
        testZX97AndTapeEditors(host);
        testZoom300(config);
        testInterface1(config);
        testClientSocket();
#ifdef _WIN32
        testSerialPortsWindows();
#endif
        testMakeHDF(config);
        testDroppedFiles(config);
        testGameControllers();
        testZXPrinter(config);
        testPorts(config);
        testUserFolders(config);
        testZXpandNames(config);
        testSpectrumAYPorts();
        testAcePortReads();
        testZ80StackWrap();
        testAYVolume(host);
        testInverseVideo(host);
        testAudioPitch(host);
        testSnapshots(config);
        testDebugger();
        testMemoryViewer();
        testLiveMemory();
        testMenuItems(config);
        testQuestions(host);
        testHardwareDefaults();

        eo::Shutdown();
        SetHost(NULL);
        printf("%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
        return failures ? 1 : 0;
}
