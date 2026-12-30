/* EightyOne+ - crash reports.
 *
 * A crash writes <config>/crash.log: the signal and faulting address, a
 * backtrace (function names thanks to -rdynamic; turn addresses into source
 * lines with "addr2line -f -C -e build/eightyoneplus ADDRESS", run in build/)
 * and /proc/self/maps for addresses in shared libraries (macOS: the
 * program's load address, for "atos -o EightyOnePlus.app/Contents/MacOS/EightyOnePlus
 * -l LOADADDRESS ADDRESS").  The handler only
 * uses async-signal-safe calls (backtrace() is primed at installation so it
 * does not load libgcc inside the handler), runs on its own stack so a
 * stack overflow is reported too, and then re-raises the signal so the
 * program still dies (and dumps core) as it would have.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "crashhandler.h"

#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace {

char logPath[4096];             // <config>/crash.log, set up front (no allocation in the handler)
char altStack[64 * 1024];       // the handler's own stack (a stack overflow can still be reported)
#ifdef __APPLE__
char loadAddress[32];           // the program's load address in hex, set up front
#endif

// Writes 's' to 'fd' with write(2), which is safe in a signal handler.
void put(int fd, const char* s)
{
        if (fd >= 0 && s) { ssize_t r = write(fd, s, strlen(s)); (void)r; }
}

// Writes an unsigned number in the given base (printf is not safe in a
// signal handler).
void putNumber(int fd, unsigned long v, int base)
{
        char buf[32];
        int i = sizeof(buf) - 1;
        buf[i] = '\0';
        do
        {
                buf[--i] = "0123456789abcdef"[v % base];
                v /= base;
        } while (v && i > 0);
        if (base == 16) put(fd, "0x");
        put(fd, buf + i);
}

// "SIGSEGV (invalid memory access)" and so on.
const char* SignalName(int sig)
{
        switch (sig)
        {
        case SIGSEGV: return "SIGSEGV (invalid memory access)";
        case SIGBUS:  return "SIGBUS (bus error)";
        case SIGFPE:  return "SIGFPE (arithmetic error, e.g. division by zero)";
        case SIGILL:  return "SIGILL (illegal instruction)";
        case SIGABRT: return "SIGABRT (abort)";
        default:      return "signal";
        }
}

// The report's head to 'fd': the signal, the time, the faulting address
// and a backtrace (innermost first).
void Report(int fd, int sig, siginfo_t* info)
{
        put(fd, "EightyOne crashed: ");
        put(fd, SignalName(sig));
        put(fd, "\nTime (Unix seconds): ");
        putNumber(fd, (unsigned long)time(NULL), 10);
        if (info->si_code <= 0)                 // kill(), raise(), abort()
        {
                put(fd, "\nSent by process ");
                putNumber(fd, (unsigned long)info->si_pid, 10);
        }
        else
        {
                put(fd, "\nFaulting address: ");
                putNumber(fd, (unsigned long)info->si_addr, 16);
        }
        put(fd, "\n\nBacktrace (innermost first):\n");
        void* frames[64];
        int n = backtrace(frames, 64);
        if (fd >= 0) backtrace_symbols_fd(frames, n, fd);
}

// The executable mappings of /proc/self/maps (where the code is); on
// macOS, where the program was loaded.
void CopyCodeMappings(int to)
{
#ifdef __APPLE__
        put(to, "Program loaded at 0x");
        put(to, loadAddress);
        put(to, "\n");
        return;
#endif
        int from = open("/proc/self/maps", O_RDONLY);
        if (from < 0 || to < 0) return;
        char buf[4096], line[1024];
        size_t len = 0;
        ssize_t n;
        while ((n = read(from, buf, sizeof(buf))) > 0)
                for (ssize_t i = 0; i < n; i++)
                {
                        if (len < sizeof(line) - 1) line[len++] = buf[i];
                        if (buf[i] != '\n') continue;
                        line[len] = '\0';
                        if (strstr(line, " r-xp ")) put(to, line);
                        len = 0;
                }
        close(from);
}

// The signal handler: the report to crash.log, a note to stderr, then
// the default action (the program dies, with a core dump if enabled).
void OnCrash(int sig, siginfo_t* info, void*)
{
        int fd = open(logPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        Report(fd, sig, info);
        if (fd >= 0)
        {
                put(fd, "\nCode mappings:\n");
                CopyCodeMappings(fd);
                close(fd);
        }

        put(STDERR_FILENO, "\nEightyOne crashed (");
        put(STDERR_FILENO, SignalName(sig));
        put(STDERR_FILENO, ").\nA crash report was written to ");
        put(STDERR_FILENO, logPath);
        put(STDERR_FILENO, "\n");

        // Die as the signal would have made us (core dump included).
        signal(sig, SIG_DFL);
        raise(sig);
}

} // namespace

void InstallCrashHandler(const std::string& configDir)
{
        std::string path = configDir + "/crash.log";
        strncpy(logPath, path.c_str(), sizeof(logPath) - 1);
#ifdef __APPLE__
        snprintf(loadAddress, sizeof(loadAddress), "%lx",
                 (unsigned long)(uintptr_t)_dyld_get_image_header(0));
#endif

        // Load the unwinder now, not inside the handler.
        void* frame[1];
        backtrace(frame, 1);

        stack_t ss;
        memset(&ss, 0, sizeof(ss));
        ss.ss_sp = altStack;
        ss.ss_size = sizeof(altStack);
        sigaltstack(&ss, NULL);

        struct sigaction sa;
        memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = OnCrash;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
        sigemptyset(&sa.sa_mask);
        for (int sig : { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT })
                sigaction(sig, &sa, NULL);
}
