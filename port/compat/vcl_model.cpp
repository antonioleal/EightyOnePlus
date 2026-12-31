/* EightyOne+ - headless VCL control behaviour: the methods
 * declared (and described) in vcl_model.h.
 *
 * The rules follow the VCL / Win32 combobox behaviour that the upstream
 * form code relies on:
 *   - ItemIndex := i     selects item i, Text becomes Items[i] ('' if -1)
 *   - Text := s          selects the item equal to s (case-insensitive);
 *                        a csDropDownList box shows '' if s is not listed,
 *                        an editable csDropDown box keeps s (ItemIndex -1)
 *   - Items.Clear        ItemIndex -1 (and Text '' for csDropDownList)
 *   - Items.Delete(i)    selection follows its item; deleting it -> -1
 *   - Items.Insert(i)    selection follows its item
 *   - Items[i] := s      if i is selected, Text follows
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "vcl_model.h"
#include <algorithm>
#include <cstdlib>
#include "host.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* --------------------------------------------------------------- TObject */

void* TObject::operator new(size_t size)
{
        void* p = ::operator new(size);
        memset(p, 0, size);
        return p;
}

void TObject::operator delete(void* p)
{
        ::operator delete(p);
}

/* -------------------------------------------------------------- TStrings */

void TStrings::Insert(int index, const AnsiString& s)
{
        if (index < 0) index = 0;
        if (index > (int)items_.size()) index = (int)items_.size();
        items_.insert(items_.begin() + index, s);
        Count = (int)items_.size();
        Inserted(index);
}

void TStrings::Delete(int index)
{
        if (index < 0 || index >= (int)items_.size()) return;
        items_.erase(items_.begin() + index);
        Count = (int)items_.size();
        Deleted(index);
}

void TStrings::Clear()
{
        items_.clear();
        Count = 0;
        Cleared();
}

const AnsiString& TStrings::Get(int index) const
{
        static const AnsiString empty;
        if (lenientGet_ && (index < 0 || index >= (int)items_.size())) return empty;
        return items_.at(index);
}

void TStrings::Put(int index, const AnsiString& s)
{
        items_.at(index) = s;
        PutDone(index);
}

void TStrings::Assign(const TStrings* other)
{
        if (other == this) return;
        Clear();
        for (const AnsiString& s : other->items_) Add(s);
}

int TStrings::IndexOf(const AnsiString& s) const
{
        AnsiString l = s.LowerCase();
        for (size_t i = 0; i < items_.size(); i++)
                if (items_[i].LowerCase() == l) return (int)i;
        return -1;
}

// Items joined by commas; one that is empty or holds a space, comma or
// quote is quoted, with its quotes doubled.
AnsiString TStrings::GetCommaText() const
{
        AnsiString r;
        for (size_t i = 0; i < items_.size(); i++)
        {
                if (i) r += ",";
                bool quote = items_[i].IsEmpty() || items_[i].Pos(" ") || items_[i].Pos(",") || items_[i].Pos("\"");
                if (quote) r += "\"" + StringReplace(items_[i], "\"", "\"\"", TReplaceFlags() << rfReplaceAll) + "\"";
                else r += items_[i];
        }
        return r;
}

AnsiString TStrings::GetText() const
{
        AnsiString r;
        for (const AnsiString& line : items_)
        {
                r += line;
                r += "\r\n";
        }
        return r;
}

void TStrings::SetText(const AnsiString& text)
{
        Clear();
        std::string t = text.str(), cur;
        for (size_t i = 0; i < t.size(); i++)
        {
                if (t[i] == '\r' || t[i] == '\n')
                {
                        Add(cur.c_str());
                        cur.clear();
                        if (t[i] == '\r' && i + 1 < t.size() && t[i + 1] == '\n') i++;
                }
                else cur += t[i];
        }
        if (!cur.empty()) Add(cur.c_str());
}

