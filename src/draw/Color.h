// Colours as a picker needs them. No Windows in here.
#pragma once

#include <cstdint>

namespace snag {

// All 0 to 1. A picker keeps these: red, green and blue lose the hue at black and grey.
struct Hsb {
    double hue = 0, saturation = 0, brightness = 0;
};

uint32_t rgbOf(const Hsb& color);
// Black keeps the hue and saturation of `before`, grey its hue.
Hsb hsbOf(uint32_t color, Hsb before);

} // namespace snag
