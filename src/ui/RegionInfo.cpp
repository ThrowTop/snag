#include "ui/RegionInfo.h"

#include "ui/Glass.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <initializer_list>
#include <vector>

namespace snag {

namespace {

constexpr int Height = 26, PositionHeight = 24, Side = 11, Gap = 8, TextSize = 13, PositionTextSize = 12; // At 100%.

struct Corner {
    int left, top;
};

// The first place that is free; else the first on the monitor.
Box place(int width, int height, std::initializer_list<Corner> corners, const Box& monitor,
    const std::vector<Box>& obstacles) {
    const auto boxAt = [&](Corner corner) {
        const int left =
            std::clamp(corner.left, monitor.left + 4, std::max(monitor.left + 4, monitor.right - width - 4));
        return Box{left, corner.top, left + width, corner.top + height};
    };
    const auto fits = [&](const Box& box) { return box.top >= monitor.top + 4 && box.bottom <= monitor.bottom - 4; };
    for (const Corner& corner : corners) {
        const Box box = boxAt(corner);
        if (fits(box) && std::ranges::none_of(obstacles, [&](const Box& other) { return !box.clipped(other).empty(); }))
            return box;
    }
    for (const Corner& corner : corners)
        if (const Box box = boxAt(corner); fits(box))
            return box;
    return boxAt(*corners.begin());
}

} // namespace

void drawRegionInfo(const Pixels& frame, Painter& painter, Text& text, const Box& region, POINT screen,
    const Box& monitor, std::span<const Box> obstacles, double scale) {
    const auto scaled = [&](int size) { return int(std::lround(size * scale)); };
    std::vector<Box> taken(obstacles.begin(), obstacles.end());
    const int gap = scaled(Gap);

    const std::wstring size = std::format(L"{} \u00d7 {}", region.width(), region.height());
    const int width = int(std::ceil(text.width(size, scaled(TextSize)))) + 2 * scaled(Side), height = scaled(Height);
    const int middle = (region.left + region.right - width) / 2, center = (region.top + region.bottom - height) / 2;
    const Box sizeBox = place(width, height,
        {{middle, region.bottom + gap}, {middle, region.top - gap - height}, {region.right + gap, center},
            {region.left - gap - width, center}, {middle, region.bottom - gap - height}, {middle, region.top + gap}},
        monitor, taken);
    taken.push_back(sizeBox);

    const std::wstring position = std::format(L"{}, {}", screen.x + region.left, screen.y + region.top);
    const int mark = scaled(7), markRoom = mark + scaled(6);
    const int positionWidth =
        int(std::ceil(text.width(position, scaled(PositionTextSize)))) + markRoom + 2 * scaled(Side - 1);
    const int positionHeight = scaled(PositionHeight);
    const Box positionBox = place(positionWidth, positionHeight,
        {{region.left, region.top - gap - positionHeight}, {region.left - gap - positionWidth, region.top},
            {region.left + gap, region.top + gap}, {region.left, region.bottom + gap}},
        monitor, taken);

    paintGlass(frame, painter, positionBox, positionHeight / 2.0, scale);
    // The corner that the numbers are about.
    const double left = positionBox.left + scaled(Side - 1), line = (positionBox.top + positionBox.bottom) / 2.0;
    const double top = line - mark / 2.0;
    painter.segment({left, top}, {left + mark, top}, 0.8 * scale);
    painter.segment({left, top}, {left, top + mark}, 0.8 * scale);
    painter.paint(0x5cb4ff);
    text.draw(frame, position, {left + markRoom, line}, scaled(PositionTextSize), 0xe4e4e8);

    painter.shadow(sizeBox, height / 2.0, scaled(3), 14 * scale);
    painter.paint(0, 0.4);
    painter.rounded(sizeBox, height / 2.0);
    painter.paint(AccentColor);
    text.draw(frame, size, {double(sizeBox.left + scaled(Side)), (sizeBox.top + sizeBox.bottom) / 2.0},
        scaled(TextSize), 0xffffff);
}

} // namespace snag
