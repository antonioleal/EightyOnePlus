/* EightyOne+ - Borland <dir.h> subset. GPL v2 or later. */
#ifndef EO_COMPAT_DIR_H
#define EO_COMPAT_DIR_H
#ifdef _WIN32
/* Windows: the C library's mkdir() takes one argument, as Borland's. */
#include <direct.h>
#include <io.h>
#include <sys/stat.h>
#else
#include <unistd.h>
#include <sys/stat.h>
#endif
#include "windows.h"
#ifndef MAXPATH
#define MAXPATH MAX_PATH
#endif
#if defined(__cplusplus) && !defined(_WIN32)
/* Borland's single-argument mkdir(). */
static inline int mkdir(const char* path) { return ::mkdir(path, 0755); }
#endif
#endif
