/* EightyOne+ - POSIX replacement for zxpand/dirlib.cpp, which
 * enumerates the emulated ZXpand SD card (a host directory) with the Win32
 * FindFirstFile API.  Same interface and semantics: dirOpen() skips the
 * first entry ('.'), dirReadNext() fills a FatFs-style FILINFO and leaves
 * fname empty at the end of the directory.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "windows.h"
#include "zx81config.h"
#include <stdio.h>
#include <dirent.h>
#include <string.h>
#include <strings.h>
#include <string>
#include <sys/stat.h>

static DIR* dir = NULL;                 // the directory being listed
static std::string dirPath;             // its path, ending in '/'

const int FR_OK = 0;                    // FatFs result codes
const int FR_NO_PATH = 5;

// Upstream keeps the SD card ("ZXpand_SD_Card") next to the program; here
// it is in the user's configuration directory (see seedUserFolders in
// port/core/emulator.cpp), as the program's directory may be read-only.
void dirGetExeLocation(char* buffer, int bufSize)
{
        snprintf(buffer, bufSize, "%s", emulator.configpath);
}

// The ZX81 asks for upper-case names (LOAD "GAME" opens "GAME.P"), which
// Windows finds whatever the case of the file on the card; Linux would
// not.  Each component of the absolute 'path' after its first 'rootLen'
// characters (the SD card root, ending in '/') that does not exist as it is
// spelt is replaced, in place, by the name of an entry of its directory
// that matches ignoring case.  A component with no match (a file about to
// be created, a missing folder) and everything after it are kept as given.
void dirMatchCase(char* path, size_t rootLen)
{
        size_t start = rootLen;
        while (start < strlen(path))
        {
                size_t end = start;
                while (path[end] && path[end] != '/') ++end;
                const char saved = path[end];
                path[end] = 0;

                struct stat st;
                bool found = stat(path, &st) == 0;
                if (!found)
                {
                        std::string parent(path, start);
                        if (DIR* d = opendir(parent.c_str()))
                        {
                                struct dirent* e;
                                while (!found && (e = readdir(d)) != NULL)
                                {
                                        // same length, so it can replace the name in place
                                        if (strcasecmp(e->d_name, path + start) == 0 &&
                                            strlen(e->d_name) == end - start)
                                        {
                                                memcpy(path + start, e->d_name, end - start);
                                                found = true;
                                        }
                                }
                                closedir(d);
                        }
                }

                path[end] = saved;
                if (!found || !saved) return;
                start = end + 1;
        }
}

// Starts listing 'path' (a directory of the SD card); FR_OK or FR_NO_PATH.
int dirOpen(const char* path)
{
        if (dir)
        {
                closedir(dir);
                dir = NULL;
        }
        if (path == NULL) return FR_NO_PATH;

        dirPath = path;
        if (!dirPath.empty() && dirPath[dirPath.size() - 1] != '/' && dirPath[dirPath.size() - 1] != '\\')
                dirPath += '/';

        dir = opendir(dirPath.c_str());
        if (!dir) return FR_NO_PATH;
        return FR_OK;
}

// CAREFUL! MUST MATCH THE FILINFO LAYOUT IN zxpand (FatFs).
typedef struct _FILINFO_ {
        DWORD fsize;      /* File size */
        WORD  fdate;      /* Last modified date */
        WORD  ftime;      /* Last modified time */
        BYTE  fattrib;    /* Attribute */
        char  fname[13];  /* Short file name (8.3 format) */
} FILINFO;

#define AM_RDO 0x01
#define AM_HID 0x02
#define AM_DIR 0x10

// The next entry into the FILINFO at 'fil': size, attributes and name (8.3
// at most; the date and time are not set, as upstream does not); an empty
// name at the end of the directory.
void dirReadNext(void* fil)
{
        FILINFO* fileinfo = reinterpret_cast<FILINFO*>(fil);
        memset(&fileinfo->fname[0], 0, 13);
        if (!dir) return;

        struct dirent* e;
        while ((e = readdir(dir)) != NULL)
        {
                // Windows enumerates "." first and the caller skipped it;
                // readdir order is arbitrary, so drop it explicitly.  ".." is
                // reported like Windows does.
                if (strcmp(e->d_name, ".") == 0) continue;
                // ZXpand works with 8.3 names; longer names can't be shown.
                if (strlen(e->d_name) > 12) continue;

                std::string full = dirPath + e->d_name;
                struct stat st;
                if (stat(full.c_str(), &st) != 0) continue;

                BYTE attrib = 0;
                if (!(st.st_mode & S_IWUSR)) attrib |= AM_RDO;
                if (e->d_name[0] == '.' && strcmp(e->d_name, "..") != 0) attrib |= AM_HID;
                if (S_ISDIR(st.st_mode)) attrib |= AM_DIR;

                fileinfo->fsize = (DWORD)st.st_size;
                fileinfo->fattrib = attrib;
                strcpy(&fileinfo->fname[0], e->d_name);
                return;
        }
}
