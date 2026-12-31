/* EightyOne+ - wx view of an upstream (headless VCL) form.
 * GPL v2 or later. */
#ifndef EO_GUI_FORMVIEW_H
#define EO_GUI_FORMVIEW_H

#include <wx/dialog.h>
#include <wx/bitmap.h>
#include <wx/font.h>
#include <functional>
#include <map>
#include <vector>

class TForm;
class TControl;
class TListView;
struct TPoint;
class TStringGrid;
class wxNotebook;
class wxStaticText;
class wxListCtrl;

// Builds wx widgets for a form's controls at their .dfm positions (scaled
// to the toolkit's font) and keeps them in sync with the model:
//   user input  -> model property + the control's event (Click/Change),
//   any change  -> every widget refreshed from the model,
// so upstream's form code decides what is shown, enabled and selected.
class FormView : public wxDialog
{
public:
        // Builds the widgets for 'form' (not shown yet: the main window
        // shows the view when the form becomes Visible).
        FormView(wxWindow* parent, TForm* form);

        TForm* Form() const { return form_; }   // the model form shown

        // Refresh every widget from the model.
        void Sync();

        // Called after the user changed something (the model may have
        // reconfigured the machine).
        std::function<void()> OnModelChanged;

        // Run as a modal dialog until the form sets a modal result or closes.
        int RunModal();

        // The form hid itself (TForm::Close()): end the modal loop, once,
        // with the form's result, or hide a modeless form.
        void FormHidden();

        // Form units (.dfm pixels for MS Sans Serif 8pt) to this toolkit's
        // pixels: the text's height or average width, whichever is larger.
        static double DfmScale(wxWindow* w);

        // The form is being shown: let it draw on its canvas (OnPaint).
        void Shown();

        // The forms whose code set Visible (shown) or cleared it, other
        // than the main window's form.  'isShown' tells whether a form's
        // view is shown now; Out: the forms to show and to hide.
        static void FormsToShowAndHide(std::vector<TForm*>& show, std::vector<TForm*>& hide,
                                       const std::function<bool(TForm*)>& isShown);

        // True if the form has visible controls to show.
        bool HasControls() const { return !widgets_.empty(); }

        // The form gallery (gallery.cpp): the tab sheets of the form's page
        // controls, in .dfm order, and making one the active page (as a
        // click on its tab does).
        std::vector<TControl*> TabSheets() const;
        void ShowTabSheet(TControl* sheet);

private:
        // Where a control's widget goes: the wx parent (the dialog, or a
        // notebook page) and the offset added to the control's Left/Top
        // (its containers' positions, as containers are siblings).
        struct Placement
        {
                wxWindow* parent;
                int dx, dy;
        };

        // Lays out tool bars and aligned controls, then creates a widget for
        // every control (except those painted on the form: bevels, shapes).
        void Build();
        Placement Place(TControl* control);
        // The widget for one control (NULL for none), bound to the model:
        // user input sets the property and fires the control's event.
        wxWindow* Create(TControl* control, const Placement& p);
        // A control's widget position and size in screen pixels.
        wxPoint Pos(TControl* c, const Placement& p) const;
        wxSize Size(TControl* c) const;
        // Visible / Enabled, and so are all its parents up to the form.
        bool EffectivelyVisible(TControl* c) const;
        bool EffectivelyEnabled(TControl* c) const;
        // After any input: hide the view if the form closed itself, else
        // Sync(); end a modal run once ModalResult is set; OnModelChanged.
        void AfterUserAction();
        // A grid / list view's rows and texts into its wxListCtrl.
        void SyncGrid(TStringGrid* grid, wxListCtrl* list);
        void ContextMenu(TStringGrid* grid, int row, wxWindow* widget);
        void SyncListView(TListView* view, wxListCtrl* list);  // as SyncGrid, for a TListView
        TPoint GridRowPoint(TStringGrid* grid, int row);
        void BindMouseAndKeys(TControl* c, wxWindow* w);
        // A right click on 'c' at 'local' (control pixels): Mouse->CursorPos,
        // OnContextPopup, then (unless handled) c's PopupMenu at 'at'.
        void PopupMenuFor(TControl* c, wxWindow* w, TPoint local, wxPoint at);
        // The window's close button: the form's Close() (it may refuse);
        // in a modal run, cancels it.
        void OnCloseWindow(wxCloseEvent& event);
        void OnSizeWindow(wxSizeEvent& event);
        // A control's rectangle in form (.dfm) units, containers' offsets added.
        wxRect Geometry(TControl* c) const;
        // The form's surface: its canvas, then TShape controls (outside
        // group boxes and panels).
        void OnPaintWindow(wxPaintEvent& event);
        // The canvas scaled to the window (evenly for PixelArt), then its text runs.
        void PaintCanvas(wxDC& dc);
        void PaintTextRuns(wxDC& dc);
        void OnMouseWindow(wxMouseEvent& event);
        // The user moved the window: the form's Left/Top follow.
        void OnMoveWindow(wxMoveEvent& event);
        void OnKeyWindow(wxKeyEvent& event);
        void SyncPosition();
        int ToPixels(int dfm) const;    // a window position: .dfm units -> pixels
        int ToDfm(int pixels) const;    // and back (both rounded)
        void AutoSizeForm();
        // Widens the form if a combo or tool bar button outgrew it (Build).
        void FitControls();
        // Widens picture buttons with captions (the hardware form's
        // machines) so that every caption fits in the normal font (Build).
        void WidenCaptionButtons();
        // Places a right-justified or centred label's text (Create, Sync).
        void AlignLabel(TControl* c, wxStaticText* s);

        TForm* form_;
        double scale_;                  // .dfm pixels -> screen pixels (DfmScale)
        bool syncing_;                  // in Sync(): widget events are echoes, ignore them
        bool modal_;                    // running in RunModal()
        std::map<TControl*, wxWindow*> widgets_;        // each control's widget
        std::map<TControl*, wxRect> geometry_;          // last applied, in .dfm units
        std::map<TControl*, wxWindow*> pages_;          // TTabSheet -> notebook page
        std::map<TControl*, wxWindow*> panels_;         // Windows: TPanel/TToolBar -> its panel
        std::map<TControl*, wxNotebook*> notebooks_;    // TPageControl -> notebook
        bool hasGrid_;                  // a grid view scrolls itself: no TScrollBar
        unsigned canvasVersion_;        // of the form's canvas, when last painted
        wxBitmap canvasBitmap_;         // the canvas, scaled (rebuilt when its version changes)
        wxFont runFont_;               // the canvas text's real font (PaintTextRuns)
        int lastLeft_, lastTop_;        // the form's Left/Top as last applied
        int lastWidth_ = -1, lastHeight_ = -1;  // the form's sizes as last applied
        int top_ = 0;                           // a form menu's strip above the client area
        void BuildMenuStrip();
        int MouseTop(const wxMouseEvent& e) const;      // top_ if 'e' is on the form itself
        int lastClientWidth_ = -1, lastClientHeight_ = -1;
        int minClientWidth_ = 0;        // what its controls need (FitControls)
        void SyncSize();
        void NoteSize();                // records the sizes now applied (last*_)
        std::map<TControl*, wxSize> imageSizes_;        // TImage -> bitmap size shown
        std::map<TControl*, unsigned> imageVersions_;   // TImage drawn by code -> canvas version shown
};

#endif
