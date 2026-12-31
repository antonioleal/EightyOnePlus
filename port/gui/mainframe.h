/* EightyOne+ - main window.
 * GPL v2 or later. */
#ifndef EO_GUI_MAINFRAME_H
#define EO_GUI_MAINFRAME_H

#include <wx/frame.h>
#include <wx/timer.h>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "host.h"
#include "audio_sdl.h"
#include "gamepads.h"

class DisplayPanel;
class FormView;
class ModelMenuBar;

// The emulator's window: the display, upstream's menu bar, a status bar
// (machine, tape, speed), and the IHost the core reports to (frames,
// sound, messages, file dialogs, the forms' windows).
class MainFrame : public wxFrame, public IHost
{
public:
        // dataDir: ROMs, examples ... ; configDir: the user's settings.
        MainFrame(const std::string& dataDir, const std::string& configDir);
        ~MainFrame();

        // Starts the emulator; false if it could not be initialised.
        bool Start();

        // Load a tape, program, listing or snapshot, insert a disk image,
        // microdrive cartridge or hard disk image, or load a symbol file
        // (by extension; a .zip: the file in it).  False (after a message)
        // if it failed.
        bool OpenFile(const wxString& path);

        // "--form-gallery DIR": a picture of every form in DIR (gallery.h),
        // then the program quits; 'done' gets the number of failed pictures.
        void RunFormGallery(const wxString& dir, std::function<void(int failures)> done);

        // IHost (see host.h)
        void ShowMessage(const char* title, const char* text, HostMessageKind kind) override;
        HostAnswer AskQuestion(const char* title, const char* text, HostButtons buttons,
                               HostMessageKind kind) override;
        void FrameReady(const uint32_t* pixels, int width, int height, int stride) override;
        bool FileDialog(bool save, const char* title, const char* filter,
                        const char* initialDir, std::string& fileName) override;
        void ShowForm(TForm* form) override;
        void HideForm(TForm* form) override;
        int ShowModalForm(TForm* form) override;
        void SetClipboardText(const char* text) override;
        void UpdateForms() override;
        bool AudioOpen(int sampleRate, int channels, int fps) override;
        void AudioFrame(const int16_t* samples, int frames, int channels) override;
        void AudioClose() override;

private:
        void UpdateStatus();            // machine, tape state and fps (or "Paused")
        void UpdateTitle();             // "EightyOne+ - <machine>"
        // The window follows the menus' state: pause, status bar, full
        // screen, picture fit, zoom.
        void ApplyWindowState();
        // Client area = picture x zoom (unless user-defined, maximised or full screen).
        void ApplyZoom();

        // Every 4 ms: runs the frames due by the clock (nudged by the sound
        // queue), polls controllers, syncs the forms 4 times a second.
        void OnTimer(wxTimerEvent& event);
        void OnClose(wxCloseEvent& event);      // stops and saves the settings
        void OnActivate(wxActivateEvent& event);        // keyboard to the display, or keys released

        FormView* ViewFor(TForm* form);         // a form's view, created on first use
        // focusDisplay: give the emulator the keyboard back (after a menu
        // command); not after a change in another window, which keeps it.
        // Something changed the emulator's state (a menu command, a form):
        // close if asked, else window state, title, status, menus follow.
        void OnModelChanged(bool focusDisplay = true);
        // Restart frame pacing from now (after a pause, dialog, stall).
        void ResetClock();

        std::string dataDir_, configDir_;
        DisplayPanel* display_;
        std::unique_ptr<ModelMenuBar> menus_;
        wxTimer timer_;                 // the 4 ms emulation tick (OnTimer)
        wxTimer splashTimer_;           // closes the start-up splash screen
        bool started_;                  // the emulator is initialised
        bool inFrame_;                  // running frames (a nested event loop must not re-enter)
        int zoom_;              // 1, 2, 3, 4; 0 = user defined
        bool fullScreen_;
        bool paused_;
        wxSize frameSize_;              // the picture size the window was sized for
        wxString lastDir_;              // the file dialogs' last directory
        AudioOutput audio_;
        Gamepads gamepads_;
        std::map<TForm*, FormView*> formViews_; // each form's window
        bool audioWarned_;              // "no sound" already printed

        typedef std::chrono::steady_clock Clock;
        Clock::time_point clockStart_;  // pacing: frames due = elapsed x frame rate
        long framesSinceStart_;         // frames run since clockStart_
        Clock::time_point fpsStart_;    // the fps measurement's start
        Clock::time_point formsSynced_; // when the forms were last synced
        Clock::time_point audioPlayed_; // when the sound queue last went down
        double audioQueued_ = 0;        // the sound queue then (in frames)
        int fpsFrames_;                 // frames since fpsStart_
        double fps_;                    // shown in the status bar
};

#endif
