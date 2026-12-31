/* EightyOne+ - wx view of an upstream (headless VCL) form.
 *
 * The upstream forms (HW_.cpp, kb_.cpp, sound/SoundForm.cpp ...) run
 * unchanged on plain-data controls (port/compat/vcl_model.h) created from
 * their .dfm.  This view gives them a face: one wx widget per control, at
 * the .dfm position scaled for the GTK font.  Group boxes and panels are
 * drawn as siblings of their children (positions are offset), tab sheets
 * become notebook pages.
 *
 * Input is pushed into the model the way the VCL would deliver it (e.g.
 * a checkbox click sets Checked, which fires OnClick); afterwards every
 * widget is refreshed from the model, so whatever the form's code changed
 * (captions, enabled state, combo-box contents, visibility) shows up.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "formview.h"
#include <cmath>
#include "appicon.h"

#include <wx/panel.h>
#include <wx/notebook.h>
#include <wx/stattext.h>
#include <wx/statbox.h>
#include <wx/checkbox.h>
#include <wx/radiobut.h>
#include <wx/choice.h>
#include <wx/combobox.h>
#include <wx/textctrl.h>
#include <wx/button.h>
#include <wx/tglbtn.h>
#include <wx/slider.h>
#include <wx/gauge.h>
#include <wx/dcclient.h>
#include <wx/evtloop.h>
#include <wx/listctrl.h>
#include <wx/listbox.h>
#include <wx/scrolbar.h>
#include <wx/dcclient.h>
#include <wx/menu.h>
#include <wx/mstream.h>
#include <wx/image.h>
#include <wx/bitmap.h>
#include <wx/renderer.h>
#include <wx/dcbuffer.h>
#include <wx/display.h>
#include <wx/statbmp.h>
#include <wx/bmpbndl.h>
#include <wx/settings.h>
#ifdef EO_HAVE_GTK3
#include <gtk/gtk.h>
#endif
#ifdef __WXMSW__
#include <wx/msw/wrapwin.h>        // a drop-down list's state (CB_GETDROPPEDSTATE)
#endif
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>

// The headless VCL, after the wx headers (it brings Win32-style names).
#include "vcl_model.h"
#include "main_.h"
#include "keymap.h"
#ifdef __WXOSX__
#include "macchoice.h"
#endif

namespace {

// The model object as a T, or NULL.
template <class T> T* As(TObject* o) { return dynamic_cast<T*>(o); }

// Shrink a button's font until its caption fits (Windows uses an 8pt font
// for the 65-pixel machine buttons).
void FitLabel(wxWindow* w, int width)
{
        wxFont font = w->GetFont();
        wxString label = w->GetLabel();
        label.Replace("&", "");
        while (font.GetPointSize() > 6 && w->GetTextExtent(label).x > width - 8)
        {
                font.SetPointSize(font.GetPointSize() - 1);
                w->SetFont(font);
        }
}

// Model text -> wx text, and back.
wxString W(const AnsiString& s)
{
        // Form text is Windows-1252/Latin-1; '&' marks a mnemonic in both
        // toolkits.
        return wxString(s.c_str(), wxConvISO8859_1);
}

// And back: wx text to the forms' Latin-1.
AnsiString A(const wxString& s)
{
        return AnsiString(s.mb_str(wxConvISO8859_1).data());
}

// VCL colours (0x00BBGGRR or system colours) -> wx.
wxColour Colour(TColor c)
{
        if (c == clDefault || c == clNone) return wxNullColour;
        if ((unsigned)c & 0xFF000000u)
        {
                switch (c & 0xFF)
                {
                case 0x05: return wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
                case 0x08: return wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
                case 0x0D: return wxSystemSettings::GetColour(wxSYS_COLOUR_HOTLIGHT);  // links
                case 0x0E: return wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHTTEXT);
                case 0x0F: return wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE);
                case 0x11: return wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);
                case 0x12: return wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT);
                default:   return wxNullColour;
                }
        }
        return wxColour(c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF);
}

// A word-wrapped label laid out for more than one line (13 pixels each);
// a one-line label keeps its line, as it fitted in the VCL (the toolkit's
// font being a little wider would otherwise break it).
static bool WrapsLabel(TControl* c)
{
        TLabel* label = As<TLabel>(c);
        return label && label->WordWrap && label->Height > 19;
}

// A check box's or radio button's new caption (the hardware dialog's
// "ZXpand" becomes "ZXpand+" for the ZX81), only when it changes: the box
// was made as wide as its first caption and grows to fit the new one (a
// longer caption in the old width made GTK complain, "gtk_box_gadget_
// distribute: assertion 'size >= 0' failed in GtkCheckButton", at every
// Sync).
static void Relabel(wxControl* w, const wxString& caption)
{
        if (w->GetLabel() == caption) return;
        w->SetLabel(caption);
        w->InvalidateBestSize();
        wxSize best = w->GetBestSize();
        if (best.x > w->GetSize().x) w->SetSize(wxSize(best.x, w->GetSize().y));
}

// A one-line label whose caption is right-justified or centred in it.
static bool AlignsLabel(TControl* c)
{
        TLabel* label = As<TLabel>(c);
        if (!label || WrapsLabel(c)) return false;
        return label->Alignment == taRightJustify || (label->Alignment == taCenter && !label->AutoSize);
}

// A control's own font (style and size from the .dfm) on top of the
// dialog's default one.
void ApplyFont(wxWindow* w, TControl* c, double scale)
{
        wxFont font = w->GetFont();
        if (c->Font->Style & fsBold) font.SetWeight(wxFONTWEIGHT_BOLD);
        if (c->Font->Style & fsItalic) font.SetStyle(wxFONTSTYLE_ITALIC);
        if (c->Font->Style & fsUnderline) font.SetUnderlined(true);
        if (c->Font->Height < -11)      // the forms' default is -11 (8pt at 96 dpi)
                font.SetPixelSize(wxSize(0, (int)(-c->Font->Height * scale)));
        else if (c->Font->Height < 0 && c->Font->Height > -11)  // smaller: scaled down from the default
                font.SetFractionalPointSize(font.GetFractionalPointSize() * -c->Font->Height / 11.0);
        AnsiString name = c->Font->Name.LowerCase();
        if (name == "fixedsys" || name.Pos("courier") || name == "terminal" || name == "lucida console")
        {
                wxFont fixed(font.GetPointSize(), wxFONTFAMILY_TELETYPE, font.GetStyle(), font.GetWeight());
                if (fixed.IsOk()) font = fixed;
        }
        w->SetFont(font);
        wxColour fg = Colour(c->Font->Color);
        if (fg.IsOk() && c->Font->Color != clWindowText) w->SetForegroundColour(fg);
}

// The forms were laid out for Windows' 21-pixel text boxes and combo boxes
// and 23-25 pixel buttons; GTK's default theme makes them ~34 pixels high
// (and pads buttons widely), so rows of them overlap.
// Controls marked with this get less padding (only in the forms).
void CompactStyle(wxWindow* w)
{
#ifdef EO_HAVE_GTK3
        static bool installed = false;
        if (!installed)
        {
                installed = true;
                GtkCssProvider* css = gtk_css_provider_new();
                gtk_css_provider_load_from_data(css,
                        "entry.eo-compact { min-height: 0; padding: 1px 4px; }\n"
                        "combobox.eo-compact button, combobox.eo-compact entry "
                        "{ min-height: 0; padding-top: 1px; padding-bottom: 1px; }\n"
                        "button.eo-compact { min-height: 0; min-width: 0; padding: 2px 4px; }\n", -1, NULL);
                gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css),
                                                          GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
                g_object_unref(css);
        }
        GtkWidget* widget = static_cast<GtkWidget*>(w->GetHandle());
        if (widget) gtk_style_context_add_class(gtk_widget_get_style_context(widget), "eo-compact");
        w->InvalidateBestSize();
        w->SetSize(wxSize(w->GetSize().x, w->GetBestSize().y));
#elif defined(__WXOSX__)
        // Cocoa's small controls are close to the Windows sizes.
        wxFont font = w->GetFont();
        w->SetWindowVariant(wxWINDOW_VARIANT_SMALL);
        w->SetFont(font);       // keep the form's font
        w->InvalidateBestSize();
        w->SetSize(wxSize(w->GetSize().x, w->GetBestSize().y));
#else
        (void)w;
#endif
}

// Controls that hold others: drawn as a box or panel beside (not around)
// their children, whose positions are offset instead.
bool IsContainer(TControl* c)
{
        return As<TGroupBox>(c) || As<TPanel>(c) || As<TToolBar>(c);
}

// Scale2x (EPX): the picture at twice its size, each pixel made 2x2 and
// its corners taken from the neighbours where two of them meet diagonally,
// so pixel art's diagonals and curves stay smooth instead of turning into
// steps.
static wxImage Scale2x(const wxImage& src)
{
        const int w = src.GetWidth(), h = src.GetHeight();
        const unsigned char* in = src.GetData();
        wxImage out(2 * w, 2 * h, false);
        unsigned char* o = out.GetData();
        auto px = [&](int x, int y) {
                x = std::min(std::max(x, 0), w - 1);
                y = std::min(std::max(y, 0), h - 1);
                return in + 3 * ((size_t)y * w + x);
        };
        auto same = [](const unsigned char* a, const unsigned char* b) {
                return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
        };
        for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                {
                        const unsigned char *P = px(x, y), *A = px(x, y - 1), *B = px(x + 1, y),
                                            *C = px(x - 1, y), *D = px(x, y + 1);
                        const unsigned char* e[4] = { P, P, P, P };
                        if (!same(A, D) && !same(C, B))
                        {
                                if (same(C, A)) e[0] = A;
                                if (same(A, B)) e[1] = B;
                                if (same(D, C)) e[2] = C;
                                if (same(B, D)) e[3] = D;
                        }
                        for (int i = 0; i < 4; i++)
                                memcpy(o + 3 * ((size_t)(2 * y + i / 2) * 2 * w + 2 * x + i % 2), e[i], 3);
                }
        return out;
}

// A stretched picture from the .dfm at 'size'.  The keyboard maps (F1,
// the 128 keypad, the ZX80 functions strip) are the port's PNGs
// ('pixelArt' false, port/resources/keyboards), scaled smoothly.  A .bmp
// of upstream's would be pixel art: a few flat colours with letters 7
// pixels high, which plain smooth scaling blurs; enlarged, it is doubled
// with Scale2x until at least 1.5 times 'size', then reduced to it by
// averaging: sharp edges, rounded letters.
static void StretchPicture(wxImage& image, const wxSize& size, bool pixelArt)
{
        if (pixelArt && !image.HasAlpha() && size.x > image.GetWidth() * 11 / 10)
                while (image.GetWidth() * 2 < size.x * 3)
                        image = Scale2x(image);
        image.Rescale(size.x, size.y, wxIMAGE_QUALITY_HIGH);
}

// Whether a picture from the .dfm is one of the port's PNGs (not a .bmp).
static bool IsPng(const TBitmap* picture)
{
        static const unsigned char pngSignature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
        return picture && picture->Data.size() >= 8 &&
               std::equal(pngSignature, pngSignature + 8, picture->Data.begin());
}

wxBitmap GlyphBitmap(const TBitmap* glyph, double scale, bool transparent);

// A stretched picture (TImage::Stretch) at 'size': a bitmap or PNG scaled
// to it (StretchPicture).
static wxImage StretchedImage(const TBitmap* picture, const wxSize& size, bool transparent)
{
        if (IsPng(picture))     // at its full size (not DataScale's), then scaled
        {
                wxMemoryInputStream png(picture->Data.data(), picture->Data.size());
                wxImage image;
                if (!image.LoadFile(png, wxBITMAP_TYPE_PNG)) return wxImage();
                StretchPicture(image, size, false);
                return image;
        }
        wxBitmap bmp = GlyphBitmap(picture, 1.0, transparent);
        if (!bmp.IsOk()) return wxImage();
        wxImage image = bmp.ConvertToImage();
        StretchPicture(image, size, !IsPng(picture));
        return image;
}

// A button glyph from the .dfm (a Windows .bmp).  As in Delphi, the
// bottom-left pixel's colour is transparent.
wxBitmap GlyphBitmap(const TBitmap* glyph, double scale, bool transparent = true)
{
        if (!glyph || glyph->Data.size() < 54) return wxNullBitmap;

        // A PNG (the port's own pictures): its alpha channel is the mask.
        static const unsigned char pngSignature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
        if (std::equal(pngSignature, pngSignature + 8, glyph->Data.begin()))
        {
                wxMemoryInputStream png(glyph->Data.data(), glyph->Data.size());
                wxImage image;
                if (!image.LoadFile(png, wxBITMAP_TYPE_PNG)) return wxNullBitmap;
                // An enlarged PNG (DataScale) is shown at the picture's size.
                double f = (scale > 1.2 ? scale : 1.0) / glyph->DataScale;
                int w = std::max(1, (int)(image.GetWidth() * f + 0.5)), h = std::max(1, (int)(image.GetHeight() * f + 0.5));
                if (w != image.GetWidth() || h != image.GetHeight())
                        image.Rescale(w, h, wxIMAGE_QUALITY_HIGH);
                (void)transparent;
                return wxBitmap(image);
        }

        // Delphi stores only the palette entries in use (biClrUsed) but may
        // leave the file header's sizes as for a full palette; Windows copes,
        // wx trusts the header.  Recompute bfSize and bfOffBits.
        std::vector<unsigned char> bmp(glyph->Data);
        auto le32 = [&bmp](size_t at) {
                return (uint32_t)bmp[at] | (uint32_t)bmp[at + 1] << 8 | (uint32_t)bmp[at + 2] << 16 | (uint32_t)bmp[at + 3] << 24;
        };
        auto put32 = [&bmp](size_t at, uint32_t v) {
                for (int i = 0; i < 4; i++) bmp[at + i] = (unsigned char)(v >> (8 * i));
        };
        uint32_t infoSize = le32(14);
        unsigned bpp = bmp[28] | bmp[29] << 8;
        uint32_t colours = le32(46);
        if (colours == 0 && bpp <= 8) colours = 1u << bpp;
        uint32_t offBits = 14 + infoSize + 4 * colours;
        if (le32(10) > bmp.size() && offBits < bmp.size())
        {
                put32(2, (uint32_t)bmp.size());
                put32(10, offBits);
        }

        wxMemoryInputStream in(bmp.data(), bmp.size());
        wxImage image;
        if (!image.LoadFile(in, wxBITMAP_TYPE_BMP)) return wxNullBitmap;
        int h = image.GetHeight();
        if (transparent) image.SetMaskColour(image.GetRed(0, h - 1), image.GetGreen(0, h - 1), image.GetBlue(0, h - 1));
        if (scale > 1.2)
                image.Rescale((int)(image.GetWidth() * scale), (int)(h * scale), wxIMAGE_QUALITY_NEAREST);
        return wxBitmap(image);
}

// A picture-only speed button (Delphi's flat toolbar buttons).  GTK's own
// buttons need more padding than these 25-30 pixel buttons have, so this
// draws the native button frame itself with the glyph in the middle.
class GlyphButton : public wxControl
{
public:
        GlyphButton(wxWindow* parent, const wxBitmap& glyph, const wxPoint& pos, const wxSize& size)
                : wxControl(parent, wxID_ANY, pos, size, wxBORDER_NONE),
                  glyph_(glyph), disabled_(glyph.ConvertToDisabled()), down_(false), hover_(false), pressed_(false)
        {
                SetBackgroundStyle(wxBG_STYLE_PAINT);
                Bind(wxEVT_PAINT, &GlyphButton::OnPaint, this);
                Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent&) { hover_ = true; Refresh(); });
                Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent&) { hover_ = pressed_ = false; Refresh(); });
                Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent&) { pressed_ = true; Refresh(); });
                Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) {
                        bool click = pressed_;
                        pressed_ = false;
                        Refresh();
                        if (click && OnClick) OnClick();
                });
        }

        void SetDown(bool down) { if (down != down_) { down_ = down; Refresh(); } }    // shown pressed in
        std::function<void()> OnClick;  // a press and release over the button

private:
        // The frame only while hovered, pressed or down (flat buttons); the
        // glyph centred, shifted a pixel when pressed, greyed when disabled.
        void OnPaint(wxPaintEvent&)
        {
                wxAutoBufferedPaintDC dc(this);
                dc.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));
                dc.Clear();
                wxRect r(GetClientSize());
                int flags = 0;
                if (down_ || pressed_) flags |= wxCONTROL_PRESSED;
                if (hover_) flags |= wxCONTROL_CURRENT;
                if (!IsEnabled()) flags |= wxCONTROL_DISABLED;
                if (down_ || pressed_ || hover_)
                        wxRendererNative::Get().DrawPushButton(this, dc, r, flags);
                const wxBitmap& b = IsEnabled() ? glyph_ : disabled_;
                int shift = (down_ || pressed_) ? 1 : 0;
                dc.DrawBitmap(b, (r.width - b.GetWidth()) / 2 + shift, (r.height - b.GetHeight()) / 2 + shift, true);
        }

        wxBitmap glyph_, disabled_;     // the picture, and its greyed copy
        bool down_, hover_, pressed_;   // Down; pointer over it; mouse button held on it
};

// What code drew on a bitmap's canvas (e.g. the ZX printer's paper),
// 'size' pixels (scaled to fit).
wxBitmap CanvasBitmap(TCanvas* canvas, wxSize size)
{
        int w = canvas->SurfaceWidth(), h = canvas->SurfaceHeight();
        if (w <= 0 || h <= 0 || size.x <= 0 || size.y <= 0) return wxNullBitmap;
        wxImage image(w, h);
        const std::vector<TColor>& px = canvas->Surface();
        unsigned char* rgb = image.GetData();
        for (size_t i = 0; i < (size_t)w * h; i++)
        {
                wxColour c = Colour(px[i]);
                if (!c.IsOk()) c = *wxWHITE;
                rgb[i * 3] = c.Red(); rgb[i * 3 + 1] = c.Green(); rgb[i * 3 + 2] = c.Blue();
        }
        if (w != size.x || h != size.y) image.Rescale(size.x, size.y, wxIMAGE_QUALITY_NEAREST);
        return wxBitmap(image);
}

// Build a wx menu from the TMenuItems whose Parent is 'parent'.
void BuildMenu(wxMenu* menu, TForm* form, TControl* parent, std::map<int, TMenuItem*>& ids)
{
        // The visible items, without the separators the VCL hides
        // (AutoLineReduction): at the start or end, or after another one.
        std::vector<TMenuItem*> shown;
        for (TComponent* comp : form->Components)
        {
                TMenuItem* item = dynamic_cast<TMenuItem*>(comp);
                if (!item || item->Parent != parent || !item->Visible) continue;
                if (item->Caption == "-" && (shown.empty() || shown.back()->Caption == "-")) continue;
                shown.push_back(item);
        }
        while (!shown.empty() && shown.back()->Caption == "-") shown.pop_back();
        for (TMenuItem* item : shown)
        {
                if (item->Caption == "-")
                {
                        menu->AppendSeparator();
                        continue;
                }
                bool hasChildren = false;
                for (TComponent* c : form->Components)
                {
                        TMenuItem* sub = dynamic_cast<TMenuItem*>(c);
                        if (sub && sub->Parent == item) { hasChildren = true; break; }
                }
                wxString caption(item->Caption.c_str(), wxConvISO8859_1);
                if (hasChildren)
                {
                        wxMenu* submenu = new wxMenu;
                        BuildMenu(submenu, form, item, ids);
                        menu->AppendSubMenu(submenu, caption)->Enable(item->Enabled);
                        continue;
                }
                int id = wxWindow::NewControlId();
                ids[id] = item;
                wxMenuItem* mi = item->Checked || item->RadioItem
                        ? menu->AppendCheckItem(id, caption)
                        : menu->Append(id, caption);
                if (mi->IsCheckable()) mi->Check(item->Checked);
                mi->Enable(item->Enabled);
        }
}

// A form's status bar (TStatusBar): its panels' texts side by side, the
// last one taking the rest of the width.
class StatusLine : public wxControl
{
public:
        StatusLine(wxWindow* parent, TStatusBar* bar, double scale, const wxPoint& pos, const wxSize& size)
                : wxControl(parent, wxID_ANY, pos, size, wxBORDER_NONE), bar_(bar), scale_(scale)
        {
                SetBackgroundStyle(wxBG_STYLE_PAINT);
                Bind(wxEVT_PAINT, [this](wxPaintEvent&) { Paint(); });
        }
        // Repaint if the texts changed.
        void SyncTexts()
        {
                wxString all;
                for (int i = 0; i < bar_->Panels->Count(); i++)
                        all << W(bar_->Panels->Items[i]->Text) << '\n' << bar_->Panels->Items[i]->Width << '\n';
                if (all != shown_) { shown_ = all; Refresh(); }
        }
private:
        // A line on top, then each panel's text (ellipsized) with a divider.
        void Paint()
        {
                wxAutoBufferedPaintDC dc(this);
                wxSize sz = GetClientSize();
                dc.SetBackground(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE)));
                dc.Clear();
                dc.SetFont(GetParent()->GetFont());
                dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT));
                dc.SetPen(wxPen(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNSHADOW)));
                dc.DrawLine(0, 0, sz.x, 0);
                int x = 0, n = bar_->Panels->Count();
                for (int i = 0; i < n && x < sz.x; i++)
                {
                        int w = (i == n - 1) ? sz.x - x : (int)(bar_->Panels->Items[i]->Width * scale_);
                        wxRect r(x + 4, 1, std::max(w - 8, 0), sz.y - 1);
                        dc.DrawLabel(wxControl::Ellipsize(W(bar_->Panels->Items[i]->Text), dc, wxELLIPSIZE_END, r.width),
                                     r, wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL);
                        x += w;
                        if (i < n - 1) dc.DrawLine(x - 1, 3, x - 1, sz.y - 2);
                }
        }
        TStatusBar* bar_;
        double scale_;                  // .dfm -> screen pixels
        wxString shown_;                // texts and widths last painted
};

} // namespace

double FormView::DfmScale(wxWindow* w)
{
        // MS Sans Serif 8pt: 13-pixel lines, 6 pixels an average character
        // (Windows' dialog base units).  The larger of the two ratios, so
        // the text fits both ways: GTK's fonts are relatively taller (the
        // height decides), the Mac's relatively wider (the width does:
        // scaled by height its text overran its labels and buttons).
        wxClientDC dc(w);
        dc.SetFont(w->GetFont());
        double byHeight = dc.GetCharHeight() / 13.0;
        wxCoord width = 0, height = 0;
        dc.GetTextExtent("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ", &width, &height);
        double byWidth = width / 52.0 / 6.0;
        return std::max(1.0, std::max(byHeight, byWidth));
}

FormView::FormView(wxWindow* parent, TForm* form)
        : wxDialog(parent, wxID_ANY, W(form->Caption), wxDefaultPosition, wxDefaultSize,
                   form->Borderless ? (wxBORDER_NONE | wxSTAY_ON_TOP)
                                    : (wxDEFAULT_DIALOG_STYLE | (form->Resizable ? wxRESIZE_BORDER : 0))),
          form_(form), scale_(1.0), syncing_(false), modal_(false), hasGrid_(false), canvasVersion_(0),
          lastLeft_(0), lastTop_(0)
{
        // .dfm geometry is in pixels for MS Sans Serif 8pt (13 px lines);
        // scale it to the height of this toolkit's text.
        scale_ = DfmScale(this);
        SetIcons(AppIcons());

        // Form code may have resized the form before it was first shown.  A
        // new client size is used as it is (e.g. the About box's extra
        // line); a new outer size (the Drives window fits its Height to its
        // drive groups) changes the client area by as much, moving anchored
        // controls as the VCL does.
        if (form_->DesignWidth >= 0)
        {
                int dw = form_->ClientWidth == form_->DesignClientWidth ? form_->Width - form_->DesignWidth : 0;
                int dh = form_->ClientHeight == form_->DesignClientHeight ? form_->Height - form_->DesignHeight : 0;
                if (dw || dh)
                {
                        form_->ClientWidth = std::max(form_->ClientWidth + dw, 1);
                        form_->ClientHeight = std::max(form_->ClientHeight + dh, 1);
                        form_->ApplyAnchors(dw, dh);
                }
        }

        Build();
        Bind(wxEVT_CLOSE_WINDOW, &FormView::OnCloseWindow, this);
        // What the form draws on its canvas is the dialog's background.
        Bind(wxEVT_PAINT, &FormView::OnPaintWindow, this);
        if (form_->OnMouseMove) Bind(wxEVT_MOTION, &FormView::OnMouseWindow, this);
        // The form's own mouse events, on its background (e.g. the memory
        // viewer's bytes, drawn on its canvas): down/up, a click, the right
        // button's popup menu, the wheel.
        BindMouseAndKeys(form_, this);
        if (form_->OnClick)
                Bind(wxEVT_LEFT_UP, [this](wxMouseEvent& e) {
                        e.Skip();
                        if (syncing_) return;
                        Mouse->CursorPos = TPoint((int)(e.GetX() / scale_), (int)((e.GetY() - MouseTop(e)) / scale_));
                        form_->Click();
                        AfterUserAction();
                });
        if (form_->OnMouseWheel)
                Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& e) {
                        if (syncing_) return;
                        TPoint at((int)(e.GetX() / scale_), (int)((e.GetY() - MouseTop(e)) / scale_));
                        bool handled = false;
                        int delta = e.GetWheelRotation() * 120 / std::max(e.GetWheelDelta(), 1);
                        form_->OnMouseWheel(form_, TShiftState(), delta, at, handled);
                        AfterUserAction();
                        if (!handled) e.Skip();
                });
        Sync();

        // A borderless form (the splash screen) closes when clicked.
        if (form_->Borderless)
        {
                auto close = [this](wxMouseEvent&) {
                        form_->Close();
                        if (OnModelChanged) OnModelChanged();
                };
                Bind(wxEVT_LEFT_DOWN, close);
                for (auto& kv : widgets_) kv.second->Bind(wxEVT_LEFT_DOWN, close);
        }

        if (getenv("EIGHTYONE_DEBUG_FORMS"))
        {
                fprintf(stderr, "form '%s' client %dx%d scale %.2f\n", form_->Caption.c_str(),
                        form_->ClientWidth, form_->ClientHeight, scale_);
                for (auto& kv : widgets_)
                {
                        wxRect r = kv.second->GetRect();
                        fprintf(stderr, "  %-22s %-16s %4d,%4d %4dx%-4d %s parent=%s\n", kv.first->Name.c_str(),
                                (const char*)wxString(kv.second->GetClassInfo()->GetClassName()).mb_str(),
                                r.x, r.y, r.width, r.height, kv.second->IsShown() ? "shown" : "hidden",
                                kv.second->GetParent() == this ? "dialog" : "other");
                }
        }
        if (form_->Resizable)
        {
                SetMinClientSize(GetClientSize() / 2);
                Bind(wxEVT_SIZE, &FormView::OnSizeWindow, this);
        }

        // Beside the main window if the screen has room (upstream's forms
        // float next to it), otherwise centred on it.
        wxRect main = parent->GetScreenRect();
        wxRect screen = wxGetClientDisplayRect();
        wxSize size = GetSize();
        if (form_->Borderless)
                CentreOnScreen();               // the splash screen
        else if (main.GetRight() + size.x <= screen.GetRight())
                Move(main.GetRight() + 1, std::max(main.y, screen.y));
        else
                CentreOnParent();

        // From now on the form's Left/Top/Width/Height are the window's (in
        // .dfm units): form code can place windows relative to each other
        // (e.g. the keyboard map's companions).
        form_->Left = lastLeft_ = ToDfm(GetPosition().x);
        form_->Top = lastTop_ = ToDfm(GetPosition().y);
        NoteSize();     // the VCL frame, as the .dfm generator assumes
        Bind(wxEVT_MOVE, &FormView::OnMoveWindow, this);
        if (form_->OnKeyDown || form_->OnKeyUp)
        {
                Bind(wxEVT_CHAR_HOOK, &FormView::OnKeyWindow, this);
                Bind(wxEVT_KEY_UP, &FormView::OnKeyWindow, this);
        }
        if (form_->Color != clBtnFace && form_->Color != clDefault)
        {
                wxColour bg = Colour(form_->Color);
                if (bg.IsOk()) SetBackgroundColour(bg);
        }
}

void FormView::OnMoveWindow(wxMoveEvent& event)
{
        event.Skip();
        wxPoint p = GetPosition();
        form_->Left = lastLeft_ = ToDfm(p.x);
        form_->Top = lastTop_ = ToDfm(p.y);
}

// Form code moved the form.
void FormView::SyncPosition()
{
        if (form_->Left == lastLeft_ && form_->Top == lastTop_) return;
        lastLeft_ = form_->Left;
        lastTop_ = form_->Top;
        // A borderless form (the splash) centres itself on the screen in
        // screen pixels; the GUI does that.
        if (form_->Borderless) { CentreOnScreen(); return; }
        Move(ToPixels(form_->Left), ToPixels(form_->Top));
}

// A window position in pixels from .dfm units and back, both rounded: with
// a scale of 1 or more a position read back is the one set.  (Truncated,
// the ZX80's keyboard map and its functions window, which upstream keeps
// side by side with a timer, crept a pixel each time, moving on their own.)
int FormView::ToPixels(int dfm) const { return (int)std::lround(dfm * scale_); }
int FormView::ToDfm(int pixels) const { return (int)std::lround(pixels / scale_); }

// Form code resized the form (e.g. the Drives window fits its height to
// the drive groups shown): resize the client area by as much, moving
// anchored controls as the VCL does.
void FormView::SyncSize()
{
        if (lastWidth_ < 0) { NoteSize(); return; }
        // Per axis: a new ClientWidth/Height, else a new Width/Height.
        int dw = form_->ClientWidth != lastClientWidth_ ? form_->ClientWidth - lastClientWidth_
                                                        : form_->Width - lastWidth_;
        int dh = form_->ClientHeight != lastClientHeight_ ? form_->ClientHeight - lastClientHeight_
                                                          : form_->Height - lastHeight_;
        // Not narrower than its controls need (FitControls), even when the
        // form's code sets its width (the BASIC lister: its listing's).
        int width = std::max(std::max(lastClientWidth_ + dw, 1), minClientWidth_);
        dw = width - lastClientWidth_;
        if (!dw && !dh)
        {
                NoteSize();             // the form's sizes back to those shown
                return;
        }
        form_->ClientWidth = width;
        form_->ClientHeight = std::max(lastClientHeight_ + dh, 1);
        form_->ApplyAnchors(dw, dh);
        SetClientSize((int)(form_->ClientWidth * scale_), (int)(form_->ClientHeight * scale_) + top_);
        NoteSize();
}

// The form's sizes as now applied; the outer size follows the client size
// with the frame the generator assumes.
void FormView::NoteSize()
{
        form_->Width = form_->ClientWidth + 8;
        form_->Height = form_->ClientHeight + 27;
        lastWidth_ = form_->Width;
        lastHeight_ = form_->Height;
        lastClientWidth_ = form_->ClientWidth;
        lastClientHeight_ = form_->ClientHeight;
}

// AutoSize forms take the size of their visible controls.
void FormView::AutoSizeForm()
{
        if (!form_->AutoSize) return;
        int w = 0, h = 0;
        for (TComponent* comp : form_->Components)
        {
                TControl* c = As<TControl>(comp);
                if (!c || c->Parent != form_ || !c->Visible || As<TMenuItem>(c)) continue;
                w = std::max(w, c->Left + c->Width);
                h = std::max(h, c->Top + c->Height);
        }
        if (w <= 0 || h <= 0 || (w == form_->ClientWidth && h == form_->ClientHeight)) return;
        form_->ClientWidth = w;
        form_->ClientHeight = h;
        SetClientSize((int)(w * scale_), (int)(h * scale_) + top_);
        NoteSize();     // the VCL frame, as the .dfm generator assumes
}

// Keys pressed in a form that handles them (e.g. the keyboard map passes
// them on to the emulated machine).
void FormView::OnKeyWindow(wxKeyEvent& event)
{
        int vk = WxKeyToVK(event);
        bool down = event.GetEventType() != wxEVT_KEY_UP;
        auto& handler = down ? form_->OnKeyDown : form_->OnKeyUp;
        if (!vk || !handler)
        {
                event.Skip();
                return;
        }
        WORD key = (WORD)vk;
        TShiftState shift;
        if (event.ShiftDown()) shift << ssShift;
        if (event.RawControlDown()) shift << ssCtrl;      // Control, not Command, on a Mac
        if (event.AltDown()) shift << ssAlt;
        handler(form_, key, shift);
}

void FormView::FormsToShowAndHide(std::vector<TForm*>& show, std::vector<TForm*>& hide,
                                  const std::function<bool(TForm*)>& isShown)
{
        for (TForm* f : TForm::Instances())
        {
                if (f == Form1) continue;
                bool shown = isShown(f);
                if (f->Visible && !shown) show.push_back(f);
                else if (!f->Visible && shown) hide.push_back(f);
        }
}

/* ------------------------------------------------------------- geometry */

