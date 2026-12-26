#include "draw/Color.h"

#include <algorithm>
#include <cmath>

namespace snag {

uint32_t rgbOf(const Hsb& color) {
    const auto channel = [&](int offset) {
        const double place = std::fmod(offset + color.hue * 6, 6.0);
        const double missing = std::clamp(std::min(place, 4 - place), 0.0, 1.0);
        return uint32_t(std::lround(color.brightness * (1 - color.saturation * missing) * 255));
    };
    return channel(5) << 16 | channel(3) << 8 | channel(1);
}

Hsb hsbOf(uint32_t color, Hsb before) {
    const int red = int(color >> 16 & 255), green = int(color >> 8 & 255), blue = int(color & 255);
    const int high = std::max({red, green, blue}), range = high - std::min({red, green, blue});
    before.brightness = high / 255.0;
    if (high == 0)
        return before;
    before.saturation = double(range) / high;
    if (range == 0)
        return before;
    const double sector = high == red     ? double(green - blue) / range
                          : high == green ? 2 + double(blue - red) / range
                                          : 4 + double(red - green) / range;
    before.hue = (sector < 0 ? sector + 6 : sector) / 6;
    return before;
}

} // namespace snag
