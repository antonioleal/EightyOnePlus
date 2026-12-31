/* EightyOne+ - implementation of the VCL/Win32 compatibility layer
 * declared in vcl4.h, io.h and windows.h: AnsiString, the SysUtils
 * functions, message boxes (through the IHost), TIniFile and a few
 * Borland C / Win32 functions.  Behaviour is documented at the declarations.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "vcl4.h"
#include "io.h"
#include "../host/host.h"

#include <ctype.h>
#include <strings.h>
#include <errno.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fstream>
#include <algorithm>
#include <chrono>
#include <thread>

/* ---------------------------------------------------------------- AnsiString */

AnsiString::AnsiString(double v)
{
        char buf[64];
        snprintf(buf, sizeof(buf), "%g", v);
        s_ = buf;
}

AnsiString AnsiString::SubString(int index, int count) const
{
        if (index < 1) index = 1;
        if (count <= 0 || index > (int)s_.size()) return AnsiString();
        return AnsiString(s_.substr(index - 1, count));
}

int AnsiString::Pos(const AnsiString& sub) const
{
        std::string::size_type p = s_.find(sub.s_);
        return p == std::string::npos ? 0 : (int)p + 1;
}

int AnsiString::LastDelimiter(const AnsiString& delimiters) const
{
        std::string::size_type p = s_.find_last_of(delimiters.s_);
        return p == std::string::npos ? 0 : (int)p + 1;
}

bool AnsiString::IsDelimiter(const AnsiString& delimiters, int index) const
{
        if (index < 1 || index > (int)s_.size()) return false;
        return delimiters.s_.find(s_[index - 1]) != std::string::npos;
}

AnsiString& AnsiString::Delete(int index, int count)
{
        if (index >= 1 && index <= (int)s_.size() && count > 0)
                s_.erase(index - 1, count);
        return *this;
}

AnsiString& AnsiString::Insert(const AnsiString& str, int index)
{
        if (index < 1) index = 1;
        if (index > (int)s_.size() + 1) index = (int)s_.size() + 1;
        s_.insert(index - 1, str.s_);
        return *this;
}

AnsiString AnsiString::TrimLeft() const
{
        std::string::size_type b = 0;
        while (b < s_.size() && (unsigned char)s_[b] <= ' ') b++;
        return AnsiString(s_.substr(b));
}

AnsiString AnsiString::TrimRight() const
{
        std::string::size_type e = s_.size();
        while (e > 0 && (unsigned char)s_[e - 1] <= ' ') e--;
        return AnsiString(s_.substr(0, e));
}

AnsiString AnsiString::Trim() const
{
        return TrimLeft().TrimRight();
}

AnsiString AnsiString::UpperCase() const
{
        std::string r = s_;
        for (char& c : r) c = (char)toupper((unsigned char)c);
        return AnsiString(r);
}

AnsiString AnsiString::LowerCase() const
{
        std::string r = s_;
        for (char& c : r) c = (char)tolower((unsigned char)c);
        return AnsiString(r);
}

AnsiString AnsiString::IntToHex(int value, int digits)
{
        return ::IntToHex(value, digits);
}

int AnsiString::ToInt() const
{
        return StrToInt(*this);
}

int AnsiString::ToIntDef(int def) const
{
        return StrToIntDef(*this, def);
}

// vsnprintf into a std::string of the exact length.
static std::string vformat(const char* fmt, va_list ap)
{
        va_list ap2;
        va_copy(ap2, ap);
        int n = vsnprintf(NULL, 0, fmt, ap2);
        va_end(ap2);
        if (n < 0) return std::string();
        std::string r(n + 1, '\0');
        vsnprintf(&r[0], n + 1, fmt, ap);
        r.resize(n);
        return r;
}

AnsiString& AnsiString::sprintf(const char* fmt, ...)
{
        va_list ap;
        va_start(ap, fmt);
        s_ = vformat(fmt, ap);
        va_end(ap);
        return *this;
}

AnsiString& AnsiString::cat_sprintf(const char* fmt, ...)
{
        va_list ap;
        va_start(ap, fmt);
        s_ += vformat(fmt, ap);
        va_end(ap);
        return *this;
}

/* ------------------------------------------------------------------ SysUtils */

AnsiString IntToStr(int value) { return AnsiString(value); }

int CompareText(const AnsiString& a, const AnsiString& b)
{
        return strcasecmp(a.c_str(), b.c_str());
}