wxPoint FormView::Pos(TControl* c, const Placement& p) const
{
        // (Controls on the form itself sit below its menu strip, if any.)
        return wxPoint((int)((c->Left + p.dx) * scale_), (int)((c->Top + p.dy) * scale_) + (p.parent == this ? top_ : 0));
}

wxSize FormView::Size(TControl* c) const
{
        return wxSize((int)(c->Width * scale_), (int)(c->Height * scale_));
}

// The wx parent of a control's widget and the offset of its coordinates.
FormView::Placement FormView::Place(TControl* control)
{
        TControl* parent = control->Parent;
        if (!parent || parent == form_) return Placement{ this, 0, 0 };

        auto page = pages_.find(parent);
        if (page != pages_.end()) return Placement{ page->second, 0, 0 };
#ifdef __WXMSW__
        // Windows: the controls on a panel or tool bar are its children
        // (as siblings, the panel would be drawn over them).
        auto panel = panels_.find(parent);
        if (panel != panels_.end()) return Placement{ panel->second, 0, 0 };
#endif

        // Group boxes (and elsewhere panels) are siblings of their children.
        Placement p = Place(parent);
        p.dx += parent->Left;
        p.dy += parent->Top;
        return p;
}

/* ----------------------------------------------------------- building */

// A form's own menu bar (TMainMenu, e.g. the live memory overview's):
// a dialog has none, so a strip of buttons above the form's client area
// opens the menus.
void FormView::BuildMenuStrip()
{
        TMainMenu* bar = nullptr;
        for (TComponent* comp : form_->Components)
                if (TMainMenu* m = As<TMainMenu>(comp)) { bar = m; break; }
        if (!bar) return;
        int x = 0, height = 0;
        for (TComponent* comp : form_->Components)
        {
                TMenuItem* item = As<TMenuItem>(comp);
                if (!item || item->Parent != bar || !item->Visible) continue;
                wxString label = W(item->Caption);
                label.Replace("&", "");
                wxButton* b = new wxButton(this, wxID_ANY, label, wxPoint(x, 0), wxDefaultSize,
                                           wxBU_EXACTFIT | wxBORDER_NONE);
                CompactStyle(b);
                b->Bind(wxEVT_BUTTON, [this, item, b](wxCommandEvent&) {
                        if (syncing_) return;
                        wxMenu menu;
                        std::map<int, TMenuItem*> ids;
                        BuildMenu(&menu, form_, item, ids);
                        int id = b->GetPopupMenuSelectionFromUser(menu, wxPoint(0, b->GetSize().y));
                        auto it = ids.find(id);
                        if (it != ids.end())
                        {
                                it->second->Click();
                                AfterUserAction();
                        }
                });
                b->SetSize(wxSize(b->GetSize().x + 12, -1));      // some room around the caption
                x += b->GetSize().x + 2;
                height = std::max(height, b->GetSize().y);
        }
        top_ = height ? height + 2 : 0;
}

