#include "draw/View.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace snag {

namespace {

constexpr double MaxZoom = 32;
constexpr double Notch = 1.15;   // Zoom per notch of the wheel.
constexpr double LineRadius = 2; // In pixels of the window, as the arrow's head.
constexpr double HeadLength = 18;
constexpr int Block = 12; // Of pixelate, in pixels of the picture.

void addArrow(Painter& painter, Point from, Point tip) {
    const double length = std::hypot(tip.x - from.x, tip.y - from.y);
    if (length < 1)
        return;
    const double x = (tip.x - from.x) / length, y = (tip.y - from.y) / length;
    const double head = std::min(HeadLength, length), half = head * 0.45;
    const Point base{tip.x - x * head, tip.y - y * head};
    painter.triangle(tip, {base.x - y * half, base.y + x * half}, {base.x + y * half, base.y - x * half});
    if (length > HeadLength)
        painter.segment(from, {base.x + x, base.y + y}, LineRadius);
}

// Every pixel it touches, of the picture.
Box hiddenBox(const Pixels& picture, const Shape& shape) {
    const Point a = shape.points.front(), b = shape.points.back();
    return Box{int(std::floor(std::min(a.x, b.x))), int(std::floor(std::min(a.y, b.y))),
        int(std::ceil(std::max(a.x, b.x))), int(std::ceil(std::max(a.y, b.y)))}
        .clipped(picture.box());
}

// Where the picture's columns or rows are in the window.
std::pair<int, int> range(const std::vector<int>& map, int from, int to) {
    return {
        int(std::ranges::lower_bound(map, from) - map.begin()), int(std::ranges::lower_bound(map, to) - map.begin())};
}

} // namespace

int lineCount(const std::wstring& text) { return 1 + int(std::ranges::count(text, L'\n')); }

double textSize(const Shape& shape) {
    return (shape.points.back().y - shape.points.front().y) / (lineCount(shape.text) * TextLine);
}

Point View::toPicture(Point window) const {
    return {center.x + (window.x - width / 2.0) / zoom, center.y + (window.y - height / 2.0) / zoom};
}

Point View::toWindow(Point picture) const {
    return {(picture.x - center.x) * zoom + width / 2.0, (picture.y - center.y) * zoom + height / 2.0};
}

void View::lookAt(Point picture) {
    const double halfWidth = width / 2.0 / zoom, halfHeight = height / 2.0 / zoom;
    center = {
        std::clamp(picture.x, halfWidth, width - halfWidth), std::clamp(picture.y, halfHeight, height - halfHeight)};
}

void View::pan(double dx, double dy) { lookAt({center.x + dx / zoom, center.y + dy / zoom}); }

void View::zoomBy(double notches, Point anchor) {
    const Point before = toPicture(anchor);
    zoom = std::clamp(zoom * std::pow(Notch, notches), 1.0, MaxZoom);
    const Point after = toPicture(anchor);
    lookAt({center.x + before.x - after.x, center.y + before.y - after.y});
}

