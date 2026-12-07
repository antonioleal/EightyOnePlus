/* EightyOne+ - Windows only: the compatibility layer's functions that
 * Windows' own libraries (kernel32, user32, gdi32, winmm) also have are
 * linked under other names, EO_...  (FillRect and GetPixel are TCanvas
 * methods as well: they are renamed alike in every file that sees the
 * VCL, so they still meet.)  Included by windows.h and windows_overlay.h.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_COMPAT_WIN_NAMES_H
#define EO_COMPAT_WIN_NAMES_H
#ifdef _WIN32
/* kernel32 */
#define CloseHandle            EO_CloseHandle
#define GetLastError           EO_GetLastError
#define ReadFile               EO_ReadFile
#define WriteFile              EO_WriteFile
#define SetFilePointer         EO_SetFilePointer
#define Sleep                  EO_Sleep
#define GetTickCount           EO_GetTickCount
/* user32 */
#define FillRect               EO_FillRect
#define GetClientRect          EO_GetClientRect
#define GetSysColor            EO_GetSysColor
#define GetKeyState            EO_GetKeyState
#define GetAsyncKeyState       EO_GetAsyncKeyState
/* gdi32 */
#define BitBlt                 EO_BitBlt
#define StretchBlt             EO_StretchBlt
#define CreateCompatibleBitmap EO_CreateCompatibleBitmap
#define CreateCompatibleDC     EO_CreateCompatibleDC
#define CreateDIBSection       EO_CreateDIBSection
#define CreateSolidBrush       EO_CreateSolidBrush
#define DeleteDC               EO_DeleteDC
#define DeleteObject           EO_DeleteObject
#define SelectObject           EO_SelectObject
#define GetPixel               EO_GetPixel
#define SetPixelV              EO_SetPixelV
#define GetBkColor             EO_GetBkColor
#define SetBkColor             EO_SetBkColor
#define SetBkMode              EO_SetBkMode
#define SetTextColor           EO_SetTextColor
/* winmm */
#define joyGetNumDevs          EO_joyGetNumDevs
#define joyGetDevCaps          EO_joyGetDevCaps
#define joyGetPosEx            EO_joyGetPosEx
#endif
#endif
