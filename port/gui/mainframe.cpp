/* EightyOne+ - main window.
 *
 * The menu bar is upstream's (main_.dfm, see menubar.cpp): its handlers
 * change the model (zoom, full screen, status bar, pause, exit) and the
 * window follows in ApplyWindowState().  The emulation runs on the GUI thread, paced by
 * a timer against a steady clock at the machine's frame rate.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "mainframe.h"
#include "displaypanel.h"
#include "formview.h"
#include "menubar.h"
#include "appicon.h"
#include "gallery.h"

#include <wx/menu.h>
#include <wx/statusbr.h>
#include <wx/filedlg.h>
#include <wx/msgdlg.h>
#include <wx/dnd.h>
#include <wx/clipbrd.h>
#include <wx/filename.h>
#include <wx/evtloop.h>

#include <stdio.h>

#include "emulator.h"
#include "zx81config.h"         // MACHINE*, SPECCY*, BORDER* (after wx)

namespace {

// Snapshot files (loaded as a machine state, not inserted as a tape).
bool IsSnapshot(const wxString& path)
{
        wxString ext = wxFileName(path).GetExt().Lower();
        return ext == "z81" || ext == "ace" || ext == "z80" || ext == "sna";
}

// Files dropped on the window are opened (OpenFile).
class FileDropTarget : public wxFileDropTarget
{
public:
        explicit FileDropTarget(MainFrame* frame) : frame_(frame) {}
        bool OnDropFiles(wxCoord, wxCoord, const wxArrayString& files) override
        {
                bool ok = false;
                for (const wxString& f : files) ok |= frame_->OpenFile(f);
                return ok;
        }
private:
        MainFrame* frame_;
};

} // namespace

MainFrame::MainFrame(const std::string& dataDir, const std::string& configDir)
        : wxFrame(NULL, wxID_ANY, "EightyOne+"),
          dataDir_(dataDir), configDir_(configDir), display_(NULL), timer_(this),
          started_(false), inFrame_(false), zoom_(2), fullScreen_(false), paused_(false),
          audioWarned_(false),
          framesSinceStart_(0), fpsFrames_(0), fps_(0)
{
        SetIcons(AppIcons());
        display_ = new DisplayPanel(this);
        display_->OnKeyUp = [](int vk) { eo::KeyUp(vk); };
        display_->OnFocusLost = []() { eo::AllKeysUp(); };

        CreateStatusBar(3);
        int widths[] = { -2, -3, -1 };
        GetStatusBar()->SetStatusWidths(3, widths);

        display_->OnKeyDown = [this](int vk)
        {
                // Esc is View > Zoom > Full Screen's shortcut.  Windows gives menu
                // shortcuts priority over the keys; here the display panel
                // sees Esc first (and the menu bar is hidden in full screen).
                if (vk == 0x1B && menus_) { ModelMenuBar::ToggleFullScreen(); OnModelChanged(); return; }
                eo::KeyDown(vk);
        };
        SetDropTarget(new FileDropTarget(this));

        Bind(wxEVT_TIMER, &MainFrame::OnTimer, this);
        Bind(wxEVT_CLOSE_WINDOW, &MainFrame::OnClose, this);
        Bind(wxEVT_ACTIVATE, &MainFrame::OnActivate, this);
}

MainFrame::~MainFrame()
{
        SetHost(NULL);
}

// Initialises the emulator (settings, machine, forms), builds the menus,
// runs a first frame and starts the tick.
bool MainFrame::Start()
{
        SetHost(this);
        // Controllers first: a saved controller choice is kept only if the
        // controller is present when the machine starts (upstream).
        gamepads_.Update();
        eo::SetScreenSize(wxGetDisplaySize().x, wxGetDisplaySize().y);
        if (!eo::Initialise(dataDir_, configDir_))
        {
                SetHost(NULL);
                return false;
        }
        started_ = true;

        // Upstream's splash screen, up for a moment over the started
        // emulator (a click on it closes it sooner).
        if (eo::SplashShown())
        {
                splashTimer_.Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
                        eo::CloseSplash();
                        OnModelChanged(false);
                });
                splashTimer_.StartOnce(1500);
        }

        // Dialogs place themselves relative to the main window (Form1).
        auto geometry = [this](wxEvent& e) {
                e.Skip();
                double s = FormView::DfmScale(this);
                wxRect r = GetScreenRect();
                eo::SetMainWindowGeometry((int)(r.x / s), (int)(r.y / s), (int)(r.width / s), (int)(r.height / s));
        };
        Bind(wxEVT_MOVE, geometry);
        Bind(wxEVT_SIZE, geometry);
        {
                wxCommandEvent dummy;
                geometry(dummy);
        }

        // Upstream's menus exist once the forms are created.
        menus_.reset(new ModelMenuBar(this));
        menus_->OnItemChosen = [this]() { OnModelChanged(); };

        // Run one frame so that the display knows the picture size.
        eo::RunFrame();
        ApplyWindowState();
        menus_->Sync();
        UpdateTitle();
        UpdateStatus();

        ResetClock();
        timer_.Start(4);
        display_->SetFocus();
        return true;
}

/* ----------------------------------------------------------------- status */

