/* EightyOne+ - the upstream forms without windows.
 *
 * Upstream EightyOne creates ~40 VCL forms at start-up (splashImpl.cpp).
 * The port creates the same objects, in the same order, in CreateForms():
 *
 *   - forms whose code is compiled unchanged (THW from HW_.cpp, TKb from
 *     kb_.cpp, TMidiForm from sound/SoundForm.cpp, TTZX from
 *     tzx/TZXMan.cpp, TLoadBasicListingOptionsForm): controls created
 *     from their .dfm by generated code;
 *   - facade forms (port/facade/): only what the core uses, with the
 *     relevant upstream methods ported below (TForm1, the main window);
 *   - the other forms are upstream's code, compiled with the generated
 *     controls of their .dfm too.
 *
 * It also holds the port's additions to upstream's forms: the pictures
 * replaced by PNGs, the About box's credits, the 300% zoom, and the
 * menu handlers of main_.cpp.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "vcl_model.h"
#include "zx81config.h"
#include "kbstatus.h"
#include "emulator.h"

#include "main_.h"
#include "HW_.h"
#include "kb_.h"
#include "Keyboard_.h"
#include "Speed_.h"
#include "DebugWin/Debug.h"
#include "DebugWin/EditValue_.h"
#include "DebugWin/SetBreakpoint_.h"
#include "DebugWin/SearchSequence_.h"
#include "DebugWin/Hist.h"
#include "DebugWin/Profiler.h"
#include "DebugWin/ProfilePlot_.h"
#include "memoryWindow.h"
#include "zx97Config.h"
#include "Plus3Drives.h"
#include "MakeHDF.h"
#include "zxprinter/zxprinter.h"
#include "SerialPort.h"
#include "Parallel.h"
#include "Interface1.h"
#include "LiveMemoryWindow_.h"
#include "BasicLister/BasicLister_.h"
#include "BasicLister/IBasicLister.h"
#include "BasicLister/BasicListerOptions_.h"
#include "BasicLister/BasicListingFormatInfo_.h"
#include "BasicLoader/BasicLoaderOptions_.h"
#include "tzx/TZXMan.h"
#include "ZipFile_.h"
#include "SymBrowse.h"
#include "Artifacts_.h"
#include "sound/SoundForm.h"
#include "sound/SoundOP.h"
#include "tzx/tzxEditPause.h"
#include "tzx/tzxEditArchive.h"
#include "tzx/tzxEditText.h"
#include "tzx/tzxEditHWInfo.h"
#include "tzx/tzxEditGeneral.h"
#include "tzx/tzxEditData.h"
#include "display.h"
#include "About_.h"
#include "SplashScreen.h"
#include "host.h"
#include "FullScreen.h"
#include "KeyboardFunctions_.h"
#include "Keypad_.h"
#include "MemSave_.h"
#include "Utils.h"
#include "snap.h"
#include "rzx/rzx.h"
#include "z80/Z80.H"
#include "Chroma/Chroma.h"
#include "Spectra/Spectra.h"
#include "SP0256/sp0256drv.h"
#include "sound/sound.h"
#include "Joystick.h"
#include "zx81.h"
#include "wavload_.h"
#include "forms.h"

#include <set>
#include <map>
#include <vector>
#include <algorithm>
#include <new>
#include <dirent.h>
#include <sys/stat.h>

// Declared by upstream units as externs (main_.cpp does the same).
extern void loadFileSymbolsProxy(const char* path);
extern void spec_load_z80(char *fname);
extern void spec_load_sna(char *fname);
extern void spec_save_z80(char *fname);
extern void spec_save_sna(char *fname);
extern void DebugUpdate(void);
extern BYTE spec48_getbyte(int Address);
extern int QuicksilvaHiResMode;

// Generated from the .dfm files by tools/dfm2cpp.py
void InitialiseComponents(TForm1* form);
void FormCreated(TForm1* form);
void FormCreated(TKb* form);
void FormCreated(THW* form);
void FormCreated(TMidiForm* form);
void FormCreated(TTZX* form);
void FormCreated(TLoadBasicListingOptionsForm* form);
void FormCreated(TAbout* form);
void FormCreated(TZipFile* form);
void FormCreated(TWavLoad* form);
void FormCreated(TFSSettings* form);
void FormCreated(TKeyboard* form);
void FormCreated(TKeyboardFunctions* form);
void FormCreated(TKeypad128* form);
void FormCreated(TMemSave* form);
void FormCreated(TArtifacts* form);
void FormCreated(TSpeed* form);
void FormCreated(TZX97Dialog* form);
void FormCreated(TDbg* form);
void FormCreated(TMemoryWindow* form);
void FormCreated(TLiveMemoryWindow* form);
void FormCreated(TSoundOutput* form);
void FormCreated(TSplash* form);
void FormCreated(TBasicLister* form);
void FormCreated(TSaveBasicListingOptionsForm* form);
void FormCreated(TBasicListingFormatInfoForm* form);
void FormCreated(TEditValue* form);
void FormCreated(TSetBreakpoint* form);
void FormCreated(TSearchSequence* form);
void FormCreated(THistoryBox* form);
void FormCreated(TSymbolBrowser* form);
void FormCreated(TProfiler* form);
void FormCreated(TProfilePlot* form);
void FormCreated(TIF1* form);
void FormCreated(TP3Drive* form);
void FormCreated(TCreateHDF* form);
void FormCreated(TZXPrinter* form);
void FormCreated(TSerialConfig* form);
void FormCreated(TParallelPort* form);
void FormCreated(TEditPauseForm* form);
void FormCreated(TEditArchiveInfo* form);
void FormCreated(TEditTextForm* form);
void FormCreated(TEditHWInfoForm* form);
void FormCreated(TEditDataForm* form);
void FormCreated(TEditGeneralForm* form);

TForm1* Form1;
// Kb, HW, Speed and Artifacts are defined by their upstream units.

/* ===================================================================== */

// Replacements for upstream's pictures, as PNGs embedded with a table
// generated by CMake: port/resources/keyboards/NAME.png for the keyboard
// maps' picture NAME (traced from scans, photos, or upstream's bitmaps
// enlarged; tools/keyboards), port/resources/pictures/FORM.NAME.png for
// the picture or button NAME of form FORM (upstream's bitmaps enlarged,
// tools/bmp2png.py).  Each form's are put in as it is created.  The
// keyboard maps are stretched to their box; another picture is shown at
// its bitmap's size: DataScale is the PNG's width over the bitmap's.
struct PortPicture { const char* name; const unsigned char* data; const unsigned int* size; };
extern const PortPicture portPictures[];            // ends with a NULL name

static void UsePortPicture(TBitmap* picture, const PortPicture& p)
{
        const std::vector<unsigned char>& old = picture->Data;
        auto le32 = [](const unsigned char* b) { return (int)(b[0] | b[1] << 8 | b[2] << 16 | (unsigned)b[3] << 24); };
        auto be32 = [](const unsigned char* b) { return (int)((unsigned)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]); };
        int bmpWidth = old.size() > 22 && old[0] == 'B' && old[1] == 'M' ? le32(&old[18]) : 0;
        int pngWidth = *p.size > 20 ? be32(p.data + 16) : 0;
        picture->SetData(p.data, *p.size);
        picture->DataScale = bmpWidth > 0 && pngWidth > 0 ? (double)pngWidth / bmpWidth : 1.0;
}

static void UsePortPictures(TForm* form)
{
        bool keyboard = form->Name == "Keyboard" || form->Name == "Keypad128" || form->Name == "KeyboardFunctions";
        for (TComponent* comp : form->Components)
        {
                TBitmap* picture = NULL;
                if (TImage* image = dynamic_cast<TImage*>(comp)) picture = image->Picture->Bitmap;
                else if (TSpeedButton* button = dynamic_cast<TSpeedButton*>(comp)) picture = button->Glyph;
                if (!picture) continue;
                AnsiString qualified = form->Name + "." + comp->Name;
                for (const PortPicture* p = portPictures; p->name; p++)
                        if (strchr(p->name, '.') ? qualified == p->name : keyboard && comp->Name == p->name)
                                UsePortPicture(picture, *p);
        }
}

// The hardware dialog's ZXpand "i": upstream's 15x15 bitmap is blurred when
// the dialog is scaled to the toolkit's font, so it is replaced by the
// port's 64x64 picture (port/resources/info.png), scaled down to the same
// size.
extern const unsigned char info_png[];      // port/resources/info.png
extern const unsigned int info_png_size;

static void SharpenZXpandInfo(THW* hw)
{
        TImage* info = hw->ZXpandEmulationInfo;
        info->Picture->Bitmap->SetData(info_png, info_png_size);
        info->Stretch = true;
}

// The port's line in the About box, under upstream's last copyright
// line (Label21, "(c) 2011-2025 Charlie Robson and Paul Farrow").
#define EO_HOME_PAGE "https://github.com/antonioleal/EightyOnePlus"

extern const unsigned char zx81_png[];      // port/resources/zx81.png
extern const unsigned int zx81_png_size;

// Moves everything in the About box below 'above' down a line, to make
// room for one.
static void MakeRoomBelow(TAbout* about, TControl* above, int line)
{
        for (TComponent* comp : about->Components)
        {
                TControl* c = dynamic_cast<TControl*>(comp);
                if (c && c->Parent == about && c->Top > above->Top)
                        c->Top = c->Top + line;
        }
        about->ClientHeight = about->ClientHeight + line;
}

// The About box's port additions: the ZX81 picture, EightyOne+'s version,
// the port's copyright line, a link to EightyOne+, who ported it, a
// thank-you for the keyboard images and "Original" in the icon's credit
// (see below).
static void AddPortCredit(TAbout* about)
{
        const int line = 16;

        // EightyOne+'s version (upstream's leaves out a part that is 0).
        about->Version->Caption = "Version " EO_VERSION;
        // on the title's baseline ("EightyOne+" is larger and bold): upstream's
        // sat a few pixels lower
        about->Label8->Top = about->Label8->Top + 3;    // both a little lower, nearer the copyright lines
        about->Version->Top = about->Label8->Top + 2;

        // The port's ZX81 picture (port/resources/zx81.png, also the
        // program's icon) instead of upstream's drawing, fitted to the
        // drawing's width, centred on its height; no "info" icon by the
        // dedication.
        TImage* picture = about->Image1;
        picture->Picture->Bitmap->SetData(zx81_png, zx81_png_size);
        int height = picture->Width;                            // a square picture
        picture->Top = picture->Top + (picture->Height - height) / 2;
        picture->Height = height;
        picture->Stretch = true;
        picture->Hint = "Click to visit the EightyOne+ home page";       // as the link below
        picture->ShowHint = true;
        picture->OnClick = [](TObject*) { ShellExecute(NULL, NULL, EO_HOME_PAGE, NULL, NULL, SW_NORMAL); };
        about->Image2->Visible = false;
        TLabel* credit = new TLabel(about);
        credit->Name = "PortCopyright";
        credit->Parent = about;
#ifdef __APPLE__
        credit->Caption = "\xA9 2026-2027 Antonio Leal (EightyOne+ for macOS)";        // Latin-1, like the .dfm captions
#elif defined(_WIN32)
        credit->Caption = "\xA9 2026-2027 Antonio Leal (EightyOne+ for Windows)";
#else
        credit->Caption = "\xA9 2026-2027 Antonio Leal (EightyOne+ for Linux)";
#endif
        credit->Left = about->Label21->Left;
        credit->Width = about->Label21->Width;
        credit->Height = about->Label21->Height;
        credit->Top = about->Label21->Top;      // out of the way while the rest moves
        MakeRoomBelow(about, about->Label21, line);
        credit->Top = about->Label21->Top + (about->Label21->Top - about->Label1->Top);   // as the two above

        // EightyOne+'s home under upstream's (Label15), a link like it.
        TLabel* home = about->Label15;
        MakeRoomBelow(about, home, line);
        TLabel* link = new TLabel(about);
        link->Name = "PortHome";
        link->Parent = about;
        link->Caption = EO_HOME_PAGE;
        link->Hint = "Click to visit the EightyOne+ home page";
        link->ShowHint = home->ShowHint;
        link->Color = home->Color;
        link->Font->Color = home->Font->Color;
        link->Font->Style = home->Font->Style;
        link->Font->Height = home->Font->Height;
        link->Font->Name = home->Font->Name;
        link->Left = home->Left;
        link->Top = home->Top + line;
        link->Width = home->Width;
        link->Height = home->Height;
        link->OnClick = [](TObject*) { ShellExecute(NULL, NULL, EO_HOME_PAGE, NULL, NULL, SW_NORMAL); };

        // Who ported it, a line of its own at the end of the releases'
        // paragraph (Label19, Label20), as far below Label20 as Label20 is
        // below Label19 (a wrapped second line of Label20 came out closer
        // than the paragraph's other lines).
        TLabel* releases = about->Label20;
        MakeRoomBelow(about, releases, line);
        TLabel* port = new TLabel(about);
        port->Name = "PortPorting";
        port->Parent = about;
#ifdef __APPLE__
        port->Caption = "Porting to macOS done by Antonio Leal.";
#elif defined(_WIN32)
        port->Caption = "Porting to Windows 64 bits done by Antonio Leal.";
#else
        port->Caption = "Porting to Linux done by Antonio Leal.";
#endif
        port->Left = releases->Left;
        port->Top = releases->Top + (releases->Top - about->Label19->Top);
        port->Width = releases->Width;
        port->Height = releases->Height;

        // A thank-you just above the dk'tronics line (Label13), a paragraph
        // of its own: everything from that line down moves down to make room.
        TLabel* below = about->Label13;
        const int paragraph = below->Top - about->Label16->Top;     // as between the paragraphs there
        const int top = below->Top;
        MakeRoomBelow(about, about->Label16, paragraph);
        TLabel* thanks = new TLabel(about);
        thanks->Name = "PortThanks";
        thanks->Parent = about;
        thanks->Caption = "Thanks to the LoadZX Museum for some of the keyboard images.";
        thanks->Left = below->Left;
        thanks->Top = top;
        thanks->Width = about->Label2->Width;
        thanks->Height = below->Height;

        // Paul E Collins drew upstream's icon; the port has its own picture.
        about->Label17->Caption = "Original Icon designed by Paul E Collins.";
        about->Label17->Width = about->Label2->Width;

        // The last paragraphs (lib765, speech, icon, dedication) as far apart
        // as the others: upstream has them 23, 23 and 22 pixels apart, not 24.
        // The OK button moves with the dedication.
        const int apart = about->Label7->Top - about->Label14->Top;    // 24
        TControl* last[] = { about->Label7, about->Label22, about->Label17, about->Label18 };
        for (int i = 1; i < 4; i++)
                MakeRoomBelow(about, last[i - 1], last[i - 1]->Top + apart - last[i]->Top);

        // The OK button a little lower, beside the dedication's text.
        const int lower = 10;
        about->ClientHeight = about->ClientHeight + lower;
        about->Button1->Top = about->Button1->Top + lower;
}