void FormView::Build()
{
        BuildMenuStrip();
        form_->AlignControls();
        for (TComponent* comp : form_->Components)
        {
                if (As<TStringGrid>(comp)) hasGrid_ = true;
                if (TToolBar* bar = As<TToolBar>(comp))
                        bar->Arrange([this](const AnsiString& caption) {
                                // GTK buttons need more room than the
                                // VCL's: the caption plus their padding.
                                wxButton probe(this, wxID_ANY, W(caption), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
                                CompactStyle(&probe);
                                int width = (int)(probe.GetBestSize().x / scale_ + 0.99) - 8;
                                probe.Hide();
                                return width;
                        });
        }

        WidenCaptionButtons();

        for (TComponent* comp : form_->Components)
        {
                TControl* c = As<TControl>(comp);
                if (!c || As<TMenuItem>(c) || As<TPopupMenu>(c)) continue;
                if (As<TBevel>(c) || As<TShape>(c)) continue;   // painted on the form
                if (As<TScrollBar>(c) && hasGrid_) continue;    // the grid view scrolls itself
                if (As<TTabSheet>(c)) continue;         // created with its notebook
                Placement p = Place(c);
                wxWindow* w = Create(c, p);
                if (w)
                {
                        widgets_[c] = w;
#ifdef __WXMSW__
                        if (IsContainer(c) && wxDynamicCast(w, wxPanel)) panels_[c] = w;    // (Place)
#endif
                        geometry_[c] = Geometry(c);
                        BindMouseAndKeys(c, w);
                }
        }
        FitControls();
        SetClientSize((int)(form_->ClientWidth * scale_), (int)(form_->ClientHeight * scale_) + top_);
}

// A right-justified label ends at its right edge, a centred one is centred
// in its box (AlignsLabel), as in the VCL; a caption wider than the box
// (this toolkit's font) grows to the left, or both ways.  (The hardware
// information editor's labels end where their lines start.)
void FormView::AlignLabel(TControl* c, wxStaticText* s)
{
        if (!AlignsLabel(c)) return;
        TLabel* label = As<TLabel>(c);
        wxPoint pos = Pos(c, Place(c));
        int box = Size(c).x;
        wxSize text = s->GetTextExtent(s->GetLabel());
        int width = std::max(box, text.x + 1);
        int x = pos.x + (label->Alignment == taRightJustify ? box - width : (box - width) / 2);
        s->SetSize(x, pos.y, width, std::max(text.y, s->GetSize().y));
}

// Editable combos and tool bar buttons are made wider than the .dfm says
// (this toolkit's controls need more room than the VCL's); one that now
// reaches past the form's right edge widens the form by as much, as if it
// had been designed so (anchored controls follow, tool bars widen), and
// stays at least that wide (SyncSize).
void FormView::FitControls()
{
        int right = 0;          // the furthest right edge, in pixels
        for (auto& kv : widgets_)
        {
                TControl* c = kv.first;
                wxWindow* w = kv.second;
                if (!As<TComboBox>(c) && !As<TToolButton>(c)) continue;
                if (!EffectivelyVisible(c)) continue;
                // Its left edge in the dialog, through its parents (a tool
                // bar's panel); not on a notebook page, which keeps its size.
                int x = 0;
                wxWindow* win = w;
                while (win && win != this && !wxDynamicCast(win->GetParent(), wxNotebook))
                {
                        x += win->GetPosition().x;
                        win = win->GetParent();
                }
                if (win == this) right = std::max(right, x + w->GetSize().x);
        }
        int margin = (int)(4 * scale_);
        int need = (int)std::ceil((right + margin) / scale_) - form_->ClientWidth;
        if (right <= 0 || need <= 0) return;
        form_->ClientWidth += need;
        form_->ApplyAnchors(need, 0);
        minClientWidth_ = form_->ClientWidth;
}

// The hardware form's machine buttons (picture buttons with a caption, in
// rows) are 65 units wide, made for Windows' old 8-point font; this
// toolkit's font may not fit "48K Spectrum+" there.  Rather than shrink
// some captions (FitLabel), all such buttons get the width the widest
// caption needs, each row is spaced out again with its old gap, and the
// form widens when a row no longer fits its page (the page controls are
// anchored to the right, so they widen with it), as if designed so.
void FormView::WidenCaptionButtons()
{
        std::vector<TSpeedButton*> buttons;
        int text = 0;           // the widest caption, in pixels
        for (TComponent* comp : form_->Components)
        {
                TSpeedButton* b = As<TSpeedButton>(comp);
                if (!b || b->Caption.IsEmpty() || b->Glyph->Data.empty() || !b->Parent) continue;
                buttons.push_back(b);
                wxString caption = W(b->Caption);
                caption.Replace("&", "");
                wxToggleButton probe(this, wxID_ANY, caption);
                text = std::max(text, probe.GetTextExtent(caption).x);
                probe.Hide();
        }
        if (buttons.size() < 2) return;

        int width = (int)std::ceil((text + 12) / scale_);       // the caption and some room
        int widest = 0;
        for (TSpeedButton* b : buttons) widest = std::max(widest, b->Width);
        if (width <= widest) return;

        // Rows: buttons with the same parent and top, left to right.
        std::map<std::pair<TControl*, int>, std::vector<TSpeedButton*>> rows;
        for (TSpeedButton* b : buttons) rows[{ b->Parent, b->Top }].push_back(b);
        int grow = 0;
        for (auto& kv : rows)
        {
                std::vector<TSpeedButton*>& row = kv.second;
                std::sort(row.begin(), row.end(), [](TSpeedButton* a, TSpeedButton* b) { return a->Left < b->Left; });
                int gap = row.size() > 1 ? std::max(0, row[1]->Left - row[0]->Left - row[0]->Width) : 2;
                int x = row[0]->Left;
                for (TSpeedButton* b : row)
                {
                        b->Left = x;
                        b->Width = width;
                        x += width + gap;
                }
                // The room on its page: a tab sheet is its page control
                // less the VCL's 4-unit border on each side.
                TControl* parent = kv.first.first;
                int room = As<TTabSheet>(parent) && parent->Parent ? parent->Parent->Width - 8 : parent->Width;
                if (room > 0) grow = std::max(grow, x - gap - room);
        }
        if (grow <= 0) return;
        form_->ClientWidth += grow;
        form_->ApplyAnchors(grow, 0);
        minClientWidth_ = form_->ClientWidth;
}

wxWindow* FormView::Create(TControl* c, const Placement& p)
{
        wxWindow* parent = p.parent;
        wxPoint pos = Pos(c, p);
        wxSize size = Size(c);

        if (TPageControl* pc = As<TPageControl>(c))
        {
                wxNotebook* nb = new wxNotebook(parent, wxID_ANY, pos, size);
                notebooks_[c] = nb;
                for (TComponent* comp : form_->Components)
                {
                        TTabSheet* ts = As<TTabSheet>(comp);
                        if (!ts || ts->Parent != pc) continue;
                        wxPanel* page = new wxPanel(nb);
                        nb->AddPage(page, W(ts->Caption));
                        pages_[ts] = page;
                        widgets_[ts] = page;
                }
                nb->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, [this, pc, nb](wxBookCtrlEvent& e) {
                        if (syncing_) return;
                        wxWindow* page = nb->GetPage(e.GetSelection());
                        for (auto& kv : pages_)
                                if (kv.second == page) pc->ActivePage = static_cast<TTabSheet*>(kv.first);
                        pc->Change();
                        AfterUserAction();
                });
                return nb;
        }

        if (IsContainer(c))
        {
                if ((As<TPanel>(c) && c->Caption.IsEmpty()) || As<TToolBar>(c))
                        return new wxPanel(parent, wxID_ANY, pos, size);
                return new wxStaticBox(parent, wxID_ANY, W(c->Caption), pos, size);
        }

        if (As<TLabel>(c))
        {
                long align = 0;         // (GTK takes it only here)
                if (AlignsLabel(c))
                        align = wxST_NO_AUTORESIZE |
                                (As<TLabel>(c)->Alignment == taRightJustify ? wxALIGN_RIGHT : wxALIGN_CENTRE_HORIZONTAL);
                wxStaticText* s = new wxStaticText(parent, wxID_ANY, W(c->Caption), pos, wxDefaultSize, align);
                ApplyFont(s, c, scale_);
                // Its own background (the splash screen's black status
                // line), else the form's.
                if (c->Color != clDefault && c->Color != clBtnFace)
                {
                        wxColour bg = Colour(c->Color);
                        if (bg.IsOk()) s->SetBackgroundColour(bg);
                }
                if (WrapsLabel(c)) s->Wrap(size.x);
                AlignLabel(c, s);
                if (c->OnClick)         // e.g. the web link in the About box
                {
                        s->SetCursor(wxCursor(wxCURSOR_HAND));
                        s->Bind(wxEVT_LEFT_UP, [this, c](wxMouseEvent&) { c->Click(); AfterUserAction(); });
                }
                return s;
        }

        if (TImage* im = As<TImage>(c))
        {
                // A picture drawn by code (its canvas), or none yet: shown
                // at the control's size and updated as it changes (Sync).
                if (im->Picture->Bitmap->Painted() || im->Picture->Bitmap->Empty())
                {
                        wxStaticBitmap* sbmp = new wxStaticBitmap(parent, wxID_ANY, wxNullBitmap, pos, size);
                        if (im->Picture->Bitmap->Painted())
                        {
                                TCanvas* canvas = im->Picture->Bitmap->Canvas;
                                sbmp->SetBitmap(CanvasBitmap(canvas, size));
                                imageVersions_[c] = canvas->Version();
                        }
                        else imageVersions_[c] = 0;
                        return sbmp;
                }
                wxImage image;
                if (im->Stretch)
                        image = StretchedImage(im->Picture->Bitmap, size, im->Transparent);
                else
                {
                        // A PNG is scaled from its own (often larger) pixels.
                        bool png = IsPng(im->Picture->Bitmap);
                        wxBitmap bmp = GlyphBitmap(im->Picture->Bitmap, png ? scale_ : 1.0, im->Transparent);
                        if (bmp.IsOk()) image = bmp.ConvertToImage();
                        if (!png && image.IsOk() && scale_ > 1.2)
                                image.Rescale((int)(image.GetWidth() * scale_), (int)(image.GetHeight() * scale_), wxIMAGE_QUALITY_HIGH);
                }
                if (!image.IsOk()) return NULL;
                if (im->DisplayScale != 1.0)
                {
                        wxSize full(image.GetWidth(), image.GetHeight());
                        image.Rescale(std::max(1, (int)(full.x * im->DisplayScale + 0.5)),
                                      std::max(1, (int)(full.y * im->DisplayScale + 0.5)), wxIMAGE_QUALITY_HIGH);
                        if (im->Center)
                                pos += wxPoint((full.x - image.GetWidth()) / 2, (full.y - image.GetHeight()) / 2);
                }
                wxStaticBitmap* sbmp = new wxStaticBitmap(parent, wxID_ANY, wxBitmap(image), pos);
                imageSizes_[c] = wxSize(image.GetWidth(), image.GetHeight());
                if (c->OnClick)         // e.g. the ZXpand "i" in the hardware dialog
                {
                        sbmp->SetCursor(wxCursor(wxCURSOR_HAND));
                        sbmp->Bind(wxEVT_LEFT_UP, [this, c](wxMouseEvent&) { c->Click(); AfterUserAction(); });
                }
                if (c->OnDblClick)
                        sbmp->Bind(wxEVT_LEFT_DCLICK, [this, c](wxMouseEvent&) { c->DblClick(); AfterUserAction(); });
                return sbmp;
        }

        if (TRadioButton* rb = As<TRadioButton>(c))
        {
                // Grouping is done by the model (same parent), so each wx
                // button is on its own and only reflects the model.  (wxOSX
                // ignores wxRB_SINGLE: a button without wxRB_GROUP joins the
                // previous one's group, so a group box's buttons turned each
                // other off.  There each starts a group of its own.)
#ifdef __WXOSX__
                const long single = wxRB_GROUP;
#else
                const long single = wxRB_SINGLE;
#endif
                wxRadioButton* w = new wxRadioButton(parent, wxID_ANY, W(c->Caption), pos, wxDefaultSize, single);
                w->Bind(wxEVT_RADIOBUTTON, [this, rb](wxCommandEvent&) {
                        if (syncing_) return;
                        rb->Checked = true;             // unchecks the others, fires OnClick
                        AfterUserAction();
                });
                return w;
        }

        if (TCheckBox* cb = As<TCheckBox>(c))
        {
                wxCheckBox* w = new wxCheckBox(parent, wxID_ANY, W(c->Caption), pos, wxDefaultSize);
                w->Bind(wxEVT_CHECKBOX, [this, cb, w](wxCommandEvent&) {
                        if (syncing_) return;
                        cb->Checked = w->GetValue();    // fires OnClick (VCL)
                        AfterUserAction();
                });
                return w;
        }

        if (TListView* lv = As<TListView>(c))
        {
                wxListCtrl* w = new wxListCtrl(parent, wxID_ANY, pos, size,
                                               wxLC_REPORT | wxLC_SINGLE_SEL | wxLC_HRULES);
                for (int i = 0; i < lv->Columns->Count; i++)
                        w->AppendColumn(W((*lv->Columns)[i]->Caption), wxLIST_FORMAT_LEFT,
                                        (int)((*lv->Columns)[i]->Width * scale_));
                w->Bind(wxEVT_LIST_ITEM_SELECTED, [this, lv](wxListEvent& e) {
                        if (syncing_) return;
                        lv->SelectIndex((int)e.GetIndex());
                        AfterUserAction();
                });
                w->Bind(wxEVT_LIST_ITEM_DESELECTED, [this, lv, w](wxListEvent&) {
                        if (syncing_) return;
                        if (w->GetSelectedItemCount() == 0) lv->SelectIndex(-1);
                        AfterUserAction();
                });
                w->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this, lv](wxListEvent& e) {
                        if (syncing_) return;
                        lv->SelectIndex((int)e.GetIndex());
                        lv->DblClick();
                        AfterUserAction();
                });
                return w;
        }

        if (TListBox* lb = As<TListBox>(c))
        {
                wxListBox* w = new wxListBox(parent, wxID_ANY, pos, size, 0, NULL, wxLB_SINGLE);
                ApplyFont(w, c, scale_);
                w->Bind(wxEVT_LISTBOX, [this, lb, w](wxCommandEvent&) {
                        if (syncing_) return;
                        lb->ItemIndex = w->GetSelection();
                        lb->Click();
                        AfterUserAction();
                });
                w->Bind(wxEVT_LISTBOX_DCLICK, [this, lb, w](wxCommandEvent&) {
                        if (syncing_) return;
                        lb->ItemIndex = w->GetSelection();
                        lb->DblClick();
                        AfterUserAction();
                });
                return w;
        }

        if (TComboBox* combo = As<TComboBox>(c))
        {
                wxSize sz(size.x, -1);
                if (combo->Style == csDropDownList)
                {
                        wxChoice* w = new wxChoice(parent, wxID_ANY, pos, sz);
                        CompactStyle(w);
                        w->Bind(wxEVT_CHOICE, [this, combo, w](wxCommandEvent&) {
                                if (syncing_) return;
                                combo->ItemIndex = w->GetSelection();
                                combo->Change();
                                AfterUserAction();
#ifdef __WXOSX__
                                SyncChoiceTicks(w);
#endif
                        });
                        return w;
                }
                wxComboBox* w = new wxComboBox(parent, wxID_ANY, "", pos, sz, 0, NULL, wxTE_PROCESS_ENTER);
                // An editable combo needs room for its entry and button: the
                // widest item (or 4 characters) and the button (GTK's is
                // wider than Cocoa's).  The form grows if it no longer fits
                // (FitControls).
#ifdef __WXOSX__
                const int button = 30;
#else
                const int button = 52;
#endif
                int text = 4 * GetCharWidth();
                for (int i = 0; i < combo->Items->Count; i++)
                        text = std::max(text, GetTextExtent(W(combo->Items->Strings[i])).x);
                text = std::max(text, GetTextExtent(W(combo->Text)).x);
                w->SetSize(wxSize(std::max(sz.x, text + button), -1));
                CompactStyle(w);
                w->Bind(wxEVT_COMBOBOX, [this, combo, w](wxCommandEvent&) {
                        if (syncing_) return;
                        combo->ItemIndex = w->GetSelection();
                        combo->Change();
                        AfterUserAction();
                });
                w->Bind(wxEVT_TEXT, [this, combo, w](wxCommandEvent&) {
                        if (syncing_) return;
                        combo->Text = A(w->GetValue());
                        combo->Change();
                        AfterUserAction();
                });
                return w;
        }

        if (TMemo* memo = As<TMemo>(c))
        {
                long style = wxTE_MULTILINE;
                if (memo->ReadOnly) style |= wxTE_READONLY;
                if (!memo->WordWrap || memo->ScrollBars == ssHorizontal || memo->ScrollBars == ssBoth)
                        style |= wxHSCROLL | wxTE_DONTWRAP;
                wxTextCtrl* w = new wxTextCtrl(parent, wxID_ANY, "", pos, size, style);
                ApplyFont(w, c, scale_);
                w->Bind(wxEVT_TEXT, [this, memo, w](wxCommandEvent&) {
                        if (syncing_) return;
                        memo->Lines->Text = A(w->GetValue());
                        AfterUserAction();
                });
                return w;
        }

        if (TEdit* edit = As<TEdit>(c))
        {
                wxTextCtrl* w = new wxTextCtrl(parent, wxID_ANY, "", pos, wxSize(size.x, -1));
                w->SetMinSize(wxSize(-1, -1));
                if (size.x < 3 * GetCharWidth()) w->SetSize(wxSize(3 * GetCharWidth(), -1));
                if (edit->MaxLength > 0) w->SetMaxLength(edit->MaxLength);
                CompactStyle(w);
                w->Bind(wxEVT_TEXT, [this, edit, w](wxCommandEvent&) {
                        if (syncing_) return;
                        edit->Text = A(w->GetValue());   // fires OnChange
                        AfterUserAction();
                });
                return w;
        }

        if (TToolButton* tb = As<TToolButton>(c))
        {
                if (tb->Style == tbsDivider || tb->Style == tbsSeparator) return NULL;  // a gap
                if (tb->Style == tbsCheck)
                {
                        wxToggleButton* w = new wxToggleButton(parent, wxID_ANY, W(c->Caption), pos, size);
                        w->Bind(wxEVT_TOGGLEBUTTON, [this, tb](wxCommandEvent&) {
                                if (syncing_) return;
                                // A check button toggles, unless its handler
                                // does that itself (the BASIC lister's Line
                                // Ends; the history window's do not).
                                bool down = tb->Down;
                                tb->Click();
                                if (tb->Down == down) tb->Down = !down;
                                AfterUserAction();
                        });
                        return w;
                }
                wxButton* w = new wxButton(parent, wxID_ANY, W(c->Caption), pos, size, wxBU_EXACTFIT);
                CompactStyle(w);
                w->Bind(wxEVT_BUTTON, [this, tb](wxCommandEvent&) {
                        if (syncing_) return;
                        tb->Click();
                        AfterUserAction();
                });
                return w;
        }

        if (TSpeedButton* sb = As<TSpeedButton>(c))
        {
                // Upstream code manages Down itself (e.g. the machine
                // buttons), so a click only fires the event.
                wxBitmap glyph = GlyphBitmap(sb->Glyph, scale_);
                if (glyph.IsOk() && c->Caption.IsEmpty())
                {
                        GlyphButton* g = new GlyphButton(parent, glyph, pos, size);
                        g->OnClick = [this, sb]() {
                                if (syncing_) return;
                                sb->Click();
                                AfterUserAction();
                        };
                        return g;
                }
                wxToggleButton* w = new wxToggleButton(parent, wxID_ANY, W(c->Caption), pos, size);
                if (getenv("EIGHTYONE_DEBUG_FORMS"))
                        fprintf(stderr, "  glyph %s: %zu bytes -> %s %dx%d\n", c->Name.c_str(), sb->Glyph->Data.size(),
                                glyph.IsOk() ? "ok" : "FAILED", glyph.IsOk() ? glyph.GetWidth() : 0, glyph.IsOk() ? glyph.GetHeight() : 0);
                if (glyph.IsOk())
                {
#ifdef __WXMSW__
                        // Windows' scale (about 1.17) leaves the picture
                        // at its 32 pixels, at the top edge of the button,
                        // the caption at the bottom (GTK, at 1.4, has it at
                        // 45 of the button's 91).  So: as on GTK, 60% of
                        // the button's height, from the full-size PNG, and a
                        // margin over and under it that spreads the space
                        // left (Windows centres the caption under it).
                        if (!c->Caption.IsEmpty())
                        {
                                int side = size.y * 3 / 5;
                                // (Scale DataScale: the PNG as stored, four times enlarged.)
                                wxBitmap full = GlyphBitmap(sb->Glyph, sb->Glyph->DataScale);
                                if (full.IsOk() && side > glyph.GetHeight())
                                {
                                        wxImage image = full.ConvertToImage();
                                        image.Rescale(side * image.GetWidth() / image.GetHeight(), side, wxIMAGE_QUALITY_HIGH);
                                        glyph = wxBitmap(image);
                                }
                                int text = w->GetTextExtent(W(c->Caption)).y;
                                int margin = std::max(1, (size.y - glyph.GetHeight() - text) / 4);
                                w->SetBitmap(glyph);
                                w->SetBitmapPosition(wxTOP);
                                w->SetBitmapMargins(0, margin);
                        }
                        else
                                w->SetBitmap(glyph);
#else
                        w->SetBitmap(glyph);
                        if (!c->Caption.IsEmpty()) w->SetBitmapPosition(wxTOP);
#endif
                }
                FitLabel(w, size.x);
                w->Bind(wxEVT_TOGGLEBUTTON, [this, sb](wxCommandEvent&) {
                        if (syncing_) return;
                        sb->Click();
                        AfterUserAction();
                });
                return w;
        }

        if (TButton* b = As<TButton>(c))
        {
                // The .dfm width, unless the caption needs more (without
                // EXACTFIT wx makes every button at least ~72 pixels wide).
                wxButton* w = new wxButton(parent, wxID_ANY, W(c->Caption), pos, wxSize(size.x, -1), wxBU_EXACTFIT);
                CompactStyle(w);
                // (OnMouseDown/Up: BindMouseAndKeys.)  Never narrower than GTK can draw.
                w->SetSize(wxSize(std::max(size.x, w->GetBestSize().x), -1));
                w->Bind(wxEVT_BUTTON, [this, b](wxCommandEvent&) {
                        if (syncing_) return;
                        b->Click();
                        if (b->ModalResult != mrNone) form_->ModalResult = b->ModalResult;
                        AfterUserAction();
                });
                return w;
        }

        if (TStringGrid* grid = As<TStringGrid>(c))
        {
                // No fixed rows: no header (e.g. the debugger's breakpoints).
                wxListCtrl* w = new wxListCtrl(parent, wxID_ANY, pos, size,
                                               wxLC_REPORT | wxLC_SINGLE_SEL | wxLC_HRULES |
                                               (grid->FixedRows == 0 ? wxLC_NO_HEADER : 0));
                for (int col = 0; col < grid->ColCount; col++)
                        w->AppendColumn(W(grid->Cells[col][0]), wxLIST_FORMAT_LEFT,
                                        (int)(grid->ColWidths[col] * scale_));
                w->Bind(wxEVT_LIST_ITEM_SELECTED, [this, grid](wxListEvent& e) {
                        if (syncing_) return;
                        grid->SelectRow(grid->FixedRows + (int)e.GetIndex());
                        AfterUserAction();
                });
                w->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this, grid](wxListEvent& e) {      // double-click, Enter
                        if (syncing_ || !grid->OnDblClick) return;
                        int row = grid->FixedRows + (int)e.GetIndex();
                        Mouse->CursorPos = GridRowPoint(grid, row);     // upstream may ask MouseToCell
                        grid->SelectRow(row);
                        grid->DblClick();
                        AfterUserAction();
                });
                w->Bind(wxEVT_LIST_ITEM_RIGHT_CLICK, [this, grid, w](wxListEvent& e) {
                        ContextMenu(grid, grid->FixedRows + (int)e.GetIndex(), w);
                });
                w->Bind(wxEVT_CONTEXT_MENU, [this, grid, w](wxContextMenuEvent&) {
                        ContextMenu(grid, grid->RowCount, w);   // below the last row
                });
                return w;
        }

        if (TScrollBar* sb = As<TScrollBar>(c))
        {
                bool vertical = c->Height > c->Width;
                wxScrollBar* w = new wxScrollBar(parent, wxID_ANY, pos, size, vertical ? wxSB_VERTICAL : wxSB_HORIZONTAL);
                auto changed = [this, sb, w](wxScrollEvent&) {
                        if (syncing_) return;
                        sb->Position = sb->Min + w->GetThumbPosition();        // fires OnChange
                        AfterUserAction();
                };
                w->Bind(wxEVT_SCROLL_THUMBTRACK, changed);
                w->Bind(wxEVT_SCROLL_THUMBRELEASE, changed);
                w->Bind(wxEVT_SCROLL_LINEUP, changed);
                w->Bind(wxEVT_SCROLL_LINEDOWN, changed);
                w->Bind(wxEVT_SCROLL_PAGEUP, changed);
                w->Bind(wxEVT_SCROLL_PAGEDOWN, changed);
                w->Bind(wxEVT_SCROLL_TOP, changed);
                w->Bind(wxEVT_SCROLL_BOTTOM, changed);
                return w;
        }

        if (TStatusBar* bar = As<TStatusBar>(c))
                return new StatusLine(parent, bar, scale_, pos, size);

        if (TUpDown* ud = As<TUpDown>(c))
        {
                // Two small arrow buttons in the .dfm's size (a GTK spin
                // button is far larger than the VCL's up/down control).
                bool horizontal = ud->Orientation == udHorizontal;
                wxPanel* w = new wxPanel(parent, wxID_ANY, pos, size);
                wxSize half = horizontal ? wxSize(size.x / 2, size.y) : wxSize(size.x, size.y / 2);
                const char* labels[2] = { horizontal ? "\u25C2" : "\u25B4", horizontal ? "\u25B8" : "\u25BE" };
                for (int i = 0; i < 2; i++)
                {
                        wxPoint at = horizontal ? wxPoint(i * half.x, 0) : wxPoint(0, i * half.y);
                        wxButton* b = new wxButton(w, wxID_ANY, wxString::FromUTF8(labels[i]), at, half, wxBU_EXACTFIT);
                        CompactStyle(b);
                        b->SetSize(half);
                        TUDBtnType button = i == 0 ? btPrev : btNext;   // left/down = previous
                        if (!horizontal) button = i == 0 ? btNext : btPrev;
                        b->Bind(wxEVT_BUTTON, [this, ud, button](wxCommandEvent&) {
                                if (syncing_) return;
                                ud->Click(button);
                                AfterUserAction();
                        });
                }
                return w;
        }

        if (TProgressBar* pb = As<TProgressBar>(c))
                return new wxGauge(parent, wxID_ANY, std::max(pb->Max - pb->Min, 1), pos, size);

        if (TTrackBar* tb = As<TTrackBar>(c))
        {
                bool vertical = c->Height > c->Width;
                wxSlider* w = new wxSlider(parent, wxID_ANY, tb->Position, tb->Min, tb->Max, pos, size,
                                           vertical ? wxSL_VERTICAL : wxSL_HORIZONTAL);
                w->Bind(wxEVT_SLIDER, [this, tb, w](wxCommandEvent&) {
                        if (syncing_) return;
                        tb->Position = w->GetValue();                          // fires OnChange
                        AfterUserAction();
                });
                return w;
        }

        return NULL;    // TBevel ...: nothing to show yet
}

