#include "ui/Text.h"

#include <algorithm>
#include <cmath>

namespace snag {

namespace {

constexpr int Larger = 4;
constexpr int LargestWidth = 1024, LargestHeight = 256; // Of the enlarged text.

} // namespace

void Text::select(int size) {
    if (!m_dc) {
        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), LargestWidth, -LargestHeight, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        m_dc = CreateCompatibleDC(nullptr);
        m_large = {nullptr, LargestWidth, LargestHeight};
        SelectObject(m_dc,
            CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, reinterpret_cast<void**>(&m_large.data), nullptr, 0));
        SetTextColor(m_dc, RGB(255, 255, 255));
        SetBkColor(m_dc, 0);
        SetTextAlign(m_dc, TA_BASELINE | TA_LEFT);
    }
    auto font = std::ranges::find(m_fonts, size, &std::pair<int, HFONT>::first);
    if (font == m_fonts.end()) {
        m_fonts.emplace_back(
            size, CreateFontW(-size * Larger, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                      CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI"));
        font = m_fonts.end() - 1;
    }
    SelectObject(m_dc, font->second);
}

double Text::width(std::wstring_view text, int size) {
    select(size);
    SIZE extent{};
    GetTextExtentPoint32W(m_dc, text.data(), int(text.size()), &extent);
    return double(extent.cx) / Larger;
}

void Text::draw(const Pixels& target, std::wstring_view text, Point leftMiddle, int size, uint32_t color) {
    const int columns = std::min(int(std::ceil(width(text, size))) + 2, LargestWidth / Larger);
    const int rows = std::min(size * 2, LargestHeight / Larger), baseline = size * 3 / 2;
    if (!m_large.data)
        return;
    const RECT all{0, 0, columns * Larger, rows * Larger};
    // Without ETO_IGNORELANGUAGE GDI loads a library for complex scripts.
    ExtTextOutW(m_dc, Larger, baseline * Larger, ETO_OPAQUE | ETO_IGNORELANGUAGE, &all, text.data(), UINT(text.size()),
        nullptr);
    GdiFlush();

    const int left = int(std::lround(leftMiddle.x)) - 1;
    const int top = int(std::lround(leftMiddle.y + size * 0.35)) - baseline; // Capitals are 0.7 of the size.
    const Box box = Box{left, top, left + columns, top + rows}.clipped(target.box());
    for (int y = box.top; y < box.bottom; ++y) {
        for (int x = box.left; x < box.right; ++x) {
            uint32_t sum = 0;
            for (int row = 0; row < Larger; ++row)
                for (int column = 0; column < Larger; ++column)
                    sum += m_large.at((x - left) * Larger + column, (y - top) * Larger + row) & 255;
            if (sum)
                blend(target.at(x, y), color, sum / (Larger * Larger));
        }
    }
}

} // namespace snag
