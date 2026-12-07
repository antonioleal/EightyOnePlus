/* EightyOne+ - a small Win32 GDI on the headless VCL's canvases.
 *
 * Upstream's memory viewer and live memory overview draw through GDI:
 * an off-screen bitmap (CreateCompatibleBitmap / CreateDIBSection) selected
 * into a memory DC, TextOut with text and background colours, BitBlt of the
 * machine's character set, GetPixel/SetPixelV, then a BitBlt or StretchBlt
 * onto the form's canvas (Canvas->Handle), which the GUI paints.
 *
 * Here every HDC, HBITMAP and HBRUSH is an object of this file, kept in a
 * registry so that foreign handles (an HFONT is a TFont*, NULL...) are
 * recognised and ignored.  Pixels are TColor values (0x00BBGGRR, like
 * COLORREF, or a system colour from GetSysColor that the GUI resolves).
 * Text uses the built-in 8x13 font (font8x13.inc, X11 misc-fixed); opaque
 * text is also recorded as text runs, which BitBlt carries along, so the
 * GUI can draw it again in a real font.  Blitting marks the destination
 * canvas PixelArt (the GUI then scales it evenly).  The Win32 functions
 * are described at their declarations in windows.h.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "vcl_model.h"
#include "windows.h"

#include <stdio.h>
#include <string.h>
#include <set>
#include <vector>

#include "font8x13.inc"

namespace {

// Base of every GDI object this file hands out (dynamic_cast tells them apart).
struct GdiObject
{
        virtual ~GdiObject() {}
};

// A bitmap: a TBitmap's canvas, or (CreateDIBSection) 32-bit pixels the
// caller writes directly.
struct GdiBitmap : GdiObject
{
        TBitmap* bitmap = nullptr;      // the TBitmap drawn on (NULL for a DIB)
        bool ownsBitmap = false;        // deleted with this object (CreateCompatibleBitmap)
        std::vector<RGBQUAD> dib;       // a DIB section's pixels
        int dibWidth = 0, dibHeight = 0;
        bool topDown = true;            // row 0 at the top (negative biHeight)
        ~GdiBitmap() { if (ownsBitmap) delete bitmap; }
};

// A solid brush (CreateSolidBrush).
struct GdiBrush : GdiObject
{
        COLORREF colour = 0;
};

// A device context: a canvas's own DC, or a memory DC with a selected
// bitmap; plus the TextOut settings.
struct GdiDC : GdiObject
{
        TCanvas* canvas = nullptr;      // a canvas's own DC
        GdiBitmap* selected = nullptr;  // a memory DC's bitmap
        HGDIOBJ font = nullptr;
        COLORREF text = RGB(0, 0, 0);           // SetTextColor
        COLORREF background = RGB(255, 255, 255);       // SetBkColor
        int mode = OPAQUE;                      // SetBkMode
};

// Every live object: a handle not in here is foreign (or deleted).
std::set<GdiObject*>& Objects()
{
        static std::set<GdiObject*> objects;
        return objects;
}

// 'handle' as a T, or NULL if it is not one of ours or not a T.
template <class T> T* As(void* handle)
{
        GdiObject* o = static_cast<GdiObject*>(handle);
        if (!handle || !Objects().count(o)) return nullptr;
        return dynamic_cast<T*>(o);
}

// A new registered T.
template <class T> T* Make()
{
        T* o = new T;
        Objects().insert(o);
        return o;
}

// Unregisters and deletes 'o' (nothing for NULL or a foreign handle).
void Destroy(GdiObject* o)
{
        if (o && Objects().erase(o)) delete o;
}

// What a DC draws on: a canvas, or a DIB's pixels.
struct Surface
{
        TCanvas* canvas = nullptr;
        GdiBitmap* dib = nullptr;
        int width = 0, height = 0;

        // A pixel as COLORREF (CLR_INVALID outside).
        COLORREF Get(int x, int y) const
        {
                if (x < 0 || y < 0 || x >= width || y >= height) return CLR_INVALID_LOCAL;
                if (canvas) return (COLORREF)canvas->Pixels32()[(size_t)y * width + x];
                const RGBQUAD& q = dib->dib[(size_t)(dib->topDown ? y : height - 1 - y) * width + x];
                return RGB(q.rgbRed, q.rgbGreen, q.rgbBlue);
        }
        // Sets a pixel (ignored outside).
        void Set(int x, int y, COLORREF c)
        {
                if (x < 0 || y < 0 || x >= width || y >= height) return;
                if (canvas) { canvas->Pixels32()[(size_t)y * width + x] = (TColor)c; return; }
                RGBQUAD& q = dib->dib[(size_t)(dib->topDown ? y : height - 1 - y) * width + x];
                q.rgbRed = c & 0xFF; q.rgbGreen = (c >> 8) & 0xFF; q.rgbBlue = (c >> 16) & 0xFF;
        }
        void Done() { if (canvas) canvas->Changed(); }  // after drawing: the GUI repaints
        static const COLORREF CLR_INVALID_LOCAL = 0xFFFFFFFF;
};

// What 'handle' draws on, into 's' (a canvas's DC is fitted to its form's
// client area first); false for a foreign DC, no selected bitmap or an
// empty surface.
bool SurfaceOf(HDC handle, Surface& s)
{
        GdiDC* dc = As<GdiDC>(handle);
        if (!dc) return false;
        if (dc->canvas)
        {
                s.canvas = dc->canvas;
                dc->canvas->FitToOwner();
        }
        else if (dc->selected && dc->selected->bitmap)
                s.canvas = dc->selected->bitmap->Canvas;
        else if (dc->selected)
        {
                s.dib = dc->selected;
                s.width = dc->selected->dibWidth;
                s.height = dc->selected->dibHeight;
                return s.width > 0 && s.height > 0;
        }
        else return false;
        s.width = s.canvas->SurfaceWidth();
        s.height = s.canvas->SurfaceHeight();
        return s.width > 0 && s.height > 0;
}

} // namespace

/* ------------------------------------------------- text (canvas and GDI) */