void Renderer::draw(const View& view, const Pixels& picture, const std::vector<Shape>& shapes, const Pixels& target) {
    // Nearest pixel: magnified pixels stay sharp squares.
    m_columns.resize(size_t(view.width));
    m_rows.resize(size_t(view.height));
    for (int x = 0; x < view.width; ++x)
        m_columns[size_t(x)] = std::clamp(int(view.toPicture({x + 0.5, 0}).x), 0, view.width - 1);
    for (int y = 0; y < view.height; ++y)
        m_rows[size_t(y)] = std::clamp(int(view.toPicture({0, y + 0.5}).y), 0, view.height - 1);

    const size_t rowBytes = size_t(view.width) * sizeof(uint32_t);
    for (int y = 0; y < view.height; ++y) {
        const int row = m_rows[size_t(y)];
        uint32_t* const out = &target.at(0, y);
        const uint32_t* const in = &picture.at(0, row);
        if (view.zoom == 1) {
            std::memcpy(out, in, rowBytes);
        } else if (y > 0 && row == m_rows[size_t(y - 1)]) {
            std::memcpy(out, out - view.width, rowBytes);
        } else {
            for (int x = 0; x < view.width; ++x)
                out[x] = in[m_columns[size_t(x)]];
        }
    }
    if (shapes.empty())
        return;

    // Lines are above what is hidden, whichever came first. Pixelate reads the picture, so black has to cover it: below,
    // it would show again where the two overlap.
    for (const Tool tool : {Tool::Pixelate, Tool::Redact})
        for (const Shape& shape : shapes)
            if (shape.tool == tool && shape.points.size() >= 2)
                tool == Tool::Pixelate ? pixelate(picture, shape, target) : redact(picture, shape, target);
    m_painter.begin(target);
    uint32_t color = 0;
    for (const Shape& shape : shapes) {
        if (hides(shape.tool) || shape.tool == Tool::Text || shape.points.size() < 2)
            continue;
        if (shape.color != color)
            m_painter.paint(color);
        color = shape.color;
        addLines(view, shape);
    }
    m_painter.paint(color);
}

void Renderer::addLines(const View& view, const Shape& shape) {
    const Point a = view.toWindow(shape.points.front()), b = view.toWindow(shape.points.back());
    if (shape.tool == Tool::Pen) {
        for (size_t i = 1; i < shape.points.size(); ++i)
            m_painter.segment(view.toWindow(shape.points[i - 1]), view.toWindow(shape.points[i]), LineRadius);
    } else if (shape.tool == Tool::Rectangle) {
        m_painter.segment(a, {b.x, a.y}, LineRadius);
        m_painter.segment({b.x, a.y}, b, LineRadius);
        m_painter.segment(b, {a.x, b.y}, LineRadius);
        m_painter.segment({a.x, b.y}, a, LineRadius);
    } else if (shape.tool == Tool::Arrow) {
        addArrow(m_painter, a, b);
    }
}

void Renderer::redact(const Pixels& picture, const Shape& shape, const Pixels& target) {
    const Box hidden = hiddenBox(picture, shape);
    const auto [left, right] = range(m_columns, hidden.left, hidden.right);
    const auto [top, bottom] = range(m_rows, hidden.top, hidden.bottom);
    fill(target, {left, top, right, bottom}, 0);
}

// Blocks lie on a grid of the picture, not of the shape: they do not flicker while the shape grows.
void Renderer::pixelate(const Pixels& picture, const Shape& shape, const Pixels& target) {
    const Box hidden = hiddenBox(picture, shape);
    for (int top = hidden.top / Block * Block; top < hidden.bottom; top += Block) {
        const auto [firstRow, endRow] = range(m_rows, std::max(top, hidden.top), std::min(top + Block, hidden.bottom));
        if (firstRow == endRow)
            continue;
        for (int left = hidden.left / Block * Block; left < hidden.right; left += Block) {
            const auto [firstColumn, endColumn] =
                range(m_columns, std::max(left, hidden.left), std::min(left + Block, hidden.right));
            if (firstColumn == endColumn)
                continue;
            const Box block = Box{left, top, left + Block, top + Block}.clipped(picture.box());
            uint32_t red = 0, green = 0, blue = 0;
            const auto count = uint32_t(block.width() * block.height());
            for (int y = block.top; y < block.bottom; ++y) {
                for (int x = block.left; x < block.right; ++x) {
                    const uint32_t pixel = picture.at(x, y);
                    red += pixel >> 16 & 255;
                    green += pixel >> 8 & 255;
                    blue += pixel & 255;
                }
            }
            fill(target, {firstColumn, firstRow, endColumn, endRow},
                red / count << 16 | green / count << 8 | blue / count);
        }
    }
}

} // namespace snag
