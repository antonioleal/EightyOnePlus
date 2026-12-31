/* EightyOne+ - a "headless VCL": controls as data.
 *
 * Upstream EightyOne keeps much of its configuration inside VCL controls
 * (HW->RomBox->Text, Form1->Sound1->Checked, TZX->PlayBtn->Down ...) and
 * its form code (e.g. the 5000-line hardware dialog HW_.cpp) is mostly
 * logic that reads and writes those controls.
 *
 * The classes below have the member names *and the property semantics* of
 * the VCL controls, without any windowing:
 *   - TComboBox: setting ItemIndex updates Text; setting Text selects the
 *     matching item; clearing or deleting items adjusts the selection.
 *   - TCheckBox/TRadioButton: changing Checked fires OnClick (VCL does).
 *   - TEdit: changing Text fires OnChange.
 *   - TComboBox::ItemIndex/Text and TMenuItem::Checked never fire events.
 * Form code therefore compiles and behaves unchanged.  Controls are
 * created from the form's .dfm by code generated with tools/dfm2cpp.py.
 * The real GUI (wxWidgets) mirrors these models: it displays their state
 * and, on user input, updates them and calls Click()/Change().
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#ifndef EO_COMPAT_VCL_MODEL_H
#define EO_COMPAT_VCL_MODEL_H

#include "vcl4.h"
#include <vector>
#include <string>
#include <algorithm>
#include <functional>
#include <type_traits>

#ifndef __published
#define __published public
#endif

typedef bool Boolean;

// Base of every VCL class.
class TObject
{
public:
        virtual ~TObject() {}
        // As in the VCL (TObject.InitInstance), objects created with new
        // start zero-filled: upstream forms leave members such as FILE*
        // pointers to that (Interface1.cpp's InFile/OutFile).  Defined in
        // vcl_model.cpp: inlined, GCC 15 took the pair for a mismatched
        // allocation and deallocation (-Wmismatched-new-delete).
        static void* operator new(size_t size);
        static void operator delete(void* p);
};

// An event handler taking the sender (VCL TNotifyEvent: OnClick, OnChange...).
typedef std::function<void(TObject*)> TNotifyEvent;

/* Window message maps (BEGIN_MESSAGE_MAP ... END_MESSAGE_MAP in a form's
 * class): there are no window messages here; the handlers are not called
 * (e.g. WM_ERASEBKGND, which forms use to avoid flicker). */
#define BEGIN_MESSAGE_MAP
#define MESSAGE_HANDLER(message, type, handler)
#define END_MESSAGE_MAP(base)
struct TMessage { UINT Msg; WPARAM WParam; LPARAM LParam; LRESULT Result; };
typedef TMessage TWMEraseBkgnd;

/* ----------------------------------------------------- small VCL enums */

enum TMouseButton { mbLeft, mbRight, mbMiddle };
// TControl::Anchors bits (VCL default: akLeft | akTop)
enum { akLeft = 1, akTop = 2, akRight = 4, akBottom = 8 };
enum TCloseAction { caNone, caHide, caFree, caMinimize };
enum TComboBoxStyle { csDropDown, csSimple, csDropDownList, csOwnerDrawFixed, csOwnerDrawVariable };
enum TCheckBoxState { cbUnchecked, cbChecked, cbGrayed };
enum { mrNone = 0, mrOk = 1, mrCancel = 2, mrAbort = 3, mrRetry = 4, mrIgnore = 5, mrYes = 6, mrNo = 7 };
typedef int TModalResult;

// The modifier keys and mouse buttons held with an input event (a Delphi
// set: state << ssShift, state.Contains(ssCtrl)).
enum TShiftStateFlag { ssShift, ssAlt, ssCtrl, ssLeft, ssRight, ssMiddle, ssDouble };
class TShiftState
{
public:
        TShiftState() : bits(0) {}
        TShiftState& operator<<(TShiftStateFlag f) { bits |= 1u << f; return *this; }
        TShiftState& operator>>(TShiftStateFlag f) { bits &= ~(1u << f); return *this; }
        bool Contains(TShiftStateFlag f) const { return (bits >> f) & 1u; }
private:
        unsigned bits;
};

/* ------------------------------------------- string-valued properties
 * VCL string properties return AnsiString by value.  The proxies below
 * behave like an AnsiString in expressions (comparison, concatenation,
 * c_str(), SubString ...) and route assignments to the owning control.
 * D must provide: const AnsiString& Ref() const.
 */
template <class D>
class StrOps
{
        const AnsiString& s() const { return static_cast<const D*>(this)->Ref(); }
public:
        operator AnsiString() const { return s(); }
        char* c_str() const { return s().c_str(); }
        int Length() const { return s().Length(); }
        bool IsEmpty() const { return s().IsEmpty(); }
        AnsiString SubString(int index, int count) const { return s().SubString(index, count); }
        int Pos(const AnsiString& sub) const { return s().Pos(sub); }
        int AnsiPos(const AnsiString& sub) const { return s().Pos(sub); }
        int LastDelimiter(const AnsiString& d) const { return s().LastDelimiter(d); }
        AnsiString UpperCase() const { return s().UpperCase(); }
        AnsiString LowerCase() const { return s().LowerCase(); }
        AnsiString Trim() const { return s().Trim(); }
        int ToInt() const { return s().ToInt(); }
        int ToIntDef(int def) const { return s().ToIntDef(def); }
        char operator[](int i) const { return s()[i]; }

        friend bool operator==(const D& a, const AnsiString& b) { return a.Ref() == b; }
        friend bool operator==(const AnsiString& a, const D& b) { return a == b.Ref(); }
        friend bool operator==(const D& a, const char* b) { return a.Ref() == b; }
        friend bool operator==(const char* a, const D& b) { return b.Ref() == a; }
        friend bool operator!=(const D& a, const AnsiString& b) { return !(a.Ref() == b); }
        friend bool operator!=(const AnsiString& a, const D& b) { return !(a == b.Ref()); }
        friend bool operator!=(const D& a, const char* b) { return !(a.Ref() == b); }
        friend bool operator!=(const char* a, const D& b) { return !(b.Ref() == a); }
        friend AnsiString operator+(const D& a, const AnsiString& b) { return a.Ref() + b; }
        friend AnsiString operator+(const AnsiString& a, const D& b) { return a + b.Ref(); }
        friend AnsiString operator+(const D& a, const char* b) { return a.Ref() + b; }
        friend AnsiString operator+(const char* a, const D& b) { return a + b.Ref(); }
};

// Comparing / concatenating two proxies (e.g. Edit1->Text == Edit2->Text).
template <class A, class B>
inline bool operator==(const StrOps<A>& a, const StrOps<B>& b)
{
        return static_cast<const A&>(a).Ref() == static_cast<const B&>(b).Ref();
}
template <class A, class B>
inline bool operator!=(const StrOps<A>& a, const StrOps<B>& b) { return !(a == b); }
template <class A, class B>
inline AnsiString operator+(const StrOps<A>& a, const StrOps<B>& b)
{
        return static_cast<const A&>(a).Ref() + static_cast<const B&>(b).Ref();
}

/* -------------------------------------------------------------- TStrings */

// A list of strings (VCL TStrings / TStringList; also a combo box's,
// list box's and memo's Items/Lines).  Indexes are 0-based.
class TStrings : public TObject
{
public:
        // Strings[i]: reads like an AnsiString, assigning calls Put(i, ...).
        class Element : public StrOps<Element>
        {
        public:
                Element(TStrings* o, int i) : o_(o), i_(i) {}
                // A copy refers to the same item (Strings[i] is returned by
                // value); assigning one Element to another copies the text.
                Element(const Element&) = default;
                const AnsiString& Ref() const { return o_->Get(i_); }
                Element& operator=(const AnsiString& v) { o_->Put(i_, v); return *this; }
                Element& operator=(const Element& e) { o_->Put(i_, e.Ref()); return *this; }
        private:
                TStrings* o_;
                int i_;
        };

        // The Strings property: Strings[i] -> Element.
        class Accessor
        {
        public:
                explicit Accessor(TStrings* o) : o_(o) {}
                Element operator[](int i) const { return Element(o_, i); }
        private:
                TStrings* o_;
        };

        // CommaText property: "a,b,\"c d\"" <-> items.
        class CommaTextProperty
        {
        public:
                explicit CommaTextProperty(TStrings* o) : o_(o) {}
                operator AnsiString() const { return o_->GetCommaText(); }
                CommaTextProperty& operator=(const AnsiString& s) { o_->SetCommaText(s); return *this; }
                CommaTextProperty& operator=(const char* s) { o_->SetCommaText(s); return *this; }
        private:
                TStrings* o_;
        };

