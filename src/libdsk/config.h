#if defined(_WIN32) && defined(EO_LINUX_PORT)
/* 64-bit Windows (EightyOne+): the portable drivers, as on Linux, through
   port/compat/win (unistd.h, dirent.h); temporary files with mktemp. */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

#define HAVE_LIBZ 1
#define HAVE_LIMITS_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_FCNTL_H 1
#define HAVE_ERRNO_H 1
#define HAVE_TIME_H 1
#define HAVE_SYS_UTIME_H 1
#define HAVE_DIRENT_H 1
#define HAVE_DIRECT_H 1
#define HAVE_STRICMP 1

#elif defined(__linux__) || defined(__APPLE__)
/* Auto-configuration for Linux (EightyOne Linux port) */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

#define HAVE_LIBZ 1
#define HAVE_LIMITS_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_FCNTL_H 1
#define HAVE_ERRNO_H 1
#define HAVE_TIME_H 1
#define HAVE_UTIME_H 1
#define HAVE_DIRENT_H 1
#define HAVE_MKSTEMP 1
#define HAVE_STRCASECMP 1

#else
/* Auto-configuration for 16-bit Windows */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#ifndef PATH_MAX
#define PATH_MAX _MAX_PATH
#endif

#define HAVE_GETTEMPFILENAME

#ifndef WIN32
#define WIN32
#endif
#define NOTWINDLL

#define HAVE_LIMITS_H 1
#define HAVE_STRICMP 1
#define HAVE_WINDOWS_H 1
#define HAVE_WINIOCTL_H 1
#define HAVE_SYS_STAT_H 1


#endif /* __linux__ */