/* --------------------------------------------------------------- sync */

bool FormView::EffectivelyVisible(TControl* c) const
{
        for (TControl* p = c; p && p != form_; p = p->Parent)
                if (!p->Visible) return false;
        return true;
}

bool FormView::EffectivelyEnabled(TControl* c) const
{
        for (TControl* p = c; p && p != form_; p = p->Parent)
                if (!p->Enabled) return false;
        return true;
}

void FormView::Sync()
{
        if (form_->RaiseRequested)
        {
                form_->RaiseRequested = false;
                if (IsShown()) Raise();
        }
        // Invalidate()/Repaint() in form code: paint again (OnPaint).
        if (form_->RepaintRequested)
        {
                form_->RepaintRequested = false;
                if (form_->OnPaint) form_->OnPaint(form_);
        }
        if (form_->Canvas->Used() && form_->Canvas->Version() != canvasVersion_) Refresh(false);
        SyncPosition();
        SyncSize();
        syncing_ = true;
        SetTitle(W(form_->Caption));

        // Every widget from its control: position and size when the model
        // moved or resized it, visibility, enabled state, tooltip, then the
        // control's value (text, check, selection, items, position ...).
        for (auto& kv : widgets_)
        {
                TControl* c = kv.first;
                wxWindow* w = kv.second;
                if (pages_.count(c)) continue;          // pages follow their notebook

                // Form code may move or resize controls (e.g. OnResize).
                wxRect g = Geometry(c);
                if (g != geometry_[c])
                {
                        Placement p = Place(c);
                        wxPoint pos = Pos(c, p);
                        if (g.GetPosition() != geometry_[c].GetPosition()) w->Move(pos);
                        // Moved into a status bar (the memory viewer's
                        // buttons): above it.
                        if (As<TStatusBar>(c->Parent)) w->Raise();
                        if (g.GetSize() != geometry_[c].GetSize())
                        {
                                wxSize sz = Size(c);
                                bool fixedHeight = wxDynamicCast(w, wxChoice) || wxDynamicCast(w, wxComboBox) ||
                                                   (wxDynamicCast(w, wxTextCtrl) && !As<TMemo>(c)) ||
                                                   wxDynamicCast(w, wxButton);
                                w->SetSize(wxSize(sz.x, fixedHeight ? -1 : sz.y));
                                // A stretched picture is drawn at its new size.
                                TImage* im = As<TImage>(c);
                                wxStaticBitmap* sbmp = wxDynamicCast(w, wxStaticBitmap);
                                if (im && im->Stretch && sbmp && imageSizes_[c] != sz)
                                {
                                        wxImage image = StretchedImage(im->Picture->Bitmap, sz, im->Transparent);
                                        if (image.IsOk())
                                        {
                                                sbmp->SetBitmap(wxBitmap(image));
                                                imageSizes_[c] = sz;
                                        }
                                }
                        }
                        geometry_[c] = g;
                        if (wxStaticText* s = wxDynamicCast(w, wxStaticText)) AlignLabel(c, s);
                }

                w->Show(EffectivelyVisible(c));
                w->Enable(EffectivelyEnabled(c));
                // Only when it changes: setting a tooltip restarts GTK's hover
                // timer, and Sync runs many times a second.
                if (!c->Hint.IsEmpty() && w->GetToolTipText() != W(c->Hint)) w->SetToolTip(W(c->Hint));

                if (GlyphButton* gb = dynamic_cast<GlyphButton*>(w))
                {
                        gb->SetDown(As<TSpeedButton>(c)->Down);
                        continue;
                }
                if (wxListCtrl* lc = wxDynamicCast(w, wxListCtrl))
                {
                        if (TListView* lv = As<TListView>(c)) SyncListView(lv, lc);
                        else SyncGrid(As<TStringGrid>(c), lc);
                        continue;
                }
                if (imageVersions_.count(c))
                {
                        TBitmap* b = As<TImage>(c)->Picture->Bitmap;
                        if (b->Painted() && b->PaintedCanvas()->Version() != imageVersions_[c])
                        {
                                imageVersions_[c] = b->PaintedCanvas()->Version();
                                if (wxStaticBitmap* sbmp = wxDynamicCast(w, wxStaticBitmap))
                                        sbmp->SetBitmap(CanvasBitmap(b->PaintedCanvas(), Size(c)));
                        }
                        continue;
                }
                if (wxStaticText* s = wxDynamicCast(w, wxStaticText))
                {
                        wxString shown = s->GetLabel();
                        if (WrapsLabel(c)) shown.Replace("\n", " ");     // Wrap()'s line breaks
                        if (shown != W(c->Caption))
                        {
                                s->SetLabel(W(c->Caption));
                                if (WrapsLabel(c)) s->Wrap(Size(c).x);
                                AlignLabel(c, s);
                        }
                        wxColour fg = Colour(c->Font->Color);
                        if (fg.IsOk() && c->Font->Color != clWindowText && s->GetForegroundColour() != fg)
                        {
                                s->SetForegroundColour(fg);
                                s->Refresh();
                        }
                }
                else if (wxStaticBox* b = wxDynamicCast(w, wxStaticBox))
                        b->SetLabel(W(c->Caption));
                else if (wxRadioButton* rbw = wxDynamicCast(w, wxRadioButton))
                {
                        Relabel(rbw, W(c->Caption));
                        rbw->SetValue(As<TCheckBox>(c)->Checked);
                }
                else if (wxCheckBox* cbw = wxDynamicCast(w, wxCheckBox))
                {
                        Relabel(cbw, W(c->Caption));
                        cbw->SetValue(As<TCheckBox>(c)->Checked);
                }
                else if (wxListBox* lbw = wxDynamicCast(w, wxListBox))
                {
                        TListBox* lb = As<TListBox>(c);
                        wxArrayString items;
                        for (int i = 0; i < lb->Items->Count; i++) items.Add(W(lb->Items->Strings[i]));
                        if (items != lbw->GetStrings()) lbw->Set(items);
                        if (lb->ItemIndex >= 0 && lb->ItemIndex < (int)lbw->GetCount())
                        {
                                if (lbw->GetSelection() != lb->ItemIndex) lbw->SetSelection(lb->ItemIndex);
                        }
                        else if (lbw->GetSelection() != wxNOT_FOUND) lbw->DeselectAll();
                }
                else if (wxChoice* ch = wxDynamicCast(w, wxChoice))
                {
                        TComboBox* combo = As<TComboBox>(c);
                        wxArrayString items;
                        for (int i = 0; i < combo->Items->Count; i++) items.Add(W(combo->Items->Strings[i]));
                        // Not while its list is open (Windows: setting the
                        // selection moves the list's highlight back, every
                        // 1/4 s), and only when it differs.
                        bool open = false;
#ifdef __WXMSW__
                        open = ::SendMessageW((HWND)ch->GetHWND(), CB_GETDROPPEDSTATE, 0, 0) != 0;
#endif
                        int want = combo->ItemIndex >= 0 ? (int)combo->ItemIndex : wxNOT_FOUND;
                        if (!open && items != ch->GetStrings()) ch->Set(items);
                        if (!open && ch->GetSelection() != want) ch->SetSelection(want);
#ifdef __WXOSX__
                        SyncChoiceTicks(ch);
#endif
                }
                else if (wxComboBox* cmb = wxDynamicCast(w, wxComboBox))
                {
                        TComboBox* combo = As<TComboBox>(c);
                        wxArrayString items;
                        for (int i = 0; i < combo->Items->Count; i++) items.Add(W(combo->Items->Strings[i]));
                        if (items != cmb->GetStrings()) cmb->Set(items);
                        if (cmb->GetValue() != W(combo->Text)) cmb->ChangeValue(W(combo->Text));
                }
                else if (TMemo* memo = As<TMemo>(c))
                {
                        wxTextCtrl* t = wxDynamicCast(w, wxTextCtrl);
                        // One line per item, without the final line break.
                        wxString text;
                        for (int i = 0; i < memo->Lines->Count; i++)
                        {
                                if (i) text += "\n";
                                text += W(memo->Lines->Strings[i]);
                        }
                        if (t && t->GetValue() != text) t->ChangeValue(text);
                }
                else if (wxTextCtrl* t = wxDynamicCast(w, wxTextCtrl))
                {
                        if (t->GetValue() != W(c->Text)) t->ChangeValue(W(c->Text));
                }
                else if (wxToggleButton* tg = wxDynamicCast(w, wxToggleButton))
                {
                        tg->SetLabel(W(c->Caption));
                        tg->SetValue(As<TSpeedButton>(c)->Down);
                }
                else if (wxButton* bt = wxDynamicCast(w, wxButton))
                        bt->SetLabel(W(c->Caption));
                else if (wxScrollBar* sbw = wxDynamicCast(w, wxScrollBar))
                {
                        TScrollBar* sb = As<TScrollBar>(c);
                        int range = std::max(sb->Max - sb->Min, 0);
                        int page = std::max((int)sb->LargeChange, 1);
                        int pos = std::min(std::max(sb->Position - sb->Min, 0), range);
                        if (sbw->GetRange() != range + page || sbw->GetThumbPosition() != pos)
                                sbw->SetScrollbar(pos, page, range + page, page);
                }
                else if (StatusLine* st = dynamic_cast<StatusLine*>(w))
                        st->SyncTexts();
                else if (wxGauge* ga = wxDynamicCast(w, wxGauge))
                {
                        TProgressBar* pb = As<TProgressBar>(c);
                        int range = std::max(pb->Max - pb->Min, 1);
                        if (ga->GetRange() != range) ga->SetRange(range);
                        int value = std::min(std::max(pb->Position - pb->Min, 0), range);
                        if (ga->GetValue() != value) ga->SetValue(value);
                }
                else if (wxSlider* sl = wxDynamicCast(w, wxSlider))
                        sl->SetValue(As<TTrackBar>(c)->Position);
                else if (wxNotebook* nb = wxDynamicCast(w, wxNotebook))
                {
                        TPageControl* pc = As<TPageControl>(c);
                        auto page = pages_.find(pc->ActivePage);
                        if (page != pages_.end())
                        {
                                int i = nb->FindPage(page->second);
                                if (i != wxNOT_FOUND && i != nb->GetSelection()) nb->ChangeSelection(i);
                        }
                }
        }
        syncing_ = false;
        AutoSizeForm();
}

