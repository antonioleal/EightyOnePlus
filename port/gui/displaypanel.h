/* EightyOne+ - the emulator display.
 * GPL v2 or later. */
#ifndef EO_GUI_DISPLAYPANEL_H
#define EO_GUI_DISPLAYPANEL_H

#include <wx/panel.h>
#include <wx/image.h>
#include <chrono>
#include <functional>
#include <stdint.h>

// Shows the emulated screen scaled to the panel (aspect kept, nearest
// neighbour) and forwards keyboard input as Windows VK codes.
class DisplayPanel : public wxPanel
{
public:
        explicit DisplayPanel(wxWindow* parent);

        // A new frame (0x00RRGGBB pixels); repaints the panel.
        void SetFrame(const uint32_t* pixels, int width, int height, int stride);
        wxSize GetFrameSize() const { return wxSize(width_, height_); } // the last frame's size

        // The last frame is not painted yet (for at most 100 ms after it
        // came, so a window that cannot paint never holds the emulator up).
        bool AwaitingPaint() const;

        // Keyboard input for the emulator (VK codes, see WxKeyToVK), and
        // focus lost (the main window releases all keys then).
        std::function<void(int vk)> OnKeyDown;
        std::function<void(int vk)> OnKeyUp;
        std::function<void()> OnFocusLost;

        // How the picture fills the panel: keeping its proportions with
        // black or white bars (letterbox), or stretched to the whole panel.
        void SetFit(bool stretch, bool whiteBars);

private:
        void OnPaint(wxPaintEvent& event);      // draws image_ scaled, with the bars
        void OnSize(wxSizeEvent& event);        // repaints at the new size
        void OnKey(wxKeyEvent& event);          // key down/up -> OnKeyDown/OnKeyUp
        void OnKillFocus(wxFocusEvent& event);  // -> OnFocusLost

        wxImage image_;                 // the last frame
        int width_, height_;            // its size
        bool stretch_ = false, whiteBars_ = false;      // see SetFit
        bool painted_ = true;                           // see AwaitingPaint
        std::chrono::steady_clock::time_point frameTime_;       // when the last frame came
};

#endif