void MainFrame::UpdateTitle()
{
        SetTitle("EightyOne+ - " + wxString(eo::MachineName()));
}

void MainFrame::UpdateStatus()
{
        SetStatusText(wxString(eo::MachineName()), 0);

        eo::TapeStatus t = eo::GetTapeStatus();
        wxString tape;
        if (!t.fileName.empty())
                tape = wxFileName(wxString(t.fileName)).GetFullName();
        else
                tape = "No tape";
        if (t.recording) tape += " [recording]";
        else if (t.playing) tape += " [playing]";
        if (!t.wavDeck && t.blocks > 1)
        {
                if (t.block >= t.blocks) tape += "  (end of tape)";
                else tape += wxString::Format("  block %d/%d", t.block + 1, t.blocks);
        }
        SetStatusText(tape, 1);

        SetStatusText(ModelMenuBar::State().paused ? wxString("Paused") : wxString::Format("%.0f fps", fps_), 2);
}

/* ----------------------------------------------------------------- timing */

void MainFrame::ResetClock()
{
        clockStart_ = Clock::now();
        framesSinceStart_ = 0;
        fpsStart_ = clockStart_;
        fpsFrames_ = 0;
}

void MainFrame::OnTimer(wxTimerEvent&)
{
        // A message box opened from inside a frame runs a nested event loop.
        if (!started_ || inFrame_) return;
        eo::ServiceTimers();

        Clock::time_point now = Clock::now();
        double elapsed = std::chrono::duration<double>(now - clockStart_).count();
        long due = (long)(elapsed * eo::FramesPerSecond());

        // Too far behind (machine busy, window dragged ...): don't race.
        if (due - framesSinceStart_ > 5)
        {
                ResetClock();
                due = 1;
        }

        // The sound card's clock is the reference: keep 2-5 frames of audio
        // queued (40-100 ms).  Running low -> one frame early; too much ->
        // skip one.  The wall clock above stays the baseline, so a stalled
        // audio device can't stop the emulation: if the queue hasn't gone
        // down for 200 ms the device isn't playing (on the Raspberry Pi it
        // stops for seconds at times), and the sound is dropped rather than
        // waited for.
        if (audio_.IsOpen())
        {
                double queued = audio_.QueuedFrames();
                if (queued < audioQueued_) audioPlayed_ = now;
                audioQueued_ = queued;
                if (queued > 5.0 && std::chrono::duration<double>(now - audioPlayed_).count() > 0.2)
                {
                        audio_.Clear();         // stalled: don't wait for it
                        audioQueued_ = 0;
                        audioPlayed_ = now;
                }
                else if (queued > 5.0 && due > framesSinceStart_)
                        framesSinceStart_++;            // audio ahead: skip
                else if (queued < 2.0 && due <= framesSinceStart_)
                        due = framesSinceStart_ + 1;    // audio running dry
        }

        if (gamepads_.Update())         // a controller plugged in or removed
        {
                eo::JoysticksChanged();
                menus_->Sync();
        }

        // The last picture is painted before the next is made.  GTK paints
        // only when idle: a machine that can't keep up (a Spectrum loading
        // a tape at flash speed on the Raspberry Pi) would otherwise keep
        // it busy, and the window would show nothing until it caught up.
        // On minimised windows nothing is painted: no wait.
        if (framesSinceStart_ < due && display_->AwaitingPaint() && !IsIconized() && IsShownOnScreen())
                return;

        inFrame_ = true;
        while (framesSinceStart_ < due)
        {
                eo::RunFrame();
                framesSinceStart_++;
                fpsFrames_++;
        }
        inFrame_ = false;

        // Open forms follow the emulator (e.g. the tape manager's block).
        double formsElapsed = std::chrono::duration<double>(now - formsSynced_).count();
        if (formsElapsed >= 0.25)
        {
                formsSynced_ = now;
                for (auto& kv : formViews_)
                        if (kv.second->IsShown() && !kv.second->HasCapture()) kv.second->Sync();
                // Forms shown or hidden by setting Visible (not Show/Close).
                std::vector<TForm*> show, hide;
                FormView::FormsToShowAndHide(show, hide, [this](TForm* f) {
                        auto it = formViews_.find(f);
                        return it != formViews_.end() && it->second->IsShown();
                });
                for (TForm* f : show) ShowForm(f);
                for (TForm* f : hide) HideForm(f);
                menus_->Sync();
                // Paused from elsewhere (e.g. the debugger) or a new picture size.
                if (ModelMenuBar::State().paused != paused_ || display_->GetFrameSize() != frameSize_)
                        ApplyWindowState();
        }

        double fpsElapsed = std::chrono::duration<double>(now - fpsStart_).count();
        if (fpsElapsed >= 1.0)
        {
                fps_ = fpsFrames_ / fpsElapsed;
                fpsStart_ = now;
                fpsFrames_ = 0;
                UpdateStatus();
        }
}

