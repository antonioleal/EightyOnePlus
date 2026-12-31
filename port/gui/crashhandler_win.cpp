/* EightyOne+ - crash reports (Windows; Linux and macOS: crashhandler.cpp).
 *
 * A crash writes <config>/crash.log: the exception and its address, and a
 * backtrace (innermost first), each address as "module+offset" (turn those
 * of EightyOnePlus.exe into source lines with the program's .pdb, e.g. in
 * Visual Studio or WinDbg: "ln EightyOne+0x1234"); and <config>/crash.dmp,
 * a minidump to open in Visual Studio or WinDbg.  Aborts (abort(), a
 * failed assertion) are reported too, and room is kept on the stack so a
 * stack overflow can be.  Then the program dies as it would have.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "crashhandler.h"

#include <wx/msw/wrapwin.h>
#include <dbghelp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <string>

namespace {

wchar_t logPath[MAX_PATH], dumpPath[MAX_PATH];  // set up front (no allocation in the handler)

// Writes 's' to 'file'.
void put(HANDLE file, const char* s)
{
        DWORD written;
        if (file != INVALID_HANDLE_VALUE && s) WriteFile(file, s, (DWORD)strlen(s), &written, NULL);
}

// "EightyOnePlus.exe+0x1234" for a code address ("0x..." outside any module).
void putAddress(HANDLE file, DWORD64 address)
{
        char line[MAX_PATH + 64];
        HMODULE module = NULL;
        char name[MAX_PATH] = "";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCSTR)(uintptr_t)address, &module) && module &&
            GetModuleFileNameA(module, name, sizeof(name)))
        {
                const char* base = strrchr(name, '\\');
                snprintf(line, sizeof(line), "  %s+0x%llx\r\n", base ? base + 1 : name,
                         (unsigned long long)(address - (DWORD64)(uintptr_t)module));
        }
        else snprintf(line, sizeof(line), "  0x%llx\r\n", (unsigned long long)address);
        put(file, line);
}

// A readable name for a structured exception's code.
const char* ExceptionName(DWORD code)
{
        switch (code)
        {
        case EXCEPTION_ACCESS_VIOLATION:      return "access violation (invalid memory access)";
        case EXCEPTION_STACK_OVERFLOW:        return "stack overflow";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:    return "integer division by zero";
        case EXCEPTION_ILLEGAL_INSTRUCTION:   return "illegal instruction";
        case EXCEPTION_DATATYPE_MISALIGNMENT: return "misaligned data";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "array bounds exceeded";
        case EXCEPTION_IN_PAGE_ERROR:         return "in-page error";
        case EXCEPTION_PRIV_INSTRUCTION:      return "privileged instruction";
        case 0xC0000409:                      return "fast fail (the C library stopped the program)";
        default:                              return "exception";
        }
}

// The backtrace from 'context' (the faulting one), innermost first.
void Backtrace(HANDLE file, CONTEXT context)
{
        put(file, "\r\nBacktrace (innermost first):\r\n");
        for (int i = 0; i < 64; i++)
        {
#if defined(_M_X64)
                DWORD64 pc = context.Rip;
#elif defined(_M_ARM64)
                DWORD64 pc = context.Pc;
#endif
                if (!pc) break;
                putAddress(file, pc);
                DWORD64 imageBase;
                PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(pc, &imageBase, NULL);
                if (function)
                {
                        void* handlerData;
                        DWORD64 establisher;
                        RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, pc, function, &context,
                                         &handlerData, &establisher, NULL);
                }
                else                            // a leaf function: the return address is at hand
                {
#if defined(_M_X64)
                        context.Rip = *(DWORD64*)context.Rsp;
                        context.Rsp += 8;
#elif defined(_M_ARM64)
                        if (context.Lr == pc) break;
                        context.Pc = context.Lr;
#endif
                }
        }
}

// crash.dmp: a minidump (threads, stacks, modules) for a debugger.
void WriteDump(EXCEPTION_POINTERS* pointers)
{
        HANDLE dump = CreateFileW(dumpPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (dump == INVALID_HANDLE_VALUE) return;
        MINIDUMP_EXCEPTION_INFORMATION info;
        info.ThreadId = GetCurrentThreadId();
        info.ExceptionPointers = pointers;
        info.ClientPointers = FALSE;
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dump, MiniDumpNormal,
                          pointers ? &info : NULL, NULL, NULL);
        CloseHandle(dump);
}

// The report: what happened, where, the backtrace; the minidump; a note
// to stderr.
void Report(const char* what, DWORD64 address, const CONTEXT* context, EXCEPTION_POINTERS* pointers)
{
        HANDLE file = CreateFileW(logPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        char line[256];
        put(file, "EightyOne crashed: ");
        put(file, what);
        snprintf(line, sizeof(line), "\r\nTime (Unix seconds): %llu\r\n", (unsigned long long)time(NULL));
        put(file, line);
        if (address)
        {
                put(file, "At:\r\n");
                putAddress(file, address);
        }
        if (context) Backtrace(file, *context);
        put(file, "\r\nA minidump is in crash.dmp, beside this file.\r\n");
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        WriteDump(pointers);

        char note[MAX_PATH + 128];
        snprintf(note, sizeof(note), "\nEightyOne crashed (%s).\nA crash report was written to %ls\n", what, logPath);
        fputs(note, stderr);
}

// The unhandled exception filter: reports the first crash only.
LONG WINAPI OnException(EXCEPTION_POINTERS* pointers)
{
        static LONG reported;
        if (InterlockedExchange(&reported, 1)) return EXCEPTION_CONTINUE_SEARCH;
        const EXCEPTION_RECORD* record = pointers->ExceptionRecord;
        char what[128];
        snprintf(what, sizeof(what), "%s, code 0x%08lx", ExceptionName(record->ExceptionCode),
                 (unsigned long)record->ExceptionCode);
        Report(what, (DWORD64)(uintptr_t)record->ExceptionAddress, pointers->ContextRecord, pointers);
        return EXCEPTION_CONTINUE_SEARCH;       // the program dies, as it would have
}

// abort() (e.g. a failed assertion): reported, then the default action.
void OnAbort(int)
{
        CONTEXT context;
        RtlCaptureContext(&context);
        Report("abort", 0, &context, NULL);
        signal(SIGABRT, SIG_DFL);
}

} // namespace

void InstallCrashHandler(const std::string& configDir)
{
        std::wstring dir;
        int n = MultiByteToWideChar(CP_UTF8, 0, configDir.c_str(), -1, NULL, 0);
        if (n > 0)
        {
                dir.resize(n - 1);
                MultiByteToWideChar(CP_UTF8, 0, configDir.c_str(), -1, &dir[0], n);
        }
        _snwprintf(logPath, MAX_PATH - 1, L"%ls\\crash.log", dir.c_str());
        _snwprintf(dumpPath, MAX_PATH - 1, L"%ls\\crash.dmp", dir.c_str());

        ULONG guarantee = 64 * 1024;            // room for the report after a stack overflow
        SetThreadStackGuarantee(&guarantee);
        SetUnhandledExceptionFilter(OnException);
        signal(SIGABRT, OnAbort);
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
}
