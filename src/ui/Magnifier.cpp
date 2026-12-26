#include "ui/Magnifier.h"

#include "ui/Glass.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace snag {

namespace {

// Pixels of the screen across the circle, odd so that one is in the middle. The fourth is the default.
constexpr int Across[] = {43, 31, 21, 13, 9, 7, 5};
constexpr int Diameter = 143, Distance = 20, Gap = 8; // At 100% scaling, as the others.
constexpr int LineHeight = 20, LabelWidth = 132, LabelPadding = 6, TextSize = 13, Swatch = 13;

} // namespace

void drawCrosshair(const Pixels& frame, const Box& monitor, Point pointer) {
    const int column = int(pointer.x), row = int(pointer.y);
    // Dashed in black and white, so it shows on everything.
    const auto color = [](int i) { return i / 4 % 2 ? 0xffffffu : 0u; };
    if (row >= monitor.top && row < monitor.bottom)
        for (int x = monitor.left; x < monitor.right; ++x)
            frame.at(x, row) = color(x);
    if (column >= monitor.left && column < monitor.right)
        for (int y = monitor.top; y < monitor.bottom; ++y)
            frame.at(column, y) = color(y);
}

void Magnifier::zoomBy(double notches) { m_step = std::clamp(m_step + notches, 0.0, double(std::size(Across) - 1)); }

Box Magnifier::place(const Box& monitor, Point pointer, double scale) {
    const int size = int(std::lround(Diameter * scale)), distance = int(std::lround(Distance * scale));
    const int height = size + int(std::lround((Gap + 2 * LineHeight + 2 * LabelPadding) * scale));
    int left = int(pointer.x) + distance, top = int(pointer.y) + distance;
    if (left + size + 4 > monitor.right)
        left = int(pointer.x) - distance - size;
    if (top + height + 4 > monitor.bottom)
        top = int(pointer.y) - distance - height;
    return {left, top, left + size, top + height};
}

void Magnifier::draw(const Pixels& frame, Painter& painter, Text& text, const Pixels& picture, const Box& monitor,
    Point pointer, const Label& label, double scale) const {
    const auto scaled = [&](int size) { return int(std::lround(size * scale)); };
    const Box all = place(monitor, pointer, scale);
    const int left = all.left, top = all.top, size = all.width();
    const int column = int(pointer.x), row = int(pointer.y);

    painter.begin(frame);
    painter.shadow({left, top, left + size, top + size}, size / 2.0, scaled(5), 20 * scale);
    painter.paint(0, 0.45);

    const double cell = double(size) / Across[std::lround(m_step)], radius = size / 2.0;
    const Point center{left + radius, top + radius};
    const auto offset = [&](int position) { return int(std::floor((position + 0.5 - radius) / cell + 0.5)); };
    for (int y = 0; y < size; ++y) {
        const int targetRow = top + y, sourceRow = row + offset(y);
        if (targetRow < 0 || targetRow >= frame.height)
            continue;
        const double half = std::sqrt(radius * radius - (y + 0.5 - radius) * (y + 0.5 - radius));
        const int from = std::max(int(std::ceil(center.x - half)), 0);
        const int to = std::min(int(center.x + half), frame.width);
        for (int x = from; x < to; ++x) {
            const int sourceColumn = column + offset(x - left);
            uint32_t& pixel = frame.at(x, targetRow);
            pixel = picture.box().contains({double(sourceColumn), double(sourceRow)})
                        ? picture.at(sourceColumn, sourceRow)
                        : 0;
            // The pointer's row and column, to line up with an edge.
            if ((sourceColumn == column) != (sourceRow == row))
                blend(pixel, AccentColor, 90);
        }
    }

    const auto edge = [&](double middle, double side) { return int(std::ceil(middle + side * cell / 2 - 0.5)); };
    const Box target{edge(center.x, -1), edge(center.y, -1), edge(center.x, 1), edge(center.y, 1)};
    const auto frameAround = [&](const Box& box, uint32_t color) {
        fill(frame, {box.left - 1, box.top - 1, box.right + 1, box.top}, color);
        fill(frame, {box.left - 1, box.bottom, box.right + 1, box.bottom + 1}, color);
        fill(frame, {box.left - 1, box.top, box.left, box.bottom}, color);
        fill(frame, {box.right, box.top, box.right + 1, box.bottom}, color);
    };
    frameAround(target, 0xffffff);
    frameAround({target.left - 1, target.top - 1, target.right + 1, target.bottom + 1}, 0);
    painter.ring(center, radius, 1.5);
    painter.paint(0xf2f2f4);

    const int labelLeft = left + (size - scaled(LabelWidth)) / 2, labelTop = top + size + scaled(Gap);
    paintGlass(frame, painter, {labelLeft, labelTop, labelLeft + scaled(LabelWidth), all.bottom}, 14 * scale, scale);
    const int textSize = scaled(TextSize);
    const double firstLine = labelTop + scaled(LabelPadding) + scaled(LineHeight) / 2.0;
    text.draw(frame, label.first, {center.x - text.width(label.first, textSize) / 2, firstLine}, textSize, 0xc4c4ca);

    const double secondLine = firstLine + scaled(LineHeight);
    const int swatch = scaled(Swatch), room = swatch + scaled(7);
    const double start = center.x - (text.width(label.second, textSize) + room) / 2;
    const int x = int(std::lround(start)), y = int(std::lround(secondLine - swatch / 2.0));
    painter.rounded({x, y, x + swatch, y + swatch}, 3.5 * scale);
    painter.paint(0x85858c); // Without an edge a dark colour would be lost on the panel.
    painter.rounded({x + 1, y + 1, x + swatch - 1, y + swatch - 1}, 2.5 * scale);
    painter.paint(label.color);
    text.draw(frame, label.second, {start + room, secondLine}, textSize, 0xffffff);
}

} // namespace snag