// The splash screen (splashImpl.cpp): upstream's caption for each form as
// it is created, keyed by the form's global pointer.
bool ShowSplash = true;         // EightyOne.cpp; View > Show Splash Screen
static bool splashShown = false;

// The table of captions (only forms listed here advance the progress bar).
static const std::map<const void*, const char*>& SplashCaptions()
{
        static const std::map<const void*, const char*> captions = {
                { &Form1, "Main Timer" }, { &About, "About Box" }, { &Keyboard, "Keyboard" },
                { &KeyboardFunctions, "Keyboard" }, { &Keypad128, "Keyboard" }, { &Kb, "Keyboard Helper" },
                { &Speed, "Speed" }, { &MemSave, "Memory Manager" }, { &Dbg, "Z80 Debugger" },
                { &MemoryWindow, "Z80 Debugger" }, { &EditValue, "Z80 Debugger" },
                { &SetBreakpoint, "Z80 Debugger" }, { &SearchSequence, "Z80 Debugger" },
                { &HistoryBox, "Z80 Debugger" }, { &SymbolBrowser, "Z80 Debugger" },
                { &LiveMemoryWindow, "Z80 Debugger" }, { &Profiler, "Z80 Debugger" },
                { &ProfilePlot, "Z80 Debugger" }, { &TZX, "TZX Manager" }, { &EditPauseForm, "TZX Manager" },
                { &EditArchiveInfo, "TZX Manager" }, { &EditTextForm, "TZX Manager" },
                { &EditHWInfoForm, "TZX Manager" }, { &EditDataForm, "TZX Manager" },
                { &FSSettings, "TZX Manager" }, { &EditGeneralForm, "TZX Manager" },
                { &WavLoad, "Wav Loader" }, { &ZipFile, "ZIP Support" },
                { &LoadBasicListingOptionsForm, "Basic Loader" }, { &SaveBasicListingOptionsForm, "Basic Loader" },
                { &BasicLister, "Basic Lister" }, { &BasicListingFormatInfoForm, "Basic Lister" },
                { &Artifacts, "TV Emulation" }, { &ZX97Dialog, "ZX97" }, { &IF1, "ZX Interface 1" },
                { &P3Drive, "Floppy Disk" }, { &CreateHDF, "Hard Disk" }, { &SerialConfig, "Serial Port" },
                { &ParallelPort, "Parallel Port" }, { &SoundOutput, "Sound" }, { &MidiForm, "Midi" },
                { &ZXPrinter, "ZX Printer" }, { &HW, "Machine Emulation" },
        };
        return captions;
}

// A form's caption, NULL for one the splash screen does not count.
static const char* SplashCaption(const void* formPointer)
{
        auto it = SplashCaptions().find(formPointer);
        return it != SplashCaptions().end() ? it->second : NULL;
}

// As the VCL's Application->CreateForm: the global form pointer is set
// before the constructor runs (upstream constructors use it, e.g. TDbg's
// ResetLastIOAccesses), and the object starts zero-filled (TObject's
// operator new, vcl_model.h).  With the
// splash screen up, it first shows the form's step.
template <class T> static void CreateForm(T*& form)
{
        if (splashShown)
                if (const char* caption = SplashCaption(&form))
                {
                        Splash->IncProgress(caption);
                        GetHost()->UpdateForms();
                }
        void* storage = T::operator new(sizeof(T));
        form = static_cast<T*>(storage);
        ::new (storage) T(NULL);
        UsePortPictures(form);
}

// Creates every upstream form, as the program's start-up did (see forms.h).
void CreateForms()
{
        // Same order as splashImpl.cpp (THW last: its constructor configures
        // the machine and uses the other forms).
        CreateForm(Splash);
        FormCreated(Splash);
        // A step per form created after the splash is shown (not Form1).
        Splash->SetProgress((int)SplashCaptions().size() - 1, "");
        CreateForm(Form1);
        FormCreated(Form1);
        {
                // TForm1's constructor reads it (main_.cpp).
                TIniFile ini(emulator.inipath);
                ShowSplash = ini.ReadBool("MAIN", "ShowSplash", ShowSplash);
        }
        Form1->EnableSplashScreen->Checked = ShowSplash;
        if (ShowSplash)
        {
                Splash->Show();
                GetHost()->UpdateForms();
                splashShown = true;
        }
        CreateForm(About);
        FormCreated(About);
        AddPortCredit(About);
        CreateForm(Keyboard);
        FormCreated(Keyboard);
        CreateForm(KeyboardFunctions);
        FormCreated(KeyboardFunctions);
        CreateForm(Keypad128);
        FormCreated(Keypad128);
        CreateForm(Kb);
        FormCreated(Kb);
        CreateForm(Speed);
        FormCreated(Speed);
        CreateForm(MemSave);
        FormCreated(MemSave);
        // The debugger's windows (splashImpl.cpp order)
        CreateForm(Dbg);
        FormCreated(Dbg);
        CreateForm(MemoryWindow);
        FormCreated(MemoryWindow);
        CreateForm(EditValue);
        FormCreated(EditValue);
        CreateForm(SetBreakpoint);
        FormCreated(SetBreakpoint);
        CreateForm(SearchSequence);
        FormCreated(SearchSequence);
        CreateForm(HistoryBox);
        FormCreated(HistoryBox);
        CreateForm(SymbolBrowser);
        FormCreated(SymbolBrowser);
        CreateForm(LiveMemoryWindow);
        FormCreated(LiveMemoryWindow);
        CreateForm(Profiler);
        FormCreated(Profiler);
        CreateForm(ProfilePlot);
        FormCreated(ProfilePlot);
        CreateForm(TZX);
        FormCreated(TZX);
        CreateForm(EditPauseForm);
        FormCreated(EditPauseForm);
        CreateForm(EditArchiveInfo);
        FormCreated(EditArchiveInfo);
        CreateForm(EditTextForm);
        FormCreated(EditTextForm);
        CreateForm(EditHWInfoForm);
        FormCreated(EditHWInfoForm);
        CreateForm(EditDataForm);
        FormCreated(EditDataForm);
        CreateForm(EditGeneralForm);
        FormCreated(EditGeneralForm);
        CreateForm(WavLoad);
        FormCreated(WavLoad);
        CreateForm(ZipFile);
        FormCreated(ZipFile);
        // Its LoadSettings restores the outer size; the GUI sizes forms by
        // their client area (the generator's frame: 8 x 27 pixels).
        ZipFile->ClientWidth = std::max(ZipFile->Width - 8, 120);
        ZipFile->ClientHeight = std::max(ZipFile->Height - 27, 100);
        CreateForm(LoadBasicListingOptionsForm);
        FormCreated(LoadBasicListingOptionsForm);
        CreateForm(SaveBasicListingOptionsForm);
        FormCreated(SaveBasicListingOptionsForm);
        CreateForm(BasicLister);
        FormCreated(BasicLister);
        CreateForm(BasicListingFormatInfoForm);
        FormCreated(BasicListingFormatInfoForm);
        CreateForm(Artifacts);
        FormCreated(Artifacts);
        CreateForm(FSSettings);
        FormCreated(FSSettings);
        // Port: no choice of Windows renderer (GDI, DirectDraw).
        FSSettings->Label2->Visible = false;
        FSSettings->GDIBtn->Visible = false;
        FSSettings->DDrawBtn->Visible = false;
        FSSettings->GroupBox1->Top = FSSettings->GroupBox1->Top - 40;
        FSSettings->OK->Top = FSSettings->OK->Top - 40;
        FSSettings->ClientHeight = FSSettings->ClientHeight - 40;
        CreateForm(ZX97Dialog);
        FormCreated(ZX97Dialog);
        CreateForm(IF1);
        FormCreated(IF1);
        CreateForm(P3Drive);
        FormCreated(P3Drive);
        CreateForm(CreateHDF);
        FormCreated(CreateHDF);
        CreateForm(SerialConfig);
        FormCreated(SerialConfig);
        CreateForm(ParallelPort);
        FormCreated(ParallelPort);
        CreateForm(SoundOutput);
        FormCreated(SoundOutput);
        CreateForm(MidiForm);
        FormCreated(MidiForm);
        CreateForm(ZXPrinter);
        FormCreated(ZXPrinter);
        CreateForm(HW);
        FormCreated(HW);
        SharpenZXpandInfo(HW);
        // Apply sits right of OK and Cancel, which follow the right edge
        // while upstream anchors it to the left: when the form widens (its
        // machine buttons, FormView::WidenCaptionButtons) it must follow
        // them, not be covered by them.
        HW->Apply->Anchors = akRight | akBottom;

        // Port: the forms are created in a few milliseconds, so the
        // splash stays up a moment longer over the running emulator; the
        // GUI closes it (CloseSplash).
        splashShown = false;
}

// See forms.h.
bool SplashShown()
{
        return Splash && Splash->Visible;
}

// See forms.h.
void CloseSplash()
{
        if (SplashShown()) Splash->Close();
}

// Every form that keeps settings writes them (upstream TForm1::FormClose).
void SaveFormSettings(TIniFile* ini)
{
        Form1->SaveSettings(ini);
        Artifacts->SaveSettings(ini);
        Speed->SaveSettings(ini);
        ZipFile->SaveSettings(ini);
        WavLoad->SaveSettings(ini);
        FSSettings->SaveSettings(ini);
        Keyboard->SaveSettings(ini);
        Kb->SaveSettings(ini);
        MidiForm->SaveSettings(ini);
        TZX->SaveSettings(ini);
        LoadBasicListingOptionsForm->SaveSettings(ini);
        ZX97Dialog->SaveSettings(ini);
        IF1->SaveSettings(ini);
        P3Drive->SaveSettings(ini);
        ZXPrinter->SaveSettings(ini);
        SerialConfig->SaveSettings(ini);
        ParallelPort->SaveSettings(ini);
        HW->SaveSettings(ini);
        SoundOutput->SaveSettings(ini);
        BasicLister->SaveSettings(ini);
        SaveBasicListingOptionsForm->SaveSettings(ini);
}

// A configuration's settings (upstream's TForm1::LoadIniFile; the windows
// the port has).
void LoadFormSettings(TIniFile* ini)
{
        Form1->LoadSettings(ini);
        Keyboard->LoadSettings(ini);
        Speed->LoadSettings(ini);
        Kb->LoadSettings(ini);
        WavLoad->LoadSettings(ini);
        ZXPrinter->LoadSettings(ini);
        Artifacts->LoadSettings(ini);
        SerialConfig->LoadSettings(ini);
        TZX->LoadSettings(ini);
        FSSettings->LoadSettings(ini);
        HW->LoadSettings(ini);
        IF1->LoadSettings(ini);
        P3Drive->LoadSettings(ini);
        ZX97Dialog->LoadSettings(ini);
        ParallelPort->LoadSettings(ini);
        MidiForm->LoadSettings(ini);
        ZipFile->LoadSettings(ini);
        LoadBasicListingOptionsForm->LoadSettings(ini);
        SoundOutput->LoadSettings(ini);
        BasicLister->LoadSettings(ini);
        SaveBasicListingOptionsForm->LoadSettings(ini);
}

