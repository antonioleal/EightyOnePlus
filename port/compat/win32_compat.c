/* EightyOne+ - Win32 API subset on POSIX: keyboard state, file
 * handles, module path, _fullpath, display modes and the winmm joystick
 * API.  The functions are described at their declarations (windows.h,
 * direct.h, mmsystem.h).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "windows.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#ifndef _WIN32
#include <sys/wait.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <stdlib.h>
#endif
#include "direct.h"

/* ---------------------------------------------------------------- Keyboard */

static unsigned char keyDown[256];      /* per VK_ code: 1 while held */
static unsigned char keyToggled[256];   /* per VK_ code: 1 while Caps/Num/Scroll Lock is on */

void EO_SetKeyState(int vk, int down)
{
        if (vk < 0 || vk > 255) return;
        keyDown[vk] = down ? 1 : 0;

        /* Keep the generic and the left/right modifier codes consistent,
           as Windows does. */
        switch (vk)
        {
        case VK_LSHIFT: case VK_RSHIFT:
                keyDown[VK_SHIFT] = keyDown[VK_LSHIFT] | keyDown[VK_RSHIFT];
                break;
        case VK_LCONTROL: case VK_RCONTROL:
                keyDown[VK_CONTROL] = keyDown[VK_LCONTROL] | keyDown[VK_RCONTROL];
                break;
        case VK_LMENU: case VK_RMENU:
                keyDown[VK_MENU] = keyDown[VK_LMENU] | keyDown[VK_RMENU];
                break;
        }
}

void EO_SetToggleState(int vk, int on)
{
        if (vk >= 0 && vk <= 255) keyToggled[vk] = on ? 1 : 0;
}

/* High bit set = key down, low bit = toggle state (Caps/Num Lock). */
short GetKeyState(int vk)
{
        if (vk < 0 || vk > 255) return 0;
        return (short)((keyDown[vk] ? 0x8000 : 0) | (keyToggled[vk] ? 1 : 0));
}

short GetAsyncKeyState(int vk)
{
        if (vk < 0 || vk > 255) return 0;
        return (short)(keyDown[vk] ? 0x8000 : 0);
}

BOOL GetKeyboardLayoutName(char* name)
{
        strcpy(name, "00000409");      /* US */
        return TRUE;
}

/* Map errno onto the few Win32 error codes the core tests for. */
DWORD GetLastError(void)
{
        switch (errno)
        {
        case EACCES: case EPERM: return ERROR_ACCESS_DENIED;
        case EBUSY: return ERROR_SHARING_VIOLATION;
        case EIO: return ERROR_GEN_FAILURE;
        default: return (DWORD)errno;
        }
}

/* ShellExecute(..., "explore", dir, ...) and (..., "open", program, file,
   dir, ...): open the folder or file with the desktop's default handler
   (open on macOS, xdg-open elsewhere).  The Windows program
   name (e.g. Notepad.exe) is ignored. */
HINSTANCE ShellExecute(HWND hwnd, LPCSTR operation, LPCSTR file, LPCSTR parameters, LPCSTR directory, int show)
{
        char target[4096];
#ifndef _WIN32
        pid_t pid;
#endif
        (void)hwnd; (void)operation; (void)show;

        if (parameters && *parameters)
                snprintf(target, sizeof(target), "%s%s%s", directory ? directory : "",
                         (directory && *directory && directory[strlen(directory) - 1] != '/') ? "/" : "", parameters);
        else
                snprintf(target, sizeof(target), "%s", file ? file : "");

#ifdef _WIN32
        /* Windows: the shell's own default handler (eo_win.c). */
        return (HINSTANCE)(intptr_t)(eo_shell_open(target) ? 33 : 0);
#else

        /* Double fork: the opener is reparented to init, so no zombie is
           left behind and the emulator does not wait for it. */
        pid = fork();
        if (pid == 0)
        {
                if (fork() == 0)
                {
#ifdef __APPLE__
                        execlp("/usr/bin/open", "open", target, (char*)NULL);
#else
                        execlp("xdg-open", "xdg-open", target, (char*)NULL);
#endif
                        _exit(127);
                }
                _exit(0);
        }
        if (pid > 0) waitpid(pid, NULL, 0);
        return (HINSTANCE)(intptr_t)(pid > 0 ? 33 : 0);   /* > 32 = success */
#endif
}

/* ------------------------------------------------------------ File handles */