        // Text property: the lines, each ended by CR LF (as in the VCL);
        // assigning splits at CR LF, LF or CR.
        class TextProperty
        {
        public:
                explicit TextProperty(TStrings* o) : o_(o) {}
                operator AnsiString() const { return o_->GetText(); }
                TextProperty& operator=(const AnsiString& s) { o_->SetText(s); return *this; }
                TextProperty& operator=(const char* s) { o_->SetText(s); return *this; }
                int Length() const { return o_->GetText().Length(); }
                bool operator==(const char* s) const { return o_->GetText() == s; }
                bool operator!=(const char* s) const { return !(*this == s); }
        private:
                TStrings* o_;
        };

        TStrings() : Strings(this), Count(0), CommaText(this), Text(this) {}
        TStrings(const TStrings& o) : TObject(o), Strings(this), Count(o.Count), CommaText(this), Text(this), items_(o.items_) {}
        TStrings& operator=(const TStrings& o) { Assign(&o); return *this; }

        int Add(const AnsiString& s) { items_.push_back(s); Count = (int)items_.size(); return Count - 1; }  // returns its index
        void Insert(int index, const AnsiString& s);    // before 'index' (Count: at the end)
        void Delete(int index);                         // ignored when out of range
        void Clear();
        void Put(int index, const AnsiString& s);       // replaces item 'index'
        void Exchange(int a, int b) { AnsiString t = Get(a); Put(a, Get(b)); Put(b, t); }
        void Assign(const TStrings* other);             // copies the other list's items
        int IndexOf(const AnsiString& s) const;   // case-insensitive, like VCL; -1 if absent
        void BeginUpdate() {}                           // no repainting to suspend
        void EndUpdate() {}
        // The CommaText / Text properties' conversions (see above).
        AnsiString GetCommaText() const;
        void SetCommaText(const AnsiString& text);
        AnsiString GetText() const;
        void SetText(const AnsiString& text);

        Accessor Strings;
        int Count;                      // number of items (kept equal to items_.size())
        CommaTextProperty CommaText;
        TextProperty Text;

        // Items[i] read access.  A TStringList throws on a bad index; a
        // combo box's list returns '' (Win32 CB_GETLBTEXT fails quietly).
        const AnsiString& Get(int index) const;

protected:
        bool lenientGet_ = false;       // Get() returns '' for a bad index (combo boxes)
        // Hooks for owners whose state depends on the list (TComboBox).
        virtual void Changed() {}
        virtual void Cleared() {}
        virtual void Deleted(int index) { (void)index; }
        virtual void Inserted(int index) { (void)index; }
        virtual void PutDone(int index) { (void)index; }

        std::vector<AnsiString> items_;         // the strings
};

typedef TStrings TStringList;

/* ---------------------------------------------------------- base classes */

class TCanvas;

enum TPixelFormat { pfDevice, pf1bit, pf4bit, pf8bit, pf15bit, pf16bit, pf24bit, pf32bit, pfCustom };

/* Bitmaps: a picture from the .dfm or a file (Data, FileName) for the GUI
 * to show, or one drawn on by code through its Canvas (created on first
 * use; Width/Height resize it, keeping what is drawn). */
class TBitmap : public TObject
{
public:
        // Width/Height: plain numbers, except that setting them resizes a
        // canvas in use (Bitmap->Height += 8).
        class SizeProperty
        {
        public:
                SizeProperty(TBitmap* b) : b_(b), v_(0) {}
                operator int() const { return v_; }
                SizeProperty& operator=(int v) { v_ = v; b_->Resized(); return *this; }
                SizeProperty& operator=(const SizeProperty& o) { return *this = (int)o; }
                SizeProperty& operator+=(int d) { return *this = v_ + d; }
                SizeProperty& operator-=(int d) { return *this = v_ - d; }
        private:
                TBitmap* b_;
                int v_;                 // the size in pixels
        };
        // Bitmap->Canvas->...: the drawing surface, made on first use.
        class CanvasAccess
        {
        public:
                explicit CanvasAccess(TBitmap* b) : b_(b) {}
                TCanvas* operator->() const;
                operator TCanvas*() const;
        private:
                TBitmap* b_;
        };

        // Bitmap->Handle: an HBITMAP for the GDI emulation (a picture loaded
        // from a file is decoded then).
        class HandleProperty
        {
        public:
                explicit HandleProperty(TBitmap* b) : b_(b) {}
                operator void*() const;
                HandleProperty& operator=(void* h) { set_ = h; return *this; }        // adopt an HBITMAP
                void Release() { set_ = nullptr; }      // forget an adopted one
                ~HandleProperty();
        private:
                TBitmap* b_;
                void* set_ = nullptr;           // an HBITMAP assigned by code
                mutable void* own_ = nullptr;   // the HBITMAP made for this bitmap (freed with it)
        };
        TBitmap() : Width(this), Height(this), Handle(this), PixelFormat(pfDevice), Canvas(this) {}
        TBitmap(const TBitmap&) = delete;
        TBitmap& operator=(const TBitmap&) = delete;
        ~TBitmap();
        SizeProperty Width, Height;
        HandleProperty Handle;
        TPixelFormat PixelFormat;       // ignored: pixels are TColor values
        CanvasAccess Canvas;
        AnsiString FileName;            // the GUI loads the image from here
        void LoadFromFile(const AnsiString& file) { FileName = file; }
        // Gives back a GDI bitmap assigned to Handle (VCL).
        void* ReleaseHandle() { void* h = Handle; Handle.Release(); return h; }
        // A 24-bit Windows .bmp of what was drawn.
        void SaveToFile(const AnsiString& file);
        // Image from the .dfm (a Windows .bmp file), for the GUI to show.
        std::vector<unsigned char> Data;
        void SetData(const unsigned char* bmp, size_t size) { Data.assign(bmp, bmp + size); }    // dfm2cpp
        // Port: Data is a PNG this many times the picture's size (one
        // of the port's, port/resources/pictures, enlarged): shown at its
        // size divided by this.
        double DataScale = 1.0;
        bool Empty() const { return Data.empty() && FileName.IsEmpty() && !Painted(); } // no picture at all
        bool Painted() const;           // drawn on through the canvas
        TCanvas* PaintedCanvas() const { return canvas_; }      // NULL until Canvas is used
private:
        friend class CanvasAccess;
        void Resized();                 // Width/Height changed: resize the canvas, if any
        TCanvas* canvas_ = nullptr;     // made by the first Canvas access
};

/* Pictures (TImage::Picture): the graphic from the .dfm. */
class TPicture : public TObject
{
public:
        TPicture() : Bitmap(&bitmap_) {}
        TBitmap* Bitmap;                // the picture (bitmap_)
private:
        TBitmap bitmap_;
};

/* Colours: 0x00BBGGRR, or a system colour (0xFF0000nn). */
typedef int TColor;
enum : int
{
        clBlack = 0x000000, clMaroon = 0x000080, clGreen = 0x008000, clOlive = 0x008080,
        clNavy = 0x800000, clPurple = 0x800080, clTeal = 0x808000, clGray = 0x808080,
        clSilver = 0xC0C0C0, clRed = 0x0000FF, clLime = 0x00FF00, clYellow = 0x00FFFF,
        clBlue = 0xFF0000, clFuchsia = 0xFF00FF, clAqua = 0xFFFF00, clWhite = 0xFFFFFF,
        clScrollBar = (int)0xFF000000, clBackground = (int)0xFF000001, clWindow = (int)0xFF000005,
        clWindowText = (int)0xFF000008, clHighlight = (int)0xFF00000D, clHighlightText = (int)0xFF00000E,
        clBtnFace = (int)0xFF00000F, clBtnShadow = (int)0xFF000010, clGrayText = (int)0xFF000011,
        clLtGray = 0xC0C0C0, clDkGray = 0x808080,
        clBtnText = (int)0xFF000012, clInfoBk = (int)0xFF000018, clNone = 0x1FFFFFFF,
        clDefault = 0x20000000
};

// TFont::Style bits.
enum { fsBold = 1, fsItalic = 2, fsUnderline = 4, fsStrikeOut = 8 };

// A control's or canvas's font, as the .dfm describes it; the GUI applies
// style and size to the toolkit's font (canvas text is the built-in font).
class TFont : public TObject
{
public:
        TFont() : Color(clWindowText), Style(0), Height(0), Size(0), Handle(this) {}
        TColor Color;
        int Style;              // fsBold | fsItalic ...
        int Height;             // VCL: negative = character height in pixels
        int Size;               // points (0 = default)
        AnsiString Name;        // e.g. "MS Sans Serif" ("Courier New" etc. -> monospace)
        void* Handle;           // an HFONT for SelectObject (text is the built-in font)
};

