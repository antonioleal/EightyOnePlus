/* EightyOne+ - the form gallery: a picture of every form.
 * GPL v2 or later. */
#ifndef EO_GUI_GALLERY_H
#define EO_GUI_GALLERY_H

#include <wx/string.h>
#include <functional>

class wxWindow;
class FormView;
class TForm;

// "eightyoneplus --form-gallery DIR" (app.cpp): pictures the main window, then
// opens every form in turn as its menu would (the form's Show(): upstream's
// OnShow runs), pictures it (each page of its tabs, if any) and hides it.
// Writes DIR/<form>[-<page>].png and DIR/index.html, which shows them with
// their titles, so the forms can be looked over on GTK and Cocoa, or after
// a layout change, without opening each one by hand.  Runs from timer
// events (the windows must be drawn between steps); calls 'done' with the
// number of pictures that failed.
void StartFormGallery(wxWindow* mainWindow, const wxString& dir,
                      std::function<FormView*(TForm*)> viewFor,
                      std::function<void(int failures)> done);

#endif
