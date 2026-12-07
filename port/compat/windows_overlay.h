/* EightyOne+ - Windows only: the compatibility windows.h's part when the
 * real <windows.h> came first.  That happens only in the GUI files that
 * show the VCL forms (formview.cpp, menubar.cpp, gallery.cpp): wxWidgets
 * brings the real header, the VCL model (vcl_model.h) needs ours.  The
 * real header's types stand (ours are the same types on Windows, see
 * windows.h); here only the names the real one lacks, and its macros that
 * would rename the VCL's methods undone.  Included by windows.h only.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_COMPAT_WINDOWS_OVERLAY_H
#define EO_COMPAT_WINDOWS_OVERLAY_H

#include <stdint.h>
#include <string.h>
#include <time.h>
#include <limits.h>
#include "configuration.h"      /* BYTE, WORD, DWORD, BOOL: Windows' own types */

/* Win32 "A"/"W" macros named like VCL methods (TApplication::MessageBox,
   TCanvas::TextOut ...): the methods keep their names, as in the core. */
#undef MessageBox
#undef TextOut
#undef DrawText
#undef GetObject
#undef LoadBitmap
#undef LoadIcon
#undef LoadString
#undef CreateWindow
#undef CreateFont
#undef FindText
#undef SendMessage
#undef PostMessage
#undef CopyFile
#undef DeleteFile
#undef MoveFile
#undef CreateDirectory
#undef RemoveDirectory
#undef GetCurrentDirectory
#undef SetCurrentDirectory
#undef GetCurrentTime
#undef Yield
#undef ShellExecute
#undef GetModuleFileName
#undef CreateFile
#undef joyGetDevCaps

/* The port's functions that Windows' libraries also have, under their
   EO_... names (TCanvas::FillRect and GetPixel too, as in the core). */
#include "eo_win_names.h"

#define stricmp _stricmp
#define strcmpi _stricmp
#define strnicmp _strnicmp

typedef uint8_t byte;
typedef void* THandle;

#endif
