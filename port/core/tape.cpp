/* EightyOne+ - tape decks.
 *
 * The "auto-load" keystrokes that type LOAD "" after a tape is inserted
 * (TForm1::DoAutoLoad).  The decks are upstream's tzx/TZXMan.cpp and
 * wavtape/wavload_.cpp, compiled unchanged; the tape engines (TTZXFile in
 * tzx/, TWavFile in wavtape/) are upstream code too.
 *
 * Based on main_.cpp,
 * Copyright (C) 2003-2025 Michael D Wynne.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "vcl_model.h"
#include "zx81config.h"
#include "Utils.h"
#include "tzx/TZXMan.h"
#include "TZXFILE.h"
#include "wavload_.h"
#include "WavFile.h"
#include "sound/sound.h"
#include "kbstatus.h"
#include "main_.h"

extern void HWSetMachine(int machine, int speccy);
extern int frametstates;

// The auto-load's progress (main_.cpp's variable): 0 when idle; the tape
// decks set it to 2 when a tape is inserted with auto-load on (TZXMan.cpp,
// wavload_.cpp), and DoAutoLoad advances it every frame.
int AutoLoadCount = 0;

/* ======================================================================
 * Auto-load (TForm1::DoAutoLoad): reset, then type the machine's LOAD
 * command.  Called once per frame while AutoLoadCount is non-zero.  The
 * count goes up 2 a frame at 50 Hz and 1 at 60 Hz; at 2 the machine is
 * reset, from AUTOINC(0) (340) a key goes down or up every 10, which
 * leaves the ROM time to start and to see each key; at 1000 it is idle
 * again.  The keys type LOAD "" and Enter: J, Shift+P twice (on the
 * Spectrum Symbol Shift, Ctrl here), Enter; the ZX80's own ROM: W (LOAD),
 * Enter; the Lambda: L, O, A, D, Shift+5 twice, Enter; the Spectrum 128
 * and later: Enter on the menu's first item, Tape Loader.
 * ==================================================================== */

namespace eo { void Reset(); }

void DoAutoLoad(void)
{
#define AUTOINC(i)  (340+i*10)

        // The Ace's Forth has no LOAD "" to type.  (Upstream returns
        // without resetting the count, so it is called every frame.)
        if (emulator.machine == MACHINEACE)
        {
                AutoLoadCount = 0;
                return;
        }

        bool zx80 = (emulator.machine == MACHINEZX80) && (emulator.romcrc == CRCZX80);

        switch (AutoLoadCount)
        {
        case 2:
                eo::Reset();
                break;
        case AUTOINC(0): if (emulator.machine == MACHINESPECTRUM && spectrum.model >= SPECCY128)
                                PCKeyDown(VK_RETURN);
                         else if (emulator.machine == MACHINELAMBDA) PCKeyDown('L');
                         else if (zx80) PCKeyDown('W');
                         else PCKeyDown('J');
                         break;

        case AUTOINC(1): if (emulator.machine == MACHINESPECTRUM && spectrum.model == SPECCY128)
                                PCKeyUp(VK_RETURN);
                         else if (emulator.machine == MACHINELAMBDA) PCKeyUp('L');
                         else if (zx80) PCKeyUp('W');
                         else PCKeyUp('J');
                         break;

        case AUTOINC(2): if (emulator.machine == MACHINESPECTRUM) PCKeyDown(VK_CONTROL);
                         else if (emulator.machine == MACHINELAMBDA) PCKeyDown('O');
                         else if (zx80) PCKeyDown(VK_RETURN);
                         else PCKeyDown(VK_SHIFT);
                         break;

        case AUTOINC(3): if (emulator.machine == MACHINELAMBDA) PCKeyUp('O');
                         else if (zx80) PCKeyUp(VK_RETURN);
                         else PCKeyDown('P');
                         break;

        case AUTOINC(4): if (emulator.machine == MACHINELAMBDA) PCKeyDown('A');
                         else PCKeyUp('P');
                         break;

        case AUTOINC(5): if (emulator.machine == MACHINELAMBDA) PCKeyUp('A');
                         else PCKeyDown('P');
                         break;

        case AUTOINC(6): if (emulator.machine == MACHINELAMBDA) PCKeyDown('D');
                         else PCKeyUp('P');
                         break;

        case AUTOINC(7): if (emulator.machine == MACHINELAMBDA) PCKeyUp('D');
                         else if (emulator.machine == MACHINESPECTRUM) PCKeyUp(VK_CONTROL);
                         else PCKeyUp(VK_SHIFT);
                         break;

        case AUTOINC(8): if (emulator.machine == MACHINELAMBDA) PCKeyDown(VK_SHIFT);
                         else PCKeyDown(VK_RETURN);
                         break;

        case AUTOINC(9): if (emulator.machine == MACHINELAMBDA) PCKeyDown('5');
                         else PCKeyUp(VK_RETURN);
                         break;

        case AUTOINC(10): if (emulator.machine == MACHINELAMBDA) PCKeyUp('5');
                         break;
        case AUTOINC(11): if (emulator.machine == MACHINELAMBDA) PCKeyDown('5');
                         break;
        case AUTOINC(12): if (emulator.machine == MACHINELAMBDA) PCKeyUp('5');
                         break;
        case AUTOINC(13): if (emulator.machine == MACHINELAMBDA) PCKeyUp(VK_SHIFT);
                         break;
        case AUTOINC(14): if (emulator.machine == MACHINELAMBDA) PCKeyDown(VK_RETURN);
                         break;
        case AUTOINC(15): if (emulator.machine == MACHINELAMBDA) PCKeyUp(VK_RETURN);
                         break;
        default: break;
        }
        machine.NTSC ? AutoLoadCount++ : AutoLoadCount += 2;
        if (AutoLoadCount == 1000) AutoLoadCount = 0;
#undef AUTOINC
}
