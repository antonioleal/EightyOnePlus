/* EightyOne+ - TComPort (CPort.hpp) and TClientSocket
 * (ScktComp.hpp) on POSIX serial devices and sockets.  The classes'
 * methods are described in those headers.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "CPort.hpp"
#include "ScktComp.hpp"

#include <stdlib.h>

TBaudRate StrToBaudRate(const AnsiString& s)
{
        static const struct { int baud; TBaudRate rate; } rates[] = {
                { 110, br110 }, { 300, br300 }, { 600, br600 }, { 1200, br1200 }, { 2400, br2400 },
                { 4800, br4800 }, { 9600, br9600 }, { 14400, br14400 }, { 19200, br19200 },
                { 38400, br38400 }, { 56000, br56000 }, { 57600, br57600 }, { 115200, br115200 },
                { 128000, br128000 }, { 256000, br256000 } };
        int baud = atoi(s.c_str());
        for (const auto& r : rates)
                if (r.baud == baud) return r.rate;
        return brCustom;
}

#ifndef _WIN32
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#ifdef __linux__
#include <linux/serial.h>
#endif
#include <sys/socket.h>
#include <termios.h>
#include <unistd.h>
#ifdef MSG_NOSIGNAL
#define EO_MSG_NOSIGNAL MSG_NOSIGNAL
#else
#define EO_MSG_NOSIGNAL 0
#endif
#include <algorithm>
#include <string>
#include <vector>

/* ============================================================== TComPort */

TComPort::TComPort(TComponent* owner)
        : TComponent(owner), BaudRate(br9600), CustomBaudRate(9600), DataBits(dbEight),
          StopBits(sbOneStopBit), Parity(&parity_), Connected(false),
          fd_(-1), reported_(0), sending_(false)
{
        // Received bytes are announced through OnRxChar, as the component's
        // event thread does on Windows.
        timer_ = new TTimer(NULL);
        timer_->Interval = 10;
        timer_->OnTimer = [this](TObject* s) { Poll(s); };
        timer_->Enabled = false;
}

TComPort::~TComPort()
{
        Close();
        delete timer_;
}

AnsiString TComPort::DevicePath(const AnsiString& port)
{
        std::string s = port.str();
        size_t open = s.find('('), close = s.rfind(')');
        if (open != std::string::npos && close != std::string::npos && close > open)
                return AnsiString(s.substr(open + 1, close - open - 1).c_str());
        return port;
}

// The termios speed constant nearest to 'baud' bits per second (the
// Interface 1 asks for rates termios has no constant for).
static speed_t Speed(int baud)
{
        static const struct { int baud; speed_t speed; } speeds[] = {
                { 50, B50 }, { 75, B75 }, { 110, B110 }, { 134, B134 }, { 150, B150 },
                { 200, B200 }, { 300, B300 }, { 600, B600 }, { 1200, B1200 }, { 1800, B1800 },
                { 2400, B2400 }, { 4800, B4800 }, { 9600, B9600 }, { 19200, B19200 },
                { 38400, B38400 }, { 57600, B57600 }, { 115200, B115200 }, { 230400, B230400 } };
        speed_t best = B9600;
        int distance = 1 << 30;
        for (const auto& s : speeds)    // the nearest standard rate
                if (abs(s.baud - baud) < distance) { distance = abs(s.baud - baud); best = s.speed; }
        return best;
}

// "9600" -> br9600; brCustom when the component has no name for the rate.

void TComPort::ModemLine(int bit, bool on)
{
        if (fd_ < 0) return;
        ioctl(fd_, on ? TIOCMBIS : TIOCMBIC, &bit);
}

void TComPort::SetDTR(bool on) { ModemLine(TIOCM_DTR, on); }
void TComPort::SetRTS(bool on) { ModemLine(TIOCM_RTS, on); }

void TComPort::SetBreak(bool on)
{
        if (fd_ >= 0) ioctl(fd_, on ? TIOCSBRK : TIOCCBRK);
}