void FormView::SyncGrid(TStringGrid* grid, wxListCtrl* list)
{
        // Rows below the fixed (header) rows.
        int rows = grid->RowCount - grid->FixedRows;
        if (rows < 0) rows = 0;
        while (list->GetItemCount() > rows) list->DeleteItem(list->GetItemCount() - 1);
        while (list->GetItemCount() < rows) list->InsertItem(list->GetItemCount(), "");
        for (int r = 0; r < rows; r++)
                for (int col = 0; col < grid->ColCount && col < list->GetColumnCount(); col++)
                {
                        wxString text = W(grid->Cells[col][r + grid->FixedRows]);
                        if (list->GetItemText(r, col) != text) list->SetItem(r, col, text);
                }

        // Owner drawing (e.g. the debugger's disabled breakpoints in grey):
        // the colour the form's OnDrawCell picks for the row's first cell.
        if (grid->OnDrawCell)
                for (int r = 0; r < rows; r++)
                {
                        TRect rect;
                        TGridDrawState state;
                        int row = r + grid->FixedRows;
                        if (row == grid->Row) state << gdSelected;
                        grid->Canvas->Font->Color = clWindowText;
                        grid->OnDrawCell(grid, 0, row, rect, state);
                        TColor c = grid->Canvas->Font->Color;
                        wxColour colour = (c == clHighlightText || c == clWindowText) ? wxNullColour : Colour(c);
                        if (list->GetItemTextColour(r) != colour) list->SetItemTextColour(r, colour);
                }

        int selected = grid->Row - grid->FixedRows;
        long current = list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
        if (current != selected)
        {
                if (current >= 0) list->SetItemState(current, 0, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
                if (selected >= 0 && selected < rows)
                {
                        list->SetItemState(selected, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
                                           wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
                        list->EnsureVisible(selected);
                }
        }
}

// Right click on a grid row: run the form's OnContextPopup the way the VCL
// would (it may work out the row from the mouse position), then show the
// grid's popup menu.
void FormView::ContextMenu(TStringGrid* grid, int row, wxWindow* widget)
{
        if (syncing_) return;
        TPoint local = grid->ScreenToClient(GridRowPoint(grid, row));
        Mouse->CursorPos = GridRowPoint(grid, row);

        bool handled = false;
        if (grid->OnContextPopup) grid->OnContextPopup(grid, local, handled);
        Sync();
        if (handled || !grid->PopupMenu) return;

        wxMenu menu;
        std::map<int, TMenuItem*> ids;
        BuildMenu(&menu, form_, grid->PopupMenu, ids);
        int id = widget->GetPopupMenuSelectionFromUser(menu);
        auto it = ids.find(id);
        if (it != ids.end())
        {
                it->second->Click();
                AfterUserAction();
        }
}

void FormView::AfterUserAction()
{
        if (!form_->Visible && !modal_)
        {
                Hide();                 // the form closed itself (OK, Cancel ...)
        }
        else Sync();

        // (IsModal(): the form's Close() may already have ended the loop.)
        if (modal_ && IsModal() && (form_->ModalResult != mrNone || !form_->Visible))
                EndModal(form_->ModalResult != mrNone ? form_->ModalResult : mrCancel);

        if (OnModelChanged) OnModelChanged();
}

std::vector<TControl*> FormView::TabSheets() const
{
        std::vector<TControl*> sheets;
        for (TComponent* comp : form_->Components)
                if (TTabSheet* ts = As<TTabSheet>(comp))
                        if (pages_.count(ts)) sheets.push_back(ts);
        return sheets;
}

void FormView::ShowTabSheet(TControl* sheet)
{
        TPageControl* pc = As<TPageControl>(sheet->Parent);
        if (!pc) return;
        pc->ActivePage = static_cast<TTabSheet*>(sheet);
        pc->Change();
        Sync();
}

// Like Windows when a form appears: it gets its size (OnResize), then a
// repaint on an erased background (OnPaint).
void FormView::Shown()
{
        form_->Canvas->Clear();
        if (form_->OnResize) form_->OnResize(form_);
        if (form_->OnPaint) form_->OnPaint(form_);
        Sync();
        auto focus = widgets_.find(form_->ActiveControl);
        if (focus != widgets_.end() && focus->second->IsShown())
        {
                focus->second->SetFocus();
                if (wxTextCtrl* t = wxDynamicCast(focus->second, wxTextCtrl)) t->SelectAll();
        }
}

void FormView::OnPaintWindow(wxPaintEvent&)
{
        wxPaintDC dc(this);
        PaintCanvas(dc);

        // Shapes, in creation order (later ones on top), under the form's
        // group boxes and panels (opaque windows in the VCL).
        wxRegion uncovered(wxRect(wxPoint(0, 0), GetClientSize()));
        for (TComponent* comp : form_->Components)
        {
                TControl* c = As<TControl>(comp);
                if (c && c->Parent == form_ && c->Visible && IsContainer(c))
                        uncovered.Subtract(wxRect((int)(c->Left * scale_), (int)(c->Top * scale_) + top_,
                                                  (int)(c->Width * scale_), (int)(c->Height * scale_)));
        }
        dc.SetDeviceClippingRegion(uncovered);
        for (TComponent* comp : form_->Components)
        {
                TShape* sh = As<TShape>(comp);
                if (!sh || sh->Parent != form_ || !sh->Visible) continue;
                wxColour pen = Colour(sh->Pen->Color), brush = Colour(sh->Brush->Color);
                dc.SetPen(pen.IsOk() ? wxPen(pen, std::max(1, (int)(sh->Pen->Width * scale_))) : *wxTRANSPARENT_PEN);
                dc.SetBrush(brush.IsOk() ? wxBrush(brush) : *wxTRANSPARENT_BRUSH);
                int x = (int)(sh->Left * scale_), y = (int)(sh->Top * scale_) + top_;
                int w = (int)(sh->Width * scale_), h = (int)(sh->Height * scale_);
                if (sh->Shape == stSquare || sh->Shape == stRoundSquare || sh->Shape == stCircle)
                {
                        int side = std::min(w, h);
                        x += (w - side) / 2; y += (h - side) / 2; w = h = side;
                }
                switch (sh->Shape)
                {
                case stEllipse: case stCircle: dc.DrawEllipse(x, y, w, h); break;
                case stRoundRect: case stRoundSquare: dc.DrawRoundedRectangle(x, y, w, h, std::min(w, h) / 4.0); break;
                default: dc.DrawRectangle(x, y, w, h); break;
                }
        }

        dc.DestroyClippingRegion();

        // Bevels: etched lines and boxes on the form's surface.
        wxPen dark(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNSHADOW));
        wxPen light(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNHIGHLIGHT));
        for (TComponent* comp : form_->Components)
        {
                TBevel* b = As<TBevel>(comp);
                if (!b || b->Parent != form_ || !b->Visible || b->Shape == bsSpacer) continue;
                int x0 = (int)(b->Left * scale_), y0 = (int)(b->Top * scale_) + top_;
                int x1 = (int)((b->Left + b->Width) * scale_) - 1, y1 = (int)((b->Top + b->Height) * scale_) - 1 + top_;
                const wxPen& first = b->Style == bsLowered ? dark : light;
                const wxPen& second = b->Style == bsLowered ? light : dark;
                auto hline = [&dc](int y, int xa, int xb, const wxPen& p) { dc.SetPen(p); dc.DrawLine(xa, y, xb + 1, y); };
                auto vline = [&dc](int x, int ya, int yb, const wxPen& p) { dc.SetPen(p); dc.DrawLine(x, ya, x, yb + 1); };
                switch (b->Shape)
                {
                case bsTopLine:    hline(y0, x0, x1, first); hline(y0 + 1, x0, x1, second); break;
                case bsBottomLine: hline(y1 - 1, x0, x1, first); hline(y1, x0, x1, second); break;
                case bsLeftLine:   vline(x0, y0, y1, first); vline(x0 + 1, y0, y1, second); break;
                case bsRightLine:  vline(x1 - 1, y0, y1, first); vline(x1, y0, y1, second); break;
                default:           // bsBox, bsFrame
                        hline(y0, x0, x1, first); vline(x0, y0, y1, first);
                        hline(y1, x0, x1, second); vline(x1, y0, y1, second);
                        break;
                }
        }
}

