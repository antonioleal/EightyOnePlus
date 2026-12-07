/* EightyOne+ - the small subset of <windows.h> used by the core:
 * Win32 types and constants, the GDI calls (gdi.cpp), file handles, the
 * keyboard state and a few system calls (win32_compat.c, vcl_compat.cpp).
 * Only what upstream uses exists; a missing name is a compile error.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_COMPAT_WINDOWS_H
#define EO_COMPAT_WINDOWS_H

#if defined(_WIN32) && defined(_WINDOWS_)
/* Windows, in a GUI file that has both (formview.cpp, menubar.cpp,
   gallery.cpp): wxWidgets brought the real <windows.h> first, so its types
   and functions stand and only the port's own names are added. */
#include "windows_overlay.h"
#else

#include <stdint.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#endif
#include <time.h>
#include <limits.h>

/* The fixed-size integer types live in configuration.h (shared with the
 * Z80 core); pull them in here so every unit sees the same definitions. */
#include "configuration.h"

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#ifdef _WIN32
/* Windows: Windows' own types (as its <windows.h> has them), so that a GUI
   file with both headers sees the same ones as the core. */
typedef unsigned int UINT;
typedef long LONG;
#define EO_DECLARE_HANDLE(name) struct name##__; typedef struct name##__* name
EO_DECLARE_HANDLE(HWND);
#else
typedef uint32_t UINT;
typedef int32_t LONG;
typedef void* HWND;
#endif
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef void* HANDLE;
typedef void VOID;

#ifndef MAX_PATH
#define MAX_PATH 260
#endif
#ifndef _MAX_PATH
#define _MAX_PATH MAX_PATH
#endif

/* MessageBox flags and results. */
#define MB_OK              0x00000000
#define MB_OKCANCEL        0x00000001
#define MB_YESNOCANCEL     0x00000003
#define MB_YESNO           0x00000004
#define MB_ICONERROR       0x00000010
#define MB_ICONQUESTION    0x00000020
#define MB_ICONWARNING     0x00000030
#define MB_ICONINFORMATION 0x00000040
#define IDOK     1
#define IDCANCEL 2
#define IDYES    6
#define IDNO     7

/* Memory and case-insensitive string functions under their Win32/Borland names. */
#define ZeroMemory(p, n) memset((p), 0, (n))
#define CopyMemory(d, s, n) memcpy((d), (s), (n))

#ifdef _WIN32
/* Windows (Visual Studio): the C library has them, as _stricmp and _strnicmp. */
#define stricmp _stricmp
#define strcmpi _stricmp
#define strnicmp _strnicmp
#else
#define stricmp strcasecmp
#define _stricmp strcasecmp
#define strcmpi strcasecmp
#define strnicmp strncasecmp
#define _strnicmp strncasecmp
#endif

/* Windows: its own libraries have some of these names too, so the port's
   versions are linked under others there. */
#include "eo_win_names.h"

/* Calling conventions: none (64-bit Windows ignores them too; upstream
   writes Borland's "void _stdcall (*f)()", which Visual Studio refuses). */
#define _stdcall
#define __stdcall
#define WINAPI
#define CALLBACK

typedef uint8_t byte;
#ifndef _MSC_VER
typedef int64_t __int64;        /* a keyword in Visual Studio */
#endif
typedef void* LPVOID;
typedef uint8_t* LPBYTE;
#ifdef _WIN32
typedef unsigned long ULONG;
EO_DECLARE_HANDLE(HINSTANCE);
typedef HINSTANCE HMODULE;
EO_DECLARE_HANDLE(HDC);
EO_DECLARE_HANDLE(HBITMAP);
typedef DWORD COLORREF;
#else
typedef uint32_t ULONG;
typedef void* HINSTANCE;
typedef void* HMODULE;
typedef void* HDC;
typedef void* HBITMAP;
typedef uint32_t COLORREF;
#endif
/* A COLORREF 0x00BBGGRR from red, green and blue (0..255). */
#define RGB(r, g, b) ((COLORREF)(((uint8_t)(r)) | ((uint32_t)(uint8_t)(g) << 8) | ((uint32_t)(uint8_t)(b) << 16)))
typedef struct tagRECT { LONG left, top, right, bottom; } RECT;
typedef struct _OVERLAPPED { void* hEvent; } OVERLAPPED, *LPOVERLAPPED;