HANDLE CreateFile(LPCSTR name, DWORD access, DWORD share, void* security,
                  DWORD disposition, DWORD flags, HANDLE templ)
{
        int mode, fd;
        (void)share; (void)security; (void)flags; (void)templ;

        /* Windows raw device paths have no Linux equivalent here. */
        if (!name || (name[0] == '\\' && name[1] == '\\'))
                return INVALID_HANDLE_VALUE;

        if ((access & GENERIC_READ) && (access & GENERIC_WRITE)) mode = O_RDWR;
        else if (access & GENERIC_WRITE) mode = O_WRONLY;
        else mode = O_RDONLY;

        switch (disposition)
        {
        case CREATE_NEW:    mode |= O_CREAT | O_EXCL; break;
        case CREATE_ALWAYS: mode |= O_CREAT | O_TRUNC; break;
        case OPEN_ALWAYS:   mode |= O_CREAT; break;
        default: break;
        }

#ifdef _WIN32
        mode |= O_BINARY;       /* not text mode: no CR/LF translation */
#endif
        fd = open(name, mode, 0644);
        if (fd < 0) return INVALID_HANDLE_VALUE;
        return (HANDLE)(intptr_t)fd;
}

BOOL ReadFile(HANDLE h, void* buf, DWORD len, DWORD* done, LPOVERLAPPED ov)
{
        ssize_t n;
        (void)ov;
        n = read((int)(intptr_t)h, buf, len);
        if (done) *done = n < 0 ? 0 : (DWORD)n;
        return n >= 0;
}

BOOL WriteFile(HANDLE h, const void* buf, DWORD len, DWORD* done, LPOVERLAPPED ov)
{
        ssize_t n;
        (void)ov;
        n = write((int)(intptr_t)h, buf, len);
        if (done) *done = n < 0 ? 0 : (DWORD)n;
        return n >= 0;
}

/* MSVC's off_t and lseek() are 32-bit: seek with 64 bits there. */
#ifdef _WIN32
typedef long long eo_off_t;
#define eo_lseek _lseeki64
#else
typedef off_t eo_off_t;
#define eo_lseek lseek
#endif

DWORD SetFilePointer(HANDLE h, LONG dist, LONG* distHigh, DWORD method)
{
        eo_off_t off = (eo_off_t)(uint32_t)dist;
        eo_off_t r;
        int whence = method == FILE_END ? SEEK_END : method == FILE_CURRENT ? SEEK_CUR : SEEK_SET;

        if (distHigh) off |= (eo_off_t)(*distHigh) << 32;
        else off = (eo_off_t)dist;

        r = eo_lseek((int)(intptr_t)h, off, whence);
        if (r < 0) return INVALID_SET_FILE_POINTER;
        if (distHigh) *distHigh = (LONG)(r >> 32);
        return (DWORD)r;
}

BOOL CloseHandle(HANDLE h)
{
        if (h == INVALID_HANDLE_VALUE || h == NULL) return FALSE;
        return close((int)(intptr_t)h) == 0;
}

DWORD GetModuleFileName(HMODULE h, char* buf, DWORD size)
{
        ssize_t n;
        (void)h;
        if (!buf || !size) return 0;
#if defined(_WIN32)
        n = (ssize_t)eo_exe_path(buf, size);
#elif defined(__APPLE__)
        {
                char raw[4096];
                uint32_t rawSize = sizeof(raw);
                n = 0;
                buf[0] = '\0';
                if (_NSGetExecutablePath(raw, &rawSize) == 0)
                {
                        char real[PATH_MAX];
                        const char* path = realpath(raw, real) ? real : raw;
                        n = (ssize_t)strlen(path);
                        if ((size_t)n >= size) n = 0;
                        else memcpy(buf, path, (size_t)n + 1);
                }
        }
#else
        n = readlink("/proc/self/exe", buf, size - 1);
        if (n < 0) n = 0;
        buf[n] = '\0';
#endif
        return (DWORD)n;
}

/* ---------------------------------------------------------------- Paths */
#ifndef _WIN32  /* Windows' C library has _fullpath */

/* 'path' made absolute (from the working directory), '\\' turned into
   '/', and "." / ".." resolved without touching the file system.
   Out: 'abs' (at most 'size' bytes), or NULL if it does not fit. */
