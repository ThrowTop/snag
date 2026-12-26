// What an overlay shows: which part of the captured picture, and what is drawn on it. No Windows in here.
#pragma once

#include "draw/Painter.h"

#include <vector>

namespace snag {

enum class Tool { Select, Pen, Rectangle, Arrow, Pixelate, Redact };

// These make what is below them unreadable; the others draw lines.
constexpr bool hides(Tool tool) { return tool == Tool::Pixelate || tool == Tool::Redact; }

constexpr uint32_t FirstColor = 0xff0000; // Of what is drawn, until another is picked.

// Points are in pixels of the picture, so shapes stay where they were drawn when the view moves.
struct Shape {
    Tool tool = Tool::Pen;
    std::vector<Point> points; // All of the pen's; two for the others.
    uint32_t color = FirstColor;

    bool operator==(const Shape&) const = default;
};

// The picture is as large as the window; at zoom 1 it fills it exactly.
struct View {
    int width = 0, height = 0;
    double zoom = 1;
    Point center; // In the picture.

    Point toPicture(Point window) const;
    Point toWindow(Point picture) const;
    void lookAt(Point picture);                // As near as the edges allow, as pan() and zoomBy().
    void pan(double dx, double dy);            // In pixels of the window.
    void zoomBy(double notches, Point anchor); // What is under the anchor stays there.
};

class Renderer {
public:
    // Both pictures have the view's size.
    void draw(const View& view, const Pixels& picture, const std::vector<Shape>& shapes, const Pixels& target);

private:
    void addLines(const View& view, const Shape& shape);
    void pixelate(const Pixels& picture, const Shape& shape, const Pixels& target);
    void redact(const Pixels& picture, const Shape& shape, const Pixels& target);

    std::vector<int> m_columns, m_rows; // The picture's column and row for each of the window.
    Painter m_painter;
};

} // namespace snag
