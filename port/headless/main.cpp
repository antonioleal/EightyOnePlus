/* EightyOne+ - headless runner.
 *
 * Boots a machine without any GUI, runs it for a number of frames and
 * writes the final screen to a PPM file.  Used to test the emulation core.
 *
 *   eightyoneplus-headless [--data DIR] [--machine zx81|zx80|spec48|spec128|ace]
 *                      [--frames N] [--ppm FILE] [--ascii] [--type TEXT]
 *                      [--load TAPE] [--no-flash]
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "emulator.h"
#include "host.h"
#include "zx81config.h"
#include "vkcodes.h"

// Keeps the last frame (for the PPM / ASCII output) and counts frames and
// sound; everything else is the default host's (messages to stderr).
class HeadlessHost : public IHost
{
public:
        HeadlessHost() : width(0), height(0), frames(0), audioFrames(0), audioPeak(0) {}

        void FrameReady(const uint32_t* pixels, int w, int h, int stride) override
        {
                width = w;
                height = h;
                screen.resize((size_t)w * h);
                for (int y = 0; y < h; y++)
                        memcpy(&screen[(size_t)y * w], pixels + (size_t)y * stride, w * sizeof(uint32_t));
                frames++;
        }

        // Upstream dialogs (e.g. the BASIC listing options): press OK.
        int ShowModalForm(TForm*) override { return 1; /* mrOk */ }

        void AudioFrame(const int16_t* samples, int frameCount, int channels) override
        {
                audioFrames += frameCount;
                // Peak-to-peak level: a constant (DC) offset is not sound.
                int lo = 32767, hi = -32768;
                for (int i = 0; i < frameCount * channels; i++)
                {
                        if (samples[i] < lo) lo = samples[i];
                        if (samples[i] > hi) hi = samples[i];
                }
                if (frameCount > 0 && hi - lo > audioPeak) audioPeak = hi - lo;
        }

        bool WritePpm(const char* path) const
        {
                FILE* f = fopen(path, "wb");
                if (!f) return false;
                fprintf(f, "P6\n%d %d\n255\n", width, height);
                for (uint32_t p : screen)
                {
                        unsigned char rgb[3] = { (unsigned char)(p >> 16), (unsigned char)(p >> 8), (unsigned char)p };
                        fwrite(rgb, 1, 3, f);
                }
                return fclose(f) == 0;
        }

        // Coarse terminal preview: one character per 4x8 pixel cell.
        void PrintAscii() const
        {
                for (int y = 0; y + 8 <= height; y += 8)
                {
                        std::string line;
                        for (int x = 0; x + 4 <= width; x += 4)
                        {
                                int dark = 0;
                                for (int yy = 0; yy < 8; yy++)
                                        for (int xx = 0; xx < 4; xx++)
                                        {
                                                uint32_t p = screen[(size_t)(y + yy) * width + x + xx];
                                                int lum = ((p >> 16) & 255) + ((p >> 8) & 255) + (p & 255);
                                                if (lum < 3 * 128) dark++;
                                        }
                                line += dark > 20 ? '#' : dark > 6 ? '+' : dark > 0 ? '.' : ' ';
                        }
                        printf("|%s|\n", line.c_str());
                }
        }

        int width, height;              // the last frame's size
        long frames, audioFrames;       // frames shown; sound frames received
        int audioPeak;                  // largest peak-to-peak swing in one sound frame
        std::vector<uint32_t> screen;   // the last frame (0x00RRGGBB)
};

// Prints the options and exits with status 2.
static void usage()
{
        fprintf(stderr, "usage: eightyoneplus-headless [--data DIR] [--machine zx81|zx80|spec48|spec128|ace]\n"
                        "                          [--frames N] [--ppm FILE] [--ascii] [--type TEXT]\n"
                        "                          [--load TAPE] [--no-flash]\n");
        exit(2);
}