// Raw mode, no flow control, ignoring modem control lines (CLOCAL), with
// the data bits, stop bits (1.5 becomes 2), parity and rate set; reads
// return at once (VMIN = VTIME = 0).  Nothing while closed or updating.
void TComPort::ApplySettings()
{
        if (fd_ < 0 || updating_) return;
        // bits per second for each TBaudRate (brCustom: CustomBaudRate)
        static const int rates[] = { 0, 110, 300, 600, 1200, 2400, 4800, 9600, 14400,
                                     19200, 38400, 56000, 57600, 115200, 128000, 256000 };
        int baud = BaudRate == brCustom ? CustomBaudRate : rates[BaudRate];

        struct termios t;
        if (tcgetattr(fd_, &t) != 0) return;
        cfmakeraw(&t);
        t.c_cflag |= CLOCAL | CREAD;
        t.c_cflag &= ~(CSIZE | CSTOPB | PARENB | PARODD | CRTSCTS);
        static const tcflag_t sizes[] = { CS5, CS6, CS7, CS8 };
        t.c_cflag |= sizes[DataBits];
        if (StopBits != sbOneStopBit) t.c_cflag |= CSTOPB;      // 1.5 -> 2 (no 1.5 on Linux)
        if (Parity->Bits == prOdd) t.c_cflag |= PARENB | PARODD;
        if (Parity->Bits == prEven) t.c_cflag |= PARENB;
#ifdef CMSPAR
        if (Parity->Bits == prMark) t.c_cflag |= PARENB | PARODD | CMSPAR;
        if (Parity->Bits == prSpace) t.c_cflag |= PARENB | CMSPAR;
#endif
        if (Parity->Check) t.c_iflag |= INPCK;
        t.c_cc[VMIN] = 0;
        t.c_cc[VTIME] = 0;
        cfsetispeed(&t, Speed(baud));
        cfsetospeed(&t, Speed(baud));
        tcsetattr(fd_, TCSANOW, &t);
}

void TComPort::Open()
{
        Close();
        AnsiString path = DevicePath(Port);
        fd_ = open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (fd_ < 0) throw EComPort(AnsiString("Could not open ") + path + ": " + strerror(errno));
        ApplySettings();
        Connected = true;
        reported_ = 0;
        sending_ = false;
        lastLines_ = -1;
        lastFrame_ = -1;
        timer_->Enabled = true;
}

void TComPort::Close()
{
        timer_->Enabled = false;
        if (fd_ >= 0) close(fd_);
        fd_ = -1;
        Connected = false;
}

int TComPort::Read(void* buffer, int count)
{
        if (fd_ < 0 || count <= 0) return 0;
        ssize_t n = read(fd_, buffer, count);
        if (n <= 0) return 0;
        reported_ = std::max(0, reported_ - (int)n);
        return (int)n;
}

int TComPort::Write(const void* buffer, int count)
{
        if (fd_ < 0 || count <= 0) return 0;
        ssize_t n = write(fd_, buffer, count);
        if (n <= 0) return 0;
        sending_ = true;
        return (int)n;
}

void TComPort::ClearBuffer(bool input, bool output)
{
        if (fd_ < 0) return;
        tcflush(fd_, input && output ? TCIOFLUSH : input ? TCIFLUSH : TCOFLUSH);
        if (input) reported_ = 0;
}

// Every 10 ms while open, in place of the component's event thread:
// applies a changed custom rate, reports CTS/DSR changes, line errors and
// breaks (from the driver's counters), newly arrived bytes (OnRxChar with
// how many) and drained output (OnTxEmpty).
void TComPort::Poll(TObject*)
{
        if (fd_ < 0) return;
        // Baud rate changes made while open (CustomBaudRate set by the
        // emulated Interface 1).
        if (BaudRate == brCustom && CustomBaudRate != lastBaud_)
        {
                lastBaud_ = CustomBaudRate;
                ApplySettings();
        }
        // Modem lines (CTS, DSR)
        int lines = 0;
        if (ioctl(fd_, TIOCMGET, &lines) == 0)
        {
                int changed = lastLines_ < 0 ? (TIOCM_CTS | TIOCM_DSR) : (lines ^ lastLines_);
                lastLines_ = lines;
                if ((changed & TIOCM_CTS) && OnCTSChange) OnCTSChange(this, (lines & TIOCM_CTS) != 0);
                if ((changed & TIOCM_DSR) && OnDSRChange) OnDSRChange(this, (lines & TIOCM_DSR) != 0);
        }
        // Line errors and breaks (the driver's counters)
#ifdef TIOCGICOUNT
        struct serial_icounter_struct counts;
        if (ioctl(fd_, TIOCGICOUNT, &counts) == 0)
        {
                if (lastFrame_ >= 0)
                {
                        TComErrors errors;
                        if (counts.frame != lastFrame_) errors << ceFrame;
                        if (counts.overrun != lastOverrun_) errors << ceOverrun;
                        if (counts.parity != lastParity_) errors << ceRxParity;
                        if (!errors.Empty() && OnError) OnError(this, errors);
                        if (counts.brk != lastBreaks_ && OnBreak) OnBreak(this);
                }
                lastFrame_ = counts.frame;
                lastOverrun_ = counts.overrun;
                lastParity_ = counts.parity;
                lastBreaks_ = counts.brk;
        }
#endif
        int waiting = 0;
        if (ioctl(fd_, FIONREAD, &waiting) == 0 && waiting > reported_)
        {
                int arrived = waiting - reported_;
                reported_ = waiting;
                if (OnRxChar) OnRxChar(this, arrived);
        }
        int queued = 0;
        if (sending_ && ioctl(fd_, TIOCOUTQ, &queued) == 0 && queued == 0)
        {
                sending_ = false;
                if (OnTxEmpty) OnTxEmpty(this);
        }
}

