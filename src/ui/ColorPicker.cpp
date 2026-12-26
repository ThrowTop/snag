#include "ui/ColorPicker.h"

#include "draw/View.h"

#include <algorithm>
#include <cmath>

namespace snag {

namespace {

constexpr double Width = 280, Margin = 14, Spacing = 10; // At 100% scaling.
constexpr double SquareHeight = 160, HueHeight = 22, SwatchSide = 22, SwatchSpacing = 6.75;
constexpr double Radius = 20, SquareRadius = 12, KnobRadius = 9;
constexpr uint32_t Swatches[] = {
    FirstColor, 0xff9230, 0xffd600, 0x30d158, 0x0091ff, 0xdb34f2, 0xff375f, 0xffffff, 0x000000};

double along(double value, double from, double to) { return std::clamp((value - from) / (to - from), 0.0, 1.0); }

} // namespace

void ColorPicker::place(const Box& button, const Box& monitor, double scale) {
    m_scale = scale;
    const auto px = [&](double value) { return int(std::lround(value * scale)); };
    const int left = std::clamp((button.left + button.right - px(Width)) / 2, monitor.left, monitor.right - px(Width));
    const int inner = left + px(Margin), innerRight = left + px(Width) - px(Margin);
    const int top = button.bottom + px(Spacing);
    m_square = {inner, top + px(Margin), innerRight, top + px(Margin) + px(SquareHeight)};
    m_hue = {inner, m_square.bottom + px(Spacing), innerRight, m_square.bottom + px(Spacing) + px(HueHeight)};
    m_swatches = {inner, m_hue.bottom + px(Spacing), innerRight, m_hue.bottom + px(Spacing) + px(SwatchSide)};
    m_box = {left, top, left + px(Width), m_swatches.bottom + px(Margin)};
}

Box ColorPicker::swatchBox(int index) const {
    const int left = m_swatches.left + int(std::lround(index * (SwatchSide + SwatchSpacing) * m_scale));
    return {left, m_swatches.top, left + m_swatches.height(), m_swatches.bottom};
}

void ColorPicker::follow(uint32_t color) {
    if (rgbOf(m_color) != color)
        m_color = hsbOf(color, m_color);
}

bool ColorPicker::press(Point window, uint32_t color) {
    follow(color);
    if (m_square.contains(window)) {
        m_part = Part::Square;
        return true;
    }
    if (m_hue.contains(window)) {
        m_part = Part::Hue;
        return true;
    }
    for (int i = 0; i < int(std::size(Swatches)); ++i) {
        if (swatchBox(i).contains(window)) {
            m_part = Part::Swatch;
            m_color = hsbOf(Swatches[i], m_color);
            return true;
        }
    }
    return false;
}

uint32_t ColorPicker::drag(Point window) {
    if (m_part == Part::Square) {
        m_color.saturation = along(window.x, m_square.left, m_square.right - 1);
        m_color.brightness = 1 - along(window.y, m_square.top, m_square.bottom - 1);
    } else if (m_part == Part::Hue) {
        const double inset = m_hue.height() / 2.0;
        m_color.hue = along(window.x, m_hue.left + inset, m_hue.right - inset);
    }
    return rgbOf(m_color);
}

void ColorPicker::knob(Painter& painter, Point center, uint32_t color) const {
    const auto disc = [&](double radius, uint32_t fill, double opacity) {
        painter.segment(center, center, radius * m_scale);
        painter.paint(fill, opacity);
    };
    disc(KnobRadius + 0.5, 0, 0.25);
    disc(KnobRadius, 0xffffff, 1);
    disc(KnobRadius - 2.5, 0, 0.25);
    disc(KnobRadius - 3, color, 1);
}

void ColorPicker::draw(const Pixels& target, Painter& painter, uint32_t color) {
    if (!m_open)
        return;
    follow(color);
    m_glass.paint(target, painter, m_box, Radius * m_scale, m_scale);

    const double line = std::max(1.0, m_scale);
    const uint32_t pure = rgbOf({m_color.hue, 1, 1});
    painter.rounded(m_square, SquareRadius * m_scale);
    painter.paintEach([&](int x, int y) {
        // White to the hue, and darker downwards; the same as rgbOf, without its cost for each pixel.
        const double saturation = along(x, m_square.left, m_square.right - 1);
        const double brightness = 1 - along(y, m_square.top, m_square.bottom - 1);
        uint32_t mixed = 0;
        for (int shift = 0; shift < 24; shift += 8)
            mixed |= uint32_t(brightness * (255 - saturation * (255 - (pure >> shift & 255))) + 0.5) << shift;
        return Painter::Paint{mixed, 256};
    });
    painter.rim(m_square, SquareRadius * m_scale, line);
    painter.paint(0xffffff, 0.22);

    const double inset = m_hue.height() / 2.0;
    painter.rounded(m_hue, inset);
    painter.paintEach([&](int x, int) {
        return Painter::Paint{rgbOf({along(x + 0.5, m_hue.left + inset, m_hue.right - inset), 1, 1}), 256};
    });
    painter.rim(m_hue, inset, line);
    painter.paint(0, 0.1);

    for (int i = 0; i < int(std::size(Swatches)); ++i) {
        const Box box = swatchBox(i);
        const Point center{(box.left + box.right) / 2.0, (box.top + box.bottom) / 2.0};
        const double radius = box.width() / 2.0;
        const bool selected = Swatches[i] == color;
        const double disc = selected ? radius - 4 * m_scale : radius;
        painter.segment(center, center, disc);
        painter.paint(Swatches[i]);
        painter.ring(center, disc - line / 2, line / 2);
        painter.paint(0xffffff, 0.18);
        if (selected) {
            painter.ring(center, radius - m_scale, m_scale);
            painter.paint(0xffffff);
        }
    }

    // Inside the square, also at its corners.
    const double keep = KnobRadius * m_scale * 0.6;
    knob(painter,
        {std::clamp(m_square.left + m_color.saturation * m_square.width(), m_square.left + keep, m_square.right - keep),
            std::clamp(
                m_square.bottom - m_color.brightness * m_square.height(), m_square.top + keep, m_square.bottom - keep)},
        color);
    knob(painter, {m_hue.left + inset + m_color.hue * (m_hue.width() - 2 * inset), m_hue.top + inset}, pure);
}

} // namespace snag