/* ------------------------------------------------------------------------
 * GDI, emulated on the headless VCL's canvases (port/compat/gdi.cpp): the
 * memory viewer and the live memory overview draw with it.  Device
 * contexts (a TCanvas's Handle, CreateCompatibleDC) draw on the selected
 * bitmap; text uses a built-in 8x13 font.  Colours are COLORREF
 * (0x00BBGGRR), or system colours from GetSysColor, which the GUI resolves
 * from the desktop theme.  NULL handles are accepted and do nothing.
 * --------------------------------------------------------------------- */
typedef void* HGDIOBJ;
#ifdef _WIN32
EO_DECLARE_HANDLE(HBRUSH);
EO_DECLARE_HANDLE(HFONT);
#else
typedef void* HBRUSH;
typedef void* HFONT;
#endif
typedef RECT* LPRECT;
#define SRCCOPY 0x00CC0020
#define TRANSPARENT 1
#define OPAQUE 2
#define COLOR_WINDOW 5
#define COLOR_WINDOWTEXT 8
#define COLOR_BTNFACE 15
#define COLOR_BTNTEXT 18
#define BI_RGB 0
#define DIB_RGB_COLORS 0
typedef struct tagRGBQUAD { uint8_t rgbBlue, rgbGreen, rgbRed, rgbReserved; } RGBQUAD;
typedef struct tagBITMAPINFOHEADER
{
        DWORD biSize;
        LONG biWidth, biHeight;
        WORD biPlanes, biBitCount;
        DWORD biCompression, biSizeImage;
        LONG biXPelsPerMeter, biYPelsPerMeter;
        DWORD biClrUsed, biClrImportant;
} BITMAPINFOHEADER;
typedef struct tagBITMAPINFO { BITMAPINFOHEADER bmiHeader; RGBQUAD bmiColors[1]; } BITMAPINFO;
#ifdef __cplusplus
extern "C" {
#endif
/* A system colour (COLOR_*) as a symbolic TColor the GUI resolves. */
COLORREF GetSysColor(int index);
/* A memory DC, drawing on the bitmap selected into it. */
HDC CreateCompatibleDC(HDC dc);
/* Selects a bitmap (or a font, ignored: one font) into 'dc'; returns the
   previous one.  Brushes are not selected (FillRect takes one). */
HGDIOBJ SelectObject(HDC dc, HGDIOBJ obj);
BOOL DeleteDC(HDC dc);          /* a memory DC (not a canvas's own) */
BOOL DeleteObject(HGDIOBJ obj); /* a bitmap or brush */
HBRUSH CreateSolidBrush(COLORREF c);
/* A white 'width' x 'height' bitmap. */
HBITMAP CreateCompatibleBitmap(HDC dc, int width, int height);
// A 32-bit top-down (negative height) or bottom-up DIB whose pixels the
// caller writes through *bits (RGBQUAD).
HBITMAP CreateDIBSection(HDC dc, const BITMAPINFO* info, UINT usage, void** bits, HANDLE section, DWORD offset);
/* Fills 'r' (right/bottom exclusive) with a brush, or (HBRUSH)(COLOR_x + 1). */
int FillRect(HDC dc, const RECT* r, HBRUSH b);
/* Copies pixels from 's' to 'd' (any 'rop' acts as SRCCOPY); StretchBlt
   scales by nearest pixel.  BitBlt also carries the text runs along. */
BOOL BitBlt(HDC d, int dx, int dy, int w, int h, HDC s, int sx, int sy, DWORD rop);
BOOL StretchBlt(HDC d, int dx, int dy, int dw, int dh, HDC s, int sx, int sy, int sw, int sh, DWORD rop);
COLORREF GetPixel(HDC dc, int x, int y);        /* 0xFFFFFFFF (CLR_INVALID) outside */
BOOL SetPixelV(HDC dc, int x, int y, COLORREF c);
/* Text colour, background colour and mode (OPAQUE / TRANSPARENT) for
   TextOut; the setters return the previous value. */
COLORREF SetTextColor(HDC dc, COLORREF c);
COLORREF SetBkColor(HDC dc, COLORREF c);
COLORREF GetBkColor(HDC dc);
int SetBkMode(HDC dc, int mode);
/* 'length' characters of 'text' in the built-in 8x13 font, top-left at x, y. */
BOOL TextOut(HDC dc, int x, int y, const char* text, int length);
/* A form's client area (the HWND is the TForm); FALSE for anything else. */
BOOL GetClientRect(HWND window, LPRECT rect);
#ifdef __cplusplus
}
#endif

