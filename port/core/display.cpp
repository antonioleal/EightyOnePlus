/* EightyOne+ - display rendering.
 *
 * Toolkit-independent replacement for AccDraw_.cpp.  The emulated machines
 * produce SCANLINEs (colour index per half T-state plus sync information);
 * AccurateDraw() rasterises them into a 32-bit 0x00RRGGBB frame buffer
 * exactly like the upstream GDI/DirectDraw renderers, and hands each
 * completed frame to the IHost.
 *
 * The palette (Palette[], 0x00BBGGRR) is computed by the TV emulation
 * form (upstream Artifacts_.cpp, TArtifacts::TrackBarChange).  The
 * functions are described in display.h.
 *
 * Based on AccDraw_.cpp,
 * Copyright (C) 2003-2025 Michael D Wynne.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <vector>

#include "zx81config.h"
#include "zx81.h"
#include "display.h"
#include "host.h"

#define HTOL 405
#define VTOLMIN 290
#define VTOLMAX 340
#define HMIN 10
#define VMIN 350

// Sync detection (upstream's names and values): how long a line or frame
// may run before the beam flies back by itself, and the shortest pulses
// taken as horizontal / vertical sync, in T-states.
int HSYNC_TOLLERANCE = HTOL;
int VSYNC_TOLLERANCEMIN = VTOLMIN;
int VSYNC_TOLLERANCEMAX = VTOLMAX;
int HSYNC_MINLEN = HMIN;
int VSYNC_MINLEN = VMIN;

// The visible window for each border size (none, small, normal, large,
// full), in frame-buffer pixels (doubled with TV advanced effects).
#define BlWinT 56
#define BlWinB (BlWinT+192)
#define BlWinL 74
#define BlWinR (BlWinL+256)

#define SmWinT 52
#define SmWinB (SmWinT+200)
#define SmWinL 70
#define SmWinR (SmWinL+264)

#define NoWinT  32
#define NoWinB  (NoWinT+240)
#define NoWinL  42
#define NoWinR  (NoWinL+320)

#define LaWinT 6
#define LaWinB (LaWinT+300)
#define LaWinL 7
#define LaWinR (LaWinL+400)

#define FuWinT 0
#define FuWinB (FuWinT+313)
#define FuWinL 0
#define FuWinR (FuWinL+414)

/* Pixels are always 32-bit here (upstream supported 8/16/32). */
#define BPP 4
#define Plot(x, c) { *(DWORD *)(dest + RasterX + (x)) = Colours[(c) & 0xFF]; }

int WinR = NoWinR;
int WinL = NoWinL;
int WinT = NoWinT;
int WinB = NoWinB;

int RasterX = 0, RasterY = 0;   // the beam: byte offset in the row, row number
static int TVW, TVH, TVP;       // frame buffer width, height (pixels), row pitch (bytes)
static int ScanLen;             // bytes of one full scan line
static int Scale;               // 2 with TV advanced effects, else 1

long noise;                     // TV noise state (upstream's)

DWORD Palette[256], Colours[256];       // BGR from the TV form; RGB for the host

static std::vector<DWORD> frame;        // the frame buffer
static BYTE *dest = NULL, *buffer = NULL;       // the beam's row; the buffer's start

// Appends 'tstates' T-states (two pixels each) of 'colour' to a scan line.
void add_blank(SCANLINE *CurScanLine, int tstates, BYTE colour)
{
        while (tstates-- > 0)
        {
                CurScanLine->scanline[CurScanLine->scanline_len++] = colour;
                CurScanLine->scanline[CurScanLine->scanline_len++] = colour;
        }
}

/* ------------------------------------------------------------------ palette */

void RecalcPalette(void)
{
        // Palette[] is 0x00BBGGRR (Windows COLORREF); the host wants 0x00RRGGBB.
        for (int i = 0; i < 256; i++)
        {
                DWORD p = Palette[i];
                Colours[i] = ((p & 0xff) << 16) | (p & 0xff00) | ((p >> 16) & 0xff);
        }
}

/* ---------------------------------------------------------------- geometry */