/* ------------------------------------------------------------------- IHost */

void MainFrame::ShowMessage(const char* title, const char* text, HostMessageKind kind)
{
        long style = wxOK | (kind == HostError ? wxICON_ERROR : kind == HostWarning ? wxICON_WARNING : wxICON_INFORMATION);
        eo::AllKeysUp();
        wxMessageBox(wxString(text), wxString(title && *title ? title : "EightyOne"), style, this);
        ResetClock();
}

// A modal question box with the requested buttons; Esc or the window's
// close button give Cancel (or No when there is no Cancel).
HostAnswer MainFrame::AskQuestion(const char* title, const char* text, HostButtons buttons,
                                  HostMessageKind kind)
{
        long style = buttons == HostOkCancel ? (wxOK | wxCANCEL)
                   : buttons == HostYesNoCancel ? (wxYES_NO | wxCANCEL) : wxYES_NO;
        style |= kind == HostError ? wxICON_ERROR : kind == HostWarning ? wxICON_WARNING
               : kind == HostInfo ? wxICON_INFORMATION : wxICON_QUESTION;
        eo::AllKeysUp();
        wxMessageDialog dlg(this, wxString(text, wxConvISO8859_1),
                            wxString(title && *title ? title : "EightyOne", wxConvISO8859_1), style);
        int r = dlg.ShowModal();
        ResetClock();
        switch (r)
        {
        case wxID_OK:  return HostOk;
        case wxID_YES: return HostYes;
        case wxID_NO:  return HostNo;
        default:       return buttons == HostYesNo ? HostNo : HostCancel;
        }
}

void MainFrame::FrameReady(const uint32_t* pixels, int width, int height, int stride)
{
        display_->SetFrame(pixels, width, height, stride);
}

