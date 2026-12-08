/* EightyOne+ - Windows only: the few POSIX names the port and upstream's
 * code use, on Visual Studio's C library.  Every unit of the emulator core
 * includes it first (CMakeLists.txt, /FI); unistd.h, strings.h and dirent.h
 * beside it include it too.  It does not include <windows.h>: the core
 * sees the compatibility layer's (port/compat/windows.h).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_WIN_POSIX_H
#define EO_WIN_POSIX_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <io.h>
#include <direct.h>
#include <process.h>
#include <sys/types.h>
#include <sys/stat.h>

typedef intptr_t ssize_t;
typedef int pid_t;
typedef unsigned short mode_t;

#ifndef PATH_MAX
#define PATH_MAX 4096           /* MAX_PATH (260) is too short for some paths */
#endif

/* access() modes.  Windows' _access() stops the program for any other
   value than 0, 2, 4 or 6, so there is no X_OK (1): nothing uses it, and
   Interface1.cpp and Plus3Drives.cpp define their own. */
#define F_OK 0
#define W_OK 2
#define R_OK 4

#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif
#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif
#ifndef S_IRUSR
#define S_IRUSR _S_IREAD
#define S_IWUSR _S_IWRITE
#define S_IRGRP 0       /* no group or others on Windows */
#define S_IROTH 0
#endif

#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#define strtok_r strtok_s
#define realpath(path, resolved) _fullpath((resolved), (path), PATH_MAX)

#ifdef __cplusplus
extern "C" {
#endif
/* eo_win.c, on the Win32 API (which this header leaves out). */
int eo_usleep(unsigned int microseconds);
/* Opens 'target' (a file or folder) with its default program: 1 if started. */
int eo_shell_open(const char* target);
/* The running program's full path into 'buf'; its length, 0 on failure. */
unsigned eo_exe_path(char* buf, unsigned size);
/* POSIX's truncate(): 'path' cut or zero-extended to 'size' bytes. */
int eo_truncate(const char* path, long long size);
#ifdef __cplusplus
}
#endif
#define usleep eo_usleep
#define truncate eo_truncate

#ifdef __cplusplus
/* POSIX's two-argument mkdir(); the mode means nothing on Windows. */
static inline int mkdir(const char* path, int mode) { (void)mode; return _mkdir(path); }
#endif

#endif