// A width and height (cx, cy).
struct TSize
{
        TSize() : cx(0), cy(0) {}
        TSize(int x, int y) : cx(x), cy(y) {}
        int cx, cy;
};

// A rectangle; Right and Bottom are exclusive, as in the VCL.
struct TRect
{
        TRect() : Left(0), Top(0), Right(0), Bottom(0) {}
        TRect(int l, int t, int r, int b) : Left(l), Top(t), Right(r), Bottom(b) {}
        int Left, Top, Right, Bottom;
};

/* A form's canvas (TForm::Canvas): what form code draws on its surface
 * (e.g. the WAV loader's waveform) lands in a buffer of TColor values the
 * size of the client area, which the GUI paints as the form's background. */
class TForm;

// The canvas's line colour (Width is ignored: lines are 1 pixel) and fill colour.
class TPen : public TObject { public: TPen() : Color(0), Width(1) {} TColor Color; int Width; };
class TBrush : public TObject { public: TBrush() : Color(0) {} TColor Color; };

class TCanvas : public TObject
{
public:
        // A form's canvas (the size of its client area), or (owner NULL) a
        // bitmap's, sized by SetSize.
        explicit TCanvas(TForm* owner = NULL);
        TPen* Pen;                      // pen_
        TBrush* Brush;                  // brush_
        void MoveTo(int x, int y) { penX_ = x; penY_ = y; }     // the pen position for LineTo
        void LineTo(int x, int y);      // like GDI, the end point is not drawn
        void FillRect(const TRect& r);  // with the brush, right/bottom excluded
        // Erase to the form's colour, as Windows does before a repaint.
        void Clear();
        // Copy (scaled) part of another canvas; right/bottom excluded.
        void CopyRect(const TRect& dest, TCanvas* source, const TRect& sourceRect);

        // Pixels[x][y]: read or set one pixel.
        class PixelRef
        {
        public:
                PixelRef(TCanvas* c, int x, int y) : c_(c), x_(x), y_(y) {}
                operator TColor() const { return c_->GetPixel(x_, y_); }
                PixelRef& operator=(TColor v) { c_->SetPixel(x_, y_, v); return *this; }
        private:
                TCanvas* c_;
                int x_, y_;
        };
        class PixelColumn
        {
        public:
                PixelColumn(TCanvas* c, int x) : c_(c), x_(x) {}
                PixelRef operator[](int y) const { return PixelRef(c_, x_, y); }
        private:
                TCanvas* c_;
                int x_;
        };
        class PixelAccess
        {
        public:
                explicit PixelAccess(TCanvas* c) : c_(c) {}
                PixelColumn operator[](int x) const { return PixelColumn(c_, x); }
        private:
                TCanvas* c_;
        };
        PixelAccess Pixels{this};
        TColor GetPixel(int x, int y);  // clNone outside the surface
        void SetPixel(int x, int y, TColor colour);     // ignored outside

        // A bitmap canvas's size (kept content; new area white).
        void SetSize(int width, int height);

        // Text: drawn with a built-in 8x13 font (port/compat/font8x13.inc),
        // in Font->Color on Brush->Color.
        TFont* Font;
        void TextOut(int x, int y, const AnsiString& text);     // top-left at x, y
        void TextRect(const TRect& r, int x, int y, const AnsiString& text);    // clipped to r
        TSize TextExtent(const AnsiString& text) const;         // 8 x 13 per character
        int TextWidth(const AnsiString& text) const { return TextExtent(text).cx; }
        int TextHeight(const AnsiString& text) const { return TextExtent(text).cy; }

        // Port: the opaque text drawn here (TextOut, GDI TextOut) as
        // runs, so the GUI can draw it again with a real font at screen
        // resolution over the scaled pixels, which keep the built-in font.
        // A run counts only while the pixels it covers are unchanged.
        struct TextRun
        {
                TRect rect;                     // the cells drawn, clipped
                int x, y;                       // the first cell
                std::string text;
                TColor fg, bg;
                unsigned long long hash;        // of the pixels in rect
        };
        const std::vector<TextRun>& TextRuns() const { return runs_; }
        // Whether the run's pixels are still the ones its text produced.
        bool TextRunIntact(const TextRun& run) const { return HashRect(run.rect) == run.hash; }
        // Records text just drawn in 'rect' (replacing runs it overlaps).
        void AddTextRun(const TRect& rect, int x, int y, const char* text, int length, TColor fg, TColor bg);
        // After copying 'from' of src's pixels to (dx, dy) (BitBlt): drops
        // this canvas's runs in the destination, copies src's intact ones.
        void CopyTextRuns(const TCanvas* src, const TRect& from, int dx, int dy);

        // Port: images were copied here (GDI BitBlt/StretchBlt, e.g.
        // the machine's characters), so the GUI scales the surface evenly
        // (every source pixel the same size) instead of by nearest pixel.
        bool PixelArt = false;

        // An HDC drawing on this canvas (the GDI emulation, gdi.cpp).
        HDC Handle;
        ~TCanvas();
        // For the GDI emulation: the pixels, then Changed() after writing.
        TColor* Pixels32() { Fit(); return pixels_.data(); }
        void Changed() { version_++; }
        // A form's canvas: fit it to the client area now.
        void FitToOwner() { Fit(); }

        // For the GUI: the surface, and a counter that changes on drawing.
        int SurfaceWidth() const { return width_; }
        int SurfaceHeight() const { return height_; }
        const std::vector<TColor>& Surface() const { return pixels_; }  // row by row
        unsigned Version() const { return version_; }
        bool Used() const { return version_ != 0; }     // drawn on at least once
private:
        void Fit();                     // to the owner's client area
        // One pixel in the pen colour (ignored outside).
        void Plot(int x, int y) { if (x >= 0 && y >= 0 && x < width_ && y < height_) pixels_[(size_t)y * width_ + x] = Pen->Color; }
        TForm* owner_;                  // the form (NULL: a bitmap's canvas)
        TPen pen_;
        TBrush brush_;
        TFont font_;
        int penX_, penY_;               // MoveTo / LineTo position
        int width_, height_;            // the surface size
        std::vector<TColor> pixels_;    // width_ x height_
        unsigned version_;              // bumped on every change (the GUI repaints)
        std::vector<TextRun> runs_;     // see TextRun
        unsigned long long HashRect(const TRect& r) const;     // FNV-1a of the pixels in r
        void DropTextRuns(const TRect& r);      // those overlapping r
};

// The GDI emulation (gdi.cpp): text in the built-in font, DCs and bitmaps.
// EO_DrawText: 'length' characters at x, y in 'fg' (on 'bg' when opaque,
// which also records a text run), within 'clip' (NULL: the whole canvas).
void EO_DrawText(TCanvas* canvas, int x, int y, const char* text, int length,
                 TColor fg, TColor bg, bool opaque, const TRect* clip);
TSize EO_TextExtent(int length);                // 'length' characters' size
HDC EO_GdiCanvasDC(TCanvas* canvas);            // a canvas's HDC
void* EO_GdiBitmapFor(TBitmap* bitmap);         // a bitmap's HBITMAP
void EO_GdiRelease(void* handle);               // frees either
// Decodes a Windows .bmp (1/4/8/24/32 bits, uncompressed) into 'bitmap';
// false if the file cannot be read or decoded.
bool EO_LoadBmp(const char* path, TBitmap* bitmap);
// The TBitmap a GDI bitmap (CreateCompatibleBitmap) draws on, or NULL.
TBitmap* EO_GdiBitmapPicture(void* handle);

/* The screen (VCL's global Screen object). */
// The display (one monitor: the screen the main window is on).
class TMonitor
{
public:
        TMonitor() : Left(0), Top(0), Width(0), Height(0) {}
        int Left, Top, Width, Height;
};

typedef int TCursor;
enum { crDefault = 0, crHourGlass = -11 };

// The screen: its size (set by the GUI) and one monitor of the same size.
class TScreen
{
public:
        TScreen() : Width(1024), Height(768), MonitorCount(1), Monitors(this) {}
        int Width, Height;              // pixels
        int Cursor = 0;                 // TCursor: the busy cursor is not shown
        int MonitorCount;               // always 1
        // Monitors[i]: the one monitor, sized like the screen.
        class MonitorList
        {
        public:
                explicit MonitorList(TScreen* s) : s_(s) {}
                TMonitor* operator[](int) const
                {
                        s_->monitor_.Width = s_->Width;
                        s_->monitor_.Height = s_->Height;
                        return &s_->monitor_;
                }
        private:
                TScreen* s_;
        };
        MonitorList Monitors;
private:
        TMonitor monitor_;
};
extern TScreen* Screen;

