#include "ui/Overlay.h"

#include <windowsx.h>

#include <dwmapi.h>

#include <cstdio>
#include <thread>

namespace snag {

namespace {

constexpr wchar_t ClassName[] = L"snag";
constexpr wchar_t TestClassName[] = L"snag-test";

// A cross that inverts what is under it, so it shows on every colour.
HCURSOR makeCross() {
    BYTE keep[128], invert[128]{};
    for (int i = 0; i < 128; ++i) {
        keep[i] = 0xff;
        const int y = i / 4, byte = i % 4;
        invert[i] = y >= 14 && y <= 17 ? 0xff : byte == 1 ? 0x03 : byte == 2 ? 0xc0 : 0;
    }
    return CreateCursor(GetModuleHandleW(nullptr), 16, 16, 32, 32, keep, invert);
}

double millisecondsSinceStart() {
    FILETIME created, now, unused;
    GetProcessTimes(GetCurrentProcess(), &created, &unused, &unused, &unused);
    GetSystemTimePreciseAsFileTime(&now);
    const auto ticks = [](FILETIME time) {
        return ULARGE_INTEGER{.LowPart = time.dwLowDateTime, .HighPart = time.dwHighDateTime}.QuadPart;
    };
    return double(ticks(now) - ticks(created)) / 10000;
}

} // namespace

Point mousePoint(LPARAM lparam) { return {double(GET_X_LPARAM(lparam)), double(GET_Y_LPARAM(lparam))}; }

void printLine(const std::wstring& text) {
    std::string bytes(text.size() * 3, 0);
    bytes.resize(size_t(WideCharToMultiByte(
        CP_UTF8, 0, text.data(), int(text.size()), bytes.data(), int(bytes.size()), nullptr, nullptr)));
    std::puts(bytes.c_str());
}

bool closeOther() {
    const HWND other = FindWindowW(ClassName, nullptr);
    // A hidden one is done and only saves its picture.
    return other && IsWindowVisible(other) && PostMessageW(other, WM_CLOSE, 0, 0);
}

// Puts the picture and the window's size up in one step, also before the window is shown: it never appears empty.
bool Overlay::present() {
    m_changed = false;
    draw();
    return putUp();
}

bool Overlay::putUp() {
    SIZE size{m_frame.pixels.width, m_frame.pixels.height};
    POINT from{};
    return UpdateLayeredWindow(m_window, nullptr, nullptr, &size, m_frame.dc, &from, 0, nullptr, ULW_OPAQUE);
}

void Overlay::close() {
    closing();
    DestroyWindow(m_window);
}

void Overlay::fail(const wchar_t* message) {
    m_result = 1;
    if (!m_options.test)
        MessageBoxW(nullptr, message, L"snag", MB_ICONERROR);
}

LRESULT CALLBACK Overlay::windowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE)
        SetWindowLongPtrW(window, GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams));
    auto* const self = reinterpret_cast<Overlay*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return self ? self->onMessage(window, message, wparam, lparam) : DefWindowProcW(window, message, wparam, lparam);
}

LRESULT Overlay::onMessage(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    // A test only gets posted messages: the owner goes on using the mouse. The system also tells where it rests.
    INPUT_MESSAGE_SOURCE source{};
    if (m_options.test && GetCurrentInputMessageSource(&source) &&
        (source.originId == IMO_HARDWARE ||
            (source.originId == IMO_SYSTEM && message >= WM_MOUSEFIRST && message <= WM_MOUSELAST)))
        return 0;
    if (handle(message, wparam, lparam))
        return 0;
    switch (message) {
    case WM_RBUTTONDOWN: m_closing = !stepBack(); return 0;
    case WM_RBUTTONUP:
        // Not already when it goes down: the window below would get the release and open its menu.
        if (m_closing)
            close();
        return 0;
    case WM_KEYDOWN:
        if (wparam == VK_ESCAPE)
            close();
        return 0;
    case WM_SETCURSOR: SetCursor(cursor()); return TRUE;
    case WM_DPICHANGED: return 0; // Always as large as the monitors, in their own pixels.
    case WM_CLOSE: close(); return 0;
    case WM_DESTROY: PostQuitMessage(m_result); return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

bool Overlay::createWindow() {
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = windowProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = m_options.test ? TestClassName : ClassName;
    RegisterClassW(&windowClass);
    m_cross = makeCross();
    m_window =
        CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | (m_options.test ? WS_EX_NOACTIVATE : 0),
            windowClass.lpszClassName, L"snag", WS_POPUP, m_bounds.left, m_bounds.top, m_bounds.right - m_bounds.left,
            m_bounds.bottom - m_bounds.top, nullptr, nullptr, windowClass.hInstance, this);
    if (!m_window)
        return false;
    m_scale = GetDpiForWindow(m_window) / 96.0;
    // The first time takes milliseconds longer. Nobody sees it: the window is still hidden.
    return putUp();
}

bool Overlay::open() {
    m_bounds = m_area == Area::AllMonitors && !m_options.test ? allMonitors() : monitorAt(m_options.pointer);
    const int width = m_bounds.right - m_bounds.left, height = m_bounds.bottom - m_bounds.top;
    // Here and not in the thread: a DC goes away with the thread that made it.
    if (!m_picture.create(width, height) || !m_frame.create(width, height))
        return false;
    // The copy mostly waits for the graphics card, long enough to get the window ready.
    bool copied = false;
    std::thread copying([&] {
        copied = capture(m_picture, m_bounds);
        if (m_options.test)
            m_captured = millisecondsSinceStart();
    });
    opening();
    const bool ready = createWindow();
    copying.join();
    if (!ready || !copied)
        return false;
    captured();
    if (!present())
        return false;
    ShowWindow(m_window, m_options.test ? SW_SHOWNOACTIVATE : SW_SHOW);
    if (!m_options.test)
        SetForegroundWindow(m_window); // Windows may refuse: whoever starts us can do it then.
    return true;
}

int Overlay::run() {
    if (m_options.test)
        m_begun = millisecondsSinceStart();
    if (!open()) {
        fail(L"Could not capture the screen.");
        return 1;
    }
    if (m_options.test) {
        const double shown = millisecondsSinceStart();
        DwmFlush(); // Until the desktop has been put together with the window.
        std::printf("%.1f %.1f %.1f %.1f\n", m_begun, m_captured, shown, millisecondsSinceStart());
        std::fflush(stdout);
    }
    MSG message;
    while (true) {
        // Everything that waits first, then one picture for all of it.
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                return int(message.wParam);
            TranslateMessage(&message); // For typed text.
            DispatchMessageW(&message);
        }
        if (m_changed) {
            present();
            DwmFlush(); // Not faster than the monitor shows them.
        } else {
            WaitMessage();
        }
    }
}

} // namespace snag