bool MainFrame::FileDialog(bool save, const char* title, const char* filter,
                           const char* initialDir, std::string& fileName)
{
        // VCL filters ("Desc|*.a;*.b|...") are wx wildcards already.
        wxString dir = initialDir && *initialDir ? wxString(initialDir) : lastDir_;
        wxFileDialog dlg(this, title && *title ? wxString(title) : wxString(save ? "Save" : "Open"),
                         dir, wxFileName(wxString(fileName)).GetFullName(),
                         filter && *filter ? wxString(filter) : wxString("All files|*"),
                         save ? (wxFD_SAVE | wxFD_OVERWRITE_PROMPT) : (wxFD_OPEN | wxFD_FILE_MUST_EXIST));
        eo::AllKeysUp();
        bool ok = dlg.ShowModal() == wxID_OK;
        ResetClock();
        if (!ok) return false;
        fileName = dlg.GetPath().ToStdString();
        lastDir_ = dlg.GetDirectory();
        return true;
}

bool MainFrame::AudioOpen(int sampleRate, int channels, int fps)
{
        if (audio_.Open(sampleRate, channels, fps)) return true;
        if (!audioWarned_)
        {
                audioWarned_ = true;
                fprintf(stderr, "EightyOne: no sound (%s)\n", audio_.LastError().c_str());
        }
        // Run silently rather than fail the emulator's sound set-up.
        return true;
}

void MainFrame::AudioFrame(const int16_t* samples, int frames, int)
{
        audio_.Write(samples, frames);
}

// The core restarts its sound on many occasions (machine change, sound
// options ...).  Keep the device open and just drop queued audio; it is
// reopened only if the format changes (AudioOutput::Open).
void MainFrame::AudioClose()
{
        audio_.Clear();
}

// The forms' windows are created on first show and then kept (hidden).
FormView* MainFrame::ViewFor(TForm* form)
{
        auto it = formViews_.find(form);
        if (it != formViews_.end()) return it->second;
        FormView* view = new FormView(this, form);
        view->OnModelChanged = [this]() { OnModelChanged(false); };
        formViews_[form] = view;
        return view;
}

void MainFrame::RunFormGallery(const wxString& dir, std::function<void(int)> done)
{
        StartFormGallery(this, dir, [this](TForm* f) { return ViewFor(f); },
                         [this, done](int failures) { done(failures); Close(); });
}

void MainFrame::ShowForm(TForm* form)
{
        FormView* view = ViewFor(form);
        if (!view->HasControls()) return;       // a form not ported to the GUI yet
        eo::AllKeysUp();
        view->Shown();
        view->Show();
        view->Raise();
}

void MainFrame::HideForm(TForm* form)
{
        auto it = formViews_.find(form);
        // (A modal one, e.g. the About box after OK, ends its loop.)
        if (it != formViews_.end()) it->second->FormHidden();
        display_->SetFocus();
}

// The splash screen during start-up: bring the shown forms up to date and
// let the toolkit draw them.  Only UI events (painting, showing windows)
// are handled, so no input reaches the half-started emulator; before the
// main loop runs, a loop of our own does it.
void MainFrame::UpdateForms()
{
        for (auto& kv : formViews_)
                if (kv.second->IsShown()) kv.second->Sync();
        if (wxEventLoopBase::GetActive())
                wxEventLoopBase::GetActive()->YieldFor(wxEVT_CATEGORY_UI);
        else
        {
                wxGUIEventLoop loop;
                wxEventLoopActivator active(&loop);
                loop.YieldFor(wxEVT_CATEGORY_UI);
        }
}

void MainFrame::SetClipboardText(const char* text)
{
        if (wxTheClipboard->Open())
        {
                wxTheClipboard->SetData(new wxTextDataObject(wxString(text, wxConvISO8859_1)));
                wxTheClipboard->Close();
        }
}

int MainFrame::ShowModalForm(TForm* form)
{
        FormView* view = ViewFor(form);
        if (!view->HasControls())
        {
                // A form with no controls would show as an empty window.
                // Every form has its .dfm's controls now, so this is only
                // a safeguard.
                wxMessageBox("This settings dialog is not available in EightyOne+ yet.",
                             "EightyOne", wxOK | wxICON_INFORMATION, this);
                return 2;       // mrCancel
        }
        eo::AllKeysUp();
        int r = view->RunModal();
        ResetClock();
        return r;
}