// A point (x, y) in pixels.
struct TPoint
{
        TPoint() : x(0), y(0) {}
        TPoint(int x_, int y_) : x(x_), y(y_) {}
        int x, y;
};

/* The mouse (VCL's global Mouse object).  The GUI sets CursorPos, in the
 * coordinates of the form receiving the click, before running handlers
 * that look at it; TForm::ScreenToClient is the identity accordingly. */
class TMouse
{
public:
        TPoint CursorPos;       // see above
};
extern TMouse* Mouse;

namespace Graphics { using ::TBitmap; }

class TComponent : public TObject
{
public:
        // Like the VCL, a component registers with its owner, so a form
        // knows its controls (Components[], in creation = .dfm order).
        explicit TComponent(TComponent* owner = NULL) : Handle(NULL), Owner(owner), Tag(0)
        {
                if (owner) owner->Components.push_back(this);
        }
        AnsiString Name;        // the .dfm name (e.g. "RomBox")
        HWND Handle;            // no window handles here; always NULL
        TComponent* Owner;      // the form (or component) that owns this one
        int Tag;                // free for the program's use (.dfm Tag)
        std::vector<TComponent*> Components;    // the owned components
        int ComponentCount() const { return (int)Components.size(); }
};

class TControl;

/* Text is a TControl property in the VCL (read and written through
 * WM_GETTEXT/WM_SETTEXT), so code may read it through a cast to another
 * control type, e.g. ((TEdit*)Sender)->Text for a combo box.  Here it is one
 * proxy in TControl dispatching to the control's virtual accessors. */
class ControlTextProperty : public StrOps<ControlTextProperty>
{
public:
        explicit ControlTextProperty(TControl* o) : o_(o) {}
        const AnsiString& Ref() const;                  // o_->GetTextRef()
        ControlTextProperty& operator=(const AnsiString& v);   // o_->SetTextValue(v)
        ControlTextProperty& operator=(const ControlTextProperty& p) { return *this = AnsiString(p.Ref()); }
        ControlTextProperty& operator=(const char* v) { return *this = AnsiString(v); }
        ControlTextProperty& operator=(const class PositionProperty& p);     // Text = UpDown->Position
private:
        TControl* o_;
};

enum TAlign { alNone, alTop, alBottom, alLeft, alRight, alClient };

// Base of the controls: position and size in .dfm pixels (relative to the
// parent), state, the common events, and the Text property.
class TControl : public TComponent
{
public:
        explicit TControl(TComponent* owner = NULL)
                : TComponent(owner), Parent(NULL), Left(0), Top(0), Width(0), Height(0),
                  Enabled(true), Visible(true), ShowHint(false), TabOrder(0), Font(&font_),
                  Color(clDefault), Text(this) {}
        TControl(const TControl&) = delete;
        TControl& operator=(const TControl&) = delete;

        TControl* Parent;               // the containing control (NULL or the form: top level)
        int Left, Top, Width, Height;
        int Anchors = akLeft | akTop;   // which edges follow the parent when it is resized
        TAlign Align = alNone;          // see TForm::AlignControls
        bool Enabled;
        bool Visible;
        AnsiString Caption;
        AnsiString Hint;                // the tooltip (shown when ShowHint)
        bool ShowHint;
        int TabOrder;                   // keyboard focus order (unused)
        TFont* Font;                    // font_
        TColor Color;                   // background; clDefault: the theme's

        TNotifyEvent OnClick;
        TNotifyEvent OnChange;
        TNotifyEvent OnExit;            // focus left the control (an edit's text is done)
        TNotifyEvent OnDblClick;
        // Mouse button pressed/released over the control (e.g. the ZX
        // printer's Feed button feeds while held).
        std::function<void(TObject*, TMouseButton, TShiftState, int, int)> OnMouseDown, OnMouseUp;
        // Right click (OnContextPopup): MousePos in control coordinates.
        std::function<void(TObject*, TPoint&, bool&)> OnContextPopup;
        TControl* PopupMenu = NULL;     // a TPopupMenu
        // A character typed (VCL OnKeyPress); setting it to 0 drops it.
        std::function<void(TObject*, char&)> OnKeyPress;
        // A point in the form's coordinates (see TMouse) relative to this
        // control.
        TPoint ScreenToClient(const TPoint& p) const;

        ControlTextProperty Text;
        // .dfm loading: set the text without side effects.
        void SetTextSilently(const AnsiString& v) { text_ = v; }
        // The Text property's storage; controls with side effects (TEdit
        // fires OnChange, TComboBox selects the item) override these.
        virtual const AnsiString& GetTextRef() const { return text_; }
        virtual void SetTextValue(const AnsiString& v) { text_ = v; }

        // Called by the GUI on user interaction (and by the code, as in VCL).
        virtual void Click() { if (OnClick) OnClick(this); }
        void DblClick() { if (OnDblClick) OnDblClick(this); }
        virtual void Change() { if (OnChange) OnChange(this); }

        // Ask the GUI to repaint: a form runs OnPaint again (Repaint
        // requested), controls are refreshed from the model anyway.
        void Refresh() { RepaintRequested = true; }
        void Invalidate() { RepaintRequested = true; }
        void Repaint() { RepaintRequested = true; }
        bool RepaintRequested = false;
        // Window messages (Perform): only what upstream asks of the model.
        virtual LRESULT Perform(UINT message, WPARAM wParam, LPARAM lParam) { (void)message; (void)wParam; (void)lParam; return 0; }
        // Keyboard focus is the GUI's: these do nothing.
        void SetFocus() {}
        void SelectNext(TControl* current, bool forward, bool checkTabStop) { (void)current; (void)forward; (void)checkTabStop; }
        void Show() { Visible = true; }
        void Hide() { Visible = false; }

protected:
        AnsiString text_;               // the Text property's value
private:
        TFont font_;
};

typedef TControl TWinControl;
typedef TControl TGraphicControl;

/* -------------------------------------------------------- simple controls */

// Static text (Caption).
enum TAlignment { taLeftJustify, taRightJustify, taCenter };
class TLabel : public TControl
{
public:
        explicit TLabel(TComponent* o = NULL) : TControl(o), WordWrap(false), Alignment(taLeftJustify), AutoSize(true) {}
        bool WordWrap;          // the caption wrapped to the label's width
        // The caption's place in the label: a right-justified one ends at
        // its right edge (also when AutoSize, which keeps that edge); a
        // centred one is centred in it unless AutoSize (which keeps Left).
        TAlignment Alignment;
        bool AutoSize;
};
// A push button; a ModalResult other than mrNone closes a modal form with it.
class TButton : public TControl { public: explicit TButton(TComponent* o = NULL) : TControl(o), ModalResult(mrNone) {} int ModalResult; };
// Containers: a framed box with a caption, and a plain panel.
class TGroupBox : public TControl { public: explicit TGroupBox(TComponent* o = NULL) : TControl(o) {} };
class TPanel : public TControl { public: explicit TPanel(TComponent* o = NULL) : TControl(o) {} };
enum TBevelShape { bsBox, bsFrame, bsTopLine, bsBottomLine, bsLeftLine, bsRightLine, bsSpacer };
enum TBevelStyle { bsLowered, bsRaised };
// A sunken or raised frame or line (decoration).
class TBevel : public TControl
{
public:
        explicit TBevel(TComponent* o = NULL) : TControl(o), Shape(bsBox), Style(bsLowered) {}
        TBevelShape Shape;
        TBevelStyle Style;
};
// A picture (Picture->Bitmap), from the .dfm, a file or drawn on Canvas.
class TImage : public TControl
{
public:
        // Image->Canvas: the picture's bitmap's canvas; an empty picture
        // becomes a bitmap the size of the image (as in the VCL).
        class CanvasAccess
        {
        public:
                explicit CanvasAccess(TImage* i) : i_(i) {}
                TCanvas* operator->() const;
                operator TCanvas*() const { return operator->(); }
        private:
                TImage* i_;
        };
        explicit TImage(TComponent* o = NULL)
                : TControl(o), Picture(&picture_), Stretch(false), Center(false), Transparent(false), AutoSize(false),
                  DisplayScale(1.0), Canvas(this) {}
        TPicture* Picture;              // picture_
        // Stretch: scaled to the control; Center: centred in it; AutoSize:
        // the control takes the picture's size; Transparent: ignored.
        bool Stretch, Center, Transparent, AutoSize;
        // Port only: the picture's size relative to how the GUI would
        // show it (e.g. 0.5 = half size); centred in the control if Center.
        double DisplayScale;
        CanvasAccess Canvas;
private:
        TPicture picture_;
};
// A page of a TPageControl (its controls are the page's children);
// TabVisible false hides the page's tab.
class TTabSheet : public TControl { public: explicit TTabSheet(TComponent* o = NULL) : TControl(o), TabVisible(true) {} bool TabVisible; };

