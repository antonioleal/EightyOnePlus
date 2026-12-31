/* EightyOne+ - Windows only: serial ports and TCP client sockets for
 * port/compat/comms.cpp (eo_comms_win.h).  Part of the eo_win library,
 * built with the real <windows.h> and Winsock.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "eo_comms_win.h"

#define H(h) ((HANDLE)(h))
#define S(s) ((SOCKET)(s))

/* ---------------------------------------------------------- serial ports */

intptr_t eo_ser_open(const char* name, int* error)
{
        char path[300];
        HANDLE h;
        COMMTIMEOUTS t;

        /* \\.\COM10 and above need the prefix; it does no harm below */
        if (strncmp(name, "\\\\.\\", 4) == 0) snprintf(path, sizeof(path), "%s", name);
        else snprintf(path, sizeof(path), "\\\\.\\%s", name);
        h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
        {
                *error = (int)GetLastError();
                return -1;
        }
        SetupComm(h, 4096, 4096);
        /* Reads return at once with what has arrived; writes give up after
           100 ms more than the bytes take at the line's rate (set by
           eo_ser_configure), so a stalled line cannot stop the emulator. */
        memset(&t, 0, sizeof(t));
        t.ReadIntervalTimeout = MAXDWORD;
        t.WriteTotalTimeoutMultiplier = 2;
        t.WriteTotalTimeoutConstant = 100;
        SetCommTimeouts(h, &t);
        return (intptr_t)h;
}

void eo_ser_close(intptr_t h)
{
        if (h != -1) CloseHandle(H(h));
}

int eo_ser_configure(intptr_t h, int baud, int databits, int stopbits, int parity,
                     int check, int dtr, int rts)
{
        static const int standard[] = { 110, 300, 600, 1200, 2400, 4800, 9600, 14400, 19200,
                                        38400, 57600, 115200, 128000, 256000 };
        DCB d;
        COMMTIMEOUTS t;
        int i, best, distance;

        memset(&d, 0, sizeof(d));
        d.DCBlength = sizeof(d);
        if (!GetCommState(H(h), &d)) return 0;
        /* raw bytes, no flow control */
        d.fBinary = TRUE;
        d.fOutxCtsFlow = FALSE;
        d.fOutxDsrFlow = FALSE;
        d.fDsrSensitivity = FALSE;
        d.fTXContinueOnXoff = TRUE;
        d.fOutX = FALSE;
        d.fInX = FALSE;
        d.fErrorChar = FALSE;
        d.fNull = FALSE;
        d.fAbortOnError = FALSE;
        d.fDtrControl = dtr ? DTR_CONTROL_ENABLE : DTR_CONTROL_DISABLE;
        d.fRtsControl = rts ? RTS_CONTROL_ENABLE : RTS_CONTROL_DISABLE;
        d.ByteSize = (BYTE)databits;
        /* 1.5 stop bits go only with 5 data bits: 2 otherwise, as on Linux */
        d.StopBits = stopbits == 0 ? ONESTOPBIT
                   : stopbits == 1 && databits == 5 ? ONE5STOPBITS : TWOSTOPBITS;
        d.Parity = (BYTE)parity;        /* NOPARITY ... SPACEPARITY: 0 ... 4 */
        d.fParity = parity != 0 && check;
        d.BaudRate = (DWORD)baud;
        if (!SetCommState(H(h), &d))
        {
                best = 9600;
                distance = 1 << 30;
                for (i = 0; i < (int)(sizeof(standard) / sizeof(standard[0])); i++)
                        if (abs(standard[i] - baud) < distance)
                        {
                                distance = abs(standard[i] - baud);
                                best = standard[i];
                        }
                d.BaudRate = (DWORD)best;
                if (!SetCommState(H(h), &d)) return 0;
        }
        /* a write may take the time its bytes need: about 10 bits each */
        if (GetCommTimeouts(H(h), &t))
        {
                t.WriteTotalTimeoutMultiplier = 10000 / (d.BaudRate ? d.BaudRate : 9600) + 1;
                SetCommTimeouts(H(h), &t);
        }
        return 1;
}

