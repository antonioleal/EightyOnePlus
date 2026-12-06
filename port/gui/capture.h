/* EightyOne+ - a picture of one of the program's windows.
 * GPL v2 or later. */
#ifndef EO_GUI_CAPTURE_H
#define EO_GUI_CAPTURE_H

class wxWindow;
class wxString;

// Saves a shown window's inside (its controls, without the title bar) as a
// PNG file.  The program draws the window itself, so no screen-recording
// permission is needed (macOS, Wayland) and it works under Xvfb.  False if
// the picture could not be made or saved.
bool CaptureWindow(wxWindow* window, const wxString& pngPath);

#endif