// The reverse of GetCommaText.  (Unlike the VCL, unquoted spaces do not
// separate items.)
void TStrings::SetCommaText(const AnsiString& text)
{
        Clear();
        std::string t = text.str(), cur;
        size_t i = 0;
        while (i <= t.size())
        {
                cur.clear();
                if (i < t.size() && t[i] == '"')
                {
                        for (i++; i < t.size(); i++)
                        {
                                if (t[i] == '"' && i + 1 < t.size() && t[i + 1] == '"') { cur += '"'; i++; }
                                else if (t[i] == '"') { i++; break; }
                                else cur += t[i];
                        }
                        while (i < t.size() && t[i] != ',') i++;
                }
                else
                        while (i < t.size() && t[i] != ',') cur += t[i++];
                Add(cur.c_str());
                i++;
        }
}

/* ----------------------------------------------------------- TCheckBox */

CheckedProperty& CheckedProperty::operator=(bool v)
{
        if (v_ != v)
        {
                v_ = v;
                o_->CheckedChanged(v);
        }
        return *this;
}

void TRadioButton::CheckedChanged(bool nowChecked)
{
        if (!nowChecked) return;
        if (Owner)
                for (TComponent* c : Owner->Components)
                {
                        TRadioButton* r = dynamic_cast<TRadioButton*>(c);
                        if (r && r != this && r->Parent == Parent) r->Checked.SetSilently(false);
                }
        Click();
}

/* ------------------------------------------------------------- TControl */

const AnsiString& ControlTextProperty::Ref() const { return o_->GetTextRef(); }
ControlTextProperty& ControlTextProperty::operator=(const AnsiString& v) { o_->SetTextValue(v); return *this; }

/* ---------------------------------------------------------------- TEdit */

void TEdit::SetTextValue(const AnsiString& v)
{
        if (!(text_ == v))
        {
                text_ = v;
                Change();
        }
}

/* ------------------------------------------------------------ TComboBox */

TComboBox::TComboBox(TComponent* o)
        : TControl(o), Style(csDropDown), Items(&items_), ItemIndex(this),
          SelStart(0), SelLength(0), ItemHeight(13), DropDownCount(8), Sorted(false),
          items_(this), index_(-1)
{
}

void TComboBox::SetIndex(int index)
{
        if (index < 0 || index >= Items->Count) index = -1;
        index_ = index;
        text_ = (index >= 0) ? AnsiString(Items->Strings[index]) : AnsiString();
}

void TComboBox::SetText(const AnsiString& text)
{
        int i = Items->IndexOf(text);
        if (i >= 0)
        {
                index_ = i;
                text_ = Items->Strings[i];
        }
        else
        {
                index_ = -1;
                text_ = (Style == csDropDownList) ? AnsiString() : text;
        }
}

void TComboBox::Clear()
{
        Items->Clear();
        text_ = AnsiString();
}

ComboIndexProperty::operator int() const { return o_->index_; }
ComboIndexProperty& ComboIndexProperty::operator=(int index) { o_->SetIndex(index); return *this; }


// The combo box's item list changed: its selected index follows the item
// (cleared, deleted: none; an item inserted before it: one further on), and
// a drop-down list's text follows the selected item.
void TComboBoxStrings::Cleared()
{
        o_->index_ = -1;
        if (o_->Style == csDropDownList) o_->text_ = AnsiString();
}

void TComboBoxStrings::Deleted(int index)
{
        if (o_->index_ == index)
        {
                o_->index_ = -1;
                if (o_->Style == csDropDownList) o_->text_ = AnsiString();
        }
        else if (o_->index_ > index)
                o_->index_--;
}

void TComboBoxStrings::Inserted(int index)
{
        if (o_->index_ >= index) o_->index_++;
}

void TComboBoxStrings::PutDone(int index)
{
        if (o_->index_ == index) o_->text_ = items_[index];
}

/* -------------------------------------------------- the Mouse and Screen */

static TMouse theMouse;
TMouse* Mouse = &theMouse;

static TScreen theScreen;
TScreen* Screen = &theScreen;

/* ------------------------------------------------------------ TStringGrid */

