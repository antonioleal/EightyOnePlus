/* EightyOne+ - the ComPort library's TComPort (a serial port
 * component for C++ Builder), as used by the Interface 1 form: a POSIX
 * serial device (termios) or a Windows COM port, polled for received bytes
 * by a timer.
 *
 * On Linux and macOS ports are listed as "COMn (/dev/ttyXXX)" so that
 * upstream's checks for a "COM" prefix work; Open() uses the device named
 * in the brackets.  On Windows they are the system's names ("COM3").
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_COMPAT_CPORT_HPP
#define EO_COMPAT_CPORT_HPP

#include "vcl_model.h"
#include <functional>
#include <stdint.h>

enum TDataBits { dbFive, dbSix, dbSeven, dbEight };
enum TStopBits { sbOneStopBit, sbOne5StopBits, sbTwoStopBits };
enum TParityBits { prNone, prOdd, prEven, prMark, prSpace };
enum TBaudRate { brCustom, br110, br300, br600, br1200, br2400, br4800, br9600, br14400,
                 br19200, br38400, br56000, br57600, br115200, br128000, br256000 };

// Line errors reported through OnError.
enum TComError { ceFrame, ceRxParity, ceOverrun, ceBreak, ceIO, ceMode, ceRxOver, ceTxFull };
class TComErrors
{
public:
        TComErrors() : bits_(0) {}
        TComErrors& operator<<(TComError e) { bits_ |= 1u << e; return *this; }
        bool Contains(TComError e) const { return (bits_ >> e) & 1; }
        bool Empty() const { return bits_ == 0; }
private:
        unsigned bits_;
};

// "9600" -> br9600 (brCustom for a rate the component has no name for).
TBaudRate StrToBaudRate(const AnsiString& s);

// Thrown by TComPort::Open when the device cannot be opened.
class EComPort
{
public:
        explicit EComPort(const AnsiString& message) : Message(message) {}
        AnsiString Message;
};

// Parity settings (TComPort::Parity).
class TComParity
{
public:
        TComParity() : Bits(prNone), Check(false), Replace(false) {}
        TParityBits Bits;       // none, odd, even, mark or space
        bool Check;             // report parity errors (OnError ceRxParity)
        bool Replace;           // replace bad characters: not supported
};

// A serial port (ComPort library TComPort) on a POSIX tty or a Windows
// COM port: set Port and
// the line settings, Open(), then Read/Write; a 10 ms timer polls the
// device and raises the events.
class TComPort : public TComponent
{
public:
        explicit TComPort(TComponent* owner = NULL);
        ~TComPort();

        AnsiString Port;                // "COM1 (/dev/ttyS0)", a device path or "COM3" (Windows)
        TBaudRate BaudRate;             // brCustom: CustomBaudRate is used
        int CustomBaudRate;             // bits per second
        TDataBits DataBits;
        TStopBits StopBits;
        TComParity* Parity;             // parity_
        bool Connected;                 // true while open

        std::function<void(TObject*, int)> OnRxChar;    // bytes arrived (how many)
        TNotifyEvent OnTxEmpty;                         // output drained
        TNotifyEvent OnBreak;                           // a break received
        std::function<void(TObject*, bool)> OnCTSChange, OnDSRChange;  // line now on/off
        std::function<void(TObject*, TComErrors)> OnError;     // line errors seen

        // Settings changed between these apply together (when open).
        void BeginUpdate() { updating_ = true; }
        void EndUpdate() { updating_ = false; ApplySettings(); }
        void SetDTR(bool on);           // the modem control outputs
        void SetRTS(bool on);
        void SetBreak(bool on);         // hold the line in break (space) while on

        void Open();                    // opens and configures the device; throws EComPort
        void Close();
        // Non-blocking: reads up to 'count' bytes; Out: bytes read (0: none).
        int Read(void* buffer, int count);
        // Queues 'count' bytes; Out: bytes accepted (0: none or not open).
        int Write(const void* buffer, int count);
        void ClearBuffer(bool input, bool output);      // discards queued bytes

        // The device path for a port name ("COM1 (/dev/ttyS0)" -> /dev/ttyS0;
        // others unchanged).
        static AnsiString DevicePath(const AnsiString& port);

private:
        void Poll(TObject*);            // timer: events for input, lines, errors, drained output
        void ApplySettings();           // the line settings to the open device
        void ModemLine(int bit, bool on);       // sets/clears a TIOCM_* output line
        intptr_t fd_;                   // the open device (a HANDLE on Windows), -1 when closed
        int reported_;                  // received bytes announced, not yet read
        bool sending_;                  // written bytes not yet drained (for OnTxEmpty)
        bool updating_ = false;
        int lastLines_ = -1;            // TIOCM_* bits last seen
        // The driver's error and break counters last seen (-1: not yet),
        // read on Linux only (TIOCGICOUNT): elsewhere no line errors or
        // breaks are reported.
        int lastFrame_ = -1;
#ifdef __linux__
        int lastOverrun_ = 0, lastParity_ = 0, lastBreaks_ = 0;
#endif
        int lastBaud_ = -1;             // CustomBaudRate last applied
#ifdef _WIN32
        bool dtr_ = true, rts_ = true;  // the output lines (the settings set them too)
#endif
        TComParity parity_;
        TTimer* timer_;                 // the 10 ms poll
};

// The serial ports present on this machine, as "COMn (/dev/...)" or, on
// Windows, "COM3" (used by upstream's EnumeratePorts in Utils.cpp).
// Parallel printers are not listed.
void EO_EnumerateSerialPorts(TStrings* list);

#endif
