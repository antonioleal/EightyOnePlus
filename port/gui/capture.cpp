/* EightyOne+ - a picture of one of the program's windows (GTK; Cocoa:
 * capture_mac.mm).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "capture.h"

#include <wx/window.h>
#include <wx/string.h>
#include <wx/bitmap.h>
#include <wx/dcclient.h>
#include <wx/dcmemory.h>
#ifdef EO_HAVE_GTK3
#include <gtk/gtk.h>
#endif

bool CaptureWindow(wxWindow* window, const wxString& pngPath)
{
        if (!window || !window->IsShown()) return false;
        window->Update();                       // pending paints first
#ifdef EO_HAVE_GTK3
        // GTK draws the window and its children into an image: no screen
        // grab, so other windows on top don't matter (and Wayland allows it).
        GtkWidget* widget = (GtkWidget*)window->GetHandle();
        if (!widget || !gtk_widget_get_realized(widget)) return false;
        // A window just shown or changed may not be laid out yet (GTK then
        // refuses to draw it): lay it out now.
        if (GTK_IS_CONTAINER(widget)) gtk_container_check_resize(GTK_CONTAINER(widget));
        int width = gtk_widget_get_allocated_width(widget);
        int height = gtk_widget_get_allocated_height(widget);
        if (width <= 0 || height <= 0) return false;
        cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
        cairo_t* cr = cairo_create(surface);
        gtk_widget_draw(widget, cr);
        cairo_destroy(cr);
        bool ok = cairo_surface_write_to_png(surface, pngPath.utf8_str()) == CAIRO_STATUS_SUCCESS;
        cairo_surface_destroy(surface);
        return ok;
#else
        // Other toolkits: copy from the window's device context.
        wxSize size = window->GetClientSize();
        if (size.x <= 0 || size.y <= 0) return false;
        wxBitmap bitmap(size);
        wxMemoryDC memory(bitmap);
        wxClientDC dc(window);
        memory.Blit(0, 0, size.x, size.y, &dc, 0, 0);
        memory.SelectObject(wxNullBitmap);
        return bitmap.SaveFile(pngPath, wxBITMAP_TYPE_PNG);
#endif
}