TStringGrid::TStringGrid(TComponent* o)
        : TControl(o), Cells(this), Rows(this), ColWidths(this), RowCount(this),
          ColCount(5), FixedRows(1), FixedCols(1), DefaultRowHeight(24), DefaultColWidth(64),
          GridLineWidth(1), Row(this), Col(1), TopRow(1), VisibleRowCount(this),
          Canvas(&canvas_), rowCount_(5), row_(1)
{
}

void TStringGrid::MouseToCell(int x, int y, int& col, int& row)
{
        int rowHeight = DefaultRowHeight + GridLineWidth;
        row = rowHeight > 0 && y >= 0 ? y / rowHeight : -1;
        if (row >= FixedRows) row += TopRow - FixedRows;
        if (row >= RowCount) row = -1;
        col = -1;
        int left = 0;
        for (int c = 0; c < ColCount && col < 0; c++)
        {
                left += ColWidths[c] + GridLineWidth;
                if (x >= 0 && x < left) col = c;
        }
}

TStringGrid::~TStringGrid()
{
        for (TStrings* r : rows_) delete r;
}

TStrings* TStringGrid::RowStrings(int r)
{
        if (r < 0) r = 0;
        while ((int)rows_.size() <= r) rows_.push_back(new TStrings);
        TStrings* s = rows_[r];
        while (s->Count < ColCount) s->Add("");
        return s;
}

TStrings::Element TStringGrid::Column::operator[](int r) const
{
        TStrings* s = g_->RowStrings(r);
        while (s->Count <= c_) s->Add("");
        return s->Strings[c_];
}

TStrings* TStringGrid::RowAccessor::operator[](int r) const { return g_->RowStrings(r); }

int& TStringGrid::WidthAccessor::operator[](int c) const
{
        if (c < 0) c = 0;
        while ((int)g_->colWidths_.size() <= c) g_->colWidths_.push_back(g_->DefaultColWidth);
        return g_->colWidths_[c];
}

TStringGrid::VisibleRows::operator int() const
{
        int h = g_->DefaultRowHeight + g_->GridLineWidth;
        int n = h > 0 ? (g_->Height / h) - g_->FixedRows : 0;
        int max = g_->rowCount_ - g_->FixedRows;
        return n < 0 ? 0 : (n > max ? max : n);
}

// Note: in the VCL, Row still reads the old row while OnSelectCell runs.
// EightyOne's handler (TTZX::TableSelectCell) reads Table->Row to pick the
// current tape block, which only works with the new row, so here Row
// already reads the new row during the event (and reverts on a veto).
bool TStringGrid::SelectRow(int row)
{
        if (row < FixedRows || row >= rowCount_) return false;
        bool can = true;
        int old = row_;
        row_ = row;
        if (OnSelectCell) OnSelectCell(this, Col, row, can);
        if (!can) row_ = old;
        return can;
}

GridRowProperty::operator int() const { return g_->row_; }

GridRowProperty& GridRowProperty::operator=(int row)
{
        // VCL: TCustomGrid.SetRow -> FocusCell -> SelectCell (OnSelectCell),
        // which may veto; here the handler already sees the new Row (see
        // SelectRow).
        if (row == g_->row_) return *this;
        g_->SelectRow(row);
        // Keep the selected row visible.
        if (g_->row_ < g_->TopRow) g_->TopRow = g_->row_;
        int vis = g_->VisibleRowCount;
        if (vis > 0 && g_->row_ >= g_->TopRow + vis) g_->TopRow = g_->row_ - vis + 1;
        return *this;
}

GridCountProperty::operator int() const { return g_->rowCount_; }

GridCountProperty& GridCountProperty::operator=(int count)
{
        if (count < g_->FixedRows + 1) count = g_->FixedRows + 1;
        g_->rowCount_ = count;
        g_->RowStrings(count - 1);
        while ((int)g_->rows_.size() > count) { delete g_->rows_.back(); g_->rows_.pop_back(); }
        if (g_->row_ >= count) g_->row_ = count - 1;
        if (g_->TopRow >= count) g_->TopRow = g_->FixedRows;
        return *this;
}