/* ================================================================ Form1 */

static void SetAnnotationColours(TForm1* f);

TForm1::TForm1(TComponent* Owner)
        : TForm(Owner), BaseWidth(0), BaseHeight(0), RenderMode(RENDERGDI), FullScreen(false), CloseRequested(false)
{
        InitialiseComponents(this);
        SetAnnotationColours(this);
        // Port: no Help > Check For Updates (the port is not
        // released through upstream's SourceForge page).
        CheckForUpdates->Visible = false;

        // Port: View > Zoom > 300% (Ctrl+F3, free in upstream's
        // Ctrl+F1/F2/F4 zoom keys), between 200% and 400%.
        N3001 = new TMenuItem(this);
        Components.pop_back();
        Components.insert(std::find(Components.begin(), Components.end(), N2001) + 1, N3001);
        N3001->Name = "N3001";
        N3001->Parent = N2001->Parent;
        N3001->Caption = "300%";
        N3001->ShortCut = 0x4000 | 0x72;        // Ctrl+F3
        N3001->OnClick = [this](TObject* s) { N3001Click(s); };

        BuildDocumentationMenu();
        BuildZX81ExamplesMenu();
        BuildSpectrumExamplesMenu();
}

// Control > Select Joystick 1/2 Game Controller (main_.cpp).  Upstream
// clears the submenus and adds "None" and an entry per controller present;
// here each submenu keeps one item per possible entry (the menu bar holds
// on to items), shown, hidden and checked as upstream's would be.  The
// entries name the controller: "Game Controller 1 (Xbox 360 Controller)".
static TMenuItem* JoystickEntry(TForm1* form, TMenuItem* menu, int index)
{
        AnsiString name = menu->Name + "_" + (index < 0 ? AnsiString("None") : AnsiString(index));
        for (TComponent* c : form->Components)
                if (TMenuItem* item = dynamic_cast<TMenuItem*>(c))
                        if (item->Parent == menu && item->Name == name) return item;
        TMenuItem* item = new TMenuItem(form);  // owned by the form, so the menu bar finds it
        item->Name = name;
        item->Parent = menu;
        item->Tag = index;
        item->RadioItem = true;
        bool first = (menu == form->SelectJoystick1);
        item->OnClick = [form, first](TObject* sender) {
                if (first) form->SelectJoystick1Click(sender);
                else form->SelectJoystick2Click(sender);
        };
        return item;
}

// Control > Select Joystick 1/2 Game Controller: "None" and one item
// per controller present (a choice whose controller is gone is cleared),
// the chosen one checked, a controller chosen for the other joystick
// disabled.
void TForm1::BuildMenuJoystickSelection()
{
        if (machine.joystick1Controller >= 0 && !controllerPresent[(int)machine.joystick1Controller])
                machine.joystick1Controller = -1;
        if (machine.joystick2Controller >= 0 && !controllerPresent[(int)machine.joystick2Controller])
                machine.joystick2Controller = -1;

        for (int i = -1; i < 16; i++)
        {
                AnsiString caption = "None";
                if (i >= 0)
                {
                        caption = "Game Controller " + IntToStr(i + 1);
                        JOYCAPS caps;
                        if (joyGetDevCaps(i, &caps, sizeof(caps)) == JOYERR_NOERROR && caps.szPname[0])
                                caption = caption + " (" + caps.szPname + ")";
                }
                for (TMenuItem* menu : { SelectJoystick1, SelectJoystick2 })
                {
                        TMenuItem* entry = JoystickEntry(this, menu, i);
                        entry->Caption = caption;
                        entry->Visible = (i == -1) || controllerPresent[i];
                        entry->Checked = false;
                        entry->Enabled = true;
                }

                TMenuItem* entry1 = JoystickEntry(this, SelectJoystick1, i);
                TMenuItem* entry2 = JoystickEntry(this, SelectJoystick2, i);
                if (machine.joystick1Controller == i)
                {
                        entry1->Checked = true;
                        if (i >= 0) entry2->Enabled = false;
                }
                if (machine.joystick2Controller == i)
                {
                        entry2->Checked = true;
                        if (i >= 0) entry1->Enabled = false;
                }
        }

        UpdateJoystickMenuOptions();
}

// An item of Joystick 1's controller list (Tag: controller, -1 = none);
// a controller already used by joystick 2 is not taken.
void TForm1::SelectJoystick1Click(TObject* Sender)
{
        TMenuItem* menuItem = (TMenuItem*)Sender;

        if (menuItem->Tag == -1 || (menuItem->Tag != machine.joystick1Controller && menuItem->Tag != machine.joystick2Controller))
        {
                machine.joystick1Controller = (CFGBYTE)menuItem->Tag;
                BuildMenuJoystickSelection();
        }
}

// The same for joystick 2.
void TForm1::SelectJoystick2Click(TObject* Sender)
{
        TMenuItem* menuItem = (TMenuItem*)Sender;

        if (menuItem->Tag == -1 || (menuItem->Tag != machine.joystick2Controller && menuItem->Tag != machine.joystick1Controller))
        {
                machine.joystick2Controller = (CFGBYTE)menuItem->Tag;
                BuildMenuJoystickSelection();
        }
}

// Control > Switch On Memotech Memocalc / Z80 Assembler: enabled when
// the hardware has them, checked when switched on.
void TForm1::BuildMemotechInterfaceSelection()
{
        Form1->SwitchOnZ80Assembler->Enabled = zx81.z80Assembler == 0 ? false : true;
        Form1->SwitchOnMemocalc->Enabled     = zx81.memocalc     == 0 ? false : true;

        Form1->SwitchOnZ80Assembler->Checked = zx81.z80AssemblerOn == 0 ? false : true;
        Form1->SwitchOnMemocalc->Checked     = zx81.memocalcOn     == 0 ? false : true;
}
// Options > Beeper Sound
void TForm1::Sound1Click(TObject*)
{
        Sound1->Checked = !Sound1->Checked;
        zx81.vsyncsound = Sound1->Checked;
}

// View > Border Size: checks 'item' (only), sets the border and rebuilds
// the display for it.
static void SelectBorder(TForm1* f, TMenuItem* item, int size)
{
        TMenuItem* all[] = { f->None1, f->Small1, f->Normal1, f->Large1, f->FullImage1 };
        for (TMenuItem* m : all)
                if (m != item) m->Checked = false;
        if (item->Checked) return;
        item->Checked = true;
        emulator.bordersize = (CFGBYTE)size;  // BORDERNONE ... BORDERFULL
        AccurateInit(true);
}

void TForm1::None1Click(TObject*)      { SelectBorder(this, None1, BORDERNONE); }  // View > Border Size > None (256x192)
void TForm1::Small1Click(TObject*)     { SelectBorder(this, Small1, BORDERSMALL); }  // View > Border Size > Small (264x200)
void TForm1::Normal1Click(TObject*)    { SelectBorder(this, Normal1, BORDERNORMAL); }  // View > Border Size > Normal (320x240)
void TForm1::Large1Click(TObject*)     { SelectBorder(this, Large1, BORDERLARGE); }  // View > Border Size > Large (400x300)
void TForm1::FullImage1Click(TObject*) { SelectBorder(this, FullImage1, BORDERFULL); }  // View > Border Size > Full Frame (414x313)

// Window zoom: the GUI sizes the window from the checked item.
static void SelectZoom(TForm1* f, TMenuItem* item)
{
        TMenuItem* all[] = { f->N1001, f->N2001, f->N3001, f->N4001, f->UserDefined1 };
        for (TMenuItem* m : all) m->Checked = (m == item);
}

// User Defined zoom: the window becomes freely sizeable (the GUI keeps its
// current size).
void TForm1::UserDefined1Click(TObject*) { SelectZoom(this, UserDefined1); }

// Esc: full screen on/off (upstream: FormKeyPress with VK_ESCAPE).
void TForm1::ZoomFullScreenClick(TObject*) { FullScreen = !FullScreen; }

void TForm1::N1001Click(TObject*) { SelectZoom(this, N1001); }  // View > Zoom > 100%
void TForm1::N2001Click(TObject*) { SelectZoom(this, N2001); }  // View > Zoom > 200%
void TForm1::N3001Click(TObject*) { SelectZoom(this, N3001); }  // View > Zoom > 300% (added by the port)

// Options > Ports > Timex TS2050 (main_.cpp).
void TForm1::TS20501Click(TObject*)
{
        SerialConfig->ShowModal();
}

// Options > Ports > Centronics Printer Port
void TForm1::PrinterPortClick(TObject*)
{
        ParallelPort->ShowModal();
}

// Tools > BASIC Listing (main_.cpp).
void TForm1::BasicListerOptionClick(TObject*)
{
        BasicListerOption->Checked = !BasicListerOption->Checked;
        if (BasicListerOption->Checked)
        {
                BasicLister->Show();
        }
        else
        {
                BasicLister->Close();
        }
}

// Tools > Sound Output (main_.cpp).
void TForm1::SoundOutput1Click(TObject*)
{
        SoundOutput1->Checked = !SoundOutput1->Checked;
        if (SoundOutput1->Checked) SoundOutput->Show();
        else SoundOutput->Close();
}

// Tools > Live Memory View (main_.cpp).
void TForm1::LiveMemoryOverviewClick(TObject*)
{
        LiveMemoryOverview->Checked = !LiveMemoryOverview->Checked;
        if (LiveMemoryOverview->Checked)
        {
                LiveMemoryWindow->Show();
        }
        else
        {
                LiveMemoryWindow->Hide();
        }
}

// Tools > Debugger (main_.cpp).
void TForm1::DebugWinClick(TObject*)
{
        DebugWin->Checked = !DebugWin->Checked;
        if (DebugWin->Checked)
        {
                Dbg->Show();
        }
        else
        {
                Dbg->Close();
        }
}

// View > ZX Printer (main_.cpp).
void TForm1::ViewPrinterClick(TObject*)
{
        ViewPrinter->Checked = !ViewPrinter->Checked;

        if (ViewPrinter->Checked)
        {
                PCAllKeysUp();
                ZXPrinter->Show();
        }
        else    ZXPrinter->Close();
}

// File > Drives... (main_.cpp): shows/hides the Drives window.
void TForm1::DiskDrives1Click(TObject*)
{
        DiskDrives1->Checked = !DiskDrives1->Checked;
        if (DiskDrives1->Checked) P3Drive->Show();
        else P3Drive->Close();
}

// Options > Ports > Interface 1 (main_.cpp).
void TForm1::Interface1PortsClick(TObject*)
{
        IF1->ShowModal();
}
void TForm1::N4001Click(TObject*) { SelectZoom(this, N4001); }  // View > Zoom > 400%

// Options > Tape > Source > TZX Manager
void TForm1::InTZXManagerClick(TObject*)
{
        InWaveLoader->Checked = false;
        InTZXManager->Checked = true;
        emulator.TZXin = 1;
}

// Options > Tape > Source > Wave Loader
void TForm1::InWaveLoaderClick(TObject*)
{
        InWaveLoader->Checked = true;
        InTZXManager->Checked = false;
        emulator.TZXin = 0;
}

// Options > Tape > Destination > TZX Manager
void TForm1::OutTZXManagerClick(TObject*)
{
        OutWaveLoader->Checked = false;
        OutTZXManager->Checked = true;
        OutAudioOut->Checked = false;
        emulator.TZXout = 1;
        emulator.audioout = 0;
}

// Options > Tape > Destination > Wave Loader
void TForm1::OutWaveLoaderClick(TObject*)
{
        OutWaveLoader->Checked = true;
        OutAudioOut->Checked = false;
        OutTZXManager->Checked = false;
        emulator.audioout = 0;
        emulator.TZXout = 0;
}

// Options menu: show/hide the option forms (main_.cpp).
void TForm1::Hardware1Click(TObject*)
{
        if (!Hardware1->Checked)
        {
                PCAllKeysUp();
                HW->Show();
                Hardware1->Checked = true;
        }
        else if (!HW->Apply->Enabled)
        {
                HW->Close();
                Hardware1->Checked = false;
        }
        else
                ShowMessage("Changes pending on Hardware Dialog");
}

// Options > Keyboard...
void TForm1::Keyboard1Click(TObject*)
{
        PCAllKeysUp();
        if (Keyboard1->Checked)
        {
                Kb->Close();
                Keyboard1->Checked = false;
        }
        else
        {
                Kb->Show();
                Keyboard1->Checked = true;
        }
}