// Tabbed pages (TTabSheet children); ActivePage is the one shown.
class TPageControl : public TControl
{
public:
        explicit TPageControl(TComponent* o = NULL) : TControl(o), ActivePage(NULL) {}
        TTabSheet* ActivePage;
};

// An image list from the .dfm.  Its pictures are not loaded: GetBitmap
// leaves 'bitmap' unchanged (the GUI draws menu images itself, see
// MenuImage, and the status bar LEDs).
class TImageList : public TComponent
{
public:
        explicit TImageList(TComponent* o = NULL) : TComponent(o) {}
        void GetBitmap(int index, TBitmap* bitmap) { (void)index; (void)bitmap; }
};

/* Toggle/speed buttons (TSpeedButton, TOffice97Button, TToolButton). */
class TSpeedButton : public TControl
{
public:
        explicit TSpeedButton(TComponent* o = NULL)
                : TControl(o), Down(false), GroupIndex(0), AllowAllUp(false),
                  InactiveGlyph(&glyph_), Glyph(&glyph_) {}
        bool Down;                      // pressed in
        int GroupIndex;                 // > 0: one Down button per group (radio-like)
        bool AllowAllUp;                // a group may have no button down
        TBitmap* InactiveGlyph;         // TOffice97Button's picture (same as Glyph)
        TBitmap* Glyph;                 // the button's picture
private:
        TBitmap glyph_;
};

typedef TSpeedButton TOffice97Button;

/* Tool bars: their buttons have no position in the .dfm; Arrange() lays
 * them out left to right (the GUI calls it before showing the form). */
enum TToolButtonStyle { tbsButton, tbsCheck, tbsDropDown, tbsSeparator, tbsDivider };
class TToolButton : public TSpeedButton
{
public:
        explicit TToolButton(TComponent* o = NULL) : TSpeedButton(o), Style(tbsButton), ImageIndex(-1) {}
        TToolButtonStyle Style;         // tbsCheck: a click toggles Down
        int ImageIndex;                 // picture in the tool bar's image list (-1: none)
        bool AutoSize = false;          // as wide as its caption (ShowCaptions)
};
// A row of TToolButton children at the top of the form.
class TToolBar : public TControl
{
public:
        explicit TToolBar(TComponent* o = NULL) : TControl(o), ButtonWidth(23), ButtonHeight(22), ShowCaptions(false) { Align = alTop; }
        int ButtonWidth, ButtonHeight;  // a button's size (unless AutoSize)
        bool ShowCaptions;              // buttons show their caption text
        // Lays the buttons out in a row.  captionWidth measures an AutoSize
        // button's caption (the GUI's font), in form pixels.
        void Arrange(const std::function<int(const AnsiString&)>& captionWidth = nullptr);
};

/* ------------------------------------------------------------- TCheckBox */

class TCheckBox;

// TCheckBox::Checked: a bool whose assignment notifies the box.
class CheckedProperty
{
public:
        explicit CheckedProperty(TCheckBox* o) : o_(o), v_(false) {}
        operator bool() const { return v_; }
        CheckedProperty& operator=(bool v);                     // fires OnClick on change
        CheckedProperty& operator=(const CheckedProperty& p) { return *this = (bool)p; }
        void SetSilently(bool v) { v_ = v; }                    // .dfm loading
private:
        TCheckBox* o_;
        bool v_;
};

// A check box (Caption beside it).
class TCheckBox : public TControl
{
public:
        explicit TCheckBox(TComponent* o = NULL) : TControl(o), Checked(this), AllowGrayed(false) {}
        CheckedProperty Checked;
        bool AllowGrayed;               // a third, grey state (not shown by the GUI)
        // Checked changed: a check box fires OnClick.
        virtual void CheckedChanged(bool nowChecked) { (void)nowChecked; Click(); }
};

/* VCL radio buttons: checking one unchecks the others with the same
 * parent; only becoming checked fires OnClick. */
class TRadioButton : public TCheckBox
{
public:
        explicit TRadioButton(TComponent* o = NULL) : TCheckBox(o) {}
        void CheckedChanged(bool nowChecked) override;
};

/* Menu items: Checked is plain data, setting it fires nothing (as in VCL). */
class TMenuItem : public TControl
{
public:
        explicit TMenuItem(TComponent* o = NULL)
                : TControl(o), Checked(false), RadioItem(false), GroupIndex(0), AutoCheck(false), ShortCut(0) {}
        bool Checked;                   // shows a check mark (or radio mark)
        bool RadioItem;                 // shown as a radio item of GroupIndex
        int GroupIndex;                 // radio items of one group exclude each other (code sets Checked)
        bool AutoCheck;                 // only makes the GUI show a check mark (no upstream menu sets it)
        // VCL TShortCut: virtual-key code | 0x2000 Shift | 0x4000 Ctrl | 0x8000 Alt
        int ShortCut;
        // The picture from the menu's image list; the GUI asks
        // MenuImage (below) to draw it.  -1: none.
        int ImageIndex = -1;
};

// Draws a menu item's image (ImageIndex) into 16 x 16 pixels of 0x00RRGGBB:
// set by the form that owns the image list (main window: annotation colours).
extern bool (*MenuImage)(TMenuItem* item, unsigned int* pixels);

/* -------------------------------------------------------------- TListBox */

// A list of strings, one selectable (ItemIndex, plain data: no events).
class TListBox : public TControl
{
public:
        explicit TListBox(TComponent* o = NULL)
                : TControl(o), Items(&items_), ItemIndex(-1), Sorted(false), ItemHeight(13) {}
        TStrings* Items;
        int ItemIndex;                  // the selected row, -1: none
        int TopIndex = 0;               // first row shown (set by the GUI)
        bool Sorted;                    // the GUI shows the items sorted
        int ItemHeight;                 // row height in .dfm pixels
private:
        TStringList items_;
};

/* ----------------------------------------------------------------- TEdit */

// A one-line text box (Text).
class TEdit : public TControl
{
public:
        explicit TEdit(TComponent* o = NULL)
                : TControl(o), SelStart(0), SelLength(0), MaxLength(0), ReadOnly(false) {}
        void SetTextValue(const AnsiString& v) override;        // fires OnChange on change
        void SelectAll() { SelStart = 0; SelLength = Text.Length(); }
        int SelStart, SelLength;        // the selection (not shown by the GUI)
        int MaxLength;                  // most characters the user may type (0: any)
        bool ReadOnly;
};

/* ----------------------------------------------------------------- TMemo */

enum TScrollStyle { ssNone, ssHorizontal, ssVertical, ssBoth };

// A multi-line text box (Lines).
class TMemo : public TControl
{
public:
        explicit TMemo(TComponent* o = NULL)
                : TControl(o), Lines(&lines_), ReadOnly(false), WordWrap(true), ScrollBars(ssNone) {}
        TStrings* Lines;                // lines_
        bool ReadOnly;
        bool WordWrap;                  // long lines wrap (else a horizontal scroll bar)
        TScrollStyle ScrollBars;
        void Clear() { Lines->Clear(); }        // removes all lines
private:
        TStrings lines_;
};

// Rich text boxes: plain text here (the debugger's history).
class TRichEdit : public TMemo
{
public:
        explicit TRichEdit(TComponent* o = NULL) : TMemo(o) {}
};

/* ------------------------------------------------------------- TListView */

// A list of rows with columns (vsReport), e.g. the profiler's samples.
class TListItem : public TObject
{
public:
        TListItem() : Index(0), SubItems(&subItems_) {}
        AnsiString Caption;
        int Index;              // kept up to date by TListItems
        TStrings* SubItems;     // the other columns
private:
        TStrings subItems_;
};

