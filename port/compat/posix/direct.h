/* EightyOne+ - MSVC <direct.h> subset. GPL v2 or later. */
#ifndef EO_COMPAT_DIRECT_H
#define EO_COMPAT_DIRECT_H
#include "dir.h"
#define _getcwd getcwd
#define _chdir chdir
#define _rmdir rmdir
#define _mkdir(p) mkdir((p), 0755)
#ifdef __cplusplus
extern "C" {
#endif
/* Lexically canonicalise 'path' (need not exist) into 'abs'. */
char* _fullpath(char* abs, const char* path, size_t size);
#ifdef __cplusplus
}
#endif
#endif