/* -------------------------------------------------------------- dialogs */

bool TOpenDialog::Execute()
{
        std::string name = FileName.str();
        bool ok = GetHost()->FileDialog(Save, Title.c_str(), Filter.c_str(), InitialDir.c_str(), name);
        if (ok)
        {
                FileName = name.c_str();
                Files->Clear();
                Files->Add(FileName);
        }
        return ok;
}

/* ---------------------------------------------------------------- TForm */

void TForm::Show()
{
        bool wasVisible = Visible;
        Visible = true;
        if (!wasVisible && OnShow) OnShow(this);
        GetHost()->ShowForm(this);
}

void TForm::Close()
{
        TCloseAction action = caHide;
        if (OnClose) OnClose(this, action);
        if (action == caNone) return;
        Visible = false;
        GetHost()->HideForm(this);
}

void TForm::AlignControls()
{
        std::vector<TControl*> aligned;
        for (TComponent* comp : Components)
        {
                TControl* c = dynamic_cast<TControl*>(comp);
                if (c && c != this && c->Parent == this && c->Align != alNone && c->Visible &&
                    !dynamic_cast<TMenuItem*>(c))
                        aligned.push_back(c);
        }
        int top = 0, bottom = ClientHeight, left = 0, right = ClientWidth;
        for (TControl* c : aligned)
        {
                if (c->Align == alTop)
                {
                        c->Left = 0; c->Top = top; c->Width = ClientWidth;
                        top += c->Height;
                }
        }
        // (Bottom ones stack upwards, the first nearest the edge.)
        for (TControl* c : aligned)
        {
                if (c->Align == alBottom)
                {
                        c->Left = 0; c->Width = ClientWidth;
                        bottom -= c->Height;
                        c->Top = bottom;
                }
        }
        for (TControl* c : aligned)
        {
                if (c->Align == alLeft)
                {
                        c->Left = left; c->Top = top; c->Height = std::max(bottom - top, 0);
                        left += c->Width;
                }
                else if (c->Align == alRight)
                {
                        right -= c->Width;
                        c->Left = right; c->Top = top; c->Height = std::max(bottom - top, 0);
                }
        }
        for (TControl* c : aligned)
        {
                if (c->Align == alClient)
                {
                        c->Left = left; c->Top = top;
                        c->Width = std::max(right - left, 0); c->Height = std::max(bottom - top, 0);
                }
        }
}

// For each child: anchored left and right -> wider by dw, right only ->
// moves by dw, neither -> moves by dw / 2 (stays centred); the same
// vertically.  A child that changed size passes that on to its children.
void TForm::AnchorChildren(TControl* parent, int dw, int dh)
{
        if (!dw && !dh) return;
        for (TComponent* comp : Components)
        {
                TControl* c = dynamic_cast<TControl*>(comp);
                if (!c || c == this || dynamic_cast<TMenuItem*>(c)) continue;
                if (c->Parent != parent && !(parent == this && c->Parent == NULL)) continue;
                int w = c->Width, h = c->Height;
                if ((c->Anchors & akLeft) && (c->Anchors & akRight)) c->Width += dw;
                else if (c->Anchors & akRight) c->Left += dw;
                else if (!(c->Anchors & akLeft)) c->Left += dw / 2;
                if ((c->Anchors & akTop) && (c->Anchors & akBottom)) c->Height += dh;
                else if (c->Anchors & akBottom) c->Top += dh;
                else if (!(c->Anchors & akTop)) c->Top += dh / 2;
                AnchorChildren(c, c->Width - w, c->Height - h);
        }
}

// OnShow, then the host runs the dialog until ModalResult is set or it
// is closed; returns ModalResult.
int TForm::ShowModal()
{
        if (OnShow) OnShow(this);
        ModalResult = GetHost()->ShowModalForm(this);
        return ModalResult;
}

/* ------------------------------------------------------------- TCanvas */

TCanvas::TCanvas(TForm* owner)
        : Pen(&pen_), Brush(&brush_), Font(&font_), owner_(owner), penX_(0), penY_(0),
          width_(0), height_(0), version_(0)
{
        Handle = EO_GdiCanvasDC(this);
}