// A list view's rows (TListView::Items); owns the TListItems.
class TListItems
{
public:
        ~TListItems() { Clear(); }
        // Appends an empty row; returns it to be filled in.
        TListItem* Add()
        {
                TListItem* item = new TListItem;
                item->Index = (int)items_.size();
                items_.push_back(item);
                Count = (int)items_.size();
                return item;
        }
        // Removes row 'index' (ignored when out of range), renumbering the rest.
        void Delete(int index)
        {
                if (index < 0 || index >= (int)items_.size()) return;
                if (owner_ && *owner_ == items_[index]) *owner_ = NULL;
                delete items_[index];
                items_.erase(items_.begin() + index);
                for (size_t i = 0; i < items_.size(); i++) items_[i]->Index = (int)i;
                Count = (int)items_.size();
        }
        void Clear()
        {
                while (!items_.empty()) Delete((int)items_.size() - 1);
        }
        // Item[i]: row i, NULL when out of range.
        class ItemAccess
        {
        public:
                explicit ItemAccess(TListItems* l) : l_(l) {}
                TListItem* operator[](int i) const { return i >= 0 && i < (int)l_->items_.size() ? l_->items_[i] : NULL; }
        private:
                TListItems* l_;
        };
        ItemAccess Item{this};
        int Count = 0;                  // number of rows
        TListItem** owner_ = NULL;      // the list view's Selected, cleared on delete
private:
        std::vector<TListItem*> items_;
};

// A list view column: heading and width in .dfm pixels.
class TListColumn : public TObject
{
public:
        TListColumn() : Width(50) {}
        AnsiString Caption;
        int Width;
};
// A list view's columns (owns them); Add() appends one.
class TListColumns
{
public:
        ~TListColumns() { for (TListColumn* c : columns_) delete c; }
        TListColumn* Add() { columns_.push_back(new TListColumn); Count = (int)columns_.size(); return columns_.back(); }
        TListColumn* operator[](int i) const { return columns_[i]; }
        int Count = 0;
private:
        std::vector<TListColumn*> columns_;
};

class TListView : public TControl
{
public:
        explicit TListView(TComponent* o = NULL)
                : TControl(o), Items(&items_), Columns(&columns_), Selected(NULL), RowSelect(false), ReadOnly(false)
        {
                items_.owner_ = &Selected;
        }
        TListItems* Items;
        TListColumns* Columns;
        TListItem* Selected;            // the selected row, NULL: none
        bool RowSelect, ReadOnly;       // whole-row selection; no in-place editing
        // Selection changed: the row and whether it is now selected (the
        // old row first gets false).
        std::function<void(TObject*, TListItem*, bool)> OnSelectItem;
        // Asked before editing a caption in place (the GUI does not edit).
        std::function<void(TObject*, TListItem*, bool&)> OnEditing;
        // The user selected a row (-1: none): Selected and OnSelectItem.
        void SelectIndex(int index)
        {
                TListItem* item = Items->Item[index];
                if (item == Selected) return;
                if (Selected && OnSelectItem) OnSelectItem(this, Selected, false);
                Selected = item;
                if (item && OnSelectItem) OnSelectItem(this, item, true);
        }
private:
        TListItems items_;
        TListColumns columns_;
};

/* ---------------------------------------------------------------- TShape */

enum TShapeType { stRectangle, stSquare, stRoundRect, stRoundSquare, stEllipse, stCircle };

// Drawn on the form's surface by the GUI (pen outline, brush fill).
class TShape : public TControl
{
public:
        explicit TShape(TComponent* o = NULL) : TControl(o), Shape(stRectangle), Pen(&pen_), Brush(&brush_)
        {
                brush_.Color = clWhite;
        }
        TShapeType Shape;
        TPen* Pen;                      // outline colour
        TBrush* Brush;                  // fill colour
private:
        TPen pen_;
        TBrush brush_;
};

/* ------------------------------------------------------------- TComboBox */

class TComboBox;

// TComboBox::ItemIndex: an int whose assignment selects the item (and
// sets Text) without firing events; -1 or out of range: no selection.
class ComboIndexProperty
{
public:
        explicit ComboIndexProperty(TComboBox* o) : o_(o) {}
        operator int() const;
        template <class E, class = typename std::enable_if<std::is_enum<E>::value>::type>
        explicit operator E() const { return static_cast<E>((int)*this); }
        ComboIndexProperty& operator=(int index);
        ComboIndexProperty& operator=(const ComboIndexProperty& p) { return *this = (int)p; }
        ComboIndexProperty& operator++() { return *this = (int)*this + 1; }
        ComboIndexProperty& operator--() { return *this = (int)*this - 1; }
        int operator++(int) { int v = *this; *this = v + 1; return v; }
        int operator--(int) { int v = *this; *this = v - 1; return v; }
private:
        TComboBox* o_;
};

// A combo box's Items: keeps the selection and Text consistent when items
// are cleared, deleted, inserted or replaced; reading a bad index gives ''.
class TComboBoxStrings : public TStrings
{
public:
        explicit TComboBoxStrings(TComboBox* o) : o_(o) { lenientGet_ = true; }
protected:
        void Cleared() override;
        void Deleted(int index) override;
        void Inserted(int index) override;
        void PutDone(int index) override;
private:
        TComboBox* o_;
};

// A drop-down list (csDropDownList) or an editable combo box (csDropDown).
class TComboBox : public TControl
{
public:
        explicit TComboBox(TComponent* o = NULL);
        const AnsiString& GetTextRef() const override { return text_; }
        void SetTextValue(const AnsiString& v) override { SetText(v); }

        TComboBoxStyle Style;
        TStrings* Items;                // items_
        ComboIndexProperty ItemIndex;   // the selected item, -1: none
        int SelStart, SelLength;        // the edit part's selection (not shown)
        int ItemHeight;
        int DropDownCount;              // rows shown when dropped down
        bool Sorted;                    // the GUI shows the items sorted

        void Clear();                   // removes all items and the text

private:
        friend class ComboIndexProperty;
        friend class TComboBoxStrings;
        // Selects item 'index' (or none) and sets Text to it.
        void SetIndex(int index);
        // Selects the item equal to 'text' (case-insensitive); otherwise no
        // selection and Text = 'text' ('' for a drop-down list).
        void SetText(const AnsiString& text);

        TComboBoxStrings items_;
        int index_;                     // ItemIndex's value
};

/* ------------------------------------------------------------- range */

class TTrackBar;

// Position of a track bar / scroll bar / up-down: as in the VCL, setting it
// keeps it within Min..Max and, when it changes, fires OnChange.
class PositionProperty
{
public:
        explicit PositionProperty(TTrackBar* owner) : owner_(owner), value_(0) {}
        operator int() const { return value_; }
        PositionProperty& operator=(int value);
        PositionProperty& operator=(const PositionProperty& p) { return *this = (int)p; }
        PositionProperty& operator+=(int d) { return *this = value_ + d; }
        PositionProperty& operator-=(int d) { return *this = value_ - d; }
        PositionProperty& operator++() { return *this = value_ + 1; }
        PositionProperty& operator--() { return *this = value_ - 1; }
        int operator++(int) { int v = value_; *this = v + 1; return v; }
        int operator--(int) { int v = value_; *this = v - 1; return v; }
        // .dfm loading and GUI echoes: set without clamping or OnChange.
        void SetSilently(int value) { value_ = value; }
private:
        TTrackBar* owner_;
        int value_;
};

// A slider; also the base of TScrollBar and TUpDown (the same properties).
class TTrackBar : public TControl
{
public:
        explicit TTrackBar(TComponent* o = NULL)
                : TControl(o), Min(0), Max(10), Position(this), LargeChange(1), SmallChange(1) {}
        int Min, Max;                   // the range of Position
        PositionProperty Position;
        short LargeChange, SmallChange; // steps for page / arrow movements
};

inline ControlTextProperty& ControlTextProperty::operator=(const PositionProperty& p)
{
        return *this = AnsiString((int)p);
}

inline PositionProperty& PositionProperty::operator=(int value)
{
        if (owner_->Max >= owner_->Min)
                value = std::max(owner_->Min, std::min(owner_->Max, value));
        if (value != value_)
        {
                value_ = value;
                owner_->Change();
        }
        return *this;
}

/* Timers fire OnTimer every Interval ms while Enabled, from the GUI's
 * clock (TTimer::Service, see eo::ServiceTimers). */
class TTimer : public TComponent
{
public:
        explicit TTimer(TComponent* o = NULL);
        ~TTimer();
        bool Enabled;                   // starts enabled, as in the VCL
        int Interval;                   // milliseconds (default 1000)
        TNotifyEvent OnTimer;
        // Fires every enabled timer that is due at 'nowMs' (a millisecond
        // clock); the GUI calls it often.  A timer starts counting when it
        // becomes enabled.
        static void Service(unsigned nowMs);
private:
        unsigned due_;                  // when it fires next (ms)
        bool running_;                  // counting (enabled with a handler)
};

