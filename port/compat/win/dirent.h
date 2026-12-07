/* EightyOne+ - Windows only: directory listing as POSIX's <dirent.h>
 * (opendir, readdir, closedir), on FindFirstFile (eo_win.c). GPL v2 or
 * later. */
#ifndef EO_WIN_DIRENT_H
#define EO_WIN_DIRENT_H
#include "eo_posix.h"

#ifdef __cplusplus
extern "C" {
#endif
typedef struct EO_DIR DIR;
struct dirent
{
        char d_name[PATH_MAX];  /* the entry's name, "." and ".." included */
};
DIR* opendir(const char* path);         /* NULL if it cannot be listed */
struct dirent* readdir(DIR* dir);       /* the next entry, NULL after the last */
int closedir(DIR* dir);
#ifdef __cplusplus
}
#endif
#endif
