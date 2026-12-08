/* EightyOne+ - the main window's menu bar, from upstream's menus.
 *
 * Upstream's main window (main_.dfm) defines File, View, Control, Options,
 * Tools and Help with ~140 items.  They exist as TMenuItem models (created
 * by generated code, see port/facade/main_.h); this file shows them as a wx
 * menu bar with the same captions, shortcuts and check marks, and runs the
 * item's OnClick (an upstream handler ported in port/forms/forms.cpp, or
 * TForm1::NotPorted) when one is chosen.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "menubar.h"

#include <wx/frame.h>
#include <wx/image.h>
#include <wx/bitmap.h>
#ifdef EO_HAVE_GTK3
#include <gtk/gtk.h>
#endif

// The headless VCL, after the wx headers (it brings Win32-style names).
#include "vcl_model.h"
#include "main_.h"

extern int emulation_stop;

namespace {

// Model text (Latin-1) -> wx text.
wxString W(const AnsiString& s)
{
        return wxString(s.c_str(), wxConvISO8859_1);
}

// VCL TShortCut -> wx accelerator text ("Shift+F11").
wxString ShortCutText(int shortCut)
{
        if (!shortCut) return wxString();
        int key = shortCut & 0xFF;
        wxString text;
        if (shortCut & 0x4000) text += "Ctrl+";
        if (shortCut & 0x8000) text += "Alt+";
        if (shortCut & 0x2000) text += "Shift+";
        if (key >= 0x70 && key <= 0x7B) text += wxString::Format("F%d", key - 0x70 + 1);
        else if (key == 0x1B) text += "Esc";
        else if (key == 0x0D) text += "Enter";
        else if (key == 0x2E) text += "Del";
        else if (key >= 0x20 && key < 0x7F) text += wxString((wxChar)key);
        else return wxString();
        return text;
}

// The main form's menu items whose Parent is 'parent', in .dfm order.
std::vector<TMenuItem*> Children(TControl* parent)
{
        std::vector<TMenuItem*> items;
        for (TComponent* c : Form1->Components)
        {
                TMenuItem* item = dynamic_cast<TMenuItem*>(c);
                if (item && item->Parent == parent) items.push_back(item);
        }
        return items;
}

} // namespace

ModelMenuBar::ModelMenuBar(wxFrame* frame)
        : frame_(frame), bar_(new wxMenuBar), openMenus_(0)
{
        for (TMenuItem* item : Children(Form1->MainMenu1))
        {
                if (!item->Visible) continue;
                top_.push_back(TopMenu{ item, Signature(item) });
                bar_->Append(BuildMenu(item), W(item->Caption));
        }
        frame_->SetMenuBar(bar_);

        frame_->Bind(wxEVT_MENU, &ModelMenuBar::OnMenu, this);
        frame_->Bind(wxEVT_MENU_OPEN, [this](wxMenuEvent& e) { openMenus_++; SyncItems(); e.Skip(); });
        frame_->Bind(wxEVT_MENU_CLOSE, [this](wxMenuEvent& e) { if (openMenus_ > 0) openMenus_--; e.Skip(); });
}

// An item gets a check mark slot if it is or ever was checked, or belongs
// to a radio group.
bool ModelMenuBar::Checkable(TMenuItem* item)
{
        if (item->Checked) everChecked_[item] = true;
        return item->RadioItem || item->GroupIndex > 0 || item->AutoCheck || everChecked_[item];
}

wxString ModelMenuBar::Signature(TControl* parent) const
{
        wxString s;
        for (TMenuItem* item : Children(parent))
        {
                if (!item->Visible) continue;
                bool checkable = item->RadioItem || item->GroupIndex > 0 || item->AutoCheck ||
                                 item->Checked || everChecked_.count(item);
                s << item->Name.c_str() << (checkable ? "+" : "") << item->ImageIndex
                  << "(" << Signature(item) << ")";
        }
        return s;
}

wxMenu* ModelMenuBar::BuildMenu(TControl* parent)
{
        wxMenu* menu = new wxMenu;
        unsigned int pixels[16 * 16];
        // The visible items, without the separators the VCL hides
        // (AutoLineReduction): at the start or end, or after another one,
        // which is what hidden items leave (the Control menu on a Spectrum
        // starts and ends with a ZX81-only group).
        std::vector<TMenuItem*> shown;
        for (TMenuItem* item : Children(parent))
        {
                if (!item->Visible) continue;
                bool separator = item->Caption == "-";
                if (separator && (shown.empty() || shown.back()->Caption == "-")) continue;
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

                std::vector<TMenuItem*> sub = Children(item);
                bool hasSubmenu = !sub.empty();
                // Upstream fills some submenus at run time (game controllers,
                // documents, configurations); show them as submenus too.
                static const char* dynamic[] = { "SelectJoystick1", "SelectJoystick2",
                        "DocumentationMenuEntry", "ExampleZX81ProgramsMenuEntry",
                        "ExampleSpectrumProgramsMenuEntry" };
                for (const char* name : dynamic)
                        if (item->Name == name) hasSubmenu = true;

                int id;
                auto known = idOf_.find(item);
                if (known != idOf_.end()) id = known->second;
                else
                {
                        id = wxWindow::NewControlId();
#ifdef __WXOSX__
                        // macOS moves these to the application menu (with
                        // Command-Q for Quit).
                        if (item->Name == "Exit1") id = wxID_EXIT;
                        else if (item->Name == "AboutEightyOne1") id = wxID_ABOUT;
#endif
                        idOf_[item] = id;
                        ids_[id] = item;
                }

                wxString label = W(item->Caption);
                wxString shortcut = ShortCutText(item->ShortCut);
                if (!shortcut.empty()) label += "\t" + shortcut;

                wxMenuItem* mi;
                if (hasSubmenu)
                {
                        wxMenu* submenu = BuildMenu(item);
                        if (submenu->GetMenuItemCount() == 0)
                                submenu->Append(wxID_ANY, "(none)")->Enable(false);
                        mi = menu->Append(id, label, submenu);
                }
                else if (item->ImageIndex >= 0 && MenuImage && MenuImage(item, pixels))
                {
                        // A picture instead of a check mark (upstream's
                        // annotation colours, ticked when on): GTK does not
                        // show pictures on check items.
                        wxImage image(16, 16);
                        for (int i = 0; i < 16 * 16; i++)
                                image.SetRGB(i % 16, i / 16, (pixels[i] >> 16) & 0xFF, (pixels[i] >> 8) & 0xFF, pixels[i] & 0xFF);
                        mi = new wxMenuItem(menu, id, label);
                        mi->SetBitmap(wxBitmap(image));
                        menu->Append(mi);
#ifdef EO_HAVE_GTK3
                        // GTK 3 hides menu pictures unless told otherwise.
                        if (GtkWidget* w = mi->GetMenuItem())
                                if (GTK_IS_IMAGE_MENU_ITEM(w))
                                {
                                        G_GNUC_BEGIN_IGNORE_DEPRECATIONS
                                        gtk_image_menu_item_set_always_show_image(GTK_IMAGE_MENU_ITEM(w), TRUE);
                                        G_GNUC_END_IGNORE_DEPRECATIONS
                                }
#endif
                }
                else if (Checkable(item))
                {
                        mi = menu->AppendCheckItem(id, label);
                        mi->Check(item->Checked);
                }
                else
                        mi = menu->Append(id, label);
                mi->Enable(item->Enabled);
        }
        return menu;
}

void ModelMenuBar::SyncItems()
{
        for (auto& kv : ids_)
        {
                wxMenuItem* mi = bar_->FindItem(kv.first);
                if (!mi) continue;
                TMenuItem* item = kv.second;
                if (mi->IsEnabled() != item->Enabled) mi->Enable(item->Enabled);
                if (mi->IsCheckable() && mi->IsChecked() != item->Checked) mi->Check(item->Checked);
                wxString label = W(item->Caption);
                if (mi->GetItemLabelText() != wxMenuItem::GetLabelText(label))
                {
                        wxString shortcut = ShortCutText(item->ShortCut);
                        mi->SetItemLabel(shortcut.empty() ? label : label + "\t" + shortcut);
                }
        }
}

void ModelMenuBar::Sync()
{
        if (openMenus_ == 0)
        {
                for (size_t i = 0; i < top_.size(); i++)
                {
                        wxString signature = Signature(top_[i].item);
                        if (signature == top_[i].signature) continue;
                        top_[i].signature = signature;
                        wxMenu* old = bar_->Replace(i, BuildMenu(top_[i].item), W(top_[i].item->Caption));
                        delete old;
                }
        }
        SyncItems();
}

void ModelMenuBar::OnMenu(wxCommandEvent& event)
{
        auto it = ids_.find(event.GetId());
        if (it == ids_.end())
        {
                event.Skip();
                return;
        }
        it->second->Click();
        if (OnItemChosen) OnItemChosen();
}

ModelMenuBar::WindowState ModelMenuBar::State()
{
        WindowState s;
        s.zoom = Form1->N1001->Checked ? 1 : Form1->N2001->Checked ? 2 : Form1->N3001->Checked ? 3 :
                 Form1->N4001->Checked ? 4 : 0;
        s.fullScreen = Form1->FullScreen;
        s.statusBar = Form1->StatusBar1->Visible;
        s.closeRequested = Form1->CloseRequested;
        s.paused = emulation_stop != 0;
        return s;
}

void ModelMenuBar::ToggleFullScreen()
{
        Form1->ZoomFullScreen->Click();
}

void ModelMenuBar::ClearCloseRequest()
{
        Form1->CloseRequested = false;
}