/* ------------------------------------------------------------------------
 * Window messages: there are no native windows behind the forms, so these
 * do nothing (e.g. TZXMan.cpp renames the file in a Windows save dialog).
 * --------------------------------------------------------------------- */
typedef void* THandle;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef intptr_t LRESULT;
#define CDM_SETCONTROLTEXT 0x0468
#define SB_GETRECT 0x040A
#define WM_ERASEBKGND 0x0014
static inline HWND GetParent(HWND h) { (void)h; return NULL; }
static inline LRESULT SendMessage(HWND h, UINT m, WPARAM w, LPARAM l) { (void)h; (void)m; (void)w; (void)l; return 0; }
static inline void DragAcceptFiles(HWND h, BOOL accept) { (void)h; (void)accept; }

/* ------------------------------------------------------------------------
 * Dynamic libraries: optional Windows DLLs (e.g. fdc765.dll) are simply
 * reported as absent, so the code falls back to its built-in emulation.
 * --------------------------------------------------------------------- */
static inline HMODULE LoadLibrary(LPCSTR name) { (void)name; return NULL; }
static inline void* GetProcAddress(HMODULE h, LPCSTR name) { (void)h; (void)name; return NULL; }
static inline BOOL FreeLibrary(HMODULE h) { (void)h; return TRUE; }

/* ------------------------------------------------------------------------
 * Win32 file handles, implemented on POSIX file descriptors (port/compat
 * /win32_compat.c).  Used for IDE hard-disk images.
 * --------------------------------------------------------------------- */
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
#define GENERIC_READ  0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ  0x1
#define FILE_SHARE_WRITE 0x2
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define FILE_ATTRIBUTE_READONLY  0x01
#define FILE_ATTRIBUTE_HIDDEN    0x02
#define FILE_ATTRIBUTE_DIRECTORY 0x10

/* Virtual-key codes (VK_*): see vkcodes.h. */
#include "vkcodes.h"

