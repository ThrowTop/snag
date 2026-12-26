// Short labels, without a text library: GDI draws them larger and we shrink them, which leaves the letters their
// shape and spacing where GDI alone would bend them to whole pixels.
#pragma once

#include "draw/Painter.h"

#include <windows.h>

#include <string_view>
#include <utility>
#include <vector>

namespace snag {

class Text {
public:
    double width(std::wstring_view text, int size);
    // From the left, around the middle of the capitals.
    void draw(const Pixels& target, std::wstring_view text, Point leftMiddle, int size, uint32_t color);

private:
    void select(int size);

    HDC m_dc = nullptr;
    Pixels m_large;
    std::vector<std::pair<int, HFONT>> m_fonts;
};

} // namespace snag
