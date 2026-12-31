/* EightyOne+ - wxWidgets application.
 *
 *   eightyoneplus [FILE...]     tapes, programs, listings or snapshots to load
 *   eightyoneplus --form-gallery DIR
 *                           a picture of every form in DIR, with an
 *                           index.html, then quit (gallery.h); its settings
 *                           are the defaults, in DIR/EightyOnePlus-gallery-settings
 *                           (removed afterwards)
 *
 * Data (ROMs/ ...): $EIGHTYONE_DATADIR, else the directory chosen at build
 * time (EO_DATADIR; in the macOS app, its Resources folder).  Settings:
 * $XDG_CONFIG_HOME/EightyOnePlus/EightyOne.ini (default ~/.config/EightyOnePlus;
 * on macOS ~/Library/Application Support/EightyOnePlus).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include <wx/app.h>
#include <wx/cmdline.h>
#include <wx/msgdlg.h>
#include <wx/filename.h>
#include <wx/image.h>
#include <wx/imagpng.h>
#include <wx/utils.h>

#include <stdio.h>
#include <stdlib.h>
#ifndef _WIN32
#include <unistd.h>
#endif
#include <string>

#include "mainframe.h"
#include "crashhandler.h"
#include "emulator.h"

// The program: command line "eightyoneplus [file ...]".
class EightyOneApp : public wxApp
{
public:
        bool OnInit() override;                 // checks the data, opens the main window
        void OnInitCmdLine(wxCmdLineParser& parser) override;  // adds the file arguments
        bool OnCmdLineParsed(wxCmdLineParser& parser) override; // keeps them (absolute)
        int OnExit() override;                  // restarts the program if asked
        int OnRun() override;                   // the gallery's failures: exit code 1
#ifdef __WXOSX__
        // Files opened from the Finder or dropped on the Dock icon.
        void MacOpenFiles(const wxArrayString& names) override;
#endif

private:
        wxArrayString files_;                   // files to open once started
        wxString gallery_;                      // --form-gallery DIR (absolute)
        std::string configDir_;                 // the settings folder in use
        bool galleryFailed_ = false;
        MainFrame* frame_ = nullptr;            // the main window, once started
};

wxIMPLEMENT_APP(EightyOneApp);

#ifdef __WXGTK__
// On a Wayland desktop, X11 first (XWayland), Wayland if there is none:
// Wayland lets no program know or set where its windows are, and upstream
// keeps the keyboard map's companions (the ZX80's functions, the Spectrum
// 128's keypad) beside it by moving them (Raspberry Pi OS: neither followed
// the other).  Set before GTK starts; a GDK_BACKEND of one's own is kept.
static const struct PreferX11
{
        PreferX11()
        {
                if (getenv("WAYLAND_DISPLAY") && !getenv("GDK_BACKEND"))
                        setenv("GDK_BACKEND", "x11,wayland", 0);
        }
} preferX11;
#endif

extern bool Restart;    // forms.cpp: Options > Configuration > Reset to Default Settings

// The event loop; with the form gallery, its exit status says whether
// every picture was made (1 if one failed).
int EightyOneApp::OnRun()
{
        int code = wxApp::OnRun();
        return galleryFailed_ && code == 0 ? 1 : code;
}

// Upstream starts itself again after resetting its settings.
int EightyOneApp::OnExit()
{
        int code = wxApp::OnExit();
        if (!gallery_.empty())          // the gallery's own settings (made by OnInit)
                wxFileName::Rmdir(wxString(configDir_), wxPATH_RMDIR_RECURSIVE);
        if (Restart)
        {
                std::string self = eo::ProgramPath();
                if (!self.empty())
                {
#ifdef _WIN32
                        // (No exec on Windows: a new copy, then this one ends.)
                        wxExecute("\"" + wxString::FromUTF8(self) + "\"", wxEXEC_ASYNC);
#else
                        char* args[] = { &self[0], NULL };
                        execv(self.c_str(), args);
#endif
                }
        }
        return code;
}

// Where ROMs/, Examples/ ... are: $EIGHTYONE_DATADIR, or the build's
// EO_DEFAULT_DATADIR (relative to the program's directory if relative).
// On Windows the program's own folder comes first when it holds ROMs/:
// the portable zip (packages/Windows/make-zip.ps1) is the build's program
// with the data beside it.
static std::string DataDir()
{
        const char* env = getenv("EIGHTYONE_DATADIR");
        if (env && *env) return env;
#ifdef _WIN32
        std::string own = eo::FromProgramDir("./");
        if (wxDirExists(wxString::FromUTF8(own + "ROMs"))) return own;
#endif
        return eo::FromProgramDir(EO_DEFAULT_DATADIR);
}

// The user's settings directory: $XDG_CONFIG_HOME/EightyOnePlus, or
// ~/.config/EightyOnePlus (macOS: ~/Library/Application Support/EightyOnePlus;
// Windows: %APPDATA%\EightyOnePlus, with '/' as everywhere in the port).
static std::string ConfigDir()
{
#ifdef _WIN32
        const char* appData = getenv("APPDATA");
        std::string dir = std::string(appData && *appData ? appData : ".") + "/EightyOnePlus";
        for (char& c : dir) if (c == '\\') c = '/';
        return dir;
#endif
        const char* xdg = getenv("XDG_CONFIG_HOME");
        const char* home = getenv("HOME");
        std::string base;
        if (xdg && *xdg) base = xdg;
#ifdef __APPLE__
        else base = std::string(home ? home : ".") + "/Library/Application Support";
#else
        else base = std::string(home ? home : ".") + "/.config";
#endif
        return base + "/EightyOnePlus";
}

// The command line: --form-gallery DIR, and files to open.
void EightyOneApp::OnInitCmdLine(wxCmdLineParser& parser)
{
        wxApp::OnInitCmdLine(parser);
        parser.AddOption("", "form-gallery", "save a picture of every form in DIR (see index.html there), then quit",
                         wxCMD_LINE_VAL_STRING);
        parser.AddParam("file to open (tape, program, BASIC listing, snapshot, disk image, microdrive cartridge, hard disk image or symbol file)",
                        wxCMD_LINE_VAL_STRING, wxCMD_LINE_PARAM_OPTIONAL | wxCMD_LINE_PARAM_MULTIPLE);
}

// Keeps the gallery folder and the files, as absolute paths.
bool EightyOneApp::OnCmdLineParsed(wxCmdLineParser& parser)
{
        wxString gallery;
        if (parser.Found("form-gallery", &gallery))
                gallery_ = wxFileName(gallery).GetAbsolutePath();
        for (size_t i = 0; i < parser.GetParamCount(); i++)
                files_.Add(wxFileName(parser.GetParam(i)).GetAbsolutePath());
        return wxApp::OnCmdLineParsed(parser);
}

// Start-up: the settings folder and the crash handler, the ROMs checked,
// the main window started and shown, then the files of the command line
// opened (or the form gallery run).
bool EightyOneApp::OnInit()
{
        if (!wxApp::OnInit()) return false;
        SetAppName("EightyOnePlus");
        wxImage::AddHandler(new wxPNGHandler);  // the port's pictures (port/resources)
        // The gallery: default settings, not the user's, in a folder of its
        // own (removed at the end, so it must not be there already).
        configDir_ = gallery_.empty() ? ConfigDir() : std::string((gallery_ + "/EightyOnePlus-gallery-settings").utf8_str());
        if (!gallery_.empty() && wxFileName::DirExists(wxString(configDir_)))
        {
                fprintf(stderr, "eightyoneplus: %s exists (left by a gallery that did not finish?): remove it first\n",
                        configDir_.c_str());
                gallery_.clear();
                return false;
        }
        wxFileName::Mkdir(wxString(configDir_), wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
        InstallCrashHandler(configDir_);        // <config>/crash.log

        std::string data = DataDir();
        if (!wxFileName::DirExists(wxString(data) + "/ROMs"))
        {
                wxMessageBox("The EightyOne ROM files were not found in\n" + wxString(data) +
                             "\n\nSet EIGHTYONE_DATADIR to the directory containing ROMs/.",
                             "EightyOne", wxOK | wxICON_ERROR);
                return false;
        }

        MainFrame* frame = new MainFrame(data, configDir_);
        if (!frame->Start())
        {
                frame->Destroy();
                return false;
        }
        // Centred on the screen, behind the splash screen (which centres
        // itself), rather than wherever the window manager puts it.
        frame->Centre(wxBOTH);
        frame->Show();
        frame_ = frame;

        for (const wxString& f : files_) frame->OpenFile(f);
        files_.clear();
        if (!gallery_.empty())
                frame->RunFormGallery(gallery_, [this](int failures) { galleryFailed_ = failures > 0; });
        return true;
}

#ifdef __WXOSX__
// Files opened from the Finder or dropped on the Dock icon.
void EightyOneApp::MacOpenFiles(const wxArrayString& names)
{
        if (!frame_)
        {
                // Before OnInit has finished: open them once started.
                for (const wxString& f : names) files_.Add(f);
                return;
        }
        for (const wxString& f : names) frame_->OpenFile(f);
}
#endif
