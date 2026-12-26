// The popover below the toolbar's colour: a square for saturation and brightness, a bar for the hue, and some colours
// ready to take. Its design and measures are AppleUIKit's (docs/specs/color-picker-popover-spec.md there).
#pragma once

#include "draw/Color.h"
#include "draw/Painter.h"
#include "ui/Glass.h"

namespace snag {

class ColorPicker {
public:
    void place(const Box& button, const Box& monitor, double scale);
    bool isOpen() const { return m_open; }
    void toggle() { m_open = !m_open; }
    void close() { m_open = false; }
    bool contains(Point window) const { return m_open && m_box.contains(window); }

    // False where there is no colour. Until the next press, drag() stays with what this one hit.
    bool press(Point window, uint32_t color);
    uint32_t drag(Point window);
    void draw(const Pixels& target, Painter& painter, uint32_t color);

private:
    enum class Part { Square, Hue, Swatch };
    Box swatchBox(int index) const;
    void follow(uint32_t color); // It may have changed elsewhere: another shape is selected, or undo.
    void knob(Painter& painter, Point center, uint32_t color) const;

    bool m_open = false;
    double m_scale = 1;
    Box m_box, m_square, m_hue, m_swatches;
    StillGlass m_glass;
    Part m_part = Part::Square;
    Hsb m_color;
};

} // namespace snag
