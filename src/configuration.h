/* EightyOne - A Windows emulator of the Sinclair ZX range of computers.
 * Copyright (C) 2003-2025 Michael D Wynne
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#ifndef Z80_CONFIG
#define Z80_CONFIG

#define WORDS_LITTLEENDIAN
#define HAVE_ENOUGH_MEMORY

#ifdef BYTE
#undef BYTE
#endif

#if defined(__GNUC__) || defined(_MSC_VER)
/* LP64 (Linux x86_64): 'long' is 64 bits, but the code relies on DWORD being
   exactly 32 bits (pixel plotting, file formats).  Visual Studio's (the
   Windows port's) unsigned long is 32 bits, but another type than
   uint32_t, which the port's interfaces use: uint32_t there too. */
#include <stdint.h>
typedef uint32_t            DWORD;
#else
typedef unsigned long       DWORD;
#endif
typedef int                 BOOL;
typedef unsigned char       BYTE;
typedef signed char         SBYTE;
typedef unsigned short      WORD;

/* Path separators.  Windows accepts '\\' and '/', Linux only '/'; code that
   splits paths accepts either so that paths stored in old INI files and
   snapshots keep working. */
#ifdef EO_LINUX_PORT
#define PATHSEP         '/'
#define PATHSEPSTR      "/"
#else
#define PATHSEP         '\\'
#define PATHSEPSTR      "\\"
#endif
#define IS_PATHSEP(c)   ((c) == '\\' || (c) == '/')

#endif