// "Form.Component" -> that component of the form with that Name (a .dfm
// reference to another form's component, e.g. Dbg.MemDumpPopup); NULL if
// either does not exist (yet).
class TControl;
TControl* FindFormComponent(const char* path);

/* Popup menu: its items are TMenuItems whose Parent is the menu. */
// A menu's items (VCL TMenuItem::Items[i], Count): the TMenuItems whose
// Parent is the menu, in creation order.
class MenuChildren
{
public:
        explicit MenuChildren(TControl* menu) : menu_(menu) {}
        TMenuItem* operator[](int index) const;         // NULL when out of range
        int Count() const;
private:
        TControl* menu_;
};

// A context menu (opened by the GUI on a right click over a control or
// form whose PopupMenu it is).
class TPopupMenu : public TControl
{
public:
        explicit TPopupMenu(TComponent* o = NULL) : TControl(o), Items(&root_), root_(this) {}
        // PopupMenu->Items->Items[i]
        struct Root
        {
                explicit Root(TControl* menu) : Items(menu) {}
                MenuChildren Items;
        };
        Root* Items;                    // root_
        // The control the menu was opened from (set by the GUI).
        TControl* PopupComponent = NULL;
private:
        Root root_;
};

/* A form's menu bar: its top-level items have the menu as Parent. */
class TMainMenu : public TPopupMenu
{
public:
        explicit TMainMenu(TComponent* o = NULL) : TPopupMenu(o) {}
};

/* String grid: rows of cells.  Rows[r] is the row's string list (so
 * Rows[0]->CommaText works); Cells[c][r] reads and writes a cell.
 * Setting Row calls OnSelectCell like the VCL's grid does. */
class TStringGrid;

// A cell's state passed to OnDrawCell (a Delphi set), and a block of cells.
enum TGridDrawStateFlag { gdSelected, gdFocused, gdFixed };
struct TGridRect { int Left = 0, Top = 0, Right = 0, Bottom = 0; };
class TGridDrawState
{
public:
        TGridDrawState() : bits_(0) {}
        TGridDrawState& operator<<(TGridDrawStateFlag f) { bits_ |= 1u << f; return *this; }
        bool Contains(TGridDrawStateFlag f) const { return (bits_ >> f) & 1; }
private:
        unsigned bits_;
};

// TStringGrid::Row: the selected row; assigning selects it (OnSelectCell
// may refuse) and scrolls it into view.
class GridRowProperty
{
public:
        explicit GridRowProperty(TStringGrid* g) : g_(g) {}
        operator int() const;
        GridRowProperty& operator=(int row);
        GridRowProperty& operator=(const GridRowProperty& p) { return *this = (int)p; }
        GridRowProperty& operator++() { return *this = (int)*this + 1; }
        GridRowProperty& operator--() { return *this = (int)*this - 1; }
        int operator++(int) { int v = *this; *this = v + 1; return v; }
        int operator--(int) { int v = *this; *this = v - 1; return v; }
        GridRowProperty& operator+=(int n) { return *this = (int)*this + n; }
        GridRowProperty& operator-=(int n) { return *this = (int)*this - n; }
private:
        TStringGrid* g_;
};

// TStringGrid::RowCount: assigning adds or removes rows (at least the
// fixed rows plus one) and keeps Row and TopRow within them.
class GridCountProperty
{
public:
        explicit GridCountProperty(TStringGrid* g) : g_(g) {}
        operator int() const;
        GridCountProperty& operator=(int count);
        GridCountProperty& operator=(const GridCountProperty& p) { return *this = (int)p; }
        GridCountProperty& operator++() { return *this = (int)*this + 1; }
        GridCountProperty& operator--() { return *this = (int)*this - 1; }
        int operator++(int) { int old = *this; *this = old + 1; return old; }
        int operator--(int) { int old = *this; *this = old - 1; return old; }
private:
        TStringGrid* g_;
};

class TStringGrid : public TControl
{
public:
        // Cells[c]: column c, whose [r] is the cell (a TStrings element).
        class Column
        {
        public:
                Column(TStringGrid* g, int c) : g_(g), c_(c) {}
                TStrings::Element operator[](int r) const;
        private:
                TStringGrid* g_;
                int c_;
        };
        // The Cells property: Cells[c][r].
        class ColumnAccessor
        {
        public:
                explicit ColumnAccessor(TStringGrid* g) : g_(g) {}
                Column operator[](int c) const { return Column(g_, c); }
        private:
                TStringGrid* g_;
        };
        // The Rows property: Rows[r] is row r's cells as a TStrings (created on use).
        class RowAccessor
        {
        public:
                explicit RowAccessor(TStringGrid* g) : g_(g) {}
                TStrings* operator[](int r) const;
        private:
                TStringGrid* g_;
        };
        // The ColWidths property: ColWidths[c], readable and assignable
        // (DefaultColWidth until set).
        class WidthAccessor
        {
        public:
                explicit WidthAccessor(TStringGrid* g) : g_(g) {}
                int& operator[](int c) const;
        private:
                TStringGrid* g_;
        };

        explicit TStringGrid(TComponent* o = NULL);
        ~TStringGrid();

        ColumnAccessor Cells;
        RowAccessor Rows;
        WidthAccessor ColWidths;
        GridCountProperty RowCount;
        // Columns; heading rows/columns; sizes in .dfm pixels.
        int ColCount, FixedRows, FixedCols, DefaultRowHeight, DefaultColWidth, GridLineWidth;
        GridRowProperty Row;
        int Col;                        // the selected column (plain data)
        int TopRow;                     // first non-fixed row shown
        // Rows that fit in the grid's height below the fixed rows.
        class VisibleRows
        {
        public:
                explicit VisibleRows(const TStringGrid* g) : g_(g) {}
                operator int() const;
        private:
                const TStringGrid* g_;
        };
        VisibleRows VisibleRowCount;
        // Before a row is selected: column, row, and whether to allow it.
        std::function<void(TObject*, int, int, bool&)> OnSelectCell;
        // Owner drawing: the GUI calls it per row and shows the text in the
        // colour it leaves in Canvas->Font->Color (e.g. the debugger's
        // disabled breakpoints in grey).
        std::function<void(TObject*, int, int, TRect&, TGridDrawState)> OnDrawCell;
        bool DefaultDrawing = true;     // the GUI draws the text (always)
        TCanvas* Canvas;                // canvas_: OnDrawCell's font colour
        // Selection = rect: selects its top row (rows are selected whole).
        class SelectionProperty
        {
        public:
                explicit SelectionProperty(TStringGrid* g) : g_(g) {}
                SelectionProperty& operator=(const TGridRect& r);
        private:
                TStringGrid* g_;
        };
        SelectionProperty Selection{this};
        // The cell at a point in the grid (rows from TopRow, fixed rows
        // included); -1 if none.
        void MouseToCell(int x, int y, int& col, int& row);

        // GUI: the user selected a row.  Returns false if OnSelectCell refused.
        bool SelectRow(int row);

private:
        friend class GridRowProperty;
        friend class GridCountProperty;
        TStrings* RowStrings(int r);    // row r's cells, created (with earlier rows) on use
        std::vector<TStrings*> rows_;   // one TStrings per row
        std::vector<int> colWidths_;
        int rowCount_, row_;            // RowCount's and Row's values
        TCanvas canvas_;
};

// A separate class so that the GUI can tell it apart (scroll bars that
// upstream pairs with a grid are not shown; the list scrolls itself).
class TScrollBar : public TTrackBar
{
public:
        explicit TScrollBar(TComponent* o = NULL) : TTrackBar(o) {}
};
/* Up/down arrows (spin buttons): a click moves Position by Increment
 * within Min..Max (wrapping if Wrap), then fires OnClick with the arrow. */
enum TUDBtnType { btNext, btPrev };
enum TUDOrientation { udHorizontal, udVertical };
enum TUpDownDirection { updNone, updUp, updDown };
class TUpDown : public TTrackBar
{
public:
        explicit TUpDown(TComponent* o = NULL) : TTrackBar(o), Increment(1), Wrap(false), Orientation(udVertical)
        {
                Max = 100;              // VCL defaults: 0..100
        }
        int Increment;                  // Position step per click
        bool Wrap;                      // past Max -> Min and past Min -> Max
        TUDOrientation Orientation;     // arrows up/down or left/right
        std::function<void(TObject*, TUDBtnType)> OnClick;     // hides TControl's
        // Before a change: AllowChange = false keeps Position (the memory
        // viewer uses the arrows as plain up/down buttons).
        std::function<void(TObject*, bool&, short, TUpDownDirection)> OnChangingEx;
        // An arrow was clicked (by the GUI): btNext = up/right.
        using TControl::Click;
        void Click(TUDBtnType button)
        {
                if (OnChangingEx)
                {
                        bool allow = true;
                        int next = Position + (button == btNext ? Increment : -Increment);
                        OnChangingEx(this, allow, (short)next, button == btNext ? updUp : updDown);
                        if (!allow) return;
                }
                int p = Position + (button == btNext ? Increment : -Increment);
                if (p > Max) p = Wrap ? Min : Max;
                if (p < Min) p = Wrap ? Max : Min;
                Position = p;
                if (OnClick) OnClick(this, button);
        }
};