// Serial ports that exist: USB adapters and modems always; built-in
// 16550-style ports (ttyS*) only when the kernel found a UART there.
// macOS: the call-out devices (cu.*, which do not wait for a carrier),
// without the system's Bluetooth and debug ones.
void EO_EnumerateSerialPorts(TStrings* list)
{
        std::vector<std::string> devices;
#ifdef __APPLE__
        if (DIR* d = opendir("/dev"))
        {
                while (dirent* e = readdir(d))
                {
                        std::string name = e->d_name;
                        if (name.compare(0, 3, "cu.") != 0) continue;
                        if (name == "cu.Bluetooth-Incoming-Port" || name == "cu.debug-console") continue;
                        devices.push_back(name);
                }
                closedir(d);
        }
#else
        if (DIR* d = opendir("/sys/class/tty"))
        {
                while (dirent* e = readdir(d))
                {
                        std::string name = e->d_name;
                        bool usb = name.compare(0, 6, "ttyUSB") == 0 || name.compare(0, 6, "ttyACM") == 0;
                        bool uart = name.compare(0, 4, "ttyS") == 0;
                        if (!usb && !uart) continue;
                        if (uart)
                        {
                                FILE* f = fopen(("/sys/class/tty/" + name + "/type").c_str(), "r");
                                int type = 0;
                                if (f) { if (fscanf(f, "%d", &type) != 1) type = 0; fclose(f); }
                                if (type == 0) continue;        // PORT_UNKNOWN: no UART
                        }
                        devices.push_back(name);
                }
                closedir(d);
        }
#endif
        std::sort(devices.begin(), devices.end());
        int n = 1;
        for (const std::string& dev : devices)
        {
                char label[300];
                snprintf(label, sizeof(label), "COM%d (/dev/%s)", n++, dev.c_str());
                list->Add(label);
        }
}

/* ========================================================= TClientSocket */

TClientSocket::TClientSocket(TComponent* owner)
        : TComponent(owner), Port(0), Active(false), Socket(&socket_), socket_(this)
{
}

TClientSocket::~TClientSocket()
{
        Close();
}

void TClientSocket::Open()
{
        Close();
        struct addrinfo hints, *res = NULL;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        char port[16];
        snprintf(port, sizeof(port), "%d", Port);
        if (getaddrinfo(Host.c_str(), port, &hints, &res) != 0 || !res)
        {
                socket_.Fail(eeLookup, EHOSTUNREACH);
                return;
        }
        int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
        if (fd >= 0) fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
#ifdef SO_NOSIGPIPE
        if (fd >= 0) { int one = 1; setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one); }
#endif
        if (fd < 0)
        {
                freeaddrinfo(res);
                socket_.Fail(eeConnect, errno);
                return;
        }
        int r = connect(fd, res->ai_addr, res->ai_addrlen);
        freeaddrinfo(res);
        if (r != 0 && errno != EINPROGRESS)
        {
                int error = errno;
                close(fd);
                socket_.Fail(eeConnect, error);
                return;
        }
        socket_.fd_ = fd;
        socket_.connecting_ = (r != 0);
        Active = true;
}