TCanvas::~TCanvas()
{
        EO_GdiRelease(Handle);
}

TSize TCanvas::TextExtent(const AnsiString& text) const
{
        return EO_TextExtent(text.Length());
}

// VCL text: Font->Color on the brush colour.
void TCanvas::TextOut(int x, int y, const AnsiString& text)
{
        EO_DrawText(this, x, y, text.c_str(), text.Length(), Font->Color, Brush->Color, true, nullptr);
}

// The rectangle filled with the brush, the text clipped to it.
void TCanvas::TextRect(const TRect& r, int x, int y, const AnsiString& text)
{
        FillRect(r);
        EO_DrawText(this, x, y, text.c_str(), text.Length(), Font->Color, Brush->Color, true, &r);
}

void TCanvas::Fit()
{
        if (!owner_) return;            // a bitmap's: sized by SetSize
        int w = owner_->ClientWidth, h = owner_->ClientHeight;
        if (w == width_ && h == height_) return;
        std::vector<TColor> old;
        old.swap(pixels_);
        pixels_.assign((size_t)std::max(w, 0) * std::max(h, 0), owner_->Color);
        for (int y = 0; y < std::min(h, height_); y++)
                for (int x = 0; x < std::min(w, width_); x++)
                        pixels_[(size_t)y * w + x] = old[(size_t)y * width_ + x];
        width_ = w;
        height_ = h;
}

void TCanvas::LineTo(int x, int y)
{
        Fit();
        int x0 = penX_, y0 = penY_;
        int dx = std::abs(x - x0), dy = -std::abs(y - y0);
        int sx = x0 < x ? 1 : -1, sy = y0 < y ? 1 : -1;
        int err = dx + dy;
        while (x0 != x || y0 != y)
        {
                Plot(x0, y0);
                int e2 = 2 * err;
                if (e2 >= dy) { err += dy; x0 += sx; }
                if (e2 <= dx) { err += dx; y0 += sy; }
        }
        penX_ = x;
        penY_ = y;
        version_++;
}

void TCanvas::Clear()
{
        if (!version_) return;          // never drawn on
        Fit();
        std::fill(pixels_.begin(), pixels_.end(), owner_ ? owner_->Color : Brush->Color);
        version_++;
}

// Whether two rectangles (right/bottom exclusive) share a pixel.
static bool Overlap(const TRect& a, const TRect& b)
{
        return a.Left < b.Right && b.Left < a.Right && a.Top < b.Bottom && b.Top < a.Bottom;
}

// FNV-1a over the pixels in r (a different value if r leaves the surface).
unsigned long long TCanvas::HashRect(const TRect& r) const
{
        if (r.Left < 0 || r.Top < 0 || r.Right > width_ || r.Bottom > height_) return 0;
        unsigned long long h = 1469598103934665603ull;
        for (int y = r.Top; y < r.Bottom; y++)
                for (int x = r.Left; x < r.Right; x++)
                {
                        h ^= (unsigned)pixels_[(size_t)y * width_ + x];
                        h *= 1099511628211ull;
                }
        return h;
}

void TCanvas::DropTextRuns(const TRect& r)
{
        runs_.erase(std::remove_if(runs_.begin(), runs_.end(),
                                   [&r](const TextRun& run) { return Overlap(run.rect, r); }),
                    runs_.end());
}

void TCanvas::AddTextRun(const TRect& rect, int x, int y, const char* text, int length, TColor fg, TColor bg)
{
        if (rect.Left >= rect.Right || rect.Top >= rect.Bottom) return;
        DropTextRuns(rect);
        runs_.push_back(TextRun{ rect, x, y, std::string(text, length), fg, bg, HashRect(rect) });
}