// Tools > Tape Manager...
void TForm1::TZXManClick(TObject*)
{
        // main_.cpp
        if (TZXMan->Checked)
        {
                TZX->Close();
                TZXMan->Checked = false;
        }
        else
        {
                TZX->Show();
                TZXMan->Checked = true;
        }
}

// Options > Sound...
void TForm1::Midi1Click(TObject*)
{
        if (Midi1->Checked)
        {
                MidiForm->Close();
                Midi1->Checked = false;
        }
        else
        {
                PCAllKeysUp();
                MidiForm->Show();
                Midi1->Checked = true;
        }
}

static std::vector<AnsiString> FolderEntries(const AnsiString& path);
static TMenuItem* AddMenuItem(TForm1* form, TMenuItem* parent, const AnsiString& caption);

/* ------------------------------------------- View > Annotations (main_.cpp) */

// Each annotation's menu picture: the colour it paints the display with
// (zx81.cpp), with a tick when on (upstream's image list).  The ZX81
// colour numbers are those of the display palette.
static const int ColourIndex_Tick = 16;

// The MenuImage hook: a 16x16 swatch of the item's colour (ImageIndex
// bits 0-3), framed, with a tick if bit 4 (ColourIndex_Tick) is set.
static bool AnnotationImage(TMenuItem* item, unsigned int* pixels)
{
        int colour = item->ImageIndex & 15;
        bool bright = colour & 8;
        unsigned int level = bright ? 0xFF : 0xC0;
        unsigned int rgb = ((colour & 2) ? level << 16 : 0) | ((colour & 4) ? level << 8 : 0) | ((colour & 1) ? level : 0);
        for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++)
                {
                        bool edge = x == 1 || x == 14 || y == 1 || y == 14;
                        bool inside = x > 1 && x < 14 && y > 1 && y < 14;
                        pixels[y * 16 + x] = edge ? 0x606060 : inside ? rgb : 0xFFFFFF;
                }
        if (item->ImageIndex & ColourIndex_Tick)
        {
                // A tick in black or white, whichever shows on the colour.
                unsigned int ink = (colour == 0 || colour == 1 || colour == 2 || colour == 9) ? 0xFFFFFF : 0x000000;
                static const int tick[][2] = { {4,8},{5,9},{6,10},{7,9},{8,8},{9,7},{10,6},{11,5},
                                               {4,9},{5,10},{6,11},{7,10},{8,9},{9,8},{10,7},{11,6} };
                for (const auto& p : tick) pixels[p[1] * 16 + p[0]] = ink;
        }
        return true;
}

// Gives each annotation item its colour and installs AnnotationImage.
static void SetAnnotationColours(TForm1* f)
{
        struct { TMenuItem* item; int colour; } colours[] = {
                { f->HorizontalSyncPulse, 1 },                         // Blue
                { f->VerticalSyncPulse, 2 },                           // Red
                { f->RomDisplayDriver, 10 },                           // BrightRed
                { f->BackPorch, 9 },                                   // BrightBlue
                { f->NonMaskableInterruptResponse, 3 },                // Magenta
                { f->NonMaskableInterruptResponseWaitStates, 11 },     // BrightMagenta
                { f->NonMaskableInterruptServiceRoutine, 4 },          // Green
                { f->NonMaskableInterruptServiceRoutineRecursion, 12 },// BrightGreen
                { f->MaskableInterruptResponse, 5 },                   // Cyan
                { f->MaskableInterruptServiceRoutine, 13 },            // BrightCyan
                { f->InstructionStraddlingNMI, 6 },                    // Yellow
                { f->InstructionStraddlingNMIWaitStates, 14 },         // BrightYellow
                { f->Z80Halted, 7 },                                   // White
                { f->UserProgramInstructionStartPositions, 6 },        // Yellow
        };
        for (auto& c : colours) c.item->ImageIndex = c.colour;
        MenuImage = AnnotationImage;
}

// An annotation item's tick follows its Checked state (main_.cpp).
void TForm1::UpdateAnnotationImage(TMenuItem* item)
{
        item->ImageIndex = item->Checked? item->ImageIndex | ColourIndex_Tick : item->ImageIndex & ~ColourIndex_Tick;
}

// All annotation items' ticks.
void TForm1::UpdateAnnotationImages()
{
        UpdateAnnotationImage(HorizontalSyncPulse);
        UpdateAnnotationImage(VerticalSyncPulse);
        UpdateAnnotationImage(RomDisplayDriver);
        UpdateAnnotationImage(BackPorch);
        UpdateAnnotationImage(NonMaskableInterruptResponse);
        UpdateAnnotationImage(NonMaskableInterruptResponseWaitStates);
        UpdateAnnotationImage(NonMaskableInterruptServiceRoutine);
        UpdateAnnotationImage(NonMaskableInterruptServiceRoutineRecursion);
        UpdateAnnotationImage(MaskableInterruptResponse);
        UpdateAnnotationImage(MaskableInterruptServiceRoutine);
        UpdateAnnotationImage(InstructionStraddlingNMI);
        UpdateAnnotationImage(InstructionStraddlingNMIWaitStates);
        UpdateAnnotationImage(Z80Halted);
        UpdateAnnotationImage(UserProgramInstructionStartPositions);
}

// The checked annotations into the emulator's colourisation switches.
void TForm1::UpdateEmulatorAnnotationSettings()
{
        emulator.ColouriseHorizontalSyncPulse = HorizontalSyncPulse->Checked;
        emulator.ColouriseVerticalSyncPulse = VerticalSyncPulse->Checked;
        emulator.ColouriseRomDisplayDriver = RomDisplayDriver->Checked;
        emulator.ColouriseBackPorch = BackPorch->Checked;
        emulator.ColouriseNonMaskableInterruptResponse = NonMaskableInterruptResponse->Checked;
        emulator.ColouriseNonMaskableInterruptResponseWaitStates = NonMaskableInterruptResponseWaitStates->Checked;
        emulator.ColouriseNonMaskableInterruptServiceRoutine = NonMaskableInterruptServiceRoutine->Checked;
        emulator.ColouriseNonMaskableInterruptServiceRoutineRecursion = NonMaskableInterruptServiceRoutineRecursion->Checked;
        emulator.ColouriseMaskableInterruptResponse = MaskableInterruptResponse->Checked;
        emulator.ColouriseMaskableInterruptServiceRoutine = MaskableInterruptServiceRoutine->Checked;
        emulator.ColouriseInstructionStraddlingNMI = InstructionStraddlingNMI->Checked;
        emulator.ColouriseInstructionStraddlingNMIWaitStates = InstructionStraddlingNMIWaitStates->Checked;
        emulator.ColouriseZ80Halted = Z80Halted->Checked;
        emulator.ColouriseUserProgramInstructionStartPositions = UserProgramInstructionStartPositions->Checked;
}

// Annotations exist for the ZX80/ZX81 family only, and some need a ROM
// the annotator knows: enables (or disables and clears) the items.
void TForm1::EnableAnnotationOptions()
{
        BOOL enableOption = (emulator.machine != MACHINEZX97LE && emulator.machine != MACHINESPECTRUM && emulator.machine != MACHINEACE);
        BOOL annotatableROM = IsAnnotatableROM();

        SelectAllColourisations->Enabled = enableOption;
        DeselectAllColourisations->Enabled = enableOption;

        if (!enableOption)
        {
                HorizontalSyncPulse->Checked = false;
                VerticalSyncPulse->Checked = false;
                RomDisplayDriver->Checked = false;
                Z80Halted->Checked = false;
                MaskableInterruptResponse->Checked = false;
                MaskableInterruptServiceRoutine->Checked = false;
        }
        else if (!annotatableROM)
        {
                RomDisplayDriver->Checked = false;
                MaskableInterruptServiceRoutine->Checked = false;
        }

        HorizontalSyncPulse->Enabled = enableOption;
        VerticalSyncPulse->Enabled = enableOption;
        RomDisplayDriver->Enabled = enableOption && annotatableROM;
        Z80Halted->Enabled = enableOption;
        MaskableInterruptResponse->Enabled = enableOption;
        MaskableInterruptServiceRoutine->Enabled = enableOption && annotatableROM;

        enableOption = enableOption && (emulator.machine != MACHINEZX80);
        BackPorch->Enabled = enableOption;
        NonMaskableInterruptResponse->Enabled = enableOption;
        NonMaskableInterruptResponseWaitStates->Enabled = enableOption;
        NonMaskableInterruptServiceRoutine->Enabled = enableOption && annotatableROM;
        NonMaskableInterruptServiceRoutineRecursion->Enabled = enableOption && annotatableROM;
        InstructionStraddlingNMI->Enabled = enableOption;
        InstructionStraddlingNMIWaitStates->Enabled = enableOption;
        UserProgramInstructionStartPositions->Enabled = enableOption;

        if (!enableOption)
        {
                BackPorch->Checked = false;
                NonMaskableInterruptResponse->Checked = false;
                NonMaskableInterruptResponseWaitStates->Checked = false;
                NonMaskableInterruptServiceRoutine->Checked = false;
                NonMaskableInterruptServiceRoutineRecursion->Checked = false;
                InstructionStraddlingNMI->Checked = false;
                InstructionStraddlingNMIWaitStates->Checked = false;
                UserProgramInstructionStartPositions->Checked = false;
        }
        else if (!annotatableROM)
        {
                NonMaskableInterruptServiceRoutine->Checked = false;
                NonMaskableInterruptServiceRoutineRecursion->Checked = false;
        }

        UpdateEmulatorAnnotationSettings();
        UpdateAnnotationImages();
}

// View > Annotations > Select All Colourisations
void TForm1::SelectAllColourisationsClick(TObject*)
{
        BOOL selectOption = (emulator.machine != MACHINEZX97LE && emulator.machine != MACHINESPECTRUM && emulator.machine != MACHINEACE);
        BOOL annotatableROM = IsAnnotatableROM();

        HorizontalSyncPulse->Checked = selectOption;
        VerticalSyncPulse->Checked = selectOption;
        RomDisplayDriver->Checked = selectOption && annotatableROM;
        MaskableInterruptResponse->Checked = selectOption;
        MaskableInterruptServiceRoutine->Checked = selectOption && annotatableROM;
        Z80Halted->Checked = selectOption;

        selectOption = selectOption && (emulator.machine != MACHINEZX80);

        BackPorch->Checked = selectOption;
        NonMaskableInterruptResponse->Checked = selectOption;
        NonMaskableInterruptResponseWaitStates->Checked = selectOption;
        NonMaskableInterruptServiceRoutine->Checked = selectOption;
        NonMaskableInterruptServiceRoutineRecursion->Checked = selectOption;
        InstructionStraddlingNMI->Checked = selectOption;
        InstructionStraddlingNMIWaitStates->Checked = selectOption;
        UserProgramInstructionStartPositions->Checked = selectOption;

        UpdateEmulatorAnnotationSettings();
        UpdateAnnotationImages();
}

// View > Annotations > Deselect All Colourisations
void TForm1::DeselectAllColourisationsClick(TObject*)
{
        for (TMenuItem* item : { HorizontalSyncPulse, VerticalSyncPulse, RomDisplayDriver, BackPorch,
                                 NonMaskableInterruptResponse, NonMaskableInterruptResponseWaitStates,
                                 NonMaskableInterruptServiceRoutine, NonMaskableInterruptServiceRoutineRecursion,
                                 MaskableInterruptResponse, MaskableInterruptServiceRoutine,
                                 InstructionStraddlingNMI, InstructionStraddlingNMIWaitStates,
                                 Z80Halted, UserProgramInstructionStartPositions })
                item->Checked = false;

        UpdateEmulatorAnnotationSettings();
        UpdateAnnotationImages();
}

// The single annotations: toggle, tell the emulator, tick the picture.
#define ANNOTATION_CLICK(Item) \
        void TForm1::Item##Click(TObject*) \
        { \
                Item->Checked = !Item->Checked; \
                emulator.Colourise##Item = Item->Checked; \
                UpdateAnnotationImage(Item); \
        }
ANNOTATION_CLICK(HorizontalSyncPulse)
ANNOTATION_CLICK(VerticalSyncPulse)
ANNOTATION_CLICK(RomDisplayDriver)
ANNOTATION_CLICK(BackPorch)
ANNOTATION_CLICK(NonMaskableInterruptResponse)
ANNOTATION_CLICK(NonMaskableInterruptResponseWaitStates)
ANNOTATION_CLICK(NonMaskableInterruptServiceRoutine)
ANNOTATION_CLICK(NonMaskableInterruptServiceRoutineRecursion)
ANNOTATION_CLICK(MaskableInterruptResponse)
ANNOTATION_CLICK(MaskableInterruptServiceRoutine)
ANNOTATION_CLICK(InstructionStraddlingNMI)
ANNOTATION_CLICK(InstructionStraddlingNMIWaitStates)
ANNOTATION_CLICK(Z80Halted)
ANNOTATION_CLICK(UserProgramInstructionStartPositions)
#undef ANNOTATION_CLICK

