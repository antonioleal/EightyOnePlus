/* EightyOne+ - the VCL's TClientSocket (ScktComp unit), as used by
 * the Interface 1 form: a non-blocking TCP connection (POSIX sockets, or
 * Winsock on Windows).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_COMPAT_SCKTCOMP_HPP
#define EO_COMPAT_SCKTCOMP_HPP

#include "vcl_model.h"
#include <functional>
#include <stdint.h>

enum TErrorEvent { eeGeneral, eeSend, eeReceive, eeConnect, eeDisconnect, eeAccept, eeLookup };

class TClientSocket;

// The connection itself (ClientSocket->Socket).
class TCustomWinSocket
{
public:
        explicit TCustomWinSocket(TClientSocket* owner) : owner_(owner), fd_(-1), connecting_(false) {}
        int ReceiveLength();                    // bytes waiting
        // Reads up to 'count' bytes into 'buffer'; Out: bytes read (0: none or not connected).
        int ReceiveBuf(void* buffer, int count);
        // Sends 'count' bytes; Out: bytes sent (0 on an error, which goes to OnError).
        int SendBuf(const void* buffer, int count);
        // True once the connection is established (not while connecting).
        bool Connected() const { return fd_ >= 0 && !connecting_; }

private:
        friend class TClientSocket;
        bool Ready();                           // finishes a pending connect
        void Fail(TErrorEvent event, int error);       // closes and calls OnError
        TClientSocket* owner_;
        intptr_t fd_;                           // the socket, -1 when closed
        bool connecting_;                       // a non-blocking connect is pending
};

// A TCP client (VCL TClientSocket): set Host and Port, then Open().
class TClientSocket : public TComponent
{
public:
        explicit TClientSocket(TComponent* owner = NULL);
        ~TClientSocket();

        AnsiString Host;        // name or address to connect to
        int Port;               // TCP port
        bool Active;            // true between Open() and Close()
        TCustomWinSocket* Socket;       // the connection (socket_)
        // Called on a failure (the connection is then closed): the event and
        // the errno value (a Winsock code on Windows).  The port raises no exception, so setting the
        // code to 0 (the VCL's way to suppress one) changes nothing.
        std::function<void(TObject*, TCustomWinSocket*, TErrorEvent, int&)> OnError;

        void Open();            // starts connecting; errors go to OnError
        void Close();           // closes the connection, if any

private:
        TCustomWinSocket socket_;
};

#endif
