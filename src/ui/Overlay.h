// The window over the frozen screen, one per process. A mode derives from it and says what it shows and does.
#pragma once

#include "platform/Screen.h"
#include "ui/Text.h"

#include <windows.h>

#include <string>

namespace snag {

struct Options {
    std::wstring folder; // For saved pictures; without one they are only copied.
    // Opens on the pointer's monitor only and leaves the mouse, the front window and the clipboard alone.
    bool test = false;
    POINT pointer{};
};

class Overlay {
public:
    virtual ~Overlay() = default;
    int run();

protected:
    enum class Area { Monitor, AllMonitors };
    Overlay(const Options& options, Area area) : m_options(options), m_area(area) {}

    virtual void opening() {}  // There is no window yet, and of picture() only the size: it is being captured.
    virtual void captured() {} // The picture is there; nothing is shown yet.
    virtual void draw() = 0;   // All of frame().
    virtual bool handle(UINT message, WPARAM wparam, LPARAM lparam) = 0; // False when it does not care.
    virtual bool stepBack() { return false; }                            // For the right button; false closes.
    virtual HCURSOR cursor() const = 0;
    virtual void closing() {}

    void redraw() { m_changed = true; }
    void hide() { ShowWindow(m_window, SW_HIDE); }
    void close();
    void fail(const wchar_t* message); // Shows it, and the process ends with 1.

    HWND window() const { return m_window; }
    const Options& options() const { return m_options; }
    const RECT& bounds() const { return m_bounds; } // On the screen.
    Canvas& picture() { return m_picture; }         // The screen as it was; draw() leaves it alone.
    Canvas& frame() { return m_frame; }
    Painter& painter() { return m_painter; }
    Text& text() { return m_text; }
    bool controlHeld() const { return !m_options.test && GetKeyState(VK_CONTROL) < 0; }
    HCURSOR cross() const { return m_cross; }
    double scale() const { return m_scale; }
    Point toWindow(POINT screen) const { return {double(screen.x - m_bounds.left), double(screen.y - m_bounds.top)}; }

private:
    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT onMessage(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    bool open();
    bool createWindow();
    bool present();
    bool putUp(); // What is in frame().

    Options m_options;
    Area m_area;
    HWND m_window = nullptr;
    RECT m_bounds{};
    Canvas m_picture, m_frame;
    Painter m_painter;
    Text m_text;
    HCURSOR m_cross = nullptr;
    double m_scale = 1;
    bool m_closing = false; // The right button went down to close.
    bool m_changed = true;
    int m_result = 0;
    double m_begun = 0, m_captured = 0; // Milliseconds since the process started, for a test.
};

// Of the mouse messages, in the window.
Point mousePoint(LPARAM lparam);

// The result of a test, as UTF-8.
void printLine(const std::wstring& text);

// Ends an overlay that is already open.
bool closeOther();

} // namespace snag