void FormView::PaintCanvas(wxDC& dc)
{
        TCanvas* canvas = form_->Canvas;
        if (!canvas->Used() || canvas->SurfaceWidth() <= 0 || canvas->SurfaceHeight() <= 0) return;

        if (!canvasBitmap_.IsOk() || canvasVersion_ != canvas->Version())
        {
                int w = canvas->SurfaceWidth(), h = canvas->SurfaceHeight();
                wxImage image(w, h, false);
                unsigned char* rgb = image.GetData();
                std::map<TColor, wxColour> colours;
                const std::vector<TColor>& px = canvas->Surface();
                for (size_t i = 0; i < px.size(); i++)
                {
                        auto it = colours.find(px[i]);
                        if (it == colours.end())
                        {
                                wxColour c = Colour(px[i]);
                                if (!c.IsOk()) c = GetBackgroundColour();
                                it = colours.emplace(px[i], c).first;
                        }
                        rgb[3 * i] = it->second.Red();
                        rgb[3 * i + 1] = it->second.Green();
                        rgb[3 * i + 2] = it->second.Blue();
                }
                int sw = (int)(w * scale_ + 0.5), sh = (int)(h * scale_ + 0.5);
                int k = (int)std::ceil(scale_ - 1e-6);
                if (canvas->PixelArt && scale_ > 1.01 && k != scale_)
                {
                        // Copied images (the machine's characters): to a whole
                        // multiple with sharp pixels, then averaged down, so
                        // every source pixel ends up the same size.
                        image.Rescale(w * k, h * k, wxIMAGE_QUALITY_NEAREST);
                        image.Rescale(sw, sh, wxIMAGE_QUALITY_BOX_AVERAGE);
                }
                else if (scale_ > 1.01) image.Rescale(sw, sh, wxIMAGE_QUALITY_NEAREST);
                canvasBitmap_ = wxBitmap(image);
                canvasVersion_ = canvas->Version();
        }
        dc.DrawBitmap(canvasBitmap_, 0, top_);
        PaintTextRuns(dc);
}