int eo_ser_read(intptr_t h, void* buffer, int count)
{
        DWORD n = 0;
        if (count <= 0 || !ReadFile(H(h), buffer, (DWORD)count, &n, NULL)) return 0;
        return (int)n;
}

int eo_ser_write(intptr_t h, const void* buffer, int count)
{
        DWORD n = 0;
        if (count <= 0) return 0;
        WriteFile(H(h), buffer, (DWORD)count, &n, NULL);        /* n: what went, also on a timeout */
        return (int)n;
}

int eo_ser_status(intptr_t h, int* in_queue, int* out_queue, int* lines, int* errors)
{
        DWORD e = 0, modem = 0;
        COMSTAT cs;

        memset(&cs, 0, sizeof(cs));
        if (!ClearCommError(H(h), &e, &cs)) return 0;
        *in_queue = (int)cs.cbInQue;
        *out_queue = (int)cs.cbOutQue;
        *errors = ((e & CE_FRAME) ? EO_SER_FRAME : 0)
                | ((e & CE_OVERRUN) ? EO_SER_OVERRUN : 0)
                | ((e & CE_RXPARITY) ? EO_SER_PARITY : 0)
                | ((e & CE_BREAK) ? EO_SER_BREAK : 0);
        *lines = 0;
        if (GetCommModemStatus(H(h), &modem))
                *lines = ((modem & MS_CTS_ON) ? EO_SER_CTS : 0) | ((modem & MS_DSR_ON) ? EO_SER_DSR : 0);
        return 1;
}

void eo_ser_dtr(intptr_t h, int on) { EscapeCommFunction(H(h), on ? SETDTR : CLRDTR); }
void eo_ser_rts(intptr_t h, int on) { EscapeCommFunction(H(h), on ? SETRTS : CLRRTS); }
void eo_ser_break(intptr_t h, int on) { EscapeCommFunction(H(h), on ? SETBREAK : CLRBREAK); }

void eo_ser_purge(intptr_t h, int input, int output)
{
        DWORD flags = (input ? PURGE_RXABORT | PURGE_RXCLEAR : 0)
                    | (output ? PURGE_TXABORT | PURGE_TXCLEAR : 0);
        if (flags) PurgeComm(H(h), flags);
}

/* "COM3" before "COM10"; other names after, alphabetically. */
static int port_order(const void* a, const void* b)
{
        const char* x = *(const char* const*)a;
        const char* y = *(const char* const*)b;
        int xc = _strnicmp(x, "COM", 3) == 0, yc = _strnicmp(y, "COM", 3) == 0;
        if (xc && yc && atoi(x + 3) != atoi(y + 3)) return atoi(x + 3) - atoi(y + 3);
        if (xc != yc) return yc - xc;
        return strcmp(x, y);
}

/* The ports the drivers have announced (HKLM\HARDWARE\DEVICEMAP\SERIALCOMM:
   built-in ports, USB adapters, modems, virtual ports). */
int eo_ser_list(char* names, int size)
{
        HKEY key;
        char* found[256];
        int count = 0, used = 0, i;
        DWORD index;

        if (size < 1) return 0;
        names[0] = '\0';
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &key)
            != ERROR_SUCCESS)
                return 0;
        for (index = 0; count < 256; index++)
        {
                char value[256];
                BYTE data[256];
                DWORD value_len = sizeof(value), data_len = sizeof(data) - 1, type;
                LONG r = RegEnumValueA(key, index, value, &value_len, NULL, &type, data, &data_len);
                if (r == ERROR_NO_MORE_ITEMS) break;
                if (r != ERROR_SUCCESS || type != REG_SZ || data_len == 0) continue;
                data[data_len] = '\0';
                found[count] = _strdup((const char*)data);
                if (found[count]) count++;
        }
        RegCloseKey(key);
        qsort(found, count, sizeof(found[0]), port_order);
        for (i = 0; i < count; i++)
        {
                int n = (int)strlen(found[i]) + 1;
                if (used + n + 1 <= size)
                {
                        memcpy(names + used, found[i], n);
                        used += n;
                        names[used] = '\0';
                }
                free(found[i]);
        }
        return count;
}

