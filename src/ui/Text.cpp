#include "ui/Text.h"

#include <algorithm>
#include <cmath>

namespace snag {

namespace {

constexpr int Larger = 4;
constexpr int MeasuredSize = 64;

HFONT makeFont(int height) {
    return CreateFontW(-height, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

} // namespace

void Text::select(int size) {
    if (!m_dc) {
        m_dc = CreateCompatibleDC(nullptr);
        SetTextColor(m_dc, RGB(255, 255, 255));
        SetBkColor(m_dc, 0);
        SetTextAlign(m_dc, TA_BASELINE | TA_LEFT);
    }
    auto font = std::ranges::find(m_fonts, size, &std::pair<int, HFONT>::first);
    if (font == m_fonts.end()) {
        m_fonts.emplace_back(size, makeFont(size * Larger));
        font = m_fonts.end() - 1;
    }
    SelectObject(m_dc, font->second);
}

bool Text::reserve(int width, int height) {
    if (width <= m_large.width && height <= m_large.height)
        return true;
    width = std::max({width, m_large.width, 1024});
    height = std::max({height, m_large.height, 256});
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* data = nullptr;
    const HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    if (!bitmap)
        return false;
    SelectObject(m_dc, bitmap);
    if (m_bitmap)
        DeleteObject(m_bitmap);
    m_bitmap = bitmap;
    m_large = {static_cast<uint32_t*>(data), width, height};
    return true;
}

double Text::width(std::wstring_view text, int size) {
    select(size);
    SIZE extent{};
    GetTextExtentPoint32W(m_dc, text.data(), int(text.size()), &extent);
    return double(extent.cx) / Larger;
}

void Text::draw(const Pixels& target, std::wstring_view text, Point leftMiddle, int size, uint32_t color) {
    const int columns = int(std::ceil(width(text, size))) + 2, rows = size * 2, baseline = size * 3 / 2;
    if (!reserve(columns * Larger, rows * Larger))
        return;
    const RECT all{0, 0, columns * Larger, rows * Larger};
    // Without ETO_IGNORELANGUAGE GDI loads a library for complex scripts.
    ExtTextOutW(m_dc, Larger, baseline * Larger, ETO_OPAQUE | ETO_IGNORELANGUAGE, &all, text.data(), UINT(text.size()),
        nullptr);

    const int left = int(std::lround(leftMiddle.x)) - 1;
    const int top = int(std::lround(leftMiddle.y + size * 0.35)) - baseline; // Capitals are 0.7 of the size.
    const Box box{left, top, left + columns, top + rows};
    put(target, box, Larger, color);
}

void Text::put(const Pixels& target, const Box& box, int larger, uint32_t color) {
    GdiFlush();
    const Box visible = box.clipped(target.box());
    for (int y = visible.top; y < visible.bottom; ++y) {
        for (int x = visible.left; x < visible.right; ++x) {
            uint32_t sum = 0;
            for (int row = 0; row < larger; ++row)
                for (int column = 0; column < larger; ++column)
                    sum += m_large.at((x - box.left) * larger + column, (y - box.top) * larger + row) & 255;
            if (sum)
                blend(target.at(x, y), color, sum / uint32_t(larger * larger));
        }
    }
}

std::vector<double> Text::ends(std::wstring_view line) {
    select(MeasuredSize);
    std::vector<int> extents(line.size());
    SIZE all{};
    GetTextExtentExPointW(m_dc, line.data(), int(line.size()), 0, nullptr, extents.data(), &all);
    std::vector<double> result(line.size());
    std::ranges::transform(extents, result.begin(), [](int end) { return double(end) / (MeasuredSize * Larger); });
    return result;
}

double Text::typedWidth(std::wstring_view line) { return line.empty() ? 0 : ends(line).back(); }

void Text::drawTyped(const Pixels& target, std::wstring_view line, Point baseline, double size, uint32_t color) {
    if (line.empty())
        return;
    const std::vector<double> ends = this->ends(line);
    // Letters may reach a little over their place. Only what shows is drawn: magnified it can be far larger.
    const Box box = Box{int(baseline.x - size * 0.3), int(baseline.y - size * 1.15),
        int(baseline.x + (ends.back() + 0.3) * size) + 1, int(baseline.y + size * 0.35) + 1}
                        .clipped(target.box());
    // Large letters are smooth enough by themselves. Beyond some hundred pixels GDI leaves their edges hard; drawing
    // those twice as large would take longer than a picture may.
    const int larger = size <= 32 ? Larger : size <= 96 ? 2 : 1;
    if (box.empty() || !reserve(box.width() * larger, box.height() * larger))
        return;
    std::vector<int> steps(line.size());
    int before = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        const int end = int(std::lround(ends[i] * size * larger));
        steps[i] = end - std::exchange(before, end);
    }
    const HFONT font = makeFont(int(std::lround(size * larger)));
    const HGDIOBJ previous = SelectObject(m_dc, font);
    const RECT all{0, 0, box.width() * larger, box.height() * larger};
    ExtTextOutW(m_dc, int(std::lround((baseline.x - box.left) * larger)),
        int(std::lround((baseline.y - box.top) * larger)), ETO_OPAQUE | ETO_IGNORELANGUAGE, &all, line.data(),
        UINT(line.size()), steps.data());
    SelectObject(m_dc, previous);
    DeleteObject(font);
    put(target, box, larger, color);
}

} // namespace snag