#ifdef __cplusplus
extern "C" {
#endif
/* Keyboard state, maintained by the host: EO_SetKeyState records a key
   (VK_*) going down or up (the generic VK_SHIFT/CONTROL/MENU follow their
   left/right keys); EO_SetToggleState Caps/Num/Scroll Lock.  GetKeyState:
   bit 15 = down, bit 0 = toggled on; GetAsyncKeyState: bit 15 only. */
void EO_SetKeyState(int vk, int down);
void EO_SetToggleState(int vk, int on);
short GetKeyState(int vk);
short GetAsyncKeyState(int vk);

#define ERROR_ACCESS_DENIED      5
#define ERROR_GEN_FAILURE        31
#define ERROR_SHARING_VIOLATION  32
/* errno of the last failed call, as ERROR_ACCESS_DENIED, ERROR_SHARING_VIOLATION,
   ERROR_GEN_FAILURE or the errno value itself. */
DWORD GetLastError(void);

/* See TApplication::MessageBox (vcl4.h). */
int MessageBox(HWND hwnd, LPCSTR text, LPCSTR caption, UINT type);

/* ShellExecute: opens a folder or file with the desktop's default handler
   (open on macOS, xdg-open elsewhere; not waited for): 'parameters' (a file, relative to
   'directory') when given, else 'file'.  The program named in 'file' and
   'operation' are ignored.  Returns > 32 when it was started. */
#define SW_HIDE 0
#define SW_NORMAL 1
#define SW_SHOW 5
/* SetWindowPos: the GUI places and stacks the windows (a form that stays on
 * top says so in its .dfm); nothing to do. */
#define HWND_TOPMOST ((HWND)-1)
static inline BOOL SetWindowPos(HWND h, HWND after, int x, int y, int cx, int cy, UINT flags)
{ (void)h; (void)after; (void)x; (void)y; (void)cx; (void)cy; (void)flags; return TRUE; }
#define SW_SHOWNORMAL 1
HINSTANCE ShellExecute(HWND hwnd, LPCSTR operation, LPCSTR file, LPCSTR parameters, LPCSTR directory, int show);

/* Always "00000409" (US): the host maps keys by symbol, not by layout. */
#define KL_NAMELENGTH 9
BOOL GetKeyboardLayoutName(char* name);

/* Opens 'name' (GENERIC_READ/WRITE, CREATE_NEW/ALWAYS, OPEN_EXISTING/
   ALWAYS); the handle is the file descriptor.  "\\.\..." device paths
   and failures give INVALID_HANDLE_VALUE.  Sharing, security and flags
   are ignored. */
HANDLE CreateFile(LPCSTR name, DWORD access, DWORD share, void* security,
                  DWORD disposition, DWORD flags, HANDLE templ);
/* Reads / writes up to 'len' bytes; *done = bytes transferred. */
BOOL ReadFile(HANDLE h, void* buf, DWORD len, DWORD* done, LPOVERLAPPED ov);
BOOL WriteFile(HANDLE h, const void* buf, DWORD len, DWORD* done, LPOVERLAPPED ov);
/* Seeks to 'dist' (+ *distHigh << 32) from FILE_BEGIN/CURRENT/END; returns
   the new position's low 32 bits (high ones in *distHigh), or
   INVALID_SET_FILE_POINTER. */
DWORD SetFilePointer(HANDLE h, LONG dist, LONG* distHigh, DWORD method);
BOOL CloseHandle(HANDLE h);
/* The running program's path (/proc/self/exe, or _NSGetExecutablePath on
   macOS); returns its length (0 on failure). */
DWORD GetModuleFileName(HMODULE h, char* buf, DWORD size);

/* Borland C functions (vcl_compat.cpp). */
char* itoa(int value, char* str, int base);
char* strupr(char* s);
char* strlwr(char* s);
uint32_t GetTickCount(void);
void Sleep(uint32_t ms);

/* Display modes: only the current one (a GTK program does not switch the
   screen's resolution).  The GUI tells the size with EO_SetScreenSize. */
typedef struct
{
        DWORD dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFrequency;
} DEVMODE;
/* Mode 0 only: the screen's size (32 bits, 60 Hz); FALSE for any other mode. */
BOOL EnumDisplaySettings(LPCSTR device, DWORD mode, DEVMODE* dm);
void EO_SetScreenSize(int width, int height);   /* from the GUI (default 1024x768) */
#ifdef __cplusplus
}
#endif

#if defined(__cplusplus) && !defined(_WIN32)
/* Overloads for callers that count in unsigned long (Windows' DWORD is
   32-bit on LP64 Linux, unsigned long is not; on Windows they are one). */
static inline BOOL ReadFile(HANDLE h, void* buf, DWORD len, unsigned long* done, LPOVERLAPPED ov)
{
        DWORD d = 0;
        BOOL r = ReadFile(h, buf, len, &d, ov);
        if (done) *done = d;
        return r;
}
static inline BOOL WriteFile(HANDLE h, const void* buf, DWORD len, unsigned long* done, LPOVERLAPPED ov)
{
        DWORD d = 0;
        BOOL r = WriteFile(h, buf, len, &d, ov);
        if (done) *done = d;
        return r;
}
#endif

/* <windows.h> pulls in the multimedia API (joysticks) as well. */
#include "mmsystem.h"

#endif /* the real <windows.h> first */
#endif
