/* EightyOne+ - replaces main_.h (the main window, TForm1).
 *
 * The main window's menu bar and dialogs are created from main_.dfm by
 * generated code (tools/dfm2cpp.py): every menu item of the original, with
 * its caption, shortcut and check mark.  The items the port uses by name
 * are declared here; the handlers ported from main_.cpp are in
 * port/forms/forms.cpp.  Events whose handler is not ported call
 * NotPorted() with the handler's name: only items upstream hides too
 * (Control > RZX > Play, Help Topics, Check For Updates) and Timer2,
 * upstream's start-up and frame-rate timer (enabled by EightyOne.cpp,
 * which the port replaces: the GUI's own timer runs the frames).  The GUI renders the menu bar from
 * MainMenu1.  GPL v2 or later. */
#ifndef EO_FACADE_MAIN_H
#define EO_FACADE_MAIN_H
#include "vcl_model.h"

#define RENDERGDI 0
#define RENDERDDRAW 1

class TForm1 : public TForm
{
__published:
        TMainMenu *MainMenu1;
        TOpenDialog *OpenTape1, *LoadSnapDialog;
        TSaveDialog *SaveSnapDialog, *SaveScrDialog;
        TStatusBar *StatusBar1;

        // File
        TMenuItem *DiskDrives1;
        // View
        TMenuItem *N1001, *N2001, *N4001, *UserDefined1, *ZoomFullScreen,
                  *None1, *Small1, *Normal1, *Large1, *FullImage1,
                  *InverseVideo, *StatusBar2, *EnableSplashScreen;
        TMenuItem* N3001 = NULL;        // Port: View > Zoom > 300% (forms.cpp)
        // Control
        TMenuItem *RZX1, *PauseZX81, *SelectJoystick1, *SelectJoystick2,
                  *ConnectJoystick1, *ConnectJoystick2,
                  *EnableJoystick1AutoFire, *EnableJoystick2AutoFire,
                  *ConnectSpectrum128Keypad, *ResetMemotechHRG,
                  *ResetQuicksilvaHiRes, *ResetSpeech, *QSChrEnable,
                  *ChromaColourEnable, *SpectraColourEnable, *SwitchOnMemocalc,
                  *SwitchOnZ80Assembler, *divIDEJumperEClosed,
                  *ZXCFUploadJumperClosed, *SimpleIdeRomEnabled,
                  *WriteProtect8KRAM;
        // Options
        TMenuItem *InTZXManager, *InWaveLoader, *OutTZXManager, *OutWaveLoader,
                  *OutAudioOut, *Interface1Ports, *PrinterPort, *TS20501,
                  *Sound1, *Hardware1, *Keyboard1, *Midi1, *DisplayArt, *Speed1,
                  *FullScreenSettings1;
        // Tools
        TMenuItem *TZXMan, *BasicListerOption, *WavLoadBtn, *ViewPrinter, *DebugWin,
                  *LiveMemoryOverview, *SoundOutput1;
        // View > Annotations
        TMenuItem *SelectAllColourisations, *DeselectAllColourisations,
                  *HorizontalSyncPulse, *VerticalSyncPulse, *RomDisplayDriver,
                  *BackPorch, *NonMaskableInterruptResponse,
                  *NonMaskableInterruptResponseWaitStates,
                  *NonMaskableInterruptServiceRoutine,
                  *NonMaskableInterruptServiceRoutineRecursion,
                  *MaskableInterruptResponse, *MaskableInterruptServiceRoutine,
                  *InstructionStraddlingNMI, *InstructionStraddlingNMIWaitStates,
                  *Z80Halted, *UserProgramInstructionStartPositions;
        // Options > Configuration
        TMenuItem *Config1, *DeleteConfigurations, *DeleteAll, *ConfigItem1,
                  *DeleteConfigItem1;
        TSaveDialog *SaveConfigDialog;
        // Help
        TMenuItem *CheckForUpdates, *KeyboardMap1, *DocumentationMenuEntry,
                  *ExampleZX81ProgramsMenuEntry, *ExampleSpectrumProgramsMenuEntry;