// Delphi Format: "%" [index ":"] ["-"] [width] ["." precision] type, where
// index selects the argument (the following ones continue from it), width
// and precision may be "*" (taken from the arguments), and type is one of
// d u x e f g n m p s.  'next' is the argument the next specifier uses.
AnsiString Format(const AnsiString& format, const std::vector<TVarRec>& args)
{
        const std::string& f = format.str();
        std::string out;
        size_t next = 0;
        for (size_t i = 0; i < f.size(); i++)
        {
                if (f[i] != '%') { out += f[i]; continue; }
                if (i + 1 < f.size() && f[i + 1] == '%') { out += '%'; i++; continue; }
                size_t j = i + 1;
                auto number = [&f, &j, &args, &next](int& value) {
                        if (j < f.size() && f[j] == '*')
                        {
                                value = next < args.size() ? (int)args[next++].i : 0;
                                j++;
                                return true;
                        }
                        bool any = false;
                        value = 0;
                        while (j < f.size() && isdigit((unsigned char)f[j])) { value = value * 10 + (f[j++] - '0'); any = true; }
                        return any;
                };
                int width = 0, precision = -1, index = 0;
                bool left = false;
                size_t start = j;
                if (number(index) && j < f.size() && f[j] == ':') { next = index; j++; }
                else j = start;
                if (j < f.size() && f[j] == '-') { left = true; j++; }
                number(width);
                if (j < f.size() && f[j] == '.') { j++; number(precision); }
                if (j >= f.size()) break;
                char type = (char)tolower((unsigned char)f[j]);
                i = j;
                const TVarRec empty(0);
                const TVarRec& a = next < args.size() ? args[next] : empty;
                next++;
                char spec[32], buf[512];
                std::string flags = left ? "-" : "";
                switch (type)
                {
                case 'd': case 'u':
                        snprintf(spec, sizeof(spec), "%%%s*.*lld", flags.c_str());
                        snprintf(buf, sizeof(buf), spec, width, precision < 0 ? 1 : precision,
                                 a.kind == TVarRec::Float ? (long long)a.f : a.i);
                        break;
                case 'x':
                        snprintf(spec, sizeof(spec), "%%%s*.*llX", flags.c_str());
                        snprintf(buf, sizeof(buf), spec, width, precision < 0 ? 1 : precision, a.i);
                        break;
                case 'e': case 'f': case 'g': case 'n': case 'm':
                {
                        char t = type == 'n' || type == 'm' ? 'f' : type;
                        snprintf(spec, sizeof(spec), "%%%s*.*%c", flags.c_str(), t);
                        snprintf(buf, sizeof(buf), spec, width, precision < 0 ? (type == 'g' ? 15 : 2) : precision,
                                 a.kind == TVarRec::Float ? a.f : (double)a.i);
                        break;
                }
                case 'p':
                        snprintf(buf, sizeof(buf), "%08llX", a.i);
                        break;
                default:        // 's'
                {
                        std::string text = a.kind == TVarRec::String ? a.s : std::to_string(a.i);
                        if (precision >= 0 && (int)text.size() > precision) text.resize(precision);
                        snprintf(spec, sizeof(spec), "%%%s*s", flags.c_str());
                        snprintf(buf, sizeof(buf), spec, width, text.c_str());
                        break;
                }
                }
                out += buf;
        }
        return AnsiString(out.c_str());
}

AnsiString IntToHex(int value, int digits)
{
        char buf[32];
        snprintf(buf, sizeof(buf), "%0*X", digits, (unsigned)value);
        return AnsiString(buf);
}

int StrToIntDef(const AnsiString& s, int def)
{
        std::string t = s.Trim().str();
        if (t.empty()) return def;
        int base = 10;
        const char* p = t.c_str();
        if (*p == '$') { base = 16; p++; }
        else if (t.size() > 2 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; }
        char* end;
        errno = 0;
        long v = strtol(p, &end, base);
        if (end == p || *end != '\0' || errno) return def;
        return (int)v;
}

int StrToInt(const AnsiString& s)
{
        // The VCL throws EConvertError; the core never relies on that, so a
        // zero result is the least surprising substitute.
        return StrToIntDef(s, 0);
}

AnsiString UpperCase(const AnsiString& s) { return s.UpperCase(); }
AnsiString LowerCase(const AnsiString& s) { return s.LowerCase(); }
AnsiString Trim(const AnsiString& s) { return s.Trim(); }
AnsiString TrimLeft(const AnsiString& s) { return s.TrimLeft(); }
AnsiString TrimRight(const AnsiString& s) { return s.TrimRight(); }