/* ----------------------------------------------------------- TCP client */

/* Winsock started (once, on first use); 1 if it is. */
static int winsock_ready(void)
{
        static int started;
        WSADATA w;
        if (!started && WSAStartup(MAKEWORD(2, 2), &w) == 0) started = 1;
        return started;
}

intptr_t eo_sock_connect(const char* host, int port, int* pending, int* error)
{
        struct addrinfo hints, *res = NULL;
        char service[16];
        SOCKET s;
        u_long on = 1;
        int r;

        *pending = 0;
        if (!winsock_ready())
        {
                *error = WSASYSNOTREADY;
                return -1;
        }
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        snprintf(service, sizeof(service), "%d", port);
        if (getaddrinfo(host, service, &hints, &res) != 0 || !res)
        {
                *error = WSAHOST_NOT_FOUND;
                return -2;
        }
        s = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
        if (s == INVALID_SOCKET)
        {
                *error = WSAGetLastError();
                freeaddrinfo(res);
                return -1;
        }
        ioctlsocket(s, FIONBIO, &on);
        r = connect(s, res->ai_addr, (int)res->ai_addrlen);
        freeaddrinfo(res);
        if (r != 0)
        {
                int e = WSAGetLastError();
                if (e != WSAEWOULDBLOCK)
                {
                        closesocket(s);
                        *error = e;
                        return -1;
                }
                *pending = 1;
        }
        return (intptr_t)s;
}

/* Windows reports a failed connect in the "except" set, a made one in
   the "write" set. */
int eo_sock_poll_connect(intptr_t s, int* error)
{
        fd_set writable, failed;
        struct timeval now = { 0, 0 };

        FD_ZERO(&writable);
        FD_ZERO(&failed);
        FD_SET(S(s), &writable);
        FD_SET(S(s), &failed);
        if (select(0, NULL, &writable, &failed, &now) <= 0) return 0;
        if (FD_ISSET(S(s), &failed))
        {
                int e = 0, len = sizeof(e);
                getsockopt(S(s), SOL_SOCKET, SO_ERROR, (char*)&e, &len);
                *error = e ? e : WSAECONNREFUSED;
                return -1;
        }
        return 1;
}

void eo_sock_close(intptr_t s)
{
        if (s != -1) closesocket(S(s));
}

int eo_sock_available(intptr_t s)
{
        u_long n = 0;
        if (ioctlsocket(S(s), FIONREAD, &n) != 0) return 0;
        return (int)n;
}

int eo_sock_recv(intptr_t s, void* buffer, int count)
{
        int n;
        if (count <= 0) return 0;
        n = recv(S(s), (char*)buffer, count, 0);
        return n > 0 ? n : 0;
}

int eo_sock_send(intptr_t s, const void* buffer, int count, int* error)
{
        int n;
        if (count <= 0) return 0;
        n = send(S(s), (const char*)buffer, count, 0);
        if (n == SOCKET_ERROR)
        {
                int e = WSAGetLastError();
                if (e == WSAEWOULDBLOCK) return 0;
                *error = e;
                return -1;
        }
        return n;
}

/* --------------------------------------------------------------- errors */

void eo_win_error_text(int code, char* text, int size)
{
        DWORD n;
        if (size < 1) return;
        n = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                           (DWORD)code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), text, (DWORD)size, NULL);
        if (n == 0) snprintf(text, size, "error %d", code);
        else
                while (n > 0 && (text[n - 1] == '\n' || text[n - 1] == '\r' || text[n - 1] == ' ' || text[n - 1] == '.'))
                        text[--n] = '\0';
}
