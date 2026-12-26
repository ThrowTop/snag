// The numbers of a selection, each where it belongs: the position at its first corner, the size at its edge.
#pragma once

#include "draw/Painter.h"
#include "ui/Text.h"

#include <span>

namespace snag {

// Screen is where the window's first pixel is. The numbers keep off the obstacles where there is room.
void drawRegionInfo(const Pixels& frame, Painter& painter, Text& text, const Box& region, POINT screen,
    const Box& monitor, std::span<const Box> obstacles, double scale);

} // namespace snag