/* ------------------------ View > Gather Windows / Bring to Front (main_.cpp) */

// Places 'form' at x, y (unless -1) and, if it is shown, steps x, y on
// by 20 for the next one and brings it to the front.
static void MoveWindow(TForm* form, int& x, int& y)
{
        if (x != -1 && y != -1)
        {
                form->Left = x;
                form->Top = y;

                if (form->Visible)
                {
                        x += 20;
                        y += 20;
                }
        }

        form->BringToFront();
}

// All the tool windows, cascaded from l, t (or just raised: -1).
static void MoveWindows(int l = -1, int t = -1)
{
        MoveWindow(Dbg, l, t);
        MoveWindow(MemoryWindow, l, t);
        MoveWindow(SymbolBrowser, l, t);
        MoveWindow(SoundOutput, l, t);
        MoveWindow(TZX, l, t);
        MoveWindow(WavLoad, l, t);
        MoveWindow(Speed, l, t);
        MoveWindow(Artifacts, l, t);
        MoveWindow(Keyboard, l, t);
        MoveWindow(FSSettings, l, t);
        MoveWindow(ZXPrinter, l, t);
        MoveWindow(MidiForm, l, t);
        MoveWindow(MemSave, l, t);
        MoveWindow(SerialConfig, l, t);
        MoveWindow(IF1, l, t);
        MoveWindow(HistoryBox, l, t);
        MoveWindow(ParallelPort, l, t);
        MoveWindow(Kb, l, t);
        MoveWindow(ZipFile, l, t);
        MoveWindow(P3Drive, l, t);
        MoveWindow(CreateHDF, l, t);
        MoveWindow(HW, l, t);
        MoveWindow(LiveMemoryWindow, l, t);
        MoveWindow(ProfilePlot, l, t);
        MoveWindow(Profiler, l, t);
        MoveWindow(BasicLister, l, t);
}

// View > Gather Windows
void TForm1::GatherWindows1Click(TObject*)
{
        // Port: the main window stays where it is (the GUI owns it);
        // the others gather from its middle, 20 pixels apart.
        int l = Left + Width / 2;
        int t = Top + Height / 2;
        MoveWindows(l, t);
}

// View > Bring Windows to Front
void TForm1::BringWindowsToFrontClick(TObject*)
{
        MoveWindows();
}

/* ------------------------------------ Options > Configuration (main_.cpp) */

// The configurations are .ini files in the settings folder (emulator.configpath);
// EightyOne.ini is the current settings.
bool Restart = false;   // EightyOne.cpp: start again after closing

// Hides the items of 'parent' after the first 'keep' (the fixed ones).
static void RemoveMenuItems(TForm1* form, TMenuItem* parent, int keep)
{
        // The VCL deletes the items; here they are hidden (the menu bar may
        // still hold them until it is rebuilt).
        int n = 0;
        for (TComponent* c : form->Components)
        {
                TMenuItem* item = dynamic_cast<TMenuItem*>(c);
                if (!item || item->Parent != parent) continue;
                if (n++ >= keep)
                {
                        item->Visible = false;
                        item->Parent = NULL;
                }
        }
}

// Options > Configuration: an item per saved configuration (.ini in the
// configurations folder) to load, and one to delete under Delete.
void TForm1::BuildConfigMenu()
{
        RemoveMenuItems(this, Config1, 4);
        RemoveMenuItems(this, DeleteConfigurations, 2);

        int deletable = 0;
        for (const AnsiString& FileName : FolderEntries(emulator.configpath))
        {
                AnsiString Extension = FileNameGetExt(FileName);

                if (Extension == ".INI" && !FileName.Pos("&"))
                {
                        TMenuItem* NewItem = AddMenuItem(this, Config1, RemoveExt(FileName));
                        NewItem->OnClick = [this](TObject* s) { ConfigItem1Click(s); };

                        if (FileName != "EightyOne.ini")
                        {
                                TMenuItem* DeleteItem = AddMenuItem(this, DeleteConfigurations, RemoveExt(FileName));
                                DeleteItem->OnClick = [this](TObject* s) { DeleteConfigItem1Click(s); };
                                deletable++;
                        }
                }
        }

        DeleteConfigurations->Enabled = deletable > 0;
        DeleteAll->Enabled = deletable > 0;
}

// Options > Configuration > Save Configuration
void TForm1::SaveCurrentConfigClick(TObject*)
{
        AnsiString FileName;

        SaveConfigDialog->FileName="";
        SaveConfigDialog->InitialDir=emulator.configpath;

        if (!SaveConfigDialog->Execute()) return;

        FileName=SaveConfigDialog->FileName;
        if (FileNameGetExt(FileName) != ".INI")
                FileName=FileName+".ini";

        {
                TIniFile ini(FileName);
                SaveFormSettings(&ini);
        }

        BuildConfigMenu();
}

// Options > Configuration > ConfigItem
void TForm1::ConfigItem1Click(TObject* Sender)
{
        AnsiString ConfigName = StringReplace(((TMenuItem*)Sender)->Caption, "&", "", TReplaceFlags() << rfReplaceAll);
        LoadIniFile(AnsiString(emulator.configpath) + ConfigName + ".ini");
}

// Loads a configuration: the forms' settings from 'FileName', the
// hardware applied, then a hard reset.
void TForm1::LoadIniFile(AnsiString FileName)
{
        {
                TIniFile ini(FileName);
                LoadFormSettings(&ini);
        }

        const bool disableResetStatus = false;
        HW->UpdateHardwareSettings(disableResetStatus);

        HardReset1Click(NULL);
}

// Options > Configuration > Delete Configurations > DeleteConfigItem1
void TForm1::DeleteConfigItem1Click(TObject* Sender)
{
        AnsiString name = StringReplace(((TMenuItem*)Sender)->Caption, "&", "", TReplaceFlags() << rfReplaceAll);
        remove((AnsiString(emulator.configpath) + name + ".ini").c_str());
        BuildConfigMenu();
}

// Options > Configuration > Delete Configurations > Delete All
void TForm1::DeleteAllClick(TObject*)
{
        for (const AnsiString& FileName : FolderEntries(emulator.configpath))
        {
                if (FileNameGetExt(FileName) == ".INI" && !FileName.Pos("&") && FileName != "EightyOne.ini")
                        remove((AnsiString(emulator.configpath) + FileName).c_str());
        }
        BuildConfigMenu();
}

// Options > Configuration > Reset To Default Settings
void TForm1::ResetToDefaultSettingsClick(TObject*)
{
        // Upstream deletes EightyOne.ini and starts again: closing then
        // does not save the settings (eo::Shutdown), and the program
        // starts itself again (app.cpp).
        remove(emulator.inipath);
        Restart = true;
        CloseRequested = true;
}

/* ----------------------------------------------- main_.cpp menu handlers */

// A menu item whose upstream handler is not ported: says so, naming the
// item ('handler' is the handler's name, e.g. "Foo1Click").
void TForm1::NotPorted(const char* handler)
{
        // The caption of the item that was chosen, for the message.
        AnsiString what = handler;
        for (TComponent* c : Components)
        {
                TMenuItem* m = dynamic_cast<TMenuItem*>(c);
                if (m && AnsiString(handler) == m->Name + "Click")
                {
                        what = StringReplace(m->Caption, "&", "", TReplaceFlags() << rfReplaceAll);
                        break;
                }
        }
        ShowMessage("\"" + what + "\" is not available in EightyOne+ yet.");
}

// File > Open Tape...
void TForm1::InsertTape1Click(TObject*)
{
        AnsiString Extension, Filename;
        int stopped = emulation_stop;
        emulation_stop = true;
        PCAllKeysUp();

        if (!OpenTape1->Execute())
        {
                emulation_stop = stopped;
                return;
        }

        Filename = OpenTape1->FileName;
        Extension = FileNameGetExt(Filename);
        if (Extension == ".ZIP")
        {
                Filename = ZipFile->ExpandZIP(Filename, OpenTape1->Filter);
                if (Filename == "") { emulation_stop = stopped; return; }
                Extension = FileNameGetExt(Filename);
        }

        if (Extension == ".WAV" || Extension == ".CSW")
        {
                WavLoad->LoadFile(Filename);
                InWaveLoaderClick(NULL);
                OutWaveLoaderClick(NULL);
        }

        if (Extension == ".TZX" || Extension == ".T81" || Extension == ".TAP" || Extension == ".P"
            || Extension == ".81" || Extension == ".P81" || Extension == ".80" || Extension == ".O"
            || Extension == ".A83" || Extension == ".B80" || Extension == ".B81" || Extension == ".B82"
            || Extension == ".TXT" || Extension == ".BAS")
        {
                TZX->StopBtnClick(NULL);
                TZX->OpenDialog->FileName = Filename;
                TZX->LoadFile(Filename, false);
                TZX->UpdateTable(true);
                InTZXManagerClick(NULL);
                OutTZXManagerClick(NULL);
                loadFileSymbolsProxy(Filename.c_str());
        }

        emulation_stop = stopped;
}

// File > Save Tape...
void TForm1::CloseTape1Click(TObject* Sender)
{
        PCAllKeysUp();
        if (OutTZXManager->Checked) TZX->Save1Click(Sender);
        if (OutWaveLoader->Checked) WavLoad->SaveWav1Click(Sender);
}

// File > New Tape
void TForm1::NewTape1Click(TObject* Sender)
{
        PCAllKeysUp();
        if (OutTZXManager->Checked) TZX->NewTZXClick(Sender);
        if (OutWaveLoader->Checked) WavLoad->NewWav1Click(Sender);
}

// File > Load Snapshot...
void TForm1::LoadSnapshot1Click(TObject*)
{
        int stopped = emulation_stop;
        AnsiString Path, Ext;

        if (emulator.machine == MACHINEACE)
        {
                LoadSnapDialog->Filter = ".ACE Snapshot|*.ace|Compressed Snapshot|*.zip|All Snapshot Files|*.ace;*.sna;*.z80;*.z81;*.zip";
                LoadSnapDialog->DefaultExt = "ACE";
        }
        else if (emulator.machine == MACHINESPECTRUM)
        {
                LoadSnapDialog->Filter = "Spectrum Snapshots|*.z80;*.sna|.Z80 Snapshot|*.z80|.SNA Snapshot|*.sna|Compressed Snapshot|*.zip|All Snapshot Files|*.ace;*.sna;*.z80;*.z81;*.zip";
                LoadSnapDialog->DefaultExt = "Z80";
        }
        else
        {
                LoadSnapDialog->Filter = ".Z81 Snapshot|*.z81|Compressed Snapshot|*.zip|All Snapshot Files|*.ace;*.sna;*.z80;*.z81;*.zip";
                LoadSnapDialog->DefaultExt = "Z81";
        }

        if (!LoadSnapDialog->Execute()) return;
        Path = LoadSnapDialog->FileName;
        Ext = FileNameGetExt(Path);
        if (Ext == ".ZIP")
        {
                Path = ZipFile->ExpandZIP(Path, LoadSnapDialog->Filter);
                if (Path == "") return;
                Ext = FileNameGetExt(Path);
        }

        emulation_stop = 1;
        Sound.InitDevices();
        if (BasicLister->ListerAvailable()) BasicLister->Clear();

        if ((Ext == ".Z81") || (Ext == ".ACE")) load_snap(Path.c_str());
        if (Ext == ".Z80") spec_load_z80(Path.c_str());
        if (Ext == ".SNA") spec_load_sna(Path.c_str());

        emulation_stop = stopped;
        Dbg->UpdateVals();
}

// File > Save Snapshot...
void TForm1::SaveSnapshot1Click(TObject*)
{
        AnsiString Path, Ext;
        int stopped = emulation_stop;
        emulation_stop = 1;

        if (emulator.machine == MACHINEACE)
        {
                SaveSnapDialog->Filter = ".ACE Snapshot|*.ace";
                SaveSnapDialog->DefaultExt = "ACE";
        }
        else if (emulator.machine == MACHINESPECTRUM)
        {
                SaveSnapDialog->Filter = ".Z80 Snapshot|*.z80|.SNA Snapshot|*.sna";
                SaveSnapDialog->DefaultExt = "Z80";
        }
        else
        {
                SaveSnapDialog->Filter = ".Z81 Snapshot|*.z81";
                SaveSnapDialog->DefaultExt = "Z81";
        }

        if (!SaveSnapDialog->Execute())
        {
                emulation_stop = stopped;
                return;
        }

        Path = SaveSnapDialog->FileName;
        Ext = FileNameGetExt(Path);
        if (Ext.IsEmpty())              // the VCL adds DefaultExt
        {
                Path = Path + "." + SaveSnapDialog->DefaultExt.LowerCase();
                Ext = FileNameGetExt(Path);
        }
        if ((Ext == ".Z81") || (Ext == ".ACE")) save_snap(Path.c_str());
        if (Ext == ".Z80") spec_save_z80(Path.c_str());
        if (Ext == ".SNA") spec_save_sna(Path.c_str());

        emulation_stop = stopped;
}

