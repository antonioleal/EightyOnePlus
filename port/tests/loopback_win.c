/* EightyOne+ - Windows only: the socket test's local server
 * (core_tests.cpp, testClientSocket), built with the real Winsock as the
 * tests see the compatibility layer's windows.h.  Sockets are intptr_t,
 * -1 when there is none.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdint.h>
#include <string.h>

/* A server on 127.0.0.1, on a free port (*port). */
intptr_t eo_test_listen(int* port)
{
        WSADATA w;
        SOCKET s;
        struct sockaddr_in addr;
        int len = sizeof(addr);

        if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return -1;
        s = socket(AF_INET, SOCK_STREAM, 0);
        if (s == INVALID_SOCKET) return -1;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) != 0 || listen(s, 1) != 0
            || getsockname(s, (struct sockaddr*)&addr, &len) != 0)
        {
                closesocket(s);
                return -1;
        }
        *port = ntohs(addr.sin_port);
        return (intptr_t)s;
}

/* Accept, send, receive and close: Winsock's calls on the test's sockets. */
intptr_t eo_test_accept(intptr_t server)
{
        SOCKET s = accept((SOCKET)server, NULL, NULL);
        return s == INVALID_SOCKET ? -1 : (intptr_t)s;
}

int eo_test_send(intptr_t s, const void* buffer, int count)
{
        return send((SOCKET)s, (const char*)buffer, count, 0);
}

int eo_test_recv(intptr_t s, void* buffer, int count)
{
        return recv((SOCKET)s, (char*)buffer, count, 0);
}

void eo_test_close(intptr_t s)
{
        closesocket((SOCKET)s);
}
