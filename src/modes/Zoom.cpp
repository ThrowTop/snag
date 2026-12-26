#include "modes/Zoom.h"

#include <windowsx.h>

namespace snag {

namespace {

constexpr double FirstNotches = 5; // Of the wheel: opens at 2x.

} // namespace

void Zoom::opening() {
    const Pixels& pixels = picture().pixels;
    const Point middle{pixels.width / 2.0, pixels.height / 2.0};
    m_view = {pixels.width, pixels.height, 1, middle};
    m_view.zoomBy(FirstNotches, middle);
    m_view.lookAt(toWindow(options().pointer));
}

void Zoom::draw() {
    m_drawing.drawPicture(frame().pixels, text(), m_view, picture().pixels);
    if (m_drawMode) {
        m_drawing.place(frame().pixels.box(), scale());
        if (m_drawing.draw(frame().pixels, painter(), text(), m_view, m_pointer, !m_panning))
            redraw();
    }
}

// The pointer stays hidden in the middle while the mouse moves the view: raw movement has no screen edges.
void Zoom::holdPointer(bool hold) {
    if (options().test)
        return;
    const int x = (bounds().left + bounds().right) / 2, y = (bounds().top + bounds().bottom) / 2;
    const RECT middle{x, y, x + 1, y + 1};
    ClipCursor(hold ? &middle : nullptr);
    if (hold)
        SetCursorPos(x, y);
}

void Zoom::setDrawMode(bool draw) {
    if (m_drawMode == draw)
        return;
    m_drawMode = draw;
    m_pointer = {m_view.width / 2.0, m_view.height / 2.0}; // Where it is held.
    holdPointer(!draw);
    SetCursor(cursor());
    redraw();
}

HCURSOR Zoom::cursor() const {
    if (!m_drawMode)
        return nullptr;
    const bool selecting = m_drawing.tool() == Tool::Select;
    return m_drawing.cursor(m_pointer, m_view, selecting ? LoadCursorW(nullptr, IDC_ARROW) : cross());
}

bool Zoom::stepBack() {
    if (!m_drawMode)
        return false;
    redraw();
    if (!m_drawing.dismiss(m_pointer, m_view))
        setDrawMode(false);
    ReleaseCapture();
    return true;
}

void Zoom::closing() {
    // Before the window goes: while it is destroyed it is no longer in front.
    if (!options().test && GetForegroundWindow() == window()) {
        ClipCursor(nullptr);
        SetCursorPos(options().pointer.x, options().pointer.y);
    }
}

void Zoom::onRawInput(HRAWINPUT handle) {
    RAWINPUT input;
    UINT size = sizeof input;
    if (m_drawMode || GetRawInputData(handle, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) == UINT(-1) ||
        input.header.dwType != RIM_TYPEMOUSE)
        return;
    const RAWMOUSE& mouse = input.data.mouse;
    if ((mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0 && (mouse.lLastX != 0 || mouse.lLastY != 0)) {
        m_view.pan(mouse.lLastX, mouse.lLastY);
        redraw();
    }
}

void Zoom::onKey(WPARAM key) {
    if (!m_drawing.key(key, controlHeld()))
        return;
    const auto button = Toolbar::buttonFor(key);
    if (button && *button != Toolbar::Undo)
        setDrawMode(true);
    redraw();
}

bool Zoom::handle(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE: {
        // Only while we are in front, so another window's mouse does not move the view.
        const RAWINPUTDEVICE mouse{1, 2, 0, nullptr};
        RegisterRawInputDevices(&mouse, 1, sizeof mouse);
        return true;
    }
    case WM_ACTIVATE:
        // Something else can take the front, a screenshot tool for example. The pointer is free until we have it back.
        if (!m_drawMode)
            holdPointer(LOWORD(wparam) != WA_INACTIVE);
        return true;
    case WM_INPUT: onRawInput(reinterpret_cast<HRAWINPUT>(lparam)); return false; // DefWindowProc cleans up.
    case WM_MOUSEWHEEL: {
        Point anchor{m_view.width / 2.0, m_view.height / 2.0};
        if (m_drawMode)
            anchor = toWindow({GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)});
        m_view.zoomBy(double(GET_WHEEL_DELTA_WPARAM(wparam)) / WHEEL_DELTA, anchor);
        redraw();
        return true;
    }
    case WM_LBUTTONDOWN:
        if (m_drawMode)
            m_pointer = mousePoint(lparam);
        else
            setDrawMode(true);
        m_panning = !m_drawing.press(m_pointer, m_view);
        if (m_panning || m_drawing.busy())
            SetCapture(window());
        redraw();
        return true;
    case WM_MOUSEMOVE: {
        if (!m_drawMode)
            return true;
        const Point before = m_pointer;
        m_pointer = mousePoint(lparam);
        m_drawing.move(m_pointer, m_view);
        if (m_panning)
            m_view.pan(before.x - m_pointer.x, before.y - m_pointer.y);
        else if (!m_drawing.busy())
            SetCursor(cursor());
        // Otherwise only the toolbar changes, below the pointer.
        if (m_panning || m_drawing.busy() || m_drawing.overToolbar(m_pointer) || m_drawing.overToolbar(before))
            redraw();
        return true;
    }
    case WM_LBUTTONUP: ReleaseCapture(); return true;
    case WM_CAPTURECHANGED:
        m_drawing.release();
        m_panning = false;
        redraw();
        return true;
    case WM_KEYDOWN:
        if (wparam == VK_ESCAPE && !m_drawing.typing())
            return false;
        onKey(wparam);
        return true;
    case WM_CHAR:
        if (m_drawing.type(wchar_t(wparam), text()))
            redraw();
        return true;
    }
    return false;
}

} // namespace snag