// Draw text in the built-in font: each character a font8x13_width x
// font8x13_height cell, background filled when opaque, within 'clip'.
void EO_DrawText(TCanvas* canvas, int x, int y, const char* text, int length,
                 TColor fg, TColor bg, bool opaque, const TRect* clip)
{
        if (!canvas || !text) return;
        canvas->FitToOwner();
        int w = canvas->SurfaceWidth(), h = canvas->SurfaceHeight();
        if (w <= 0 || h <= 0) return;
        TColor* px = canvas->Pixels32();
        int cx0 = 0, cy0 = 0, cx1 = w, cy1 = h;
        if (clip)
        {
                cx0 = std::max(cx0, clip->Left); cy0 = std::max(cy0, clip->Top);
                cx1 = std::min(cx1, clip->Right); cy1 = std::min(cy1, clip->Bottom);
        }
        for (int i = 0; i < length; i++)
        {
                const unsigned char* glyph = font8x13[(unsigned char)text[i]];
                for (int row = 0; row < font8x13_height; row++)
                {
                        int py = y + row;
                        if (py < cy0 || py >= cy1) continue;
                        for (int col = 0; col < font8x13_width; col++)
                        {
                                int pxx = x + i * font8x13_width + col;
                                if (pxx < cx0 || pxx >= cx1) continue;
                                if (glyph[row] & (0x80 >> col)) px[(size_t)py * w + pxx] = fg;
                                else if (opaque) px[(size_t)py * w + pxx] = bg;
                        }
                }
        }
        if (opaque && length > 0)
        {
                TRect r(std::max(x, cx0), std::max(y, cy0),
                        std::min(x + length * font8x13_width, cx1), std::min(y + font8x13_height, cy1));
                canvas->AddTextRun(r, x, y, text, length, fg, bg);
        }
        canvas->Changed();
}

// The size of 'length' characters in the built-in font.
TSize EO_TextExtent(int length)
{
        return TSize(font8x13_width * length, font8x13_height);
}

/* --------------------------------------------- canvases' and bitmaps' DCs */

// A canvas's own DC (TCanvas::Handle), drawing on the canvas.
HDC EO_GdiCanvasDC(TCanvas* canvas)
{
        GdiDC* dc = Make<GdiDC>();
        dc->canvas = canvas;
        return (HDC)dc;
}

// Frees any GDI object (a canvas's DC or a bitmap's HBITMAP when released).
void EO_GdiRelease(void* handle)
{
        Destroy(As<GdiObject>(handle));
}

// The TBitmap an HBITMAP draws on (NULL for a DIB section or a foreign handle).
TBitmap* EO_GdiBitmapPicture(void* handle)
{
        GdiBitmap* b = As<GdiBitmap>(handle);
        return b ? b->bitmap : nullptr;
}

// An HBITMAP for a TBitmap (TBitmap::Handle); the bitmap is not owned.
void* EO_GdiBitmapFor(TBitmap* bitmap)
{
        GdiBitmap* b = Make<GdiBitmap>();
        b->bitmap = bitmap;
        return b;
}