void TCanvas::CopyTextRuns(const TCanvas* src, const TRect& from, int dx, int dy)
{
        int ox = dx - from.Left, oy = dy - from.Top;
        DropTextRuns(TRect(dx, dy, dx + from.Right - from.Left, dy + from.Bottom - from.Top));
        if (!src || src == this) return;
        for (const TextRun& run : src->runs_)
        {
                if (!Overlap(run.rect, from) || !src->TextRunIntact(run)) continue;
                TRect r(std::max(run.rect.Left, from.Left) + ox, std::max(run.rect.Top, from.Top) + oy,
                        std::min(run.rect.Right, from.Right) + ox, std::min(run.rect.Bottom, from.Bottom) + oy);
                r.Left = std::max(r.Left, 0); r.Top = std::max(r.Top, 0);
                r.Right = std::min(r.Right, width_); r.Bottom = std::min(r.Bottom, height_);
                if (r.Left >= r.Right || r.Top >= r.Bottom) continue;
                runs_.push_back(TextRun{ r, run.x + ox, run.y + oy, run.text, run.fg, run.bg, HashRect(r) });
        }
}

void TCanvas::SetSize(int w, int h)
{
        w = std::max(w, 0);
        h = std::max(h, 0);
        if (w == width_ && h == height_) return;
        std::vector<TColor> old;
        old.swap(pixels_);
        pixels_.assign((size_t)w * h, clWhite);
        for (int y = 0; y < std::min(h, height_); y++)
                for (int x = 0; x < std::min(w, width_); x++)
                        pixels_[(size_t)y * w + x] = old[(size_t)y * width_ + x];
        width_ = w;
        height_ = h;
        version_++;
}

TColor TCanvas::GetPixel(int x, int y)
{
        Fit();
        if (x < 0 || y < 0 || x >= width_ || y >= height_) return clNone;
        return pixels_[(size_t)y * width_ + x];
}

void TCanvas::SetPixel(int x, int y, TColor colour)
{
        Fit();
        if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
        pixels_[(size_t)y * width_ + x] = colour;
        version_++;
}

// Nearest-pixel scaling from 'from' in 'source' to 'dest'.
void TCanvas::CopyRect(const TRect& dest, TCanvas* source, const TRect& from)
{
        Fit();
        if (!source) return;
        source->Fit();
        int dw = dest.Right - dest.Left, dh = dest.Bottom - dest.Top;
        int sw = from.Right - from.Left, sh = from.Bottom - from.Top;
        if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
        for (int y = 0; y < dh; y++)
        {
                int ty = dest.Top + y, sy = from.Top + (int)((long long)y * sh / dh);
                if (ty < 0 || ty >= height_ || sy < 0 || sy >= source->height_) continue;
                for (int x = 0; x < dw; x++)
                {
                        int tx = dest.Left + x, sx = from.Left + (int)((long long)x * sw / dw);
                        if (tx < 0 || tx >= width_ || sx < 0 || sx >= source->width_) continue;
                        pixels_[(size_t)ty * width_ + tx] = source->pixels_[(size_t)sy * source->width_ + sx];
                }
        }
        version_++;
}

/* --------------------------------------------------------------- TBitmap */

TBitmap::~TBitmap()
{
        delete canvas_;
}

TCanvas* TBitmap::CanvasAccess::operator->() const
{
        if (!b_->canvas_)
        {
                b_->canvas_ = new TCanvas(NULL);
                b_->canvas_->SetSize(b_->Width, b_->Height);
        }
        return b_->canvas_;
}

TBitmap::CanvasAccess::operator TCanvas*() const
{
        return operator->();
}

TBitmap::HandleProperty::operator void*() const
{
        if (set_) return set_;
        if (!own_)
        {
                // A picture from a file (e.g. the machine's character set,
                // machine.cset): decoded for drawing with GDI.
                if (!b_->FileName.IsEmpty() && !b_->PaintedCanvas())
                        EO_LoadBmp(b_->FileName.c_str(), b_);
                own_ = EO_GdiBitmapFor(b_);
        }
        return own_;
}

TBitmap::HandleProperty::~HandleProperty()
{
        EO_GdiRelease(own_);
}

void TBitmap::Resized()
{
        if (canvas_) canvas_->SetSize(Width, Height);
}

