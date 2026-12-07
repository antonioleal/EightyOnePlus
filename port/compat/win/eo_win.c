/* EightyOne+ - Windows only: the functions behind eo_posix.h and
 * dirent.h that need the Win32 API.  Built on its own (the eo_win library
 * in CMakeLists.txt), with the real <windows.h>: the rest of the core sees
 * the compatibility layer's.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>

#include "dirent.h"

/* ------------------------------------------------------------- dirent.h */

struct EO_DIR
{
        HANDLE find;            /* INVALID_HANDLE_VALUE after the last entry */
        WIN32_FIND_DATAA data;  /* the entry readdir returns next */
        int first;              /* 'data' holds the first entry, not yet returned */
        struct dirent entry;
};

DIR* opendir(const char* path)
{
        char pattern[PATH_MAX + 3];
        size_t n;
        DIR* d;

        if (!path || !*path) return NULL;
        n = strlen(path);
        if (n + 3 > sizeof(pattern)) return NULL;
        memcpy(pattern, path, n);
        if (path[n - 1] != '/' && path[n - 1] != '\\') pattern[n++] = '\\';
        pattern[n++] = '*';
        pattern[n] = '\0';

        d = (DIR*)calloc(1, sizeof(DIR));
        if (!d) return NULL;
        d->find = FindFirstFileA(pattern, &d->data);
        if (d->find == INVALID_HANDLE_VALUE)
        {
                free(d);
                return NULL;
        }
        d->first = 1;
        return d;
}

struct dirent* readdir(DIR* d)
{
        if (!d || d->find == INVALID_HANDLE_VALUE) return NULL;
        if (!d->first && !FindNextFileA(d->find, &d->data)) return NULL;
        d->first = 0;
        strncpy(d->entry.d_name, d->data.cFileName, sizeof(d->entry.d_name) - 1);
        d->entry.d_name[sizeof(d->entry.d_name) - 1] = '\0';
        return &d->entry;
}

int closedir(DIR* d)
{
        if (!d) return -1;
        if (d->find != INVALID_HANDLE_VALUE) FindClose(d->find);
        free(d);
        return 0;
}

/* ------------------------------------------------------------ eo_posix.h */

int eo_usleep(unsigned int microseconds)
{
        Sleep((microseconds + 999) / 1000);
        return 0;
}

int eo_shell_open(const char* target)
{
        return (INT_PTR)ShellExecuteA(NULL, "open", target, NULL, NULL, SW_SHOWNORMAL) > 32;
}

int eo_truncate(const char* path, long long size)
{
        int fd, err;
        if (_sopen_s(&fd, path, _O_RDWR | _O_BINARY, _SH_DENYNO, _S_IREAD | _S_IWRITE) != 0) return -1;
        err = _chsize_s(fd, size);
        _close(fd);
        return err ? -1 : 0;
}

unsigned eo_exe_path(char* buf, unsigned size)
{
        DWORD n;
        if (!buf || !size) return 0;
        n = GetModuleFileNameA(NULL, buf, size);
        if (n == 0 || n >= size) { buf[0] = '\0'; return 0; }
        return n;
}