// Decode a Windows .bmp (1, 4, 8, 24 or 32 bits per pixel, uncompressed)
// into the bitmap's canvas.  False if the file cannot be read.
bool EO_LoadBmp(const char* path, TBitmap* bitmap)
{
        FILE* f = fopen(path, "rb");
        if (!f) return false;
        std::vector<unsigned char> d;
        unsigned char buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0) d.insert(d.end(), buf, buf + n);
        fclose(f);
        auto u16 = [&d](size_t at) { return at + 1 < d.size() ? (unsigned)(d[at] | d[at + 1] << 8) : 0u; };
        auto u32 = [&u16](size_t at) { return u16(at) | u16(at + 2) << 16; };
        if (d.size() < 54 || d[0] != 'B' || d[1] != 'M') return false;
        unsigned offset = u32(10), header = u32(14);
        int width = (int)u32(18), height = (int)u32(22);
        unsigned bpp = u16(28), compression = u32(30), colours = u32(46);
        if (compression != 0 || width <= 0 || height == 0) return false;
        bool topDown = height < 0;
        if (topDown) height = -height;
        if (bpp <= 8 && colours == 0) colours = 1u << bpp;
        size_t palette = 14 + header;
        size_t stride = ((size_t)width * bpp + 31) / 32 * 4;
        if (offset + stride * height > d.size()) return false;

        bitmap->Width = width;
        bitmap->Height = height;
        TCanvas* c = bitmap->Canvas;
        TColor* px = c->Pixels32();
        for (int y = 0; y < height; y++)
        {
                const unsigned char* row = &d[offset + stride * (topDown ? y : height - 1 - y)];
                for (int x = 0; x < width; x++)
                {
                        unsigned r, g, b;
                        if (bpp <= 8)
                        {
                                unsigned index = bpp == 8 ? row[x]
                                               : bpp == 4 ? (row[x / 2] >> (x % 2 ? 0 : 4)) & 15
                                               : (row[x / 8] >> (7 - x % 8)) & 1;
                                size_t e = palette + 4 * std::min(index, colours - 1);
                                b = d[e]; g = d[e + 1]; r = d[e + 2];
                        }
                        else
                        {
                                const unsigned char* p = row + x * (bpp / 8);
                                b = p[0]; g = p[1]; r = p[2];
                        }
                        px[(size_t)y * width + x] = (TColor)RGB(r, g, b);
                }
        }
        c->Changed();
        return true;
}

/* -------------------------------------------- Win32 (see windows.h) */