void TClientSocket::Close()
{
        if (socket_.fd_ >= 0) close(socket_.fd_);
        socket_.fd_ = -1;
        socket_.connecting_ = false;
        Active = false;
}

void TCustomWinSocket::Fail(TErrorEvent event, int error)
{
        if (fd_ >= 0) close(fd_);
        fd_ = -1;
        connecting_ = false;
        owner_->Active = false;
        int code = error;
        if (owner_->OnError) owner_->OnError(owner_, this, event, code);
}

bool TCustomWinSocket::Ready()
{
        if (fd_ < 0) return false;
        if (!connecting_) return true;
        struct pollfd p = { fd_, POLLOUT, 0 };
        if (poll(&p, 1, 0) <= 0) return false;          // still connecting
        int error = 0;
        socklen_t len = sizeof(error);
        getsockopt(fd_, SOL_SOCKET, SO_ERROR, &error, &len);
        if (error)
        {
                Fail(eeConnect, error);
                return false;
        }
        connecting_ = false;
        return true;
}

int TCustomWinSocket::ReceiveLength()
{
        if (!Ready()) return 0;
        int waiting = 0;
        if (ioctl(fd_, FIONREAD, &waiting) != 0) return 0;
        return waiting;
}

int TCustomWinSocket::ReceiveBuf(void* buffer, int count)
{
        if (!Ready() || count <= 0) return 0;
        ssize_t n = recv(fd_, buffer, count, 0);
        return n > 0 ? (int)n : 0;
}

int TCustomWinSocket::SendBuf(const void* buffer, int count)
{
        if (!Ready() || count <= 0) return 0;
        ssize_t n = send(fd_, buffer, count, EO_MSG_NOSIGNAL);
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
        {
                Fail(eeSend, errno);
                return 0;
        }
        return n > 0 ? (int)n : 0;
}

#else   /* _WIN32 */

/* Windows, for now: no serial ports are listed and a connection cannot be
 * opened (Open throws, TClientSocket reports eeConnect).  The real ones
 * (the Win32 serial API, Winsock) are still to do: PORTING.md, "Windows
 * port (plan)". */
#include <errno.h>

TComPort::TComPort(TComponent* owner)
        : TComponent(owner), BaudRate(br9600), CustomBaudRate(9600), DataBits(dbEight),
          StopBits(sbOneStopBit), Parity(&parity_), Connected(false),
          fd_(-1), reported_(0), sending_(false), timer_(NULL)
{
}

TComPort::~TComPort() {}

AnsiString TComPort::DevicePath(const AnsiString& port)
{
        std::string s = port.str();
        size_t open = s.find('('), close = s.rfind(')');
        if (open != std::string::npos && close != std::string::npos && close > open)
                return AnsiString(s.substr(open + 1, close - open - 1).c_str());
        return port;
}


void TComPort::ModemLine(int, bool) {}
void TComPort::SetDTR(bool) {}
void TComPort::SetRTS(bool) {}
void TComPort::SetBreak(bool) {}
void TComPort::ApplySettings() {}
void TComPort::Poll(TObject*) {}

void TComPort::Open()
{
        throw EComPort(AnsiString("Serial ports are not available on Windows yet: ") + Port);
}

void TComPort::Close() { Connected = false; }
int TComPort::Read(void*, int) { return 0; }
int TComPort::Write(const void*, int) { return 0; }
void TComPort::ClearBuffer(bool, bool) {}

void EO_EnumerateSerialPorts(TStrings*) {}

TClientSocket::TClientSocket(TComponent* owner)
        : TComponent(owner), Port(0), Active(false), Socket(&socket_), socket_(this)
{
}

TClientSocket::~TClientSocket() {}

void TClientSocket::Open()
{
        socket_.Fail(eeConnect, ECONNREFUSED);
}

void TClientSocket::Close() { Active = false; }

void TCustomWinSocket::Fail(TErrorEvent event, int error)
{
        fd_ = -1;
        connecting_ = false;
        owner_->Active = false;
        int code = error;
        if (owner_->OnError) owner_->OnError(owner_, this, event, code);
}

bool TCustomWinSocket::Ready() { return false; }
int TCustomWinSocket::ReceiveLength() { return 0; }
int TCustomWinSocket::ReceiveBuf(void*, int) { return 0; }
int TCustomWinSocket::SendBuf(const void*, int) { return 0; }

#endif  /* _WIN32 */
