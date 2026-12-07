/* EightyOne+ - minimal stand-in for Borland's <vcl4.h>.
 *
 * Only the parts of the VCL that the emulation core uses are provided:
 * AnsiString, a handful of SysUtils helpers, TIniFile and the message box
 * calls (routed to the IHost).  GUI classes are deliberately absent so that
 * any form code accidentally pulled into the core fails to compile.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_COMPAT_VCL4_H
#define EO_COMPAT_VCL4_H

#include "windows.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#endif
#include <string>
#include <map>
#include <vector>
#include <iterator>   // C++Builder's headers bring it in (std::istream_iterator)
#include <math.h>
#include <float.h>
#include <time.h>

/* Borland calling convention and package keywords. */
#ifndef __fastcall
#define __fastcall
#endif
#ifndef __closure
#define __closure
#endif
#ifndef PACKAGE
#define PACKAGE
#endif

/* -------------------------------------------------------------------------
 * AnsiString - 1-based, value-semantics string, as in the VCL.
 * ---------------------------------------------------------------------- */
class AnsiString
{
public:
        AnsiString() {}
        AnsiString(const char* s) : s_(s ? s : "") {}  // NULL: empty
        AnsiString(const std::string& s) : s_(s) {}
        AnsiString(char c) : s_(1, c) {}
        // Numbers become their decimal text, as in the VCL.  Note: g++'s NULL
        // is an integer, so AnsiString(NULL) is "0" here, not empty.
        AnsiString(int v) : s_(std::to_string(v)) {}
        AnsiString(unsigned int v) : s_(std::to_string(v)) {}
        AnsiString(long v) : s_(std::to_string(v)) {}
        AnsiString(unsigned long v) : s_(std::to_string(v)) {}
        AnsiString(long long v) : s_(std::to_string(v)) {}
        AnsiString(unsigned long long v) : s_(std::to_string(v)) {}  // size_t on 64-bit Windows
        AnsiString(double v);                   // printf "%g"

        // The VCL returns a writable char*; upstream code relies on that.
        char* c_str() const { return const_cast<char*>(s_.c_str()); }
        const std::string& str() const { return s_; }  // port only: the std::string
        int Length() const { return (int)s_.size(); }  // in bytes
        bool IsEmpty() const { return s_.empty(); }

        // 1-based character access, as in the VCL.
        char& operator[](int i) { return s_[i - 1]; }
        char operator[](int i) const { return s_[i - 1]; }

        // 'count' characters from 1-based 'index' (fewer at the end; empty
        // when 'index' is past the end).
        AnsiString SubString(int index, int count) const;
        // 1-based position of the first 'sub', 0 if absent.
        int Pos(const AnsiString& sub) const;
        int AnsiPos(const AnsiString& sub) const { return Pos(sub); }
        // 1-based position of the last character found in 'delimiters', 0 if none.
        int LastDelimiter(const AnsiString& delimiters) const;
        // Whether the character at 1-based 'index' is one of 'delimiters'.
        bool IsDelimiter(const AnsiString& delimiters, int index) const;
        // Removes 'count' characters from 1-based 'index'; returns *this.
        AnsiString& Delete(int index, int count);
        // Inserts 'str' before 1-based 'index' (clamped to the ends); returns *this.
        AnsiString& Insert(const AnsiString& str, int index);
        // Truncates or extends (with NUL characters) to 'len' bytes.
        AnsiString& SetLength(int len) { s_.resize(len < 0 ? 0 : len); return *this; }
        // Case-insensitive comparison: <0, 0 or >0.
        int AnsiCompareIC(const AnsiString& o) const { return stricmp(s_.c_str(), o.s_.c_str()); }
        // Copies without leading and/or trailing spaces and control characters.
        AnsiString Trim() const;
        AnsiString TrimLeft() const;
        AnsiString TrimRight() const;
        // Copies in upper / lower case (ASCII letters).
        AnsiString UpperCase() const;
        AnsiString LowerCase() const;
        // The last character, NULL when empty.
        char* AnsiLastChar() const { return s_.empty() ? NULL : const_cast<char*>(s_.c_str()) + s_.size() - 1; }
        // The text as a number (see StrToInt / StrToIntDef).
        int ToInt() const;
        int ToIntDef(int def) const;
        // 'value' in upper-case hex, zero-padded to at least 'digits'.
        static AnsiString IntToHex(int value, int digits);
        // 'count' copies of 'c'.
        static AnsiString StringOfChar(char c, int count) { return AnsiString(std::string(count < 0 ? 0 : count, c)); }
        // printf into this string (replacing / appending); returns *this.
        AnsiString& sprintf(const char* fmt, ...);
        AnsiString& cat_sprintf(const char* fmt, ...);

