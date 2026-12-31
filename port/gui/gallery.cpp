/* EightyOne+ - the form gallery: a picture of every form.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "gallery.h"
#include "capture.h"
#include "formview.h"

#include <wx/timer.h>
#include <wx/ffile.h>
#include <wx/filename.h>
#include <memory>
#include <stdio.h>
#include <vector>

// The headless VCL, after the wx headers (it brings Win32-style names).
#include "vcl_model.h"
#include "main_.h"

namespace {

// Time for the windows to appear and be drawn between steps.
const int StepMilliseconds = 250;

// Text made safe for the index page (& < > " escaped).
wxString Html(const wxString& s)
{
        wxString out;
        for (wxUniChar c : s)
        {
                if (c == '&') out += "&amp;";
                else if (c == '<') out += "&lt;";
                else if (c == '>') out += "&gt;";
                else if (c == '"') out += "&quot;";
                else out += c;
        }
        return out;
}

wxString Text(const AnsiString& s) { return wxString(s.c_str(), wxConvISO8859_1); }

struct Gallery
{
        wxWindow* main;
        wxString dir;
        std::function<FormView*(TForm*)> viewFor;
        std::function<void(int)> done;
        std::vector<std::function<void()>> steps;
        size_t next = 0;
        wxTimer timer;
        wxString body;                  // index.html's entries
        int pictures = 0, failures = 0;

        // Steps added by the running step (steps[next]) go right after it,
        // in the order added.
        void Then(std::function<void()> step) { steps.insert(steps.begin() + next + 1 + inserted++, step); }
        size_t inserted = 0;

        void Picture(wxWindow* window, const wxString& name, const wxString& title)
        {
                wxString file = name + ".png";
                if (CaptureWindow(window, dir + "/" + file))
                {
                        pictures++;
                        body += "<figure><img src=\"" + Html(file) + "\" alt=\"" + Html(title) + "\">"
                                "<figcaption>" + Html(title) + " <code>" + Html(file) + "</code></figcaption></figure>\n";
                        printf("form gallery: %s\n", (const char*)file.utf8_str());
                }
                else
                {
                        failures++;
                        body += "<p class=\"failed\">" + Html(title) + ": no picture</p>\n";
                        printf("form gallery: %s FAILED\n", (const char*)file.utf8_str());
                }
                fflush(stdout);
        }

        void AddForm(TForm* form)
        {
                steps.push_back([this, form]() {
                        wxString name = Text(form->Name), title = Text(form->Caption);
                        FormView* view = viewFor(form);
                        if (!view->HasControls())
                        {
                                body += "<p class=\"none\">" + Html(title) + " <code>" + Html(name) +
                                        "</code>: not in the GUI yet</p>\n";
                                return;
                        }
                        form->Show();                   // OnShow, then the main window shows the view
                        std::vector<TControl*> sheets = view->TabSheets();
                        if (sheets.empty())
                                Then([this, view, name, title]() { Picture(view, name, title); });
                        for (TControl* sheet : sheets)
                        {
                                Then([view, sheet]() { view->ShowTabSheet(sheet); });
                                Then([this, view, name, title, sheet]() {
                                        Picture(view, name + "-" + Text(sheet->Name), title + " > " + Text(sheet->Caption));
                                });
                        }
                        // Hidden, without its OnClose: what that does (apply
                        // settings, report to the form that opened it, e.g.
                        // the profiler's entry dialog) is no part of a picture.
                        Then([form, view]() {
                                form->Visible = false;
                                view->Hide();
                        });
                });
        }

        void Finish()
        {
                wxFFile index(dir + "/index.html", "w");
                if (index.IsOpened())
                        index.Write("<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\">"
                                    "<title>EightyOne+ forms</title><style>"
                                    "body{font-family:sans-serif;background:#eee;margin:1em}"
                                    "figure{display:inline-block;vertical-align:top;margin:0 1em 1.5em 0}"
                                    "img{display:block;border:1px solid #999;background:#fff}"
                                    "figcaption{font-size:90%;margin-top:.3em}"
                                    "code{color:#666}.failed{color:#b00}.none{color:#666}"
                                    "</style></head><body>\n<h1>EightyOne+ forms</h1>\n<p>" +
                                    wxString::Format("%d pictures, %d failed", pictures, failures) +
                                    "</p>\n" + body + "</body></html>\n");
                printf("form gallery: %d pictures, %d failed, in %s\n", pictures, failures,
                       (const char*)dir.utf8_str());
                fflush(stdout);
                done(failures + (index.IsOpened() ? 0 : 1));
        }

        void Step()
        {
                if (next >= steps.size())
                {
                        Finish();
                        return;
                }
                inserted = 0;
                std::function<void()> step = steps[next];
                step();
                next++;
                timer.StartOnce(StepMilliseconds);
        }
};

} // namespace

void StartFormGallery(wxWindow* mainWindow, const wxString& dir,
                      std::function<FormView*(TForm*)> viewFor,
                      std::function<void(int failures)> done)
{
        wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
        // Lives until the program ends (it quits when the gallery is done).
        Gallery* g = new Gallery;
        g->main = mainWindow;
        g->dir = dir;
        g->viewFor = viewFor;
        g->done = done;
        g->timer.Bind(wxEVT_TIMER, [g](wxTimerEvent&) { g->Step(); });

        g->steps.push_back([g]() { g->Picture(g->main, "Form1", "Main window"); });
        for (TForm* form : TForm::Instances())
                if (form != Form1) g->AddForm(form);
        // After the start-up splash screen has gone (the main window closes
        // it after 1.5 s), or it would close the gallery's.
        g->timer.StartOnce(2000);
}
