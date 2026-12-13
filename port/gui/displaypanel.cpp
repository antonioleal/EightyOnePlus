/* EightyOne+ - the emulator display.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "displaypanel.h"
#include "keymap.h"

#include <wx/dcbuffer.h>
#include <wx/bitmap.h>

DisplayPanel::DisplayPanel(wxWindow* parent)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxWANTS_CHARS | wxNO_BORDER),
          width_(320), height_(240)
{
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        image_.Create(width_, height_, true);

        Bind(wxEVT_PAINT, &DisplayPanel::OnPaint, this);
        Bind(wxEVT_SIZE, &DisplayPanel::OnSize, this);
        Bind(wxEVT_KEY_DOWN, &DisplayPanel::OnKey, this);
        Bind(wxEVT_KEY_UP, &DisplayPanel::OnKey, this);
        Bind(wxEVT_KILL_FOCUS, &DisplayPanel::OnKillFocus, this);
        // Clicking the picture gives it the keyboard back.
        Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& e) { SetFocus(); e.Skip(); });
}

void DisplayPanel::SetFrame(const uint32_t* pixels, int width, int height, int stride)
{
        if (width != width_ || height != height_ || !image_.IsOk())
        {
                width_ = width;
                height_ = height;
                image_.Create(width_, height_, false);
        }

        unsigned char* rgb = image_.GetData();
        for (int y = 0; y < height; y++)
        {
                const uint32_t* src = pixels + (size_t)y * stride;
                for (int x = 0; x < width; x++)
                {
                        uint32_t p = src[x];
                        *rgb++ = (unsigned char)(p >> 16);
                        *rgb++ = (unsigned char)(p >> 8);
                        *rgb++ = (unsigned char)p;
                }
        }
        frameTime_ = std::chrono::steady_clock::now();
        painted_ = false;
        Refresh(false);
}

bool DisplayPanel::AwaitingPaint() const
{
        return !painted_ && std::chrono::steady_clock::now() - frameTime_ < std::chrono::milliseconds(100);
}

void DisplayPanel::OnPaint(wxPaintEvent&)
{
        painted_ = true;
        wxAutoBufferedPaintDC dc(this);
        wxSize client = GetClientSize();

        dc.SetBackground(whiteBars_ ? *wxWHITE_BRUSH : *wxBLACK_BRUSH);
        dc.Clear();
        if (!image_.IsOk() || client.x <= 0 || client.y <= 0) return;

        // Largest size with the frame's aspect ratio that fits the panel,
        // or all of it.
        double scale = std::min((double)client.x / width_, (double)client.y / height_);
        int w = stretch_ ? client.x : std::max(1, (int)(width_ * scale));
        int h = stretch_ ? client.y : std::max(1, (int)(height_ * scale));

        wxImage scaled = (w == width_ && h == height_) ? image_ : image_.Scale(w, h, wxIMAGE_QUALITY_NEAREST);
        dc.DrawBitmap(wxBitmap(scaled), (client.x - w) / 2, (client.y - h) / 2);
}

void DisplayPanel::SetFit(bool stretch, bool whiteBars)
{
        if (stretch == stretch_ && whiteBars == whiteBars_) return;
        stretch_ = stretch;
        whiteBars_ = whiteBars;
        Refresh(false);
}

void DisplayPanel::OnSize(wxSizeEvent& event)
{
        Refresh(false);
        event.Skip();
}

void DisplayPanel::OnKey(wxKeyEvent& event)
{
        int vk = WxKeyToVK(event);
        if (!vk)
        {
                event.Skip();           // e.g. function keys: menu shortcuts
                return;
        }
        bool down = event.GetEventType() == wxEVT_KEY_DOWN;
        bool alt = event.GetKeyCode() == WXK_ALT || event.AltDown();
#ifdef __WXOSX__
        // Keys pressed with Command are menu shortcuts (or the system's).
        if (down && event.CmdDown())
        {
                event.Skip();
                return;
        }
#endif

        // Key releases always reach the emulator (no stuck keys).  Presses
        // with Alt belong to the menus, as upstream's PCKeyDown ignores keys
        // while Alt is held; Alt itself is still noted.
        if (!down)
        {
                if (OnKeyUp) OnKeyUp(vk);
        }
        else if (!alt || event.GetKeyCode() == WXK_ALT)
        {
                if (OnKeyDown) OnKeyDown(vk);
        }
        if (alt) event.Skip();
}

void DisplayPanel::OnKillFocus(wxFocusEvent& event)
{
        // Keys released while another window has the focus never reach us.
        if (OnFocusLost) OnFocusLost();
        event.Skip();
}