void RecalcWinSize(void)
{
        // The host scales the visible window itself; nothing to compute.
}

void AccurateInit(int resize)
{
        (void)resize;

        RasterX = 0;
        RasterY = rand() % 256;

        Scale = tv.AdvancedEffects ? 2 : 1;
        ScanLen = (machine.tperscanline * 2) * BPP;

        switch (emulator.bordersize)
        {
        case BORDERNONE:
                WinL = BlWinL; WinR = BlWinR; WinT = BlWinT; WinB = BlWinB;
                if (machine.NTSC) { WinT -= 24; WinB -= 24; }
                break;
        case BORDERSMALL:
                WinL = SmWinL; WinR = SmWinR; WinT = SmWinT; WinB = SmWinB;
                if (machine.NTSC) { WinT -= 24; WinB -= 24; }
                break;
        case BORDERNORMAL:
        default:
                WinL = NoWinL; WinR = NoWinR; WinT = NoWinT; WinB = NoWinB;
                if (machine.NTSC) { WinT -= 24; WinB -= 24; }
                break;
        case BORDERLARGE:
                WinL = LaWinL; WinR = LaWinR; WinT = LaWinT; WinB = LaWinB;
                if (machine.NTSC) { WinB -= 24; }
                break;
        case BORDERFULL:
                WinL = FuWinL; WinR = FuWinR; WinT = FuWinT; WinB = FuWinB;
                if (machine.NTSC) { WinB -= 49; }
                break;
        }

        if (emulator.bordersize <= BORDERNORMAL)
        {
                if (emulator.machine == MACHINEZX80)
                {
                        WinL += 2;
                        WinR += 2;
                }
                else if ((emulator.machine == MACHINEZX81) || (emulator.machine == MACHINETS1000) || (emulator.machine == MACHINETS1500) ||
                         (emulator.machine == MACHINETK85) || (emulator.machine == MACHINER470) || (emulator.machine == MACHINEZX97LE))
                {
                        WinL += 4;
                        WinR += 4;
                }
                else if (emulator.machine == MACHINELAMBDA)
                {
                        WinL += 6;
                        WinR += 6;
                }
        }

        if (tv.AdvancedEffects)
        {
                WinL *= 2; WinR *= 2; WinT *= 2; WinB *= 2; ScanLen *= 2;
                TVW = 1024;
                TVH = 768;
        }
        else
        {
                TVW = 520;
                TVH = 380;
        }
        HSYNC_MINLEN = 10;

        // A couple of spare rows: the interlace/advanced plotting writes one
        // row ahead of the raster position.
        frame.assign((size_t)TVW * (TVH + 2), 0);
        dest = buffer = (BYTE *)&frame[0];
        TVP = TVW * BPP;

        RecalcPalette();
}

void CompleteFrame(void)
{
        int x = RasterX, y = RasterY;
        BYTE *d = buffer + y * TVP;

        while (y <= WinB)
        {
                while (x <= (WinR * BPP))
                {
                        *(DWORD *)(d + x) = Colours[0];
                        x += BPP;
                }
                x = 0;
                y++;
                d += TVP;
        }
}

void AccurateUpdateDisplay(bool singlestep)
{
        static int framecounter = 0;

        if (++framecounter > emulator.frameskip || singlestep)
                framecounter = 0;
        else
                return;

        if (!buffer) return;

        const DWORD* pixels = (const DWORD*)buffer + WinT * TVW + WinL;
        GetHost()->FrameReady((const uint32_t*)pixels, WinR - WinL, WinB - WinT, TVW);
}