// A form changed the emulator (e.g. Apply in the hardware dialog).
void MainFrame::OnModelChanged(bool focusDisplay)
{
        if (ModelMenuBar::State().closeRequested)
        {
                ModelMenuBar::ClearCloseRequest();
                Close();
                return;
        }
        ApplyWindowState();
        UpdateTitle();
        UpdateStatus();
        if (menus_) menus_->Sync();
        ResetClock();
        if (display_ && focusDisplay) display_->SetFocus();
}

/* ---------------------------------------------------------- drag and drop */

bool MainFrame::OpenFile(const wxString& path)
{
        std::string p = path.ToStdString();
        wxString file = path;
        bool zipped = wxFileName(path).GetExt().Lower() == "zip";
        if (zipped)
        {
                // As upstream: the archive's program, or a choice of them.
                p = eo::ExpandZip(p);
                if (p.empty()) return false;    // none, or cancelled (already said)
                file = wxString(p);
        }
        bool ok;
        switch (eo::InsertDrive(p, zipped))
        {
        case eo::DriveInserted:
                ok = true;
                break;
        case eo::DriveNone:
                wxMessageBox("The machine has no drive for\n" + wxFileName(file).GetFullName() +
                             "\n\nChoose one in Options > Hardware.", "EightyOne", wxOK | wxICON_INFORMATION, this);
                return false;
        case eo::DriveUnreadable:
                ok = false;
                break;
        default:                        // not a disk
                if (eo::LoadSymbols(p)) ok = true;
                else ok = IsSnapshot(file) ? eo::LoadSnapshot(p) : eo::InsertTape(p);
                break;
        }
        if (!ok)
        {
                wxMessageBox("Could not load\n" + path, "EightyOne", wxOK | wxICON_ERROR, this);
                return false;
        }
        lastDir_ = wxFileName(path).GetPath();
        OnModelChanged();       // a snapshot may switch machine (and picture size)
        return true;
}

void MainFrame::OnClose(wxCloseEvent& event)
{
        timer_.Stop();
        if (started_)
        {
                eo::Shutdown();         // saves EightyOne.ini
                started_ = false;
        }
        event.Skip();                   // destroys the frame
}

void MainFrame::OnActivate(wxActivateEvent& event)
{
        if (event.GetActive() && display_) display_->SetFocus();
        else eo::AllKeysUp();
        event.Skip();
}

/* ------------------------------------------------------------------ view */

// The window follows the menu state: zoom (client area = picture x zoom;
// "User Defined" leaves the size to the user), full screen, status bar and
// pause.
void MainFrame::ApplyWindowState()
{
        ModelMenuBar::WindowState s = ModelMenuBar::State();

        if (s.paused != paused_)
        {
                paused_ = s.paused;
                audio_.Pause(paused_);
                if (!paused_) audio_.Clear();
        }

        if (GetStatusBar() && GetStatusBar()->IsShown() != s.statusBar)
        {
                GetStatusBar()->Show(s.statusBar);
                SendSizeEvent();
        }

        if (s.fullScreen != fullScreen_)
        {
                fullScreen_ = s.fullScreen;
                ShowFullScreen(fullScreen_);
                // The window manager restores the old size later: size it
                // for the zoom again once that has happened.
                if (!fullScreen_) CallAfter([this]() { ApplyZoom(); });
        }
        // Display Settings apply to full screen; a window shows the whole
        // picture with black bars.
        eo::FullScreenOptions fs = eo::GetFullScreenOptions();
        display_->SetFit(fullScreen_ && fs.stretch, fullScreen_ && !fs.stretch && fs.whiteLetterbox);

        zoom_ = s.zoom;
        ApplyZoom();
}

void MainFrame::ApplyZoom()
{
        wxSize frame = display_->GetFrameSize();
        frameSize_ = frame;
        SetMinClientSize(frame);
        if (zoom_ == 0 || IsMaximized() || IsFullScreen()) return;
        SetClientSize(frame.x * zoom_, frame.y * zoom_);
}
