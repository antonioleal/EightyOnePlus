/* EightyOne+ - host interface.
 *
 * The emulation core never talks to a GUI toolkit directly.  Everything it
 * needs from the outside world (messages to the user, a finished video frame,
 * ...) goes through the IHost object installed with SetHost().  The headless
 * test runner and the wxWidgets front end each provide an implementation.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_HOST_H
#define EO_HOST_H

#include <stdint.h>

#ifdef __cplusplus
#include <string>

class TForm;

enum HostMessageKind
{
        HostInfo,
        HostWarning,
        HostError,
        HostQuestion
};

// The buttons of a question (AskQuestion) and the answers, with the
// values of Win32's MB_OKCANCEL ... and IDOK ... (MessageBox).
enum HostButtons { HostOkCancel = 1, HostYesNoCancel = 3, HostYesNo = 4 };
enum HostAnswer { HostOk = 1, HostCancel = 2, HostYes = 6, HostNo = 7 };

class IHost
{
public:
        virtual ~IHost() {}

        // A message box.  Must not block the emulation forever in headless
        // builds; the default implementation prints to stderr.
        virtual void ShowMessage(const char* title, const char* text, HostMessageKind kind);

        // A question with the given buttons (upstream's MessageBox with
        // MB_OKCANCEL / MB_YESNO / MB_YESNOCANCEL); returns the button chosen
        // (closing the box: Cancel, or No without a Cancel button).
        // Headless default: prints it and answers OK / Yes.
        virtual HostAnswer AskQuestion(const char* title, const char* text, HostButtons buttons,
                                       HostMessageKind kind);

        // A complete video frame is available.  'pixels' are 0x00RRGGBB,
        // 'stride' is in pixels.  The buffer stays valid until the next call.
        virtual void FrameReady(const uint32_t* pixels, int width, int height, int stride);

        // Audio output.  AudioOpen() is called when the sound system starts
        // (or restarts with new parameters); AudioFrame() once per emulated
        // video frame with that frame's sound: 'frames' sample frames of
        // 'channels' interleaved signed 16-bit samples each.
        virtual bool AudioOpen(int sampleRate, int channels, int fps);
        virtual void AudioFrame(const int16_t* samples, int frames, int channels);
        virtual void AudioClose();

        // File selection (TOpenDialog/TSaveDialog::Execute).  'filter' is in
        // VCL format ("Desc|*.a;*.b|Desc2|*.c").  Return false on cancel.
        // Headless default: cancel.
        virtual bool FileDialog(bool save, const char* title, const char* filter,
                                const char* initialDir, std::string& fileName);

        // Upstream forms shown by the core (e.g. the hardware dialog opening
        // the Interface 1 settings).  The GUI decides how to present them;
        // the headless default does nothing and cancels modal forms.
        virtual void ShowForm(TForm* form);
        virtual void HideForm(TForm* form);
        virtual int ShowModalForm(TForm* form);

        // Show the shown forms' current state now, while the core is busy
        // (the start-up splash screen's progress).  Only drawing, no input.
        // Headless: nothing.
        virtual void UpdateForms();

        // Put text on the desktop's clipboard (VCL Clipboard(), e.g. the
        // symbol browser's copy).  Headless: ignored.
        virtual void SetClipboardText(const char* text);
};

IHost* GetHost();               // the current host (the default one if none was set)
void SetHost(IHost* host);      // NULL restores the default host

#endif /* __cplusplus */

#endif