bool TBitmap::Painted() const
{
        return canvas_ && canvas_->Used();
}

// Writes the canvas (or, for a bitmap whose Handle is another GDI
// bitmap, that bitmap's picture) as a bottom-up 24-bit .bmp; a file that
// cannot be created is skipped silently.
void TBitmap::SaveToFile(const AnsiString& file)
{
        // A GDI bitmap assigned to Handle: save its picture.
        TBitmap* picture = EO_GdiBitmapPicture(Handle);
        if (picture && picture != this)
        {
                picture->SaveToFile(file);
                return;
        }
        TCanvas* c = Canvas;
        int w = c->SurfaceWidth(), h = c->SurfaceHeight();
        int stride = (w * 3 + 3) & ~3;
        unsigned size = 54 + (unsigned)stride * h;
        std::vector<unsigned char> out(size, 0);
        auto put16 = [&out](size_t at, unsigned v) { out[at] = v & 255; out[at + 1] = (v >> 8) & 255; };
        auto put32 = [&put16](size_t at, unsigned v) { put16(at, v & 0xFFFF); put16(at + 2, v >> 16); };
        out[0] = 'B'; out[1] = 'M';
        put32(2, size); put32(10, 54); put32(14, 40);
        put32(18, (unsigned)w); put32(22, (unsigned)h);
        put16(26, 1); put16(28, 24); put32(34, (unsigned)stride * h);
        put32(38, 2835); put32(42, 2835);       // 72 dpi
        const std::vector<TColor>& px = c->Surface();
        for (int y = 0; y < h; y++)
        {
                unsigned char* row = &out[54 + (size_t)(h - 1 - y) * stride];     // bottom-up
                for (int x = 0; x < w; x++)
                {
                        TColor col = px[(size_t)y * w + x];
                        row[x * 3 + 0] = (col >> 16) & 255;     // TColor is 0x00BBGGRR
                        row[x * 3 + 1] = (col >> 8) & 255;
                        row[x * 3 + 2] = col & 255;
                }
        }
        if (FILE* f = fopen(file.c_str(), "wb"))
        {
                fwrite(out.data(), 1, out.size(), f);
                fclose(f);
        }
}

/* ---------------------------------------------------------------- TImage */

TCanvas* TImage::CanvasAccess::operator->() const
{
        TBitmap* b = i_->Picture->Bitmap;
        if (!b->PaintedCanvas() && b->Width == 0 && b->Height == 0)
        {
                b->Width = i_->Width;
                b->Height = i_->Height;
        }
        return b->Canvas;
}

void TCanvas::FillRect(const TRect& r)
{
        Fit();
        int x0 = std::max(r.Left, 0), x1 = std::min(r.Right, width_);
        int y0 = std::max(r.Top, 0), y1 = std::min(r.Bottom, height_);
        for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++)
                        pixels_[(size_t)y * width_ + x] = Brush->Color;
        version_++;
}

/* --------------------------------------------------------------- TTimer */

// Every existing timer, for Service().
static std::vector<TTimer*>& Timers()
{
        static std::vector<TTimer*> timers;
        return timers;
}

TTimer::TTimer(TComponent* o)
        : TComponent(o), Enabled(true), Interval(1000), due_(0), running_(false)
{
        Timers().push_back(this);
}

TTimer::~TTimer()
{
        std::vector<TTimer*>& t = Timers();
        t.erase(std::remove(t.begin(), t.end(), this), t.end());
}

void TTimer::Service(unsigned nowMs)
{
        // A copy: an OnTimer handler may create or destroy timers.
        std::vector<TTimer*> timers = Timers();
        for (TTimer* t : timers)
        {
                if (std::find(Timers().begin(), Timers().end(), t) == Timers().end()) continue;
                bool on = t->Enabled && t->Interval > 0 && t->OnTimer;
                if (!on) { t->running_ = false; continue; }
                if (!t->running_)
                {
                        t->running_ = true;
                        t->due_ = nowMs + (unsigned)t->Interval;
                        continue;
                }
                if ((int)(nowMs - t->due_) < 0) continue;
                t->due_ = nowMs + (unsigned)t->Interval;
                t->OnTimer(t);
        }
}