        AnsiString& operator+=(const AnsiString& o) { s_ += o.s_; return *this; }
        AnsiString& operator+=(const char* o) { s_ += (o ? o : ""); return *this; }
        AnsiString& operator+=(char c) { s_ += c; return *this; }
        // As in the VCL, numbers are appended as text (AnsiString(int) ...).
        AnsiString& operator+=(int v) { s_ += std::to_string(v); return *this; }
        AnsiString& operator+=(unsigned v) { s_ += std::to_string(v); return *this; }
        AnsiString& operator+=(long v) { s_ += std::to_string(v); return *this; }
        AnsiString& operator+=(unsigned long v) { s_ += std::to_string(v); return *this; }
        AnsiString& operator+=(short v) { s_ += std::to_string(v); return *this; }
        AnsiString& operator+=(unsigned short v) { s_ += std::to_string(v); return *this; }

        friend AnsiString operator+(const AnsiString& a, const AnsiString& b) { return AnsiString(a.s_ + b.s_); }
        friend AnsiString operator+(const char* a, const AnsiString& b) { return AnsiString(std::string(a ? a : "") + b.s_); }
        friend AnsiString operator+(const AnsiString& a, const char* b) { return AnsiString(a.s_ + (b ? b : "")); }

        friend bool operator==(const AnsiString& a, const AnsiString& b) { return a.s_ == b.s_; }
        friend bool operator!=(const AnsiString& a, const AnsiString& b) { return a.s_ != b.s_; }
        friend bool operator<(const AnsiString& a, const AnsiString& b) { return a.s_ < b.s_; }
        friend bool operator>(const AnsiString& a, const AnsiString& b) { return a.s_ > b.s_; }
        friend bool operator==(const AnsiString& a, const char* b) { return a.s_ == (b ? b : ""); }
        friend bool operator!=(const AnsiString& a, const char* b) { return a.s_ != (b ? b : ""); }

private:
        std::string s_;         // the characters (0-based internally)
};

typedef AnsiString String;
typedef unsigned short Word;
typedef unsigned char Byte;
typedef char AnsiChar;

/* -------------------------------------------------------------------------
 * SysUtils subset.
 * ---------------------------------------------------------------------- */
AnsiString IntToStr(int value);                 // decimal text
AnsiString IntToHex(int value, int digits);     // upper-case hex, zero-padded to 'digits'

/* Format("$%0.4x", ARRAYOFCONST((addr))): Delphi's Format with an array of
 * values (integers, floating point, strings).  Types d u x e f g n m s p;
 * x prints upper-case hex digits, as in Delphi. */
// One Format argument: an integer, a floating-point number or a string
// (a char is a one-character string, a bool the integer 0 or 1).
class TVarRec
{
public:
        enum Kind { Integer, Float, String };
        TVarRec(int v) : kind(Integer), i((long long)v), f(0) {}
        TVarRec(unsigned v) : kind(Integer), i((long long)v), f(0) {}
        TVarRec(long v) : kind(Integer), i((long long)v), f(0) {}
        TVarRec(unsigned long v) : kind(Integer), i((long long)v), f(0) {}
        TVarRec(long long v) : kind(Integer), i(v), f(0) {}
        TVarRec(short v) : kind(Integer), i((long long)v), f(0) {}
        TVarRec(unsigned short v) : kind(Integer), i((long long)v), f(0) {}
        TVarRec(unsigned char v) : kind(Integer), i((long long)v), f(0) {}
        TVarRec(char v) : kind(String), i(0), f(0), s(1, v) {}
        TVarRec(bool v) : kind(Integer), i(v ? 1 : 0), f(0) {}
        TVarRec(double v) : kind(Float), i(0), f(v) {}
        TVarRec(const char* v) : kind(String), i(0), f(0), s(v ? v : "") {}
        TVarRec(const std::string& v) : kind(String), i(0), f(0), s(v) {}
        TVarRec(const AnsiString& v) : kind(String), i(0), f(0), s(v.str()) {}
        Kind kind;              // which of i, f, s holds the value
        long long i;
        double f;
        std::string s;
};
// ARRAYOFCONST((a, b, c)) -> the vector of TVarRec Format takes.
template <typename... Args> std::vector<TVarRec> EO_VarRecs(const Args&... args)
{
        return std::vector<TVarRec>{ TVarRec(args)... };
}
#define ARRAYOFCONST(values) EO_VarRecs values
// Decimal, "$hex" or "0xhex" text (spaces trimmed) as an int.  StrToIntDef
// returns 'def' for anything else; StrToInt returns 0 (the VCL throws).
int StrToInt(const AnsiString& s);
int StrToIntDef(const AnsiString& s, int def);
// Delphi Format: 'format' with %-specifiers filled from 'args' in order.
AnsiString Format(const AnsiString& format, const std::vector<TVarRec>& args);
int CompareText(const AnsiString& a, const AnsiString& b);   // case-insensitive, <0 =0 >0
// The AnsiString methods of the same names, as functions.
AnsiString UpperCase(const AnsiString& s);
AnsiString LowerCase(const AnsiString& s);
AnsiString Trim(const AnsiString& s);
AnsiString TrimLeft(const AnsiString& s);
AnsiString TrimRight(const AnsiString& s);
// Whether 'path' is an existing regular file / directory.
bool FileExists(const AnsiString& path);
bool DirectoryExists(const AnsiString& path);
// Creates 'path' and any missing parent directories; false on failure.
bool ForceDirectories(const AnsiString& path);
// Path parts; '/' and '\' both separate directories (upstream builds
// paths with '\').  "a/b/c.p": path "a/b/", dir "a/b", name "c.p", ext ".p".
AnsiString ExtractFilePath(const AnsiString& path);
AnsiString ExtractFileDir(const AnsiString& path);
AnsiString ExtractFileName(const AnsiString& path);
AnsiString ExtractFileExt(const AnsiString& path);
// 'path' with its extension replaced by (or extended with) 'ext' (".x").
AnsiString ChangeFileExt(const AnsiString& path, const AnsiString& ext);
AnsiString GetCurrentDir();                     // the working directory

