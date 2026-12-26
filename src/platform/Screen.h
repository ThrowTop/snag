// What is on the screen: its pixels, monitors and windows.
#pragma once

#include "draw/Painter.h"

#include <windows.h>

#include <string>
#include <vector>

namespace snag {

// A picture that GDI and we can both draw into. Never freed: Windows does that when the process ends.
struct Canvas {
    HDC dc = nullptr;
    Pixels pixels;

    bool create(int width, int height);
};

RECT allMonitors();
RECT monitorAt(POINT screen);
// Both in a window with these bounds.
Box monitorAround(const RECT& bounds, Point point);

// Into a canvas of that size.
bool capture(const Canvas& canvas, const RECT& bounds);
void capturePointer(const Canvas& canvas, const RECT& bounds);

struct VisibleWindow {
    HWND window = nullptr;
    RECT visualRect{}; // Without the invisible border that resizes it.
    bool desktop = false;
};

// Front to back.
std::vector<VisibleWindow> visibleWindows();
// "brave" for brave.exe; empty when it cannot be found out.
std::wstring programName(HWND window);

} // namespace snag