char* _fullpath(char* abs, const char* path, size_t size)
{
        char buf[4096];
        char* parts[512];
        int n = 0, i;
        size_t len = 0;
        char* tok;
        char* save;

        if (!path || !abs || size == 0) return NULL;

        if (path[0] == '/' || path[0] == '\\')
                snprintf(buf, sizeof(buf), "%s", path);
        else
        {
                char cwd[2048];
                if (!getcwd(cwd, sizeof(cwd))) return NULL;
                snprintf(buf, sizeof(buf), "%s/%s", cwd, path);
        }
        for (i = 0; buf[i]; i++) if (buf[i] == '\\') buf[i] = '/';

        for (tok = strtok_r(buf, "/", &save); tok; tok = strtok_r(NULL, "/", &save))
        {
                if (strcmp(tok, ".") == 0) continue;
                if (strcmp(tok, "..") == 0) { if (n > 0) n--; continue; }
                if (n < 512) parts[n++] = tok;
        }

        if (n == 0)
        {
                if (size < 2) return NULL;
                strcpy(abs, "/");
                return abs;
        }
        for (i = 0; i < n; i++)
        {
                size_t l = strlen(parts[i]);
                if (len + l + 2 > size) return NULL;
                abs[len++] = '/';
                memcpy(abs + len, parts[i], l);
                len += l;
        }
        /* keep a trailing separator, as _fullpath does */
        {
                size_t pl = strlen(path);
                if (pl && (path[pl - 1] == '/' || path[pl - 1] == '\\') && len + 2 <= size)
                        abs[len++] = '/';
        }
        abs[len] = '\0';
        return abs;
}
#endif

/* ---------------------------------------------------------------- Joystick */

#define MAX_JOYSTICKS 16     /* joystick ids 0..15 (joyGetNumDevs) */

/* The controllers the host last published (EO_SetJoystick). */
static struct
{
        int connected;
        char name[MAXPNAMELEN];
        DWORD x, y, z, r, buttons;      /* axes 0..65535; button bits */
} joysticks[MAX_JOYSTICKS];

/* Centres all axes, once, so that an unplugged-then-reported stick reads
   neutral. */
static void initJoysticks(void)
{
        static int done;
        int i;
        if (done) return;
        done = 1;
        for (i = 0; i < MAX_JOYSTICKS; i++)
                joysticks[i].x = joysticks[i].y = joysticks[i].z = joysticks[i].r = 32767;
}

void EO_SetJoystick(int id, int connected, const char* name,
                    DWORD x, DWORD y, DWORD z, DWORD r, DWORD buttons)
{
        initJoysticks();
        if (id < 0 || id >= MAX_JOYSTICKS) return;
        joysticks[id].connected = connected;
        if (name)
        {
                strncpy(joysticks[id].name, name, MAXPNAMELEN - 1);
                joysticks[id].name[MAXPNAMELEN - 1] = '\0';
        }
        joysticks[id].x = x;
        joysticks[id].y = y;
        joysticks[id].z = z;
        joysticks[id].r = r;
        joysticks[id].buttons = buttons;
}

UINT joyGetNumDevs(void)
{
        return MAX_JOYSTICKS;
}

UINT joyGetDevCaps(UINT id, JOYCAPS* caps, UINT size)
{
        initJoysticks();
        if (id >= MAX_JOYSTICKS || !caps || size < sizeof(JOYCAPS)) return JOYERR_PARMS;
        if (!joysticks[id].connected) return JOYERR_UNPLUGGED;

        memset(caps, 0, sizeof(*caps));
        strcpy(caps->szPname, joysticks[id].name);
        caps->wXmax = caps->wYmax = caps->wZmax = caps->wRmax = 65535;
        caps->wNumButtons = caps->wMaxButtons = 10;
        caps->wNumAxes = caps->wMaxAxes = 4;
        return JOYERR_NOERROR;
}

UINT joyGetPosEx(UINT id, JOYINFOEX* info)
{
        initJoysticks();
        if (id >= MAX_JOYSTICKS || !info) return JOYERR_PARMS;
        if (!joysticks[id].connected) return JOYERR_UNPLUGGED;

        info->dwXpos = joysticks[id].x;
        info->dwYpos = joysticks[id].y;
        info->dwZpos = joysticks[id].z;
        info->dwRpos = joysticks[id].r;
        info->dwButtons = joysticks[id].buttons;
        return JOYERR_NOERROR;
}

/* ----------------------------------------------------------- Display modes */

/* The screen size EnumDisplaySettings reports (set by the GUI). */
static int screenWidth = 1024, screenHeight = 768;

void EO_SetScreenSize(int width, int height)
{
        if (width > 0 && height > 0) { screenWidth = width; screenHeight = height; }
}

BOOL EnumDisplaySettings(LPCSTR device, DWORD mode, DEVMODE* dm)
{
        (void)device;
        if (mode != 0 || !dm) return FALSE;
        dm->dmBitsPerPel = 32;
        dm->dmPelsWidth = (DWORD)screenWidth;
        dm->dmPelsHeight = (DWORD)screenHeight;
        dm->dmDisplayFrequency = 60;
        return TRUE;
}