bool FileExists(const AnsiString& path)
{
        struct stat st;
        return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool DirectoryExists(const AnsiString& path)
{
        struct stat st;
        return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool ForceDirectories(const AnsiString& path)
{
        std::string p = path.str();
        if (p.empty()) return false;
        // Windows: "C:/..." (or '\\'), and no folder to make for the drive.
        std::string::size_type first = 1;
        if (p.size() >= 2 && p[1] == ':') first = 3;
        for (std::string::size_type i = first; i <= p.size(); i++)
        {
                if (i == p.size() || p[i] == '/' || p[i] == '\\')
                {
                        std::string part = p.substr(0, i);
                        struct stat st;
                        if (::mkdir(part.c_str(), 0755) != 0 && errno != EEXIST &&
                            !(stat(part.c_str(), &st) == 0 && S_ISDIR(st.st_mode)))
                                return false;
                }
        }
        return true;
}

/* The core builds paths with both '\\' and '/'; accept either. */
static const char* PathDelims = "/\\";

AnsiString ExtractFilePath(const AnsiString& path)
{
        int p = path.LastDelimiter(PathDelims);
        return path.SubString(1, p);
}

AnsiString ExtractFileDir(const AnsiString& path)
{
        int p = path.LastDelimiter(PathDelims);
        if (p > 1) p--;
        return path.SubString(1, p);
}

AnsiString ExtractFileName(const AnsiString& path)
{
        int p = path.LastDelimiter(PathDelims);
        return path.SubString(p + 1, path.Length());
}

AnsiString ExtractFileExt(const AnsiString& path)
{
        int p = path.LastDelimiter(AnsiString(".") + PathDelims);
        if (p > 0 && path[p] == '.') return path.SubString(p, path.Length());
        return AnsiString();
}

AnsiString ChangeFileExt(const AnsiString& path, const AnsiString& ext)
{
        int p = path.LastDelimiter(AnsiString(".") + PathDelims);
        if (p == 0 || path[p] != '.') p = path.Length() + 1;
        return path.SubString(1, p - 1) + ext;
}

AnsiString GetCurrentDir()
{
        char buf[4096];
        if (!getcwd(buf, sizeof(buf))) return AnsiString();
        return AnsiString(buf);
}

AnsiString StringReplace(const AnsiString& s, const AnsiString& oldPattern,
                         const AnsiString& newPattern, TReplaceFlags flags)
{
        if (oldPattern.IsEmpty()) return s;
        std::string src = s.str();
        std::string hay = flags.Contains(rfIgnoreCase) ? s.LowerCase().str() : src;
        std::string pat = flags.Contains(rfIgnoreCase) ? oldPattern.LowerCase().str() : oldPattern.str();
        std::string out;
        std::string::size_type pos = 0;
        for (;;)
        {
                std::string::size_type hit = hay.find(pat, pos);
                if (hit == std::string::npos) break;
                out += src.substr(pos, hit - pos);
                out += newPattern.str();
                pos = hit + pat.size();
                if (!flags.Contains(rfReplaceAll)) break;
        }
        out += src.substr(pos);
        return AnsiString(out);
}

/* ---------------------------------------------------------------- Messages */

void ShowMessage(const AnsiString& msg)
{
        GetHost()->ShowMessage("EightyOne", msg.c_str(), HostInfo);
}

// The icon bits choose the host's message kind; OK/Cancel and Yes/No
// (/Cancel) boxes are questions the host asks (IHost::AskQuestion).
int TApplication::MessageBox(const char* text, const char* caption, int flags)
{
        HostMessageKind kind = HostInfo;
        if ((flags & 0xF0) == MB_ICONERROR) kind = HostError;
        else if ((flags & 0xF0) == MB_ICONWARNING) kind = HostWarning;
        else if ((flags & 0xF0) == MB_ICONQUESTION) kind = HostQuestion;
        int buttons = flags & 0x0F;
        if (buttons == MB_OKCANCEL || buttons == MB_YESNO || buttons == MB_YESNOCANCEL)
                return GetHost()->AskQuestion(caption, text, (HostButtons)buttons, kind);
        GetHost()->ShowMessage(caption, text, kind);
        return IDOK;
}

// Win32 MessageBox: the same as Application->MessageBox (no owner window).
extern "C" int MessageBox(HWND, LPCSTR text, LPCSTR caption, UINT type)
{
        return Application->MessageBox(text, caption, (int)type);
}

static TApplication theApplication;
TApplication* Application = &theApplication;

/* ----------------------------------------------------------------- TIniFile */

// Helpers for case-insensitive section and key names.
// The INI file's helpers: lower case, spaces trimmed, equal ignoring case
// (Windows' INI files ignore the case of sections and keys).
static std::string lower(const std::string& s)
{
        std::string r = s;
        for (char& c : r) c = (char)tolower((unsigned char)c);
        return r;
}

static std::string trim(const std::string& s)
{
        return AnsiString(s).Trim().str();
}

static bool iequal(const std::string& a, const std::string& b)
{
        return lower(a) == lower(b);
}

// Parses "[section]" and "key=value" lines; blank lines and ';' comments
// are skipped, as are keys before the first section.
TIniFile::TIniFile(const AnsiString& fileName) : FileName(fileName), dirty_(false)
{
        std::ifstream in(fileName.c_str());
        std::string line;
        Section* cur = NULL;
        while (std::getline(in, line))
        {
                if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
                std::string t = trim(line);
                if (t.empty() || t[0] == ';') continue;
                if (t[0] == '[')
                {
                        std::string::size_type e = t.find(']');
                        cur = find(AnsiString(t.substr(1, e == std::string::npos ? std::string::npos : e - 1)), true);
                        continue;
                }
                std::string::size_type eq = t.find('=');
                if (!cur || eq == std::string::npos) continue;
                cur->values.push_back(std::make_pair(trim(t.substr(0, eq)), t.substr(eq + 1)));
        }
        dirty_ = false;
}

TIniFile::~TIniFile()
{
        UpdateFile();
}

TIniFile::Section* TIniFile::find(const AnsiString& section, bool create)
{
        for (Section& s : sections_)
                if (iequal(s.name, section.str())) return &s;
        if (!create) return NULL;
        sections_.push_back(Section());
        sections_.back().name = section.str();
        return &sections_.back();
}

AnsiString TIniFile::ReadString(const AnsiString& section, const AnsiString& ident, const AnsiString& def)
{
        Section* s = find(section, false);
        if (!s) return def;
        for (const auto& kv : s->values)
                if (iequal(kv.first, ident.str())) return AnsiString(kv.second);
        return def;
}

int TIniFile::ReadInteger(const AnsiString& section, const AnsiString& ident, int def)
{
        return StrToIntDef(ReadString(section, ident, ""), def);
}

bool TIniFile::ReadBool(const AnsiString& section, const AnsiString& ident, bool def)
{
        return ReadInteger(section, ident, def ? 1 : 0) != 0;
}

void TIniFile::WriteString(const AnsiString& section, const AnsiString& ident, const AnsiString& value)
{
        Section* s = find(section, true);
        for (auto& kv : s->values)
                if (iequal(kv.first, ident.str()))
                {
                        if (kv.second != value.str()) dirty_ = true;
                        kv.second = value.str();
                        return;
                }
        s->values.push_back(std::make_pair(ident.str(), value.str()));
        dirty_ = true;
}

void TIniFile::WriteInteger(const AnsiString& section, const AnsiString& ident, int value)
{
        WriteString(section, ident, AnsiString(value));
}

void TIniFile::WriteBool(const AnsiString& section, const AnsiString& ident, bool value)
{
        WriteString(section, ident, value ? "1" : "0");
}

bool TIniFile::SectionExists(const AnsiString& section)
{
        return find(section, false) != NULL;
}

bool TIniFile::ValueExists(const AnsiString& section, const AnsiString& ident)
{
        Section* s = find(section, false);
        if (!s) return false;
        for (const auto& kv : s->values)
                if (iequal(kv.first, ident.str())) return true;
        return false;
}

void TIniFile::EraseSection(const AnsiString& section)
{
        for (size_t i = 0; i < sections_.size(); i++)
                if (iequal(sections_[i].name, section.str()))
                {
                        sections_.erase(sections_.begin() + i);
                        dirty_ = true;
                        return;
                }
}

void TIniFile::UpdateFile()
{
        if (!dirty_) return;
        std::ofstream out(FileName.c_str());
        for (const Section& s : sections_)
        {
                out << '[' << s.name << "]\n";
                for (const auto& kv : s.values)
                        out << kv.first << '=' << kv.second << '\n';
                out << '\n';
        }
        dirty_ = false;
}

/* ------------------------------------------------------------------ Win32/C */

// Borland itoa: 'value' in 'base' (2..36, lower-case digits) into 'str';
// negative numbers only in base 10 (other bases show the bit pattern).
extern "C" char* itoa(int value, char* str, int base)
{
        if (base == 10) { snprintf(str, 12, "%d", value); return str; }
        char tmp[40];
        unsigned v = (unsigned)value;
        int i = 0;
        do { int d = v % base; tmp[i++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= base; } while (v);
        int j = 0;
        while (i) str[j++] = tmp[--i];
        str[j] = '\0';
        return str;
}

// Upper / lower-cases 's' in place; returns it.
extern "C" char* strupr(char* s)
{
        for (char* p = s; *p; p++) *p = (char)toupper((unsigned char)*p);
        return s;
}

extern "C" char* strlwr(char* s)
{
        for (char* p = s; *p; p++) *p = (char)tolower((unsigned char)*p);
        return s;
}

// Milliseconds since an arbitrary start (monotonic clock; wraps like Win32).
extern "C" uint32_t GetTickCount(void)
{
        using namespace std::chrono;
        return (uint32_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// Blocks the calling thread for 'ms' milliseconds.
extern "C" void Sleep(uint32_t ms)
{
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

#ifndef _WIN32
// Size of the open file 'fd' in bytes, -1 on error (Windows' C library has it).
extern "C" long filelength(int fd)
{
        struct stat st;
        if (fstat(fd, &st) != 0) return -1;
        return (long)st.st_size;
}
#endif
