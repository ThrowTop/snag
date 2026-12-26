#include "ui/Selection.h"

#include "draw/View.h"
#include "ui/RegionInfo.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>

namespace snag {

namespace {

constexpr double DragDistance = 4;

// Inside the box: a maximized window has no room around it.
void drawOutline(const Pixels& frame, const Box& box, int width) {
    fill(frame, {box.left, box.top, box.right, std::min(box.top + width, box.bottom)}, AccentColor);
    fill(frame, {box.left, std::max(box.bottom - width, box.top), box.right, box.bottom}, AccentColor);
    fill(frame, {box.left, box.top, std::min(box.left + width, box.right), box.bottom}, AccentColor);
    fill(frame, {std::max(box.right - width, box.left), box.top, box.right, box.bottom}, AccentColor);
}

} // namespace

void Selection::open(const RECT& bounds, POINT pointer) {
    m_bounds = bounds;
    m_windows = visibleWindows();
    m_pointer = {double(pointer.x - bounds.left), double(pointer.y - bounds.top)};
}

Selection::Target Selection::windowAt(Point point) const {
    const POINT screen{m_bounds.left + int(point.x), m_bounds.top + int(point.y)};
    for (const VisibleWindow& window : m_windows) {
        const RECT& rect = window.visualRect;
        if (!PtInRect(&rect, screen))
            continue;
        if (window.desktop)
            return {monitorAround(m_bounds, point), window.window};
        return {Box{rect.left - m_bounds.left, rect.top - m_bounds.top, rect.right - m_bounds.left,
                    rect.bottom - m_bounds.top}
                    .clipped(all()),
            window.window};
    }
    return {monitorAround(m_bounds, point), nullptr};
}

Selection::Target Selection::selected() const {
    if (!m_dragged)
        return windowAt(m_pressed ? m_anchor : m_pointer);
    // Both corner pixels belong to it.
    const Box box{int(std::min(m_anchor.x, m_pointer.x)), int(std::min(m_anchor.y, m_pointer.y)),
        int(std::max(m_anchor.x, m_pointer.x)) + 1, int(std::max(m_anchor.y, m_pointer.y)) + 1};
    return {box, windowAt({(box.left + box.right) / 2.0, (box.top + box.bottom) / 2.0}).window};
}

void Selection::move(Point pointer) {
    m_pointer = {std::clamp(pointer.x, 0.0, all().right - 1.0), std::clamp(pointer.y, 0.0, all().bottom - 1.0)};
    if (m_pressed && std::max(std::abs(m_pointer.x - m_anchor.x), std::abs(m_pointer.y - m_anchor.y)) >= DragDistance)
        m_dragged = true;
}

void Selection::press() {
    m_pressed = true;
    m_anchor = m_pointer;
}

void Selection::drawArea(const Pixels& frame, double scale) const {
    const Box box = selected().box;
    dimOutside(frame, box);
    drawOutline(frame, box, std::max(1, int(2 * scale)));
}

void Selection::drawNumbers(
    const Pixels& frame, Painter& painter, Text& text, std::span<const Box> obstacles, double scale) const {
    const Box monitor = monitorAround(m_bounds, m_pointer);
    drawCrosshair(frame, monitor, m_pointer);
    std::vector<Box> all{Magnifier::place(monitor, m_pointer, scale)};
    all.insert(all.end(), obstacles.begin(), obstacles.end());
    drawRegionInfo(frame, painter, text, selected().box, {m_bounds.left, m_bounds.top}, monitor, all, scale);
}

void Selection::drawMagnifier(
    const Pixels& frame, Painter& painter, Text& text, const Pixels& picture, double scale) const {
    const int x = int(m_pointer.x), y = int(m_pointer.y);
    const uint32_t color = picture.at(x, y) & 0xffffff;
    m_magnifier.draw(frame, painter, text, picture, monitorAround(m_bounds, m_pointer), m_pointer,
        {std::format(L"{}, {}", m_bounds.left + x, m_bounds.top + y), std::format(L"#{:06x}", color), color}, scale);
}

std::vector<uint32_t> cutOut(const Pixels& picture, const Box& box) {
    std::vector<uint32_t> result(size_t(box.width()) * size_t(box.height()));
    for (int y = 0; y < box.height(); ++y)
        std::memcpy(&result[size_t(y) * size_t(box.width())], &picture.at(box.left, box.top + y),
            size_t(box.width()) * sizeof(uint32_t));
    return result;
}

} // namespace snag
