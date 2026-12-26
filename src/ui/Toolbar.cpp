#include "ui/Toolbar.h"

#include "ui/Symbols.h"

#include <algorithm>
#include <cmath>

namespace snag {

namespace {

constexpr double ButtonWidth = 46, ButtonHeight = 38, Padding = 5, Gap = 10, TopMargin = 14; // At 100% scaling.
constexpr double SymbolSize = 17, NumberSize = 9.5;
constexpr double GlideTime = 180; // Milliseconds.
constexpr uint32_t IconColor = 0xffffff, NumberColor = 0xb4b4ba, OffColor = 0x77777d;

} // namespace

void Toolbar::place(const Box& monitor, double scale) {
    m_scale = scale;
    const int height = int(std::lround((ButtonHeight + 2 * Padding) * scale));
    const int width = int(std::lround((Tools * ButtonWidth + 2 * Padding) * scale)), gap = int(Gap * scale);
    const int left = (monitor.left + monitor.right - width - 2 * (gap + height)) / 2;
    const int top = monitor.top + int(TopMargin * scale);
    m_tools = {left, top, left + width, top + height};
    m_color = {m_tools.right + gap, top, m_tools.right + gap + height, top + height};
    m_undo = {m_color.right + gap, top, m_color.right + gap + height, top + height};
}

Box Toolbar::buttonBox(int index) const {
    const int padding = int(std::lround(Padding * m_scale));
    if (index >= Tools) {
        const Box& around = index == Color ? m_color : m_undo;
        return {around.left + padding, around.top + padding, around.right - padding, around.bottom - padding};
    }
    const auto edge = [&](int i) { return m_tools.left + padding + int(std::lround(i * ButtonWidth * m_scale)); };
    return {edge(index), m_tools.top + padding, edge(index + 1), m_tools.bottom - padding};
}

std::optional<int> Toolbar::buttonAt(Point window) const {
    for (int i = 0; i <= Undo; ++i)
        if (buttonBox(i).contains(window))
            return i;
    return std::nullopt;
}

std::optional<int> Toolbar::buttonFor(WPARAM key) {
    const int index = int(key) - (key >= VK_NUMPAD1 ? VK_NUMPAD1 : '1');
    return index >= 0 && index <= Undo ? std::optional(index) : std::nullopt;
}

bool Toolbar::draw(const Pixels& target, Painter& painter, Text& text, const State& state, Point pointer) {
    const Tool active = state.active;
    const ULONGLONG now = GetTickCount64();
    if (!m_active) {
        m_mark = m_markFrom = int(active);
    } else if (*m_active != active) {
        m_markFrom = m_mark;
        m_glideStart = now;
    }
    m_active = active;
    const double left = 1 - std::min(double(now - m_glideStart) / GlideTime, 1.0);
    m_mark = std::lerp(double(int(active)), m_markFrom, left * left * left);

    m_toolsGlass.paint(target, painter, m_tools, m_tools.height() / 2.0, m_scale);
    m_colorGlass.paint(target, painter, m_color, m_color.height() / 2.0, m_scale);
    m_undoGlass.paint(target, painter, m_undo, m_undo.height() / 2.0, m_scale);

    const Box color = buttonBox(Color);
    painter.rounded(color, color.height() / 2.0);
    painter.paint(state.color);
    painter.rim(color, color.height() / 2.0, std::max(1.0, m_scale));
    painter.paint(0xffffff, 0.22);

    const auto hovered = buttonAt(pointer);
    if (hovered && *hovered != int(active) && (*hovered != Undo || state.canUndo)) {
        const Box box = buttonBox(*hovered);
        painter.rounded(box, box.height() / 2.0);
        painter.paint(0xffffff, 0.12);
    }
    Box mark = buttonBox(0);
    const int moved = int(std::lround(m_mark * ButtonWidth * m_scale));
    mark = {mark.left + moved, mark.top, mark.right + moved, mark.bottom};
    painter.rounded(mark, mark.height() / 2.0);
    painter.paint(AccentColor);
    painter.rim(mark, mark.height() / 2.0, std::max(1.0, m_scale));
    painter.paint(0xffffff, 0.22);

    for (int i = 0; i <= Undo; ++i) {
        if (i == Color)
            continue; // Its disc says enough.
        const Box box = buttonBox(i);
        const bool on = i == int(active), off = i == Undo && !state.canUndo;
        // The number is a hint beside the symbol; Undo's circle has less room for it.
        const Point middle{
            (box.left + box.right) / 2.0 - (i == Undo ? 1.5 : 3) * m_scale, (box.top + box.bottom) / 2.0 - m_scale};
        addSymbol(painter, i == Undo ? Symbol::Undo : Symbol(i), middle, SymbolSize * m_scale);
        painter.paint(off ? OffColor : IconColor);
        const wchar_t number = wchar_t(L'1' + i);
        const int size = int(std::lround(NumberSize * m_scale));
        text.draw(target, {&number, 1}, {box.right - (i == Undo ? 11 : 12) * m_scale, box.bottom - 10 * m_scale}, size,
            on    ? 0xffffff
            : off ? OffColor
                  : NumberColor);
    }
    return left > 0;
}

} // namespace snag
