/* EightyOne+ - a picture of one of the program's windows (Windows; GTK:
 * capture.cpp, Cocoa: capture_mac.mm).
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
#include <wx/image.h>
#include <wx/dcmemory.h>
#include <wx/msw/wrapwin.h>

#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 0x00000002
#endif

// Whether 'image' has anything on it (a failed capture is all black).
static bool Drawn(const wxImage& image)
{
        const unsigned char* p = image.GetData();
        size_t n = (size_t)image.GetWidth() * image.GetHeight() * 3;
        for (size_t i = 0; i < n; i++) if (p[i]) return true;
        return false;
}

// The window's inside, by 'method': 0 and 1, Windows asks the window to
// draw itself into a bitmap (PrintWindow: other windows on top don't
// matter; 0 serves every form on Windows 11; 1 goes through the desktop
// compositor, which a remote session may leave black); 2, a copy of its
// pixels on the screen (the gallery brings each form to the front).
// A desktop that is not shown (a minimised or closed remote session)
// draws nothing: every method then gives black.
static wxImage Grab(HWND hwnd, int width, int height, int method)
{
        wxBitmap bitmap(width, height, 24);
        bool ok;
        {
                wxMemoryDC dc(bitmap);
                HDC hdc = (HDC)dc.GetHDC();
                if (method < 2)
                        ok = PrintWindow(hwnd, hdc, PW_CLIENTONLY | (method ? PW_RENDERFULLCONTENT : 0)) != 0;
                else
                {
                        HDC screen = GetDC(hwnd);
                        ok = screen && BitBlt(hdc, 0, 0, width, height, screen, 0, 0, SRCCOPY);
                        if (screen) ReleaseDC(hwnd, screen);
                }
                dc.SelectObject(wxNullBitmap);
        }
        return ok ? bitmap.ConvertToImage() : wxImage();
}

bool CaptureWindow(wxWindow* window, const wxString& pngPath)
{
        if (!window || !window->IsShown()) return false;
        window->Update();                       // pending paints first
        HWND hwnd = (HWND)window->GetHWND();
        if (!hwnd) return false;
        RECT client;
        if (!GetClientRect(hwnd, &client)) return false;
        int width = client.right - client.left, height = client.bottom - client.top;
        if (width <= 0 || height <= 0) return false;

        for (int method = 0; method < 3; method++)
        {
                wxImage image = Grab(hwnd, width, height, method);
                if (!image.IsOk() || !Drawn(image)) continue;
                wxImage::AddHandler(new wxPNGHandler);  // (ignored if already there)
                return image.SaveFile(pngPath, wxBITMAP_TYPE_PNG);
        }
        return false;
}
