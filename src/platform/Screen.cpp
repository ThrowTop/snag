#include "platform/Screen.h"

#include <dwmapi.h>

#include <string_view>

namespace snag {

bool Canvas::create(int width, int height) {
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    dc = CreateCompatibleDC(nullptr);
    pixels = {nullptr, width, height};
    const HBITMAP bitmap =
        CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, reinterpret_cast<void**>(&pixels.data), nullptr, 0);
    return dc && bitmap && SelectObject(dc, bitmap);
}

RECT allMonitors() {
    const int left = GetSystemMetrics(SM_XVIRTUALSCREEN), top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    return {left, top, left + GetSystemMetrics(SM_CXVIRTUALSCREEN), top + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
}

RECT monitorAt(POINT screen) {
    MONITORINFO info{};
    info.cbSize = sizeof info;
    GetMonitorInfoW(MonitorFromPoint(screen, MONITOR_DEFAULTTONEAREST), &info);
    return info.rcMonitor;
}

Box monitorAround(const RECT& bounds, Point point) {
    const RECT monitor = monitorAt({bounds.left + int(point.x), bounds.top + int(point.y)});
    return Box{
        monitor.left - bounds.left, monitor.top - bounds.top, monitor.right - bounds.left, monitor.bottom - bounds.top}
        .clipped({0, 0, bounds.right - bounds.left, bounds.bottom - bounds.top});
}

bool capture(const Canvas& canvas, const RECT& bounds) {
    const HDC screen = GetDC(nullptr);
    const bool done = BitBlt(canvas.dc, 0, 0, bounds.right - bounds.left, bounds.bottom - bounds.top, screen,
        bounds.left, bounds.top, SRCCOPY | CAPTUREBLT);
    GdiFlush();
    ReleaseDC(nullptr, screen);
    return done;
}

void capturePointer(const Canvas& canvas, const RECT& bounds) {
    CURSORINFO pointer{};
    pointer.cbSize = sizeof pointer;
    ICONINFO icon{};
    if (!GetCursorInfo(&pointer) || pointer.flags != CURSOR_SHOWING || !GetIconInfo(pointer.hCursor, &icon))
        return;
    DrawIconEx(canvas.dc, pointer.ptScreenPos.x - bounds.left - int(icon.xHotspot),
        pointer.ptScreenPos.y - bounds.top - int(icon.yHotspot), pointer.hCursor, 0, 0, 0, nullptr, DI_NORMAL);
    GdiFlush();
    DeleteObject(icon.hbmMask);
    if (icon.hbmColor)
        DeleteObject(icon.hbmColor);
}

std::vector<VisibleWindow> visibleWindows() {
    std::vector<VisibleWindow> windows;
    EnumWindows(
        [](HWND window, LPARAM list) -> BOOL {
            // Clicks go through a transparent one, so it is an overlay over what is meant.
            if (!IsWindowVisible(window) || IsIconic(window) ||
                (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0)
                return TRUE;
            DWORD cloaked = 0;
            DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
            if (cloaked)
                return TRUE;
            VisibleWindow found{.window = window};
            if (FAILED(DwmGetWindowAttribute(
                    window, DWMWA_EXTENDED_FRAME_BOUNDS, &found.visualRect, sizeof found.visualRect)))
                GetWindowRect(window, &found.visualRect);
            wchar_t name[16]{};
            GetClassNameW(window, name, int(std::size(name)));
            found.desktop = std::wstring_view(name) == L"Progman" || std::wstring_view(name) == L"WorkerW";
            reinterpret_cast<std::vector<VisibleWindow>*>(list)->push_back(found);
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&windows));
    return windows;
}

std::wstring programName(HWND window) {
    DWORD id = 0;
    GetWindowThreadProcessId(window, &id);
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    if (!process)
        return {};
    wchar_t path[1024];
    DWORD length = DWORD(std::size(path));
    if (!QueryFullProcessImageNameW(process, 0, path, &length))
        length = 0;
    CloseHandle(process);
    std::wstring_view name(path, length);
    name.remove_prefix(name.rfind(L'\\') + 1); // npos + 1 is 0.
    return std::wstring(name.substr(0, name.rfind(L'.')));
}

} // namespace snag
