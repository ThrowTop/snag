#include "modes/Shot.h"

#include "platform/Output.h"

namespace snag {

void Shot::opening() {
    m_selection.open(bounds(), options().pointer);
    const Pixels& pixels = picture().pixels;
    m_view = {pixels.width, pixels.height, 1, {pixels.width / 2.0, pixels.height / 2.0}};
}

bool Shot::selecting() const {
    return m_selection.pressed() ||
           (m_drawing.tool() == Tool::Select && !m_drawing.takesPress(m_selection.pointer(), m_view));
}

void Shot::draw() {
    const Pixels& pixels = frame().pixels;
    const Point pointer = m_selection.pointer();
    m_drawing.place(monitorAround(bounds(), pointer), scale());
    m_drawing.drawPicture(pixels, text(), m_view, picture().pixels);
    // Also while a shape is held, or the screen would flicker when the pointer crosses one.
    if (m_drawing.tool() == Tool::Select)
        m_selection.drawArea(pixels, scale());
    const Box toolbar = m_drawing.toolbarBox();
    if (selecting())
        m_selection.drawNumbers(pixels, painter(), text(), {&toolbar, m_selection.pressed() ? 0u : 1u}, scale());
    if (m_drawing.draw(pixels, painter(), text(), m_view, pointer, !m_selection.pressed()))
        redraw();
    if (selecting())
        m_selection.drawMagnifier(pixels, painter(), text(), picture().pixels, scale());
}

HCURSOR Shot::cursor() const {
    return m_selection.pressed() ? cross() : m_drawing.cursor(m_selection.pointer(), m_view, cross());
}

bool Shot::stepBack() {
    redraw();
    if (m_selection.pressed()) {
        ReleaseCapture();
        return true;
    }
    if (m_drawing.dismiss(m_selection.pointer(), m_view)) {
        ReleaseCapture();
        return true;
    }
    if (m_drawing.tool() == Tool::Select)
        return false;
    m_drawing.setTool(Tool::Select);
    return true;
}

void Shot::finish(const Selection::Target& target) {
    hide(); // The picture takes longer to encode than a frame.
    m_drawing.drawPicture(frame().pixels, text(), m_view, picture().pixels);
    std::vector<uint32_t> cut = cutOut(frame().pixels, target.box);
    const Pixels result{cut.data(), target.box.width(), target.box.height()};

    // Before the PNG is made, so it can be pasted at once.
    const bool copied = options().test || copyPicture(window(), result);
    m_png = encodePng(result);
    if (!options().folder.empty() &&
        (m_png.empty() || savePicture(m_png, options().folder, programName(target.window)).empty()))
        fail(L"Could not save the screenshot.");
    if (!copied)
        fail(L"Could not copy the screenshot.");
    close();
}

bool Shot::handle(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_MOUSEMOVE:
        m_selection.move(mousePoint(lparam));
        redraw();
        m_drawing.move(m_selection.pointer(), m_view);
        if (!m_drawing.busy())
            SetCursor(cursor());
        return true;
    case WM_MOUSEWHEEL:
        m_selection.zoomBy(double(GET_WHEEL_DELTA_WPARAM(wparam)) / WHEEL_DELTA);
        redraw();
        return true;
    case WM_LBUTTONDOWN:
        m_selection.move(mousePoint(lparam));
        redraw();
        if (!m_drawing.press(m_selection.pointer(), m_view))
            m_selection.press();
        if (m_selection.pressed() || m_drawing.busy())
            SetCapture(window());
        return true;
    case WM_LBUTTONUP: {
        m_selection.move(mousePoint(lparam));
        const bool done = m_selection.pressed();
        const Selection::Target target = m_selection.selected();
        ReleaseCapture();
        if (done)
            finish(target);
        return true;
    }
    case WM_CAPTURECHANGED:
        m_drawing.release();
        m_selection.release();
        redraw();
        return true;
    case WM_RENDERFORMAT:
    case WM_RENDERALLFORMATS: givePng(window(), message, m_png); return true;
    case WM_XBUTTONDOWN: return true;
    case WM_XBUTTONUP: // Not already when it goes down: the window below would get the release and go back a page.
        m_selection.move(mousePoint(lparam));
        finish(GET_XBUTTON_WPARAM(wparam) == XBUTTON1 ? m_selection.everything() : m_selection.monitor());
        return true;
    case WM_KEYDOWN:
        if (wparam == VK_ESCAPE && !m_drawing.typing())
            return false;
        if (!m_selection.pressed() && m_drawing.key(wparam, controlHeld()))
            redraw();
        return true;
    case WM_CHAR:
        if (m_drawing.type(wchar_t(wparam), text()))
            redraw();
        return true;
    }
    return false;
}

} // namespace snag