/* --------------------------------------------------------------- TToolBar */

// Buttons left to right in creation order, ButtonHeight tall; dividers
// and separators 8 pixels wide (or their own width up to 16).
void TToolBar::Arrange(const std::function<int(const AnsiString&)>& captionWidth)
{
        TForm* form = dynamic_cast<TForm*>(Owner);
        if (!form) return;
        int x = 0;
        for (TComponent* c : form->Components)
        {
                TToolButton* b = dynamic_cast<TToolButton*>(c);
                if (!b || b->Parent != this) continue;
                bool divider = (b->Style == tbsDivider || b->Style == tbsSeparator);
                b->Left = x;
                b->Top = 0;
                b->Height = ButtonHeight;
                // (The VCL: an AutoSize button with a caption is the
                // caption's width and some room for the button's edges.)
                if (!divider && b->AutoSize && ShowCaptions && captionWidth)
                        b->Width = captionWidth(b->Caption) + 8;
                else if (!divider) b->Width = ButtonWidth;
                else if (b->Width <= 0 || b->Width > 16) b->Width = 8;
                x += b->Width;
        }
}

/* ------------------------------------------------------------- menus etc */

// The form that (directly or through other components) owns 'c'.
static TForm* OwningForm(TControl* c)
{
        for (TComponent* o = c; o; o = o->Owner)
                if (TForm* f = dynamic_cast<TForm*>(o)) return f;
        return NULL;
}

TMenuItem* MenuChildren::operator[](int index) const
{
        TForm* form = OwningForm(menu_);
        if (!form) return NULL;
        int n = 0;
        for (TComponent* c : form->Components)
                if (TMenuItem* item = dynamic_cast<TMenuItem*>(c))
                        if (item->Parent == menu_ && n++ == index) return item;
        return NULL;
}

int MenuChildren::Count() const
{
        TForm* form = OwningForm(menu_);
        int n = 0;
        if (form)
                for (TComponent* c : form->Components)
                        if (TMenuItem* item = dynamic_cast<TMenuItem*>(c))
                                if (item->Parent == menu_) n++;
        return n;
}

TPoint TControl::ScreenToClient(const TPoint& p) const
{
        TPoint r = p;
        for (const TControl* c = this; c && !dynamic_cast<const TForm*>(c); c = c->Parent)
        {
                r.x -= c->Left;
                r.y -= c->Top;
        }
        return r;
}

TStringGrid::SelectionProperty& TStringGrid::SelectionProperty::operator=(const TGridRect& r)
{
        g_->Row = r.Top;
        return *this;
}

TControl* FindFormComponent(const char* path)
{
        std::string p = path ? path : "";
        size_t dot = p.find('.');
        if (dot == std::string::npos) return NULL;
        std::string form = p.substr(0, dot), name = p.substr(dot + 1);
        for (TForm* f : TForm::Instances())
        {
                if (f->Name != form.c_str()) continue;
                for (TComponent* c : f->Components)
                        if (TControl* control = dynamic_cast<TControl*>(c))
                                if (control->Name == name.c_str()) return control;
        }
        return NULL;
}

// SB_GETRECT: panel 'wParam''s rectangle (panels side by side from the
// left, full height) into the RECT at 'lParam'; 1 on success, else 0.
LRESULT TStatusBar::Perform(UINT message, WPARAM wParam, LPARAM lParam)
{
        if (message != SB_GETRECT || !lParam) return 0;
        RECT* r = reinterpret_cast<RECT*>(lParam);
        int left = 0;
        for (int i = 0; i < (int)wParam; i++) left += Panels->Items[i]->Width;
        r->left = left;
        r->right = left + Panels->Items[(int)wParam]->Width;
        r->top = 0;
        r->bottom = Height;
        return 1;
}

// Set by the main form's code (see vcl_model.h); NULL: no menu pictures.
bool (*MenuImage)(TMenuItem* item, unsigned int* pixels) = NULL;