// File > Load Memory Block
void TForm1::LoadMemoryBlock1Click(TObject*)
{
        MemSave->LoadMem();
}

// File > Save Memory Block
void TForm1::SaveMemoryBlock1Click(TObject*)
{
        MemSave->SaveMem();
}

// main_.cpp
void TForm1::SaveScreenshot1Click(TObject*)
{
        AnsiString Extension, Filename;
        FILE *f;

        SaveScrDialog->Filter = "Windows Bitmap (.bmp)|*.bmp";

        if (emulator.machine==MACHINESPECTRUM)
                SaveScrDialog->Filter += "|Spectrum Screen (.scr)|*.scr";

        if (!SaveScrDialog->Execute()) return;

        Filename=SaveScrDialog->FileName;
        Extension=FileNameGetExt(Filename);

        switch(SaveScrDialog->FilterIndex)
        {
        case 1:
                if (Extension!=".BMP") Filename += ".bmp";
                if (!SaveScreenShot(Filename.c_str())) ShowMessage("Could not save the screenshot to\n" + Filename);
                break;

        case 2:
                if (Extension!=".SCR") Filename += ".scr";
                f=fopen(Filename.c_str(), "wb");
                if (f)
                {
                        int i;

                        for(i=0;i<6912;i++)
                                fputc(spec48_getbyte(16384+i),f);
                        fclose(f);
                }
                break;
        default:
                break;
        }
}

// File > Exit
void TForm1::Exit1Click(TObject*)
{
        CloseRequested = true;          // the GUI closes the window
}

// View > Inverse Video
void TForm1::InverseVideoClick(TObject* Sender)
{
        InverseVideo->Checked = !InverseVideo->Checked;
        emulator.inverse = (CFGBYTE)(1 - emulator.inverse);
        if (Sender) Artifacts->TrackBarChange(NULL);
}

// View > Status Bar
void TForm1::StatusBar2Click(TObject*)
{
        StatusBar1->Visible = !StatusBar1->Visible;
        StatusBar2->Checked = StatusBar1->Visible;
}

// View > Show Splash Screen
void TForm1::EnableSplashScreenClick(TObject*)
{
        EnableSplashScreen->Checked = !EnableSplashScreen->Checked;
        ShowSplash = EnableSplashScreen->Checked;
}

// Control > Soft Reset (RESET Line)
void TForm1::ResetZX811Click(TObject*)
{
        int initialStopState = emulation_stop;

        rzx_close();
        PCAllKeysUp();
        emulation_stop = 1;
        z80_reset();
        if (machine.aytype == AY_TYPE_SINCLAIR) Sound.AYReset();
        InitialiseChroma();
        DisableSpectra();
        if (machine.reset) machine.reset();
        emulation_stop = initialStopState;
        DebugUpdate();
        if (BasicLister->ListerAvailable()) BasicLister->Clear();
}

// Control > Hard Reset (Power Cycle)
void TForm1::HardReset1Click(TObject*)
{
        int initialStopState = emulation_stop;

        rzx_close();
        emulation_stop = 1;
        z80_reset();
        AccurateInit(false);
        machine.initialise();
        Sound.InitDevices();
        emulation_stop = initialStopState;
        Dbg->Reset();
        DebugUpdate();
        if (BasicLister->ListerAvailable()) BasicLister->Clear();
}

// Control > Pause
void TForm1::PauseZX81Click(TObject*)
{
        emulation_stop = !emulation_stop;
        Dbg->UpdateVals();
}

// Control > NMI
void TForm1::GenerateNMI1Click(TObject*)
{
        nmiOccurred = 1;
}

// main_.cpp: the controller lists enabled for the joystick interface
// (joystick 2 only with a twin interface), the chosen controllers applied.
void TForm1::UpdateJoystickMenuOptions()
{
        bool joystickInterfaceSelected     = (machine.joystickInterfaceType != JOYSTICK_NONE);
        bool twinJoystickInterfaceSelected = (machine.joystickInterfaceType == JOYSTICK_INTERFACE2 || machine.joystickInterfaceType == JOYSTICK_TIMEX);

        SelectJoystick1->Enabled = joystickInterfaceSelected;
        SelectJoystick2->Enabled = twinJoystickInterfaceSelected;

        SetJoystick1Controller(machine.joystick1Controller);
        SetJoystick2Controller(machine.joystick2Controller);

        bool joystick1MappedToGameController = (machine.joystick1Controller >= 0);
        bool joystick1Available = (joystickInterfaceSelected && (joystick1MappedToGameController || emulator.UseNumericPadForJoystick1 != 0));
        ConnectJoystick1->Enabled = joystick1Available;
        ConnectJoystick1->Checked = machine.joystick1Connected;
        EnableJoystick1AutoFire->Enabled = machine.joystick1Connected;
        EnableJoystick1AutoFire->Checked = machine.joystick1AutoFireEnabled;

        bool joystick2MappedToGameController = (machine.joystick2Controller >= 0);
        bool joystick2Available = (twinJoystickInterfaceSelected && (joystick2MappedToGameController || emulator.UseNumericPadForJoystick2 != 0));
        ConnectJoystick2->Enabled = joystick2Available;
        ConnectJoystick2->Checked = machine.joystick2Connected;
        EnableJoystick2AutoFire->Enabled = machine.joystick2Connected;
        EnableJoystick2AutoFire->Checked = machine.joystick2AutoFireEnabled;
}

// Control > Connect Joystick 1
void TForm1::ConnectJoystick1Click(TObject*)
{
        ConnectJoystick1->Checked = !ConnectJoystick1->Checked;
        machine.joystick1Connected = ConnectJoystick1->Checked;
        if (machine.joystick2Controller < 0) machine.joystick2Connected = 0;
        UpdateJoystickMenuOptions();
        HW->UpdateSinclairJoystickKeys();
}

// Control > Connect Joystick 2
void TForm1::ConnectJoystick2Click(TObject*)
{
        ConnectJoystick2->Checked = !ConnectJoystick2->Checked;
        machine.joystick2Connected = ConnectJoystick2->Checked;
        if (machine.joystick1Controller < 0) machine.joystick1Connected = 0;
        UpdateJoystickMenuOptions();
        HW->UpdateSinclairJoystickKeys();
}

// Control > Switch On Joystick 1 Auto-Fire
void TForm1::EnableJoystick1AutoFireClick(TObject*)
{
        EnableJoystick1AutoFire->Checked = !EnableJoystick1AutoFire->Checked;
        machine.joystick1AutoFireEnabled = EnableJoystick1AutoFire->Checked;
}

// Control > Switch On Joystick 2 Auto-Fire
void TForm1::EnableJoystick2AutoFireClick(TObject*)
{
        EnableJoystick2AutoFire->Checked = !EnableJoystick2AutoFire->Checked;
        machine.joystick2AutoFireEnabled = EnableJoystick2AutoFire->Checked;
}

// Control > Connect Spectrum 128 Keypad
void TForm1::ConnectSpectrum128KeypadClick(TObject*)
{
        ConnectSpectrum128Keypad->Checked = !ConnectSpectrum128Keypad->Checked;
        spectrum.spectrum128Keypad = (CFGBYTE)(ConnectSpectrum128Keypad->Checked ? 1 : 0);
        Keyboard->KbChange();
}

// Control > Reset Memotech HRG Display Mode
void TForm1::ResetMemotechHRGClick(TObject*)
{
        memotechResetPressed = true;
}

// Control > Reset Quicksilva Hi-Res Display Mode
void TForm1::ResetQuicksilvaHiResClick(TObject*)
{
        QuicksilvaHiResMode = 0;
}

// Control > Reset Speech Output
void TForm1::ResetSpeechClick(TObject*)
{
        insertWaitsWhileSP0256Busy = false;
        sp0256_AL2.Reset();
}

// Control > Enable Quicksilva Character Board
void TForm1::QSChrEnableClick(TObject*)
{
        QSChrEnable->Checked = !QSChrEnable->Checked;
        zx81.enableQSchrgen = QSChrEnable->Checked;
}

// Control > Enable Chroma Colour
void TForm1::ChromaColourEnableClick(TObject*)
{
        bool previous = ChromaColourEnable->Checked;
        ChromaColourEnable->Checked = !ChromaColourEnable->Checked;
        zx81.chromaColourSwitchOn = ChromaColourEnable->Checked;
        if (previous) DisableChroma();
}

// Control > Enable Spectra Colour
void TForm1::SpectraColourEnableClick(TObject*)
{
        bool previous = SpectraColourEnable->Checked;
        SpectraColourEnable->Checked = !SpectraColourEnable->Checked;
        spectrum.spectraColourSwitchOn = SpectraColourEnable->Checked;
        if (previous) DisableSpectra();
}

// Control > Switch On Memotech Memocalc
void TForm1::SwitchOnMemocalcClick(TObject*)
{
        SwitchOnMemocalc->Checked = !SwitchOnMemocalc->Checked;
        zx81.memocalcOn = (CFGBYTE)(SwitchOnMemocalc->Checked ? 1 : 0);
}

// Control > Switch On Memotech Z80 Assembler
void TForm1::SwitchOnZ80AssemblerClick(TObject*)
{
        SwitchOnZ80Assembler->Checked = !SwitchOnZ80Assembler->Checked;
        zx81.z80AssemblerOn = (CFGBYTE)(SwitchOnZ80Assembler->Checked ? 1 : 0);
}

// Control > Enable divIDE Memory (Close Jumper E)
void TForm1::divIDEJumperEClosedClick(TObject*)
{
        divIDEJumperEClosed->Checked = !divIDEJumperEClosed->Checked;
        machine.divIDEJumperEClosed = divIDEJumperEClosed->Checked;
}

// Control > Enable ZXCF Memory (Close UPLOAD Jumper)
void TForm1::ZXCFUploadJumperClosedClick(TObject*)
{
        ZXCFUploadJumperClosed->Checked = !ZXCFUploadJumperClosed->Checked;
        machine.zxcfUploadJumperClosed = ZXCFUploadJumperClosed->Checked;
}

// Control > Enable Simple IDE ROM
void TForm1::SimpleIdeRomEnabledClick(TObject*)
{
        SimpleIdeRomEnabled->Checked = !SimpleIdeRomEnabled->Checked;
        machine.simpleIdeRomEnabled = SimpleIdeRomEnabled->Checked;
}

// Control > Write Protect 8K-16K RAM
void TForm1::WriteProtect8KRAMClick(TObject*)
{
        WriteProtect8KRAM->Checked = !WriteProtect8KRAM->Checked;
        zx81.RAM816kWriteProtected = WriteProtect8KRAM->Checked;
}

// Options > Tape > Destination > Audio Out
void TForm1::OutAudioOutClick(TObject*)
{
        OutWaveLoader->Checked = false;
        OutTZXManager->Checked = false;
        OutAudioOut->Checked = true;
        emulator.audioout = 1;
        emulator.TZXout = 0;
}

/* ---------------------------------------- Help: documentation, examples */

// main_.cpp FetchFolderList: a folder's entries, sorted.
static std::vector<AnsiString> FolderEntries(const AnsiString& path)
{
        std::vector<AnsiString> entries;
        if (DIR* dir = opendir(path.c_str()))
        {
                while (struct dirent* ent = readdir(dir))
                        if (strcmp(ent->d_name, ".") && strcmp(ent->d_name, ".."))
                                entries.push_back(AnsiString(ent->d_name));
                closedir(dir);
        }
        std::sort(entries.begin(), entries.end());
        return entries;
}

