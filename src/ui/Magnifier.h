// Helps to hit one pixel: lines through the pointer, and the pixels around it enlarged with a label.
#pragma once

#include "draw/Painter.h"
#include "ui/Text.h"

#include <string>

namespace snag {

void drawCrosshair(const Pixels& frame, const Box& monitor, Point pointer);

class Magnifier {
public:
    struct Label {
        std::wstring first, second;
        uint32_t color = 0; // Shown before the second line.
    };

    // Everything it covers, on the side of the pointer where the monitor has room.
    static Box place(const Box& monitor, Point pointer, double scale);
    void zoomBy(double notches); // Of the wheel; the circle keeps its size.
    void draw(const Pixels& frame, Painter& painter, Text& text, const Pixels& picture, const Box& monitor,
        Point pointer, const Label& label, double scale) const;

private:
    double m_step = 3;
};

} // namespace snag