/* Progress bars: Position within Min..Max. */
class TProgressBar : public TControl
{
public:
        explicit TProgressBar(TComponent* o = NULL) : TControl(o), Min(0), Max(100), Position(0) {}
        int Min, Max, Position;
};

/* ------------------------------------------------------------ status bar */

// One section of a status bar: its text and width in .dfm pixels.
class TStatusPanel : public TObject
{
public:
        TStatusPanel() : Width(50) {}
        AnsiString Text;
        int Width;
};

class TStatusPanels : public TObject
{
public:
        // Items[i] creates panels on demand (their number comes from the GUI).
        class Accessor
        {
        public:
                explicit Accessor(TStatusPanels* o) : o_(o) {}
                TStatusPanel* operator[](int i) const { return o_->Get(i); }
        private:
                TStatusPanels* o_;
        };
        TStatusPanels() : Items(this) {}
        ~TStatusPanels() { for (TStatusPanel* p : panels_) delete p; }
        TStatusPanel* Get(int i) { while ((int)panels_.size() <= i) panels_.push_back(new TStatusPanel); return panels_[i]; }
        int Count() const { return (int)panels_.size(); }       // panels created so far
        Accessor Items;
private:
        std::vector<TStatusPanel*> panels_;
};

// A status bar along the bottom of a form: Panels, or SimpleText alone.
class TStatusBar : public TControl
{
public:
        explicit TStatusBar(TComponent* o = NULL) : TControl(o), Panels(&panels_), SimplePanel(false), SizeGrip(true) { Align = alBottom; }
        TStatusPanels* Panels;
        bool SimplePanel, SizeGrip;     // show SimpleText instead of panels; resize corner
        // Read-only, follows Width (a status bar has no border here).
        class ClientWidthProperty
        {
        public:
                explicit ClientWidthProperty(TStatusBar* o) : o_(o) {}
                operator int() const { return o_->Width; }
        private:
                TStatusBar* o_;
        };
        ClientWidthProperty ClientWidth{this};
        AnsiString SimpleText;          // the text when SimplePanel
        // SB_GETRECT: panel wParam's rectangle (RECT* in lParam).
        LRESULT Perform(UINT message, WPARAM wParam, LPARAM lParam) override;
private:
        TStatusPanels panels_;
};

/* -------------------------------------------------------------- dialogs */

// File dialog options (a Delphi set).
enum TOpenOption { ofReadOnly, ofOverwritePrompt, ofHideReadOnly, ofNoChangeDir, ofShowHelp,
                   ofNoValidate, ofAllowMultiSelect, ofExtensionDifferent, ofPathMustExist,
                   ofFileMustExist, ofCreatePrompt };
class TOpenOptions
{
public:
        TOpenOptions& operator<<(TOpenOption o) { bits |= 1u << o; return *this; }
        TOpenOptions& operator>>(TOpenOption o) { bits &= ~(1u << o); return *this; }
        bool Contains(TOpenOption o) const { return bits & (1u << o); }
private:
        unsigned bits = 0;
};

// An open (or, as TSaveDialog, save) file dialog: set the properties,
// call Execute(), then read FileName.
class TOpenDialog : public TComponent
{
public:
        explicit TOpenDialog(TComponent* o = NULL) : TComponent(o), FilterIndex(1), Files(&files_), Save(false) {}
        // FileName: initial and chosen file; Filter: "Text|*.txt|All|*.*";
        // DefaultExt: added to a typed name without an extension.
        AnsiString FileName, Filter, InitialDir, Title, DefaultExt;
        int FilterIndex;                // 1-based: the filter chosen
        // Ignored: GTK's save dialog always asks before overwriting.
        TOpenOptions Options;
        TStrings* Files;                // the chosen file (one: no multiple selection)
        bool Save;                      // a save dialog (TSaveDialog)
        // Asks the host for a file name (IHost::FileDialog); false if cancelled.
        bool Execute();
private:
        TStrings files_;
};

class TSaveDialog : public TOpenDialog
{
public:
        explicit TSaveDialog(TComponent* o = NULL) : TOpenDialog(o) { Save = true; }
};

/* ------------------------------------------------------------------ TForm */

// A window: its controls are the components it owns; the GUI shows it
// while Visible (FormView).
class TForm : public TControl
{
public:
        explicit TForm(TComponent* owner = NULL)
                : TControl(owner), ClientWidth(0), ClientHeight(0), ModalResult(mrNone), OnShow(), OnClose(),
                  Canvas(&canvas_), canvas_(this)
        {
                Visible = false;                // as in the VCL: shown by Show()
                Color = clBtnFace;
                Handle = (HWND)this;            // an HWND for the GDI emulation (GetClientRect)
                canvas_.Brush->Color = clWhite; // VCL brush default
                Instances().push_back(this);
        }
        ~TForm() { Instances().erase(std::remove(Instances().begin(), Instances().end(), this), Instances().end()); }
        // Every form, for the GUI (a form's code may set Visible directly).
        static std::vector<TForm*>& Instances() { static std::vector<TForm*> forms; return forms; }

        int ClientWidth, ClientHeight;  // the inside size, in .dfm pixels
        int ModalResult;                // set non-zero to end ShowModal
        bool Resizable = false;         // BorderStyle bsSizeable / bsSizeToolWin
        bool Borderless = false;        // BorderStyle bsNone (the splash screen)
        TNotifyEvent OnShow;            // the form is being shown
        TNotifyEvent OnResize;          // after the user resized it
        TNotifyEvent OnPaint;           // the GUI calls it when the form is shown
        // Closing: the handler may change the action (caNone keeps it open).
        std::function<void(TObject*, TCloseAction&)> OnClose;
        // Pointer moved over the form (x, y in form pixels) with the buttons held.
        std::function<void(TObject*, TShiftState, int, int)> OnMouseMove;
        // A key went down / up while the form has focus (VK_ code, settable to 0).
        std::function<void(TObject*, WORD&, TShiftState)> OnKeyDown, OnKeyUp;
        // Wheel turned over the form: WheelDelta 120 per notch, away = +.
        std::function<void(TObject*, TShiftState, int, TPoint&, bool&)> OnMouseWheel;
        bool AutoSize = false;          // the client area follows the controls
        TControl* ActiveControl = NULL; // focused when the form is shown
        // The size the .dfm gave (recorded by the generated code), so the GUI
        // can tell which of ClientWidth/Height or Width/Height form code
        // changed before the form was first shown.
        int DesignClientWidth = -1, DesignClientHeight = -1, DesignWidth = -1, DesignHeight = -1;
        void MarkDesignSize()           // called after the .dfm is applied
        {
                DesignClientWidth = ClientWidth; DesignClientHeight = ClientHeight;
                DesignWidth = Width; DesignHeight = Height;
        }
        TCanvas* Canvas;                // canvas_: drawing on the form's background

        void Show();                    // Visible, OnShow (if it was hidden), then the GUI shows it
        void Close();                   // OnClose may keep it (caNone); otherwise hidden
        // Asks the host to run the form as a dialog (IHost::ShowModalForm).
        int ShowModal();
        // The GUI raises the window (FormView::Sync).
        void BringToFront() { RaiseRequested = true; }
        bool RaiseRequested = false;
        TPoint ScreenToClient(const TPoint& p) const { return p; }      // see TMouse
        // The form's client area changed by (dw, dh): move/resize the
        // controls by their Anchors, as the VCL does before OnResize.
        void ApplyAnchors(int dw, int dh) { AnchorChildren(this, dw, dh); AlignControls(); }
        // The form's controls with an Align (VCL): top and bottom ones
        // full width, then left and right ones in the height between,
        // then client ones in the rest (status bars: alBottom, tool bars:
        // alTop).
        void AlignControls();
private:
        // Applies Anchors to 'parent''s children, then to theirs.
        void AnchorChildren(TControl* parent, int dw, int dh);
        TCanvas canvas_;
public:
        TPoint ClientToScreen(const TPoint& p) const { return p; }      // see TMouse
};

#endif