// Parses the options, boots the machine, optionally loads a tape and types
// text, runs the frames, then writes the screen (PPM and/or ASCII).
int main(int argc, char** argv)
{
        std::string data = eo::FromProgramDir(EO_DEFAULT_DATADIR);
        std::string machineName = "zx81";
        std::string ppm;
        int frames = 150;
        bool ascii = false;
        std::string typeText;
        std::string tapeFile;
        bool noFlash = false;

        for (int i = 1; i < argc; i++)
        {
                std::string a = argv[i];
                if (a == "--data" && i + 1 < argc) data = argv[++i];
                else if (a == "--machine" && i + 1 < argc) machineName = argv[++i];
                else if (a == "--frames" && i + 1 < argc) frames = atoi(argv[++i]);
                else if (a == "--ppm" && i + 1 < argc) ppm = argv[++i];
                else if (a == "--ascii") ascii = true;
                else if (a == "--type" && i + 1 < argc) typeText = argv[++i];
                else if (a == "--load" && i + 1 < argc) tapeFile = argv[++i];
                else if (a == "--no-flash") noFlash = true;
                else usage();
        }

        int machineType = MACHINEZX81, model = 0;
        if (machineName == "zx81") machineType = MACHINEZX81;
        else if (machineName == "zx80") machineType = MACHINEZX80;
        else if (machineName == "ace") machineType = MACHINEACE;
        else if (machineName == "spec48") { machineType = MACHINESPECTRUM; model = SPECCY48; }
        else if (machineName == "spec128") { machineType = MACHINESPECTRUM; model = SPECCY128; }
        else usage();

        HeadlessHost host;
        SetHost(&host);

#ifdef _WIN32
        const char* appData = getenv("APPDATA");
        std::string config = std::string(appData && *appData ? appData : ".") + "/eightyoneplus-headless";
        for (char& c : config) if (c == '\\') c = '/';
#else
        const char* home = getenv("HOME");
        std::string config = std::string(home ? home : "/tmp") + "/.config/eightyoneplus-headless";
#endif

        if (!eo::Initialise(data, config)) return 1;
        if (!eo::SelectMachine(machineType, model)) return 1;

        if (!tapeFile.empty())
        {
                eo::TapeOptions o = eo::GetTapeOptions();
                o.flashLoad = !noFlash;
                eo::SetTapeOptions(o);
                for (int i = 0; i < 100; i++) eo::RunFrame();   // let the machine start
                if (!eo::InsertTape(tapeFile))
                {
                        fprintf(stderr, "cannot load %s\n", tapeFile.c_str());
                        return 1;
                }
        }

        for (int i = 0; i < frames; i++) eo::RunFrame();

        // Type text on the ZX81 keyboard: each key is held for 8 frames and
        // released for 8.  '+' is SHIFT+K and '|' is NEWLINE (ZX81 layout).
        for (char c : typeText)
        {
                int vk = 0;
                bool shift = false;
                if (c == '|') vk = VK_RETURN;
                else if (c == ' ') vk = ' ';
                else if (c == '+') { vk = 'K'; shift = true; }
                else if (c >= 'a' && c <= 'z') vk = c - 'a' + 'A';
                else vk = (unsigned char)c;

                if (shift) eo::KeyDown(VK_SHIFT);
                eo::KeyDown(vk);
                for (int f = 0; f < 8; f++) eo::RunFrame();
                eo::KeyUp(vk);
                if (shift) eo::KeyUp(VK_SHIFT);
                for (int f = 0; f < 8; f++) eo::RunFrame();
        }
        if (!typeText.empty())
                for (int i = 0; i < 100; i++) eo::RunFrame();

        printf("machine=%s emulated_frames=%d displayed_frames=%ld screen=%dx%d audio_samples=%ld audio_peak_to_peak=%d\n",
               machineName.c_str(), frames, host.frames, host.width, host.height, host.audioFrames, host.audioPeak);

        if (ascii) host.PrintAscii();
        if (!ppm.empty() && !host.WritePpm(ppm.c_str()))
        {
                fprintf(stderr, "cannot write %s\n", ppm.c_str());
                return 1;
        }

        eo::Shutdown();
        SetHost(NULL);
        return host.frames > 0 ? 0 : 1;
}
