/* EightyOne+ - winmm joystick API used by Joystick/Joystick.cpp.
 * Joystick state is supplied by the host (SDL3 gamepads in the GUI build)
 * via EO_SetJoystick(); see port/compat/win32_compat.c.  GPL v2 or later. */
#ifndef EO_COMPAT_MMSYSTEM_H
#define EO_COMPAT_MMSYSTEM_H
#include "windows.h"
#if defined(_WIN32) && defined(_WINDOWS_)
/* (Windows, with the real <windows.h>: its mmsystem.h; the port's own
   names are in windows_overlay.h.) */
#else

#define JOYERR_NOERROR   0
#define JOYERR_PARMS     165
#define JOYERR_UNPLUGGED 167
#define JOY_RETURNX       0x001
#define JOY_RETURNY       0x002
#define JOY_RETURNZ       0x004
#define JOY_RETURNR       0x008
#define JOY_RETURNU       0x010
#define JOY_RETURNV       0x020
#define JOY_RETURNPOV     0x040
#define JOY_RETURNBUTTONS 0x080
#define JOY_RETURNALL     0x0FF
#define MAXPNAMELEN 32

typedef struct
{
        DWORD dwSize, dwFlags;
        DWORD dwXpos, dwYpos, dwZpos, dwRpos, dwUpos, dwVpos;
        DWORD dwButtons, dwButtonNumber, dwPOV, dwReserved1, dwReserved2;
} JOYINFOEX;

typedef struct
{
        WORD wMid, wPid;
        char szPname[MAXPNAMELEN];
        UINT wXmin, wXmax, wYmin, wYmax, wZmin, wZmax;
        UINT wNumButtons, wPeriodMin, wPeriodMax;
        UINT wRmin, wRmax, wUmin, wUmax, wVmin, wVmax;
        UINT wCaps, wMaxAxes, wNumAxes, wMaxButtons;
} JOYCAPS;

/* MIDI output devices (sound/SoundForm.cpp lists them).  None yet:
   TODO(port): ALSA sequencer output, see port/host/sound_host.cpp. */
typedef struct
{
        WORD wMid, wPid;
        UINT vDriverVersion;
        char szPname[MAXPNAMELEN];
        WORD wTechnology, wVoices, wNotes, wChannelMask;
        DWORD dwSupport;
} MIDIOUTCAPS;
#define MMSYSERR_NOERROR 0
#define MMSYSERR_BADDEVICEID 2

#ifdef __cplusplus
extern "C" {
#endif
/* No MIDI output devices: 0 devices, and every id is invalid. */
static inline UINT midiOutGetNumDevs(void) { return 0; }
static inline UINT midiOutGetDevCaps(UINT id, MIDIOUTCAPS* caps, UINT size)
{ (void)id; (void)caps; (void)size; return MMSYSERR_BADDEVICEID; }
/* winmm joystick API over the controllers published with EO_SetJoystick
   (win32_compat.c): the number of slots, a controller's capabilities
   (axis ranges 0..65535, name) and its current position and buttons.
   Return JOYERR_NOERROR, or JOYERR_UNPLUGGED / JOYERR_PARMS. */
UINT joyGetNumDevs(void);
UINT joyGetDevCaps(UINT id, JOYCAPS* caps, UINT size);
UINT joyGetPosEx(UINT id, JOYINFOEX* info);

/* Host side: publish controller 'id' (0-based).  In: whether it is
   connected, its name, axes x/y/z/r (0..65535, 32767 centred) and the
   button bits (bit n = button n+1 held). */
void EO_SetJoystick(int id, int connected, const char* name,
                    DWORD x, DWORD y, DWORD z, DWORD r, DWORD buttons);
#ifdef __cplusplus
}
#endif
#endif /* the real <windows.h> first */
#endif