// Whether 'path' is an existing directory.
static bool IsFolder(const AnsiString& path)
{
        struct stat st;
        return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

// File names are UTF-8; menu captions are Latin-1 like the forms' text.
static AnsiString MenuCaption(const AnsiString& name)
{
        std::string out;
        const unsigned char* s = (const unsigned char*)name.c_str();
        while (*s)
        {
                if (*s < 0x80) out += (char)*s++;
                else if ((*s & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80)
                {
                        unsigned cp = ((s[0] & 0x1F) << 6) | (s[1] & 0x3F);
                        out += cp < 0x100 ? (char)cp : '?';
                        s += 2;
                }
                else
                {
                        out += '?';
                        s++;
                        while ((*s & 0xC0) == 0x80) s++;
                }
        }
        // Used as the caption as is, like upstream: the files are named for
        // menus ("States && Capitals" shows "States & Capitals").
        return AnsiString(out.c_str());
}

// A new item under 'parent' (created at run time: documents, examples).
static TMenuItem* AddMenuItem(TForm1* form, TMenuItem* parent, const AnsiString& caption)
{
        TMenuItem* item = new TMenuItem(form);  // owned by the form, so the menu bar finds it
        item->Parent = parent;
        item->Caption = caption;
        return item;
}

// What upstream's InstructionMenuItemClick opens for a document (path
// without extension): a .web file holds a URL, a .ref file the relative
// path of another document, otherwise the .pdf or .txt.
static void OpenInstructions(const AnsiString& base, const AnsiString& folder)
{
        char line[1024] = "";
        AnsiString web = base + ".web", pdf = base + ".pdf", ref = base + ".ref";
        if (FileExists(web))
        {
                if (FILE* f = fopen(web.c_str(), "r"))
                {
                        if (!fgets(line, sizeof(line), f)) line[0] = '\0';
                        fclose(f);
                }
                line[strcspn(line, "\r\n")] = '\0';
                if (line[0]) ShellExecute(NULL, "open", line, NULL, NULL, SW_NORMAL);
        }
        else if (FileExists(pdf))
                ShellExecute(NULL, "open", pdf.c_str(), NULL, NULL, SW_NORMAL);
        else if (FileExists(ref))
        {
                if (FILE* f = fopen(ref.c_str(), "rb"))
                {
                        if (!fgets(line, sizeof(line), f)) line[0] = '\0';
                        fclose(f);
                }
                line[strcspn(line, "\r\n")] = '\0';
                for (char* p = line; *p; p++) if (*p == '\\') *p = '/';
                ShellExecute(NULL, "open", (folder + line).c_str(), NULL, NULL, SW_NORMAL);
        }
        else
                ShellExecute(NULL, "open", (base + ".txt").c_str(), NULL, NULL, SW_NORMAL);
}

// main_.cpp AddDocumentationFiles: folders first (as submenus), then one
// entry per document, named without its extension.
static void AddDocumentationFiles(TForm1* form, TMenuItem* menu, const AnsiString& path)
{
        std::vector<AnsiString> entries = FolderEntries(path);
        for (const AnsiString& name : entries)
                if (IsFolder(path + name))
                        AddDocumentationFiles(form, AddMenuItem(form, menu, MenuCaption(name)), path + name + "/");

        AnsiString previous;
        for (const AnsiString& name : entries)
        {
                if (IsFolder(path + name)) continue;
                AnsiString title = RemoveExt(name);
                if (title == previous) continue;        // e.g. a .txt and a .pdf
                previous = title;
                TMenuItem* item = AddMenuItem(form, menu, MenuCaption(title));
                AnsiString base = path + title, folder = path;
                item->OnClick = [base, folder](TObject*) { OpenInstructions(base, folder); };
        }
}

// Help > Interface Manuals/Technical Details: from the Documentation folder.
void TForm1::BuildDocumentationMenu()
{
        AddDocumentationFiles(this, DocumentationMenuEntry, AnsiString(emulator.cwd) + documentationFolder);
}

// main_.cpp BuildZX81ExamplesMenu/AddZX81ExampleFolders: a submenu per
// category, an entry per example folder, which opens in the file manager.
// (Port: in the user's copy of Examples/, see seedUserFolders in
// port/core/emulator.cpp; upstream's is next to the program.)
static void BuildExamplesMenu(TForm1* form, TMenuItem* menu, const AnsiString& path)
{
        for (const AnsiString& category : FolderEntries(path))
        {
                if (!IsFolder(path + category)) continue;
                TMenuItem* sub = AddMenuItem(form, menu, MenuCaption(category));
                AnsiString categoryPath = path + category + "/";
                for (const AnsiString& example : FolderEntries(categoryPath))
                {
                        TMenuItem* item = AddMenuItem(form, sub, MenuCaption(example));
                        AnsiString folder = categoryPath + example + "/";
                        item->OnClick = [folder](TObject*) { ShellExecute(NULL, "open", folder.c_str(), "", NULL, SW_NORMAL); };
                }
        }
}

// Help > Interface Utilities/Examples (ZX81 / ZX Spectrum).
void TForm1::BuildZX81ExamplesMenu()
{
        BuildExamplesMenu(this, ExampleZX81ProgramsMenuEntry, AnsiString(emulator.configpath) + exampleZX81ProgramsFolder);   // the user's copy (emulator.cpp)
}

void TForm1::BuildSpectrumExamplesMenu()
{
        BuildExamplesMenu(this, ExampleSpectrumProgramsMenuEntry, AnsiString(emulator.configpath) + exampleSpectrumProgramsFolder);   // the user's copy (emulator.cpp)
}

// Opens a file with the desktop's viewer, or says it is missing.
static void OpenDocument(const AnsiString& path)
{
        if (!FileExists(path))
        {
                ShowMessage("File not found:\n" + path);
                return;
        }
        ShellExecute(NULL, "open", path.c_str(), "", NULL, SW_NORMAL);
}

// Help > Release History
void TForm1::ReleaseHistoryNotesClick(TObject*)
{
        OpenDocument(AnsiString(emulator.cwd) + "Release history.txt");
}

// Options > Speed...
void TForm1::Speed1Click(TObject*)
{
        if (Speed1->Checked)
        {
                Speed->Close();
                Speed1->Checked = false;
        }
        else
        {
                PCAllKeysUp();
                Speed->Show();
                Speed1->Checked = true;
        }
}

// Tools > Wav Loader...
void TForm1::WavLoadBtnClick(TObject*)
{
        if (WavLoadBtn->Checked)
        {
                WavLoad->Close();
                WavLoadBtn->Checked = false;
        }
        else
        {
                PCAllKeysUp();
                WavLoad->Show();
                WavLoadBtn->Checked = true;
        }
}

// main_.cpp
void TForm1::KeyboardMap1Click(TObject*)
{
        if (!KeyboardMap1->Checked)
        {
                PCAllKeysUp();
                Keyboard->Show();
                Keyboard->KbChange();
                KeyboardMap1->Checked = true;
        }
        else
        {
                Keyboard->Close();
                KeyboardMap1->Checked = false;
        }
}

// Keys typed while a keyboard map window has the focus go to the machine
// (upstream: TForm1::FormKeyDown/FormKeyUp), the same way as keys typed in
// the main window: the left and right Shift, Ctrl and Alt become the plain
// VK_SHIFT, VK_CONTROL and VK_MENU the key tables know (passed on as they
// came, Shift never reached the machine: SHIFT-L typed L on the ZX81).
void TForm1::FormKeyDown(TObject*, WORD& Key, TShiftState) { eo::KeyDown(Key); }
void TForm1::FormKeyPress(TObject*, char&) {}  // characters: nothing (keys go through FormKeyDown)
void TForm1::FormKeyUp(TObject*, WORD& Key, TShiftState) { eo::KeyUp(Key); }

// Options > Display Settings...
void TForm1::FullScreenSettings1Click(TObject*)
{
        if (FullScreenSettings1->Checked == true)
        {
                FSSettings->Close();
        }
        else
        {
                FullScreenSettings1->Checked = true;
                FSSettings->Show();
        }
}

// Options > TV Emulation...
void TForm1::DisplayArtClick(TObject*)
{
        DisplayArt->Checked = !DisplayArt->Checked;
        if (DisplayArt->Checked) Artifacts->Show();
        else Artifacts->Close();
}

// Help > About EightyOne
void TForm1::AboutEightyOne1Click(TObject*)
{
        PCAllKeysUp();
        About->ShowModal();
}

/* main_.cpp TForm1::LoadSettings/SaveSettings, for the ported menu items
 * (same keys as upstream's [MAIN] section). */
void TForm1::LoadSettings(TIniFile* ini)
{
        if (ini->ReadBool("MAIN", "InverseVideo", InverseVideo->Checked)) InverseVideoClick(NULL);

        EnableSplashScreen->Checked = ini->ReadBool("MAIN", "ShowSplash", EnableSplashScreen->Checked);
        Keyboard1->Checked = ini->ReadBool("MAIN", "Keyboard1", Keyboard1->Checked);
        Hardware1->Checked = ini->ReadBool("MAIN", "Hardware1", Hardware1->Checked);
        Speed1->Checked    = ini->ReadBool("MAIN", "Speed1",    Speed1->Checked);
        Sound1->Checked    = ini->ReadBool("MAIN", "Sound1",    Sound1->Checked);
        DisplayArt->Checked = ini->ReadBool("MAIN", "DisplayArt", DisplayArt->Checked);
        TZXMan->Checked    = ini->ReadBool("MAIN", "TZXManager", TZXMan->Checked);
        WavLoadBtn->Checked = ini->ReadBool("MAIN", "WavLoadBtn", WavLoadBtn->Checked);
        KeyboardMap1->Checked = ini->ReadBool("MAIN", "KeyMap", KeyboardMap1->Checked);
        ViewPrinter->Checked = ini->ReadBool("MAIN", "ViewPrinter", ViewPrinter->Checked);
        DebugWin->Checked = ini->ReadBool("MAIN", "DebugWin", DebugWin->Checked);
        SoundOutput1->Checked = ini->ReadBool("MAIN", "SoundOutput", SoundOutput1->Checked);
        BasicListerOption->Checked = ini->ReadBool("MAIN", "BasicListing", BasicListerOption->Checked);

        InWaveLoader->Checked  = ini->ReadBool("MAIN", "InWave",   InWaveLoader->Checked);
        InTZXManager->Checked  = ini->ReadBool("MAIN", "InTZX",    InTZXManager->Checked);
        OutWaveLoader->Checked = ini->ReadBool("MAIN", "OutWave",  OutWaveLoader->Checked);
        OutTZXManager->Checked = ini->ReadBool("MAIN", "OutTZX",   OutTZXManager->Checked);
        OutAudioOut->Checked   = ini->ReadBool("MAIN", "OutAudio", OutAudioOut->Checked);

        None1->Checked      = ini->ReadBool("MAIN", "BorderNone",   None1->Checked);
        Small1->Checked     = ini->ReadBool("MAIN", "BorderSmall",  Small1->Checked);
        Normal1->Checked    = ini->ReadBool("MAIN", "BorderNormal", Normal1->Checked);
        Large1->Checked     = ini->ReadBool("MAIN", "BorderLarge",  Large1->Checked);
        FullImage1->Checked = ini->ReadBool("MAIN", "BorderFull",   FullImage1->Checked);
        StatusBar2->Checked = ini->ReadBool("MAIN", "StatusBar",    StatusBar2->Checked);

        HorizontalSyncPulse->Checked                         = ini->ReadBool("MAIN", "ColouriseHorizontalSyncPulse",                         HorizontalSyncPulse->Checked);
        VerticalSyncPulse->Checked                           = ini->ReadBool("MAIN", "ColouriseVerticalSyncPulse",                           VerticalSyncPulse->Checked);
        RomDisplayDriver->Checked                            = ini->ReadBool("MAIN", "ColouriseRomDisplayDriver",                            RomDisplayDriver->Checked);
        BackPorch->Checked                                   = ini->ReadBool("MAIN", "ColouriseBackPorch",                                   BackPorch->Checked);
        NonMaskableInterruptResponse->Checked                = ini->ReadBool("MAIN", "ColouriseNonMaskableInterruptResponse",                NonMaskableInterruptResponse->Checked);
        NonMaskableInterruptResponseWaitStates->Checked      = ini->ReadBool("MAIN", "ColouriseNonMaskableInterruptResponseWaitStates",      NonMaskableInterruptResponseWaitStates->Checked);
        NonMaskableInterruptServiceRoutine->Checked          = ini->ReadBool("MAIN", "ColouriseNonMaskableInterruptServiceRoutine",          NonMaskableInterruptServiceRoutine->Checked);
        NonMaskableInterruptServiceRoutineRecursion->Checked = ini->ReadBool("MAIN", "ColouriseNonMaskableInterruptServiceRoutineRecursion", NonMaskableInterruptServiceRoutineRecursion->Checked);
        MaskableInterruptResponse->Checked                   = ini->ReadBool("MAIN", "ColouriseMaskableInterruptResponse",                   MaskableInterruptResponse->Checked);
        MaskableInterruptServiceRoutine->Checked             = ini->ReadBool("MAIN", "ColouriseMaskableInterruptServiceRoutine",             MaskableInterruptServiceRoutine->Checked);
        InstructionStraddlingNMI->Checked                    = ini->ReadBool("MAIN", "ColouriseInstructionStraddlingNMI",                    InstructionStraddlingNMI->Checked);
        InstructionStraddlingNMIWaitStates->Checked          = ini->ReadBool("MAIN", "ColouriseInstructionStraddlingNMIWaitStates",          InstructionStraddlingNMIWaitStates->Checked);
        Z80Halted->Checked                                   = ini->ReadBool("MAIN", "ColouriseZ80Halted",                                   Z80Halted->Checked);
        UserProgramInstructionStartPositions->Checked        = ini->ReadBool("MAIN", "ColouriseUserProgramInstructionStartPositions",        UserProgramInstructionStartPositions->Checked);
        UpdateEmulatorAnnotationSettings();
        UpdateAnnotationImages();

        OpenTape1->FileName    = ini->ReadString( "MAIN", "LoadFile",       OpenTape1->FileName);
        OpenTape1->FilterIndex = ini->ReadInteger("MAIN", "LoadFileFilter", OpenTape1->FilterIndex);

        SpectraColourEnable->Checked      = ini->ReadBool("MAIN", "SpectraColourEnable",      SpectraColourEnable->Checked);
        ChromaColourEnable->Checked       = ini->ReadBool("MAIN", "ChromaColourEnable",       ChromaColourEnable->Checked);
        ConnectSpectrum128Keypad->Checked = ini->ReadBool("MAIN", "ConnectSpectrum128Keypad", ConnectSpectrum128Keypad->Checked);
        ConnectJoystick1->Checked         = ini->ReadBool("MAIN", "ConnectJoystick1",         ConnectJoystick1->Checked);
        ConnectJoystick2->Checked         = ini->ReadBool("MAIN", "ConnectJoystick2",         ConnectJoystick2->Checked);
        EnableJoystick1AutoFire->Checked  = ini->ReadBool("MAIN", "EnableJoystick1AutoFire",  EnableJoystick1AutoFire->Checked);
        EnableJoystick2AutoFire->Checked  = ini->ReadBool("MAIN", "EnableJoystick2AutoFire",  EnableJoystick2AutoFire->Checked);

        SwitchOnZ80Assembler->Checked = ini->ReadBool("MAIN", "SwitchOnZ80Assembler", SwitchOnZ80Assembler->Checked);
        SwitchOnMemocalc->Checked     = ini->ReadBool("MAIN", "SwitchOnMemocalc",     SwitchOnMemocalc->Checked);
        zx81.z80AssemblerOn = (CFGBYTE)(SwitchOnZ80Assembler->Checked ? 1 : 0);
        zx81.memocalcOn     = (CFGBYTE)(SwitchOnMemocalc->Checked ? 1 : 0);
        BuildMemotechInterfaceSelection();

        machine.joystick1Controller = (CFGBYTE)ini->ReadInteger("MAIN", "Joystick1Controller", -1);
        machine.joystick2Controller = (CFGBYTE)ini->ReadInteger("MAIN", "Joystick2Controller", -1);

        divIDEJumperEClosed->Checked    = ini->ReadBool("MAIN", "divIDEJumperEClosed",    divIDEJumperEClosed->Checked);
        ZXCFUploadJumperClosed->Checked = ini->ReadBool("MAIN", "ZXCFUploadJumperClosed", ZXCFUploadJumperClosed->Checked);
        SimpleIdeRomEnabled->Checked    = ini->ReadBool("MAIN", "SimpleIdeRomEnabled",    SimpleIdeRomEnabled->Checked);
        machine.divIDEJumperEClosed    = divIDEJumperEClosed->Checked;
        machine.zxcfUploadJumperClosed = ZXCFUploadJumperClosed->Checked;
        machine.simpleIdeRomEnabled    = SimpleIdeRomEnabled->Checked;

        emulator.audioout = (CFGBYTE)(OutAudioOut->Checked   ? 1 : 0);
        emulator.TZXin    = (CFGBYTE)(InTZXManager->Checked  ? 1 : 0);
        emulator.TZXout   = (CFGBYTE)(OutTZXManager->Checked ? 1 : 0);
        if (None1->Checked)      emulator.bordersize = BORDERNONE;
        if (Small1->Checked)     emulator.bordersize = BORDERSMALL;
        if (Normal1->Checked)    emulator.bordersize = BORDERNORMAL;
        if (Large1->Checked)     emulator.bordersize = BORDERLARGE;
        if (FullImage1->Checked) emulator.bordersize = BORDERFULL;
        zx81.vsyncsound = Sound1->Checked;

        spectrum.spectrum128Keypad       = (CFGBYTE)(ConnectSpectrum128Keypad->Checked ? 1 : 0);
        spectrum.spectraColourSwitchOn   = (CFGBYTE)(SpectraColourEnable->Checked      ? 1 : 0);
        zx81.chromaColourSwitchOn        = (CFGBYTE)(ChromaColourEnable->Checked       ? 1 : 0);
        machine.joystick1Connected       = (CFGBYTE)(ConnectJoystick1->Checked         ? 1 : 0);
        machine.joystick2Connected       = (CFGBYTE)(ConnectJoystick2->Checked         ? 1 : 0);
        machine.joystick1AutoFireEnabled = (CFGBYTE)(EnableJoystick1AutoFire->Checked  ? 1 : 0);
        machine.joystick2AutoFireEnabled = (CFGBYTE)(EnableJoystick2AutoFire->Checked  ? 1 : 0);

        AccurateInit(true);

        // Upstream starts at 100% unless a zoom was saved (FormTimer, startup 1).
        if (ini->ReadBool("MAIN", "N1001", N1001->Checked)) N1001Click(NULL);
        if (ini->ReadBool("MAIN", "N2001", N2001->Checked)) N2001Click(NULL);
        if (ini->ReadBool("MAIN", "N3001", N3001->Checked)) N3001Click(NULL);  // Port
        if (ini->ReadBool("MAIN", "N4001", N4001->Checked)) N4001Click(NULL);
        if (ini->ReadBool("MAIN", "UserDefined", UserDefined1->Checked)) UserDefined1Click(NULL);
        if (!N1001->Checked && !N2001->Checked && !N3001->Checked && !N4001->Checked && !UserDefined1->Checked) N1001Click(NULL);
        if (!StatusBar2->Checked) StatusBar2Click(NULL);
        UpdateJoystickMenuOptions();

        // Upstream loads these before the forms exist, which then open
        // themselves (TArtifacts/TSpeed::LoadSettings).
        if (DisplayArt->Checked) Artifacts->Show();
        if (Speed1->Checked) Speed->Show();
        if (WavLoadBtn->Checked) WavLoad->Show();
        if (KeyboardMap1->Checked) Keyboard->KbChange();        // shows it
        if (ViewPrinter->Checked) ZXPrinter->Show();
        if (DebugWin->Checked) Dbg->Show();
        if (SoundOutput1->Checked) SoundOutput->Show();
        if (BasicListerOption->Checked && BasicLister->ListerAvailable()) BasicLister->Show();
}

// The main window's settings into the [MAIN] section (menu choices,
// file dialog filters, game controllers ...), as upstream's TForm1::SaveSettings.
void TForm1::SaveSettings(TIniFile* ini)
{
        ini->WriteBool("MAIN", "ShowSplash",   EnableSplashScreen->Checked);
        ini->WriteBool("MAIN", "N1001",        N1001->Checked);
        ini->WriteBool("MAIN", "N2001",        N2001->Checked);
        ini->WriteBool("MAIN", "N3001",        N3001->Checked);    // Port
        ini->WriteBool("MAIN", "N4001",        N4001->Checked);
        ini->WriteBool("MAIN", "UserDefined",  UserDefined1->Checked);
        ini->WriteBool("MAIN", "InverseVideo", InverseVideo->Checked);
        ini->WriteBool("MAIN", "DisplayArt",   DisplayArt->Checked);
        ini->WriteBool("MAIN", "StatusBar",    StatusBar2->Checked);
        ini->WriteBool("MAIN", "ColouriseHorizontalSyncPulse",                         HorizontalSyncPulse->Checked);
        ini->WriteBool("MAIN", "ColouriseVerticalSyncPulse",                           VerticalSyncPulse->Checked);
        ini->WriteBool("MAIN", "ColouriseRomDisplayDriver",                            RomDisplayDriver->Checked);
        ini->WriteBool("MAIN", "ColouriseBackPorch",                                   BackPorch->Checked);
        ini->WriteBool("MAIN", "ColouriseNonMaskableInterruptResponse",                NonMaskableInterruptResponse->Checked);
        ini->WriteBool("MAIN", "ColouriseNonMaskableInterruptResponseWaitStates",      NonMaskableInterruptResponseWaitStates->Checked);
        ini->WriteBool("MAIN", "ColouriseNonMaskableInterruptServiceRoutine",          NonMaskableInterruptServiceRoutine->Checked);
        ini->WriteBool("MAIN", "ColouriseNonMaskableInterruptServiceRoutineRecursion", NonMaskableInterruptServiceRoutineRecursion->Checked);
        ini->WriteBool("MAIN", "ColouriseMaskableInterruptResponse",                   MaskableInterruptResponse->Checked);
        ini->WriteBool("MAIN", "ColouriseMaskableInterruptServiceRoutine",             MaskableInterruptServiceRoutine->Checked);
        ini->WriteBool("MAIN", "ColouriseInstructionStraddlingNMI",                    InstructionStraddlingNMI->Checked);
        ini->WriteBool("MAIN", "ColouriseInstructionStraddlingNMIWaitStates",          InstructionStraddlingNMIWaitStates->Checked);
        ini->WriteBool("MAIN", "ColouriseZ80Halted",                                   Z80Halted->Checked);
        ini->WriteBool("MAIN", "ColouriseUserProgramInstructionStartPositions",        UserProgramInstructionStartPositions->Checked);
        ini->WriteBool("MAIN", "Keyboard1",    Keyboard1->Checked);
        ini->WriteBool("MAIN", "Hardware1",    Hardware1->Checked);
        ini->WriteBool("MAIN", "Speed1",       Speed1->Checked);
        ini->WriteBool("MAIN", "InWave",       InWaveLoader->Checked);
        ini->WriteBool("MAIN", "InTZX",        InTZXManager->Checked);
        ini->WriteBool("MAIN", "OutWave",      OutWaveLoader->Checked);
        ini->WriteBool("MAIN", "OutTZX",       OutTZXManager->Checked);
        ini->WriteBool("MAIN", "OutAudio",     OutAudioOut->Checked);
        ini->WriteBool("MAIN", "Sound1",       Sound1->Checked);
        ini->WriteBool("MAIN", "BorderNone",   None1->Checked);
        ini->WriteBool("MAIN", "BorderSmall",  Small1->Checked);
        ini->WriteBool("MAIN", "BorderNormal", Normal1->Checked);
        ini->WriteBool("MAIN", "BorderLarge",  Large1->Checked);
        ini->WriteBool("MAIN", "BorderFull",   FullImage1->Checked);
        ini->WriteBool("MAIN", "TZXManager",   TZXMan->Checked);
        ini->WriteBool("MAIN", "WavLoadBtn",   WavLoadBtn->Checked);
        ini->WriteBool("MAIN", "KeyMap",       KeyboardMap1->Checked);
        ini->WriteBool("MAIN", "ViewPrinter",  ViewPrinter->Checked);
        ini->WriteBool("MAIN", "DebugWin",     DebugWin->Checked);
        ini->WriteBool("MAIN", "SoundOutput",  SoundOutput1->Checked);
        ini->WriteBool("MAIN", "BasicListing", BasicListerOption->Checked);
        ini->WriteString("MAIN", "LoadFile",        OpenTape1->FileName);
        ini->WriteInteger("MAIN", "LoadFileFilter", OpenTape1->FilterIndex);
        ini->WriteBool("MAIN", "SpectraColourEnable",      SpectraColourEnable->Checked);
        ini->WriteBool("MAIN", "ChromaColourEnable",       ChromaColourEnable->Checked);
        ini->WriteBool("MAIN", "ConnectSpectrum128Keypad", ConnectSpectrum128Keypad->Checked);
        ini->WriteBool("MAIN", "ConnectJoystick1",         ConnectJoystick1->Checked);
        ini->WriteBool("MAIN", "ConnectJoystick2",         ConnectJoystick2->Checked);
        ini->WriteBool("MAIN", "EnableJoystick1AutoFire",  EnableJoystick1AutoFire->Checked);
        ini->WriteBool("MAIN", "EnableJoystick2AutoFire",  EnableJoystick2AutoFire->Checked);
        ini->WriteBool("MAIN", "SwitchOnZ80Assembler",     SwitchOnZ80Assembler->Checked);
        ini->WriteBool("MAIN", "SwitchOnMemocalc",         SwitchOnMemocalc->Checked);
        ini->WriteInteger("MAIN", "Joystick1Controller", machine.joystick1Controller);
        ini->WriteInteger("MAIN", "Joystick2Controller", machine.joystick2Controller);
        ini->WriteBool("MAIN", "divIDEJumperEClosed",    divIDEJumperEClosed->Checked);
        ini->WriteBool("MAIN", "ZXCFUploadJumperClosed", ZXCFUploadJumperClosed->Checked);
        ini->WriteBool("MAIN", "SimpleIdeRomEnabled",    SimpleIdeRomEnabled->Checked);
}

/* =============================================================== misc */

// Upstream reads the version from the Windows executable's resources;
// here it is EightyOne+'s (EO_VERSION, from CMakeLists.txt: 1.41.000 is
// 1, 41, 0, 0).
bool GetVersionNumber(int& major, int& minor, int& part3, int& part4)
{
        major = minor = part3 = part4 = 0;
        return sscanf(EO_VERSION, "%d.%d.%d", &major, &minor, &part3) >= 2;
}