// The canvas's text (8x13 cells of the built-in font) again with a real
// monospace font at screen resolution, cell by cell, over the scaled pixels.
void FormView::PaintTextRuns(wxDC& dc)
{
        TCanvas* canvas = form_->Canvas;
        if (canvas->TextRuns().empty() || scale_ <= 1.01) return;
        double cellW = 8 * scale_, cellH = 13 * scale_;
        if (!runFont_.IsOk())
        {
                for (int px = (int)(cellH + 0.5); px >= 6; px--)
                {
                        wxFont f(wxFontInfo(wxSize(0, px)).Family(wxFONTFAMILY_TELETYPE));
                        dc.SetFont(f);
                        wxSize e = dc.GetTextExtent("W");
                        runFont_ = f;
                        if (e.x <= cellW + 0.5 && e.y <= cellH + 1) break;
                }
        }
        dc.SetFont(runFont_);
        int ch = dc.GetCharHeight();
        auto X = [this](int x) { return (int)std::ceil(x * scale_ - 1e-6); };
        auto Y = [this](int y) { return (int)std::ceil(y * scale_ - 1e-6) + top_; };
        for (const TCanvas::TextRun& run : canvas->TextRuns())
        {
                if (!canvas->TextRunIntact(run)) continue;
                wxRect r(X(run.rect.Left), Y(run.rect.Top),
                         X(run.rect.Right) - X(run.rect.Left), Y(run.rect.Bottom) - Y(run.rect.Top));
                wxColour bg = Colour(run.bg), fg = Colour(run.fg);
                if (!bg.IsOk()) bg = GetBackgroundColour();
                if (!fg.IsOk()) fg = *wxBLACK;
                dc.SetClippingRegion(r);
                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(bg));
                dc.DrawRectangle(r);
                dc.SetTextForeground(fg);
                dc.SetBackgroundMode(wxBRUSHSTYLE_TRANSPARENT);
                for (size_t i = 0; i < run.text.size(); i++)
                {
                        unsigned char c = (unsigned char)run.text[i];
                        if (c <= ' ') continue;
                        wxString s(wxUniChar((unsigned)c));
                        int left = X(run.x + 8 * (int)i), w = X(run.x + 8 * (int)i + 8) - left;
                        int cw = dc.GetTextExtent(s).x;
                        dc.DrawText(s, left + (w - cw) / 2, Y(run.y) + ((int)cellH - ch) / 2);
                }
                dc.DestroyClippingRegion();
        }
}