extern "C" {

COLORREF GetSysColor(int index)
{
        return (COLORREF)(0xFF000000u | (unsigned)index);       // a TColor system colour
}

HDC CreateCompatibleDC(HDC)
{
        return (HDC)Make<GdiDC>();
}

BOOL DeleteDC(HDC dc)
{
        if (!As<GdiDC>(dc) || As<GdiDC>(dc)->canvas) return FALSE;     // not a canvas's own
        Destroy(As<GdiDC>(dc));
        return TRUE;
}

HGDIOBJ SelectObject(HDC handle, HGDIOBJ obj)
{
        GdiDC* dc = As<GdiDC>(handle);
        if (!dc || !obj) return NULL;
        if (GdiBitmap* b = As<GdiBitmap>(obj))
        {
                HGDIOBJ old = dc->selected;
                dc->selected = b;
                return old;
        }
        if (As<GdiObject>(obj)) return NULL;    // brushes: not selected here
        HGDIOBJ old = dc->font;                 // anything else: a font (TFont*)
        dc->font = obj;
        return old;
}

BOOL DeleteObject(HGDIOBJ obj)
{
        GdiObject* o = As<GdiObject>(obj);
        if (!o || dynamic_cast<GdiDC*>(o)) return FALSE;
        Destroy(o);
        return TRUE;
}

HBRUSH CreateSolidBrush(COLORREF c)
{
        GdiBrush* b = Make<GdiBrush>();
        b->colour = c;
        return (HBRUSH)b;
}

HBITMAP CreateCompatibleBitmap(HDC, int width, int height)
{
        GdiBitmap* b = Make<GdiBitmap>();
        b->bitmap = new TBitmap;
        b->ownsBitmap = true;
        b->bitmap->Width = std::max(width, 1);
        b->bitmap->Height = std::max(height, 1);
        b->bitmap->Canvas->Changed();           // a canvas, white
        return (HBITMAP)b;
}

HBITMAP CreateDIBSection(HDC, const BITMAPINFO* info, UINT, void** bits, HANDLE, DWORD)
{
        if (!info || info->bmiHeader.biBitCount != 32 || info->bmiHeader.biWidth <= 0) return NULL;
        GdiBitmap* b = Make<GdiBitmap>();
        b->dibWidth = info->bmiHeader.biWidth;
        b->dibHeight = info->bmiHeader.biHeight < 0 ? -info->bmiHeader.biHeight : info->bmiHeader.biHeight;
        b->topDown = info->bmiHeader.biHeight < 0;
        b->dib.assign((size_t)b->dibWidth * b->dibHeight, RGBQUAD{ 0, 0, 0, 0 });
        if (bits) *bits = b->dib.data();
        return (HBITMAP)b;
}

int FillRect(HDC dc, const RECT* r, HBRUSH brush)
{
        Surface s;
        if (!r || !SurfaceOf(dc, s)) return 0;
        // (HBRUSH)(COLOR_xxx + 1): a system colour's brush
        uintptr_t value = (uintptr_t)brush;
        COLORREF c = value > 0 && value <= 64 ? GetSysColor((int)value - 1)
                   : As<GdiBrush>(brush) ? As<GdiBrush>(brush)->colour : RGB(255, 255, 255);
        for (LONG y = std::max(r->top, (LONG)0); y < std::min(r->bottom, (LONG)s.height); y++)
                for (LONG x = std::max(r->left, (LONG)0); x < std::min(r->right, (LONG)s.width); x++)
                        s.Set(x, y, c);
        s.Done();
        return 1;
}

BOOL StretchBlt(HDC dst, int dx, int dy, int dw, int dh, HDC src, int sx, int sy, int sw, int sh, DWORD)
{
        Surface d, s;
        if (!SurfaceOf(dst, d) || !SurfaceOf(src, s) || dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return FALSE;
        for (int y = 0; y < dh; y++)
        {
                int ty = dy + y, fy = sy + (int)((long long)y * sh / dh);
                if (ty < 0 || ty >= d.height || fy < 0 || fy >= s.height) continue;
                for (int x = 0; x < dw; x++)
                {
                        int tx = dx + x, fx = sx + (int)((long long)x * sw / dw);
                        if (tx < 0 || tx >= d.width || fx < 0 || fx >= s.width) continue;
                        d.Set(tx, ty, s.Get(fx, fy));
                }
        }
        if (d.canvas) d.canvas->PixelArt = true;
        d.Done();
        return TRUE;
}

BOOL BitBlt(HDC dst, int dx, int dy, int w, int h, HDC src, int sx, int sy, DWORD rop)
{
        if (!StretchBlt(dst, dx, dy, w, h, src, sx, sy, w, h, rop)) return FALSE;
        Surface d, s;
        if (SurfaceOf(dst, d) && SurfaceOf(src, s) && d.canvas)     // the text goes along
                d.canvas->CopyTextRuns(s.canvas, TRect(sx, sy, sx + w, sy + h), dx, dy);
        return TRUE;
}

COLORREF GetPixel(HDC dc, int x, int y)
{
        Surface s;
        if (!SurfaceOf(dc, s)) return 0xFFFFFFFF;               // CLR_INVALID
        return s.Get(x, y);
}

BOOL SetPixelV(HDC dc, int x, int y, COLORREF c)
{
        Surface s;
        if (!SurfaceOf(dc, s)) return FALSE;
        s.Set(x, y, c);
        s.Done();
        return TRUE;
}

COLORREF SetTextColor(HDC handle, COLORREF c)
{
        GdiDC* dc = As<GdiDC>(handle);
        if (!dc) return 0;
        COLORREF old = dc->text;
        dc->text = c;
        return old;
}

COLORREF SetBkColor(HDC handle, COLORREF c)
{
        GdiDC* dc = As<GdiDC>(handle);
        if (!dc) return 0;
        COLORREF old = dc->background;
        dc->background = c;
        return old;
}

COLORREF GetBkColor(HDC handle)
{
        GdiDC* dc = As<GdiDC>(handle);
        return dc ? dc->background : 0;
}

int SetBkMode(HDC handle, int mode)
{
        GdiDC* dc = As<GdiDC>(handle);
        if (!dc) return 0;
        int old = dc->mode;
        dc->mode = mode;
        return old;
}

BOOL TextOut(HDC handle, int x, int y, const char* text, int length)
{
        GdiDC* dc = As<GdiDC>(handle);
        Surface s;
        if (!dc || !SurfaceOf(handle, s) || !s.canvas) return FALSE;
        EO_DrawText(s.canvas, x, y, text, length, (TColor)dc->text, (TColor)dc->background,
                    dc->mode == OPAQUE, nullptr);
        return TRUE;
}

BOOL GetClientRect(HWND window, LPRECT rect)
{
        if (!rect) return FALSE;
        for (TForm* f : TForm::Instances())
                if ((void*)f == window)
                {
                        rect->left = rect->top = 0;
                        rect->right = f->ClientWidth;
                        rect->bottom = f->ClientHeight;
                        return TRUE;
                }
        return FALSE;
}

} // extern "C"
