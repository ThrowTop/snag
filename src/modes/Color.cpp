#include "modes/Color.h"

#include "platform/Output.h"

#include <algorithm>
#include <cstring>
#include <format>

namespace snag {

namespace {

std::wstring hex(uint32_t color) { return std::format(L"{:06x}", color & 0xffffff); }
std::wstring decimal(uint32_t color) {
    return std::format(L"{}, {}, {}", color >> 16 & 255, color >> 8 & 255, color & 255);
}

} // namespace

void Color::draw() {
    const Pixels& pixels = frame().pixels;
    std::memcpy(pixels.data, picture().pixels.data, size_t(pixels.width) * size_t(pixels.height) * sizeof(uint32_t));
    const Box monitor = monitorAround(bounds(), m_pointer);
    drawCrosshair(pixels, monitor, m_pointer);
    m_magnifier.draw(pixels, painter(), text(), picture().pixels, monitor, m_pointer,
        {decimal(picked()), L"#" + hex(picked()), picked()}, scale());
}

void Color::movePointer(LPARAM lparam) {
    const Point point = mousePoint(lparam);
    const Pixels& pixels = frame().pixels;
    m_pointer = {std::clamp(point.x, 0.0, pixels.width - 1.0), std::clamp(point.y, 0.0, pixels.height - 1.0)};
    redraw();
}

bool Color::handle(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_MOUSEMOVE: movePointer(lparam); return true;
    case WM_MOUSEWHEEL:
        m_magnifier.zoomBy(double(GET_WHEEL_DELTA_WPARAM(wparam)) / WHEEL_DELTA);
        redraw();
        return true;
    case WM_LBUTTONUP: {
        movePointer(lparam);
        const std::wstring result = (wparam & MK_CONTROL) != 0 ? decimal(picked()) : hex(picked());
        hide();
        if (options().test)
            printLine(result);
        else if (!copyText(window(), result))
            fail(L"Could not copy the colour.");
        close();
        return true;
    }
    }
    return false;
}

} // namespace snag