// Mouse drags on the form's surface (e.g. the WAV loader's threshold).
// The pointer moved over the form (VCL OnMouseMove: with the buttons held).
void FormView::OnMouseWindow(wxMouseEvent& event)
{
        event.Skip();
        if (!form_->OnMouseMove || syncing_) return;
        TShiftState shift;
        if (event.LeftIsDown()) shift << ssLeft;
        if (event.RightIsDown()) shift << ssRight;
        if (event.ShiftDown()) shift << ssShift;
        if (event.RawControlDown()) shift << ssCtrl;      // Control, not Command, on a Mac
        form_->OnMouseMove(form_, shift, (int)(event.GetX() / scale_), (int)((event.GetY() - top_) / scale_));
        Sync();
}

int FormView::RunModal()
{
        form_->ModalResult = mrNone;
        form_->Visible = true;
        modal_ = true;
        Shown();
        int r = ShowModal();
        modal_ = false;
        form_->Visible = false;
        return r;
}

// wxGTK's Hide() on a modal dialog ends its loop with wxID_CANCEL, and a
// second EndModal() then asserts ("EndModal called twice"): end it here.
void FormView::FormHidden()
{
        if (IsModal())
                EndModal(form_->ModalResult != mrNone ? form_->ModalResult : mrCancel);
        else
                Hide();
}

wxRect FormView::Geometry(TControl* c) const
{
        Placement p = const_cast<FormView*>(this)->Place(c);
        return wxRect(c->Left + p.dx, c->Top + p.dy, c->Width, c->Height);
}

// The user resized a sizeable form: tell the form (its OnResize lays out
// the controls again), then move the widgets accordingly.
void FormView::OnSizeWindow(wxSizeEvent& event)
{
        event.Skip();
        wxSize client = GetClientSize();
        int width = (int)(client.x / scale_), height = (int)((client.y - top_) / scale_);
        int dw = width - form_->ClientWidth, dh = height - form_->ClientHeight;
        if (!dw && !dh) return;
        form_->ClientWidth = width;
        form_->ClientHeight = height;
        NoteSize();
        form_->ApplyAnchors(dw, dh);
        form_->Canvas->Clear();
        if (form_->OnResize) form_->OnResize(form_);
        if (form_->OnPaint) form_->OnPaint(form_);
        Sync();
        auto focus = widgets_.find(form_->ActiveControl);
        if (focus != widgets_.end() && focus->second->IsShown())
        {
                focus->second->SetFocus();
                if (wxTextCtrl* t = wxDynamicCast(focus->second, wxTextCtrl)) t->SelectAll();
        }
}

void FormView::OnCloseWindow(wxCloseEvent& event)
{
        // The window's close button = the form's Close() (runs OnClose).
        if (modal_)
        {
                form_->ModalResult = mrCancel;
                EndModal(mrCancel);
                return;
        }
        form_->Close();
        if (form_->Visible && event.CanVeto())
        {
                event.Veto();           // the form refused (caNone)
                return;
        }
        Hide();
        if (OnModelChanged) OnModelChanged();
}

/* -------------------------------------------- list views, mouse, keys */

// A point in a grid row (in the form's coordinates, see TMouse), where the
// grid's MouseToCell finds that row.
TPoint FormView::GridRowPoint(TStringGrid* grid, int row)
{
        int rowHeight = grid->DefaultRowHeight + grid->GridLineWidth;
        TPoint p(5, (row - grid->TopRow + grid->FixedRows) * rowHeight + rowHeight / 2);
        for (TControl* c = grid; c && c != form_; c = c->Parent)
        {
                p.x += c->Left;
                p.y += c->Top;
        }
        return p;
}

void FormView::SyncListView(TListView* view, wxListCtrl* list)
{
        int rows = view->Items->Count;
        while (list->GetItemCount() > rows) list->DeleteItem(list->GetItemCount() - 1);
        while (list->GetItemCount() < rows) list->InsertItem(list->GetItemCount(), "");
        for (int r = 0; r < rows; r++)
        {
                TListItem* item = view->Items->Item[r];
                for (int col = 0; col < list->GetColumnCount(); col++)
                {
                        wxString text = col == 0 ? W(item->Caption)
                                      : (col - 1 < item->SubItems->Count ? W(item->SubItems->Strings[col - 1]) : wxString());
                        if (list->GetItemText(r, col) != text) list->SetItem(r, col, text);
                }
        }
        int selected = view->Selected ? view->Selected->Index : -1;
        long current = list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
        if (current != selected)
        {
                if (current >= 0) list->SetItemState(current, 0, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
                if (selected >= 0)
                        list->SetItemState(selected, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
                                           wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
        }
}

// Mouse buttons and typed characters on any control, as the VCL delivers
// them: OnMouseDown (left and right), then on a right click OnContextPopup
// and the control's PopupMenu; OnKeyPress (the handler may drop the key).
void FormView::BindMouseAndKeys(TControl* c, wxWindow* w)
{
        if (As<TStringGrid>(c)) return;         // the grid view has its own (ContextMenu)
        bool mouse = c->OnMouseDown || c->OnMouseUp || c->OnContextPopup || c->PopupMenu;
        // PopupMenu may be set later by form code (the debugger's I/O ports):
        // labels and list boxes always listen.
        if (As<TLabel>(c) || As<TListBox>(c)) mouse = true;
        if (mouse)
        {
                auto down = [this, c](wxMouseEvent& e, TMouseButton button) {
                        e.Skip();
                        if (syncing_) return;
                        if (c->OnMouseDown)
                        {
                                c->OnMouseDown(c, button, TShiftState(), (int)(e.GetX() / scale_), (int)((e.GetY() - MouseTop(e)) / scale_));
                                AfterUserAction();
                        }
                };
                w->Bind(wxEVT_LEFT_DOWN, [down](wxMouseEvent& e) { down(e, mbLeft); });
                w->Bind(wxEVT_RIGHT_DOWN, [down](wxMouseEvent& e) { down(e, mbRight); });
                w->Bind(wxEVT_LEFT_UP, [this, c](wxMouseEvent& e) {
                        e.Skip();
                        if (syncing_ || !c->OnMouseUp) return;
                        c->OnMouseUp(c, mbLeft, TShiftState(), (int)(e.GetX() / scale_), (int)((e.GetY() - MouseTop(e)) / scale_));
                        AfterUserAction();
                });
                w->Bind(wxEVT_RIGHT_UP, [this, c, w](wxMouseEvent& e) {
                        if (syncing_) return;
                        TPoint local((int)(e.GetX() / scale_), (int)((e.GetY() - MouseTop(e)) / scale_));
                        // A list box: the point of the row clicked, in the
                        // form's row height (upstream works out the row).
                        if (wxListBox* lb = wxDynamicCast(w, wxListBox))
                        {
                                TListBox* list = As<TListBox>(c);
                                int row = lb->HitTest(e.GetPosition());
                                if (row != wxNOT_FOUND)
                                        local.y = (row - list->TopIndex) * list->ItemHeight + list->ItemHeight / 2;
                        }
                        PopupMenuFor(c, w, local, e.GetPosition());
                });
        }
        if (c->OnKeyPress)
                w->Bind(wxEVT_CHAR, [this, c](wxKeyEvent& e) {
                        int code = e.GetKeyCode();
                        if (code <= 0 || code > 255 || syncing_) { e.Skip(); return; }
                        char key = (char)code;
                        c->OnKeyPress(c, key);
                        AfterUserAction();
                        if (key) e.Skip();      // 0: the handler dropped it
                });
}

void FormView::PopupMenuFor(TControl* c, wxWindow* w, TPoint local, wxPoint at)
{
        Mouse->CursorPos = TPoint(local.x, local.y);
        for (TControl* p = c; p && p != form_; p = p->Parent)
        {
                Mouse->CursorPos.x += p->Left;
                Mouse->CursorPos.y += p->Top;
        }
        bool handled = false;
        if (c->OnContextPopup) c->OnContextPopup(c, local, handled);
        Sync();
        TPopupMenu* popup = dynamic_cast<TPopupMenu*>(c->PopupMenu);
        if (handled || !popup) return;
        popup->PopupComponent = c;

        wxMenu menu;
        std::map<int, TMenuItem*> ids;
        // The menu may belong to another form (Dbg.MemDumpPopup).
        TForm* owner = dynamic_cast<TForm*>(popup->Owner);
        BuildMenu(&menu, owner ? owner : form_, popup, ids);
        int id = w->GetPopupMenuSelectionFromUser(menu, at);
        auto it = ids.find(id);
        if (it != ids.end())
        {
                it->second->Click();
                AfterUserAction();
        }
}

// Mouse positions on the form itself are below its menu strip.
int FormView::MouseTop(const wxMouseEvent& e) const
{
        return e.GetEventObject() == this ? top_ : 0;
}
