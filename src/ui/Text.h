// Labels and typed text, without a text library: GDI draws them larger and we shrink them, which leaves the letters their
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

    // Typed text, in fractions of pixels: it keeps its shape at every size. Without line breaks.
    double typedWidth(std::wstring_view line); // At size 1.
    void drawTyped(const Pixels& target, std::wstring_view line, Point baseline, double size, uint32_t color);

private:
    void select(int size);
    bool reserve(int width, int height); // In m_large.
    // What is in m_large, shrunk to the box.
    void put(const Pixels& target, const Box& box, int larger, uint32_t color);
    std::vector<double> ends(std::wstring_view line); // Of the letters, at size 1.

    HDC m_dc = nullptr;
    HBITMAP m_bitmap = nullptr;
    Pixels m_large;
    std::vector<std::pair<int, HFONT>> m_fonts;
};

} // namespace snag