bool SaveScreenShot(const char* fileName)
{
        if (!buffer) return false;
        int w = WinR - WinL, h = WinB - WinT;
        int rowBytes = w * 3, pad = (4 - rowBytes % 4) % 4;
        FILE* f = fopen(fileName, "wb");
        if (!f) return false;

        auto u16 = [f](unsigned v) { fputc(v & 0xFF, f); fputc((v >> 8) & 0xFF, f); };
        auto u32 = [&u16](unsigned v) { u16(v & 0xFFFF); u16(v >> 16); };
        fwrite("BM", 1, 2, f);
        u32((unsigned)((rowBytes + pad) * h + 54)); u16(0); u16(0); u32(54);
        u32(40); u32((unsigned)w); u32((unsigned)h); u16(1); u16(24);
        u32(0); u32(0); u32(0); u32(0); u32(0); u32(0);

        const DWORD* pixels = (const DWORD*)buffer;
        for (int y = h - 1; y >= 0; y--)        // bottom-up, as BMPs are
        {
                const DWORD* row = pixels + (size_t)(WinT + y) * TVW + WinL;
                for (int x = 0; x < w; x++)
                {
                        DWORD p = row[x];       // 0x00RRGGBB
                        fputc(p & 0xFF, f);
                        fputc((p >> 8) & 0xFF, f);
                        fputc((p >> 16) & 0xFF, f);
                }
                for (int k = 0; k < pad; k++) fputc(0, f);
        }
        return fclose(f) == 0;
}

int AccurateDraw(SCANLINE *Line)
{
        // FrameNo: the interlaced field being drawn (0 or 1: odd fields go
        // one row down).  Shade: 0 or 8, added to the colour index, so that
        // alternate rows (or fields) use the palette's second set of eight,
        // the TV emulation's darker scan lines.  LastVSyncLen: the previous
        // frame-sync line's length, to keep the fields in step.
        static int FrameNo = 0;
        static int LastVSyncLen = 0, Shade = 0;
        int i, c;

        if (!dest) return 0;

        for (i = 0; i < Line->scanline_len; i++)
        {
                c = Line->scanline[i];

                Plot(FrameNo * TVP, c + Shade);

                if (tv.AdvancedEffects)
                {
                        if (!tv.Interlaced) Plot(TVP, c + 8 - Shade);

                        if (emulator.machine != MACHINESPECTRUM)
                        {
                                RasterX += BPP;
                                Plot(FrameNo * TVP, c + Shade);
                                if (!tv.Interlaced) Plot(TVP, c + 8 - Shade)
                        }
                }

                RasterX += BPP;

                if (RasterX >= ScanLen)
                {
                        RasterX = 0;
                        dest += TVP * Scale;
                        RasterY += Scale;
                        if ((!tv.AdvancedEffects) && (machine.colour != COLOURSPECTRA)) Shade = 8 - Shade;

                        if (RasterY >= TVH)
                        {
                                i = Line->scanline_len + 1;
                                Line->sync_type = SYNCTYPEV;
                                if (Line->sync_len < HSYNC_MINLEN)
                                        Line->sync_len = HSYNC_MINLEN;
                        }
                }
        }
        if (Line->sync_len < HSYNC_MINLEN) Line->sync_type = 0;
        if (Line->sync_type)
        {
                if (RasterX > (HSYNC_TOLLERANCE * BPP))
                {
                        RasterX = 0;
                        RasterY += Scale;
                        if ((!tv.AdvancedEffects) && (machine.colour != COLOURSPECTRA)) Shade = 8 - Shade;
                        dest += TVP * Scale;
                }
                if (RasterY >= TVH || RasterY >= VSYNC_TOLLERANCEMAX
                    || (Line->sync_len > VSYNC_MINLEN && RasterY > VSYNC_TOLLERANCEMIN))
                {
                        CompleteFrame();
                        RasterX = RasterY = 0;
                        dest = buffer;

                        if (tv.Interlaced)
                        {
                                FrameNo = 1 - FrameNo;
                                Shade = FrameNo * 8;

                                if (Line->scanline_len >= ((LastVSyncLen * 5) / 4)) FrameNo = 0;
                                LastVSyncLen = Line->scanline_len;
                        }
                        else
                        {
                                FrameNo = 0;
                                Shade = 0;
                        }
                        AccurateUpdateDisplay(false);
                }
        }

        if (emulator.single_step)
        {
                for (int k = 0; k < 8; k++) *(DWORD *)(dest + RasterX + k * BPP) = Colours[15];
                AccurateUpdateDisplay(true);
        }
        return 0;
}

int RenderInit(void) { return 1; }
void RenderEnd(void) {}
void RenderDrawBorder(void) {}