        // File
        void InsertTape1Click(TObject *Sender);
        void CloseTape1Click(TObject *Sender);
        void NewTape1Click(TObject *Sender);
        void LoadSnapshot1Click(TObject *Sender);
        void SaveSnapshot1Click(TObject *Sender);
        void Exit1Click(TObject *Sender);
        void LoadMemoryBlock1Click(TObject *Sender);
        void SaveMemoryBlock1Click(TObject *Sender);
        void SaveScreenshot1Click(TObject *Sender);
        // View
        void N1001Click(TObject *Sender);
        void N2001Click(TObject *Sender);
        void N4001Click(TObject *Sender);
        void N3001Click(TObject *Sender);       // Port
        void UserDefined1Click(TObject *Sender);
        void ZoomFullScreenClick(TObject *Sender);
        void None1Click(TObject *Sender);
        void Small1Click(TObject *Sender);
        void Normal1Click(TObject *Sender);
        void Large1Click(TObject *Sender);
        void FullImage1Click(TObject *Sender);
        void InverseVideoClick(TObject *Sender);
        void StatusBar2Click(TObject *Sender);
        void EnableSplashScreenClick(TObject *Sender);
        // Control
        void ResetZX811Click(TObject *Sender);
        void HardReset1Click(TObject *Sender);
        void PauseZX81Click(TObject *Sender);
        void GenerateNMI1Click(TObject *Sender);
        void ConnectJoystick1Click(TObject *Sender);
        void ConnectJoystick2Click(TObject *Sender);
        void EnableJoystick1AutoFireClick(TObject *Sender);
        void EnableJoystick2AutoFireClick(TObject *Sender);
        void ConnectSpectrum128KeypadClick(TObject *Sender);
        void ResetMemotechHRGClick(TObject *Sender);
        void ResetQuicksilvaHiResClick(TObject *Sender);
        void ResetSpeechClick(TObject *Sender);
        void QSChrEnableClick(TObject *Sender);
        void ChromaColourEnableClick(TObject *Sender);
        void SpectraColourEnableClick(TObject *Sender);
        void SwitchOnMemocalcClick(TObject *Sender);
        void SwitchOnZ80AssemblerClick(TObject *Sender);
        void divIDEJumperEClosedClick(TObject *Sender);
        void ZXCFUploadJumperClosedClick(TObject *Sender);
        void SimpleIdeRomEnabledClick(TObject *Sender);
        void WriteProtect8KRAMClick(TObject *Sender);
        // Options
        void InTZXManagerClick(TObject *Sender);
        void InWaveLoaderClick(TObject *Sender);
        void OutTZXManagerClick(TObject *Sender);
        void OutWaveLoaderClick(TObject *Sender);
        void OutAudioOutClick(TObject *Sender);
        void Sound1Click(TObject *Sender);
        void Hardware1Click(TObject *Sender);
        void Keyboard1Click(TObject *Sender);
        void Midi1Click(TObject *Sender);
        void Speed1Click(TObject *Sender);
        void Interface1PortsClick(TObject *Sender);
        void DiskDrives1Click(TObject *Sender);
        void ViewPrinterClick(TObject *Sender);
        void DebugWinClick(TObject *Sender);
        void LiveMemoryOverviewClick(TObject *Sender);
        void SoundOutput1Click(TObject *Sender);
        void BasicListerOptionClick(TObject *Sender);
        void TS20501Click(TObject *Sender);
        void PrinterPortClick(TObject *Sender);
        void DisplayArtClick(TObject *Sender);
        void FullScreenSettings1Click(TObject *Sender);
        // View > Annotations
        void SelectAllColourisationsClick(TObject *Sender);
        void DeselectAllColourisationsClick(TObject *Sender);
        void HorizontalSyncPulseClick(TObject *Sender);
        void VerticalSyncPulseClick(TObject *Sender);
        void RomDisplayDriverClick(TObject *Sender);
        void BackPorchClick(TObject *Sender);
        void NonMaskableInterruptResponseClick(TObject *Sender);
        void NonMaskableInterruptResponseWaitStatesClick(TObject *Sender);
        void NonMaskableInterruptServiceRoutineClick(TObject *Sender);
        void NonMaskableInterruptServiceRoutineRecursionClick(TObject *Sender);
        void MaskableInterruptResponseClick(TObject *Sender);
        void MaskableInterruptServiceRoutineClick(TObject *Sender);
        void InstructionStraddlingNMIClick(TObject *Sender);
        void InstructionStraddlingNMIWaitStatesClick(TObject *Sender);
        void Z80HaltedClick(TObject *Sender);
        void UserProgramInstructionStartPositionsClick(TObject *Sender);
        // View > Gather Windows, Bring Windows to Front
        void GatherWindows1Click(TObject *Sender);
        void BringWindowsToFrontClick(TObject *Sender);
        // Options > Configuration
        void SaveCurrentConfigClick(TObject *Sender);
        void ConfigItem1Click(TObject *Sender);
        void DeleteConfigItem1Click(TObject *Sender);
        void DeleteAllClick(TObject *Sender);
        void ResetToDefaultSettingsClick(TObject *Sender);
        // Tools
        void TZXManClick(TObject *Sender);
        void WavLoadBtnClick(TObject *Sender);
        // Help
        void KeyboardMap1Click(TObject *Sender);
        void ReleaseHistoryNotesClick(TObject *Sender);
        void AboutEightyOne1Click(TObject *Sender);

        // Menu items whose handler is not ported yet.
        void NotPorted(const char* handler);

public:
        explicit TForm1(TComponent* Owner);
        void BuildMenuJoystickSelection();
        void SelectJoystick1Click(TObject *Sender);
        void SelectJoystick2Click(TObject *Sender);
        void BuildMemotechInterfaceSelection();
        void EnableAnnotationOptions();
        // Control > Joystick items enabled for the machine and controllers.
        void UpdateJoystickMenuOptions();
        // Keys pressed in the keyboard map windows (Keyboard_.cpp ...).
        void FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
        void FormKeyPress(TObject *Sender, char &Key);
        void FormKeyUp(TObject *Sender, WORD &Key, TShiftState Shift);
        // Help submenus filled from the data directory's Documentation/
        // and Examples/ folders (main_.cpp).
        void BuildDocumentationMenu();
        void BuildZX81ExamplesMenu();
        void BuildSpectrumExamplesMenu();
        // View > Annotations: the items' pictures and the emulator's switches.
        void UpdateAnnotationImage(TMenuItem* item);
        void UpdateAnnotationImages();
        void UpdateEmulatorAnnotationSettings();
        void BuildConfigMenu();                 // Options > Configuration's items
        void LoadIniFile(AnsiString FileName);  // loads a configuration
        // The main window's settings, [MAIN] section of the INI file.
        void LoadSettings(TIniFile *ini);
        void SaveSettings(TIniFile *ini);

        int BaseWidth, BaseHeight;      // upstream's window sizing: unused here
        int RenderMode;                 // RENDERGDI / RENDERDDRAW: no meaning here
        // Window state the GUI applies (upstream changes the window itself).
        bool FullScreen;
        bool CloseRequested;
};

extern TForm1 *Form1;
#endif