/* StringReplace(s, old, new, TReplaceFlags() << rfReplaceAll): 's' with
 * the first (or every) 'old' replaced by 'new', optionally ignoring case. */
enum TReplaceFlag { rfReplaceAll = 1, rfIgnoreCase = 2 };
// The display a form is on (defined in vcl_model.h); declared here as
// upstream headers name Forms::TMonitor with only <vcl4.h> included.
class TMonitor;
namespace Forms { using ::TMonitor; }

// A set of TReplaceFlag values (Delphi set syntax: flags << rfReplaceAll).
class TReplaceFlags
{
public:
        TReplaceFlags() : bits(0) {}
        TReplaceFlags& operator<<(TReplaceFlag f) { bits |= f; return *this; }
        bool Contains(TReplaceFlag f) const { return (bits & f) != 0; }
private:
        int bits;
};
AnsiString StringReplace(const AnsiString& s, const AnsiString& oldPattern,
                         const AnsiString& newPattern, TReplaceFlags flags);

/* Borland's random(n): 0 <= result < n. */
inline int random(int num) { return num > 0 ? rand() % num : 0; }
inline void randomize() { srand((unsigned)time(NULL)); }

/* -------------------------------------------------------------------------
 * Message boxes, routed to the host.
 * ---------------------------------------------------------------------- */
void ShowMessage(const AnsiString& msg);         // an information box, "EightyOne"

// The VCL's Application object: only its message box.
class TApplication
{
public:
        // Shows 'text' in a box titled 'caption'; MB_ICON* choose the kind.
        // MB_OKCANCEL / MB_YESNO / MB_YESNOCANCEL ask a question (the host's
        // AskQuestion).  Out: the button chosen (IDOK, IDCANCEL, IDYES, IDNO).
        int MessageBox(const char* text, const char* caption, int flags = MB_OK);
        void ProcessMessages() {}       // nothing: the GUI runs its own loop
};
extern TApplication* Application;

/* -------------------------------------------------------------------------
 * TIniFile - Windows-style INI file, kept in memory, written on destruction.
 * ---------------------------------------------------------------------- */
class TIniFile
{
public:
        explicit TIniFile(const AnsiString& fileName);  // reads the file, if it exists
        ~TIniFile();                                    // writes it back if changed

        // A value of 'ident' in 'section', or 'def' when absent (integers as
        // for StrToIntDef; booleans are "0" / non-zero).
        AnsiString ReadString(const AnsiString& section, const AnsiString& ident, const AnsiString& def);
        int ReadInteger(const AnsiString& section, const AnsiString& ident, int def);
        bool ReadBool(const AnsiString& section, const AnsiString& ident, bool def);
        // Sets a value, creating the section and key as needed (booleans as 1/0).
        void WriteString(const AnsiString& section, const AnsiString& ident, const AnsiString& value);
        void WriteInteger(const AnsiString& section, const AnsiString& ident, int value);
        void WriteBool(const AnsiString& section, const AnsiString& ident, bool value);
        bool SectionExists(const AnsiString& section);
        bool ValueExists(const AnsiString& section, const AnsiString& ident);
        void EraseSection(const AnsiString& section);   // removes it and its keys
        void UpdateFile();                              // writes the file now (if changed)

        AnsiString FileName;

private:
        // Sections and keys keep file/insertion order, like Windows does;
        // lookups are case-insensitive.
        struct Section
        {
                std::string name;
                std::vector<std::pair<std::string, std::string> > values;
        };
        std::vector<Section> sections_;
        bool dirty_;                    // changed since read / last written
        // The section named 'section' (any case); NULL if absent and !create.
        Section* find(const AnsiString& section, bool create);
};

#endif
