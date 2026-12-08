/* EightyOne+ - Windows only: serial ports (the Win32 comm API) and TCP
 * client sockets (Winsock) for port/compat/comms.cpp, which sees the
 * compatibility layer's windows.h and so cannot use the real one.  Handles
 * are intptr_t, -1 when there is none; errors are GetLastError() or
 * WSAGetLastError() codes.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_COMMS_WIN_H
#define EO_COMMS_WIN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------- serial ports */

/* Bits of eo_ser_status's 'lines' and 'errors'. */
#define EO_SER_CTS      1
#define EO_SER_DSR      2
#define EO_SER_FRAME    1
#define EO_SER_OVERRUN  2
#define EO_SER_PARITY   4
#define EO_SER_BREAK    8

/* Opens "COM3" (or any device name) for reading and writing, reads
   returning at once; -1 and *error on failure. */
intptr_t eo_ser_open(const char* name, int* error);
void eo_ser_close(intptr_t h);
/* The line settings: data bits 5-8; stop bits 0 = 1, 1 = 1.5, 2 = 2;
   parity 0 none, 1 odd, 2 even, 3 mark, 4 space; check: report parity
   errors; dtr, rts: the output lines' state.  A rate the driver refuses
   is replaced by the nearest standard one.  0 on failure. */
int eo_ser_configure(intptr_t h, int baud, int databits, int stopbits, int parity,
                     int check, int dtr, int rts);
/* Up to 'count' bytes, without waiting; 0 when there are none. */
int eo_ser_read(intptr_t h, void* buffer, int count);
/* Queues 'count' bytes; the number accepted. */
int eo_ser_write(intptr_t h, const void* buffer, int count);
/* Bytes waiting to be read and to be sent, the input lines (EO_SER_CTS,
   EO_SER_DSR) and the errors seen since the last call (EO_SER_FRAME ...).
   0 on failure. */
int eo_ser_status(intptr_t h, int* in_queue, int* out_queue, int* lines, int* errors);
void eo_ser_dtr(intptr_t h, int on);
void eo_ser_rts(intptr_t h, int on);
void eo_ser_break(intptr_t h, int on);
void eo_ser_purge(intptr_t h, int input, int output);
/* The serial ports present ("COM1\0COM3\0\0", in number order) into
   'names' (at most 'size' bytes); how many. */
int eo_ser_list(char* names, int size);

/* ----------------------------------------------------------- TCP client */

/* Starts a non-blocking connection to host:port; *pending: the
   connection is not made yet.  On failure *error (a Winsock code) and -1,
   or -2 when the host's name could not be looked up. */
intptr_t eo_sock_connect(const char* host, int port, int* pending, int* error);
/* For a pending connection: 1 made, 0 still pending, -1 failed (*error). */
int eo_sock_poll_connect(intptr_t s, int* error);
void eo_sock_close(intptr_t s);
/* Bytes waiting; 0 on an error. */
int eo_sock_available(intptr_t s);
/* Up to 'count' bytes; 0 when there are none or on an error. */
int eo_sock_recv(intptr_t s, void* buffer, int count);
/* Sends: bytes sent, 0 when it would block, -1 on an error (*error). */
int eo_sock_send(intptr_t s, const void* buffer, int count, int* error);

/* The system's message for an error code, without the final newline. */
void eo_win_error_text(int code, char* text, int size);

#ifdef __cplusplus
}
#endif

#endif
