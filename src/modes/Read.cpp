#include "modes/Read.h"

#include "platform/Output.h"
#include "platform/TextReader.h"

#include <cstring>

namespace snag {

void Read::draw() {
    const Pixels& pixels = frame().pixels;
    std::memcpy(pixels.data, picture().pixels.data, size_t(pixels.width) * size_t(pixels.height) * sizeof(uint32_t));
    m_selection.drawArea(pixels, scale());
    m_selection.drawNumbers(pixels, painter(), text(), {}, scale());
    m_selection.drawMagnifier(pixels, painter(), text(), picture().pixels, scale());
}

bool Read::stepBack() {
    const bool pressed = m_selection.pressed();
    ReleaseCapture();
    return pressed;
}

void Read::finish(const Box& box) {
    hide();
    std::vector<uint32_t> cut = cutOut(picture().pixels, box);
    const auto text = readText({cut.data(), box.width(), box.height()});
    if (!text)
        fail(L"Windows could not read the text. Is a language with text recognition installed?");
    else if (options().test)
        printLine(*text);
    else if (text->empty())
        fail(L"There is no text in it.");
    else if (!copyText(window(), *text))
        fail(L"Could not copy the text.");
    close();
}

bool Read::handle(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_MOUSEMOVE:
        m_selection.move(mousePoint(lparam));
        redraw();
        return true;
    case WM_MOUSEWHEEL:
        m_selection.zoomBy(double(GET_WHEEL_DELTA_WPARAM(wparam)) / WHEEL_DELTA);
        redraw();
        return true;
    case WM_LBUTTONDOWN:
        m_selection.move(mousePoint(lparam));
        m_selection.press();
        SetCapture(window());
        redraw();
        return true;
    case WM_LBUTTONUP: {
        m_selection.move(mousePoint(lparam));
        const bool done = m_selection.pressed();
        const Box box = m_selection.selected().box;
        ReleaseCapture();
        if (done)
            finish(box);
        return true;
    }
    case WM_CAPTURECHANGED:
        m_selection.release();
        redraw();
        return true;
    }
    return false;
}

} // namespace snag
