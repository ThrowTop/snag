// Soft-edged shapes on a picture in memory. No Windows in here.
#pragma once

#include <cstdint>
#include <vector>

namespace snag {

struct Point {
    double x = 0, y = 0;

    bool operator==(const Point&) const = default;
};

// Whole pixels; right and bottom are the first ones outside.
struct Box {
    int left = 0, top = 0, right = 0, bottom = 0;

    int width() const { return right - left; }
    int height() const { return bottom - top; }
    bool empty() const { return right <= left || bottom <= top; }
    bool contains(Point p) const { return p.x >= left && p.x < right && p.y >= top && p.y < bottom; }
    Box clipped(const Box& to) const;
    bool operator==(const Box&) const = default;
};

// 32-bit BGRX, without gaps between the rows.
struct Pixels {
    uint32_t* data = nullptr;
    int width = 0, height = 0;

    Box box() const { return {0, 0, width, height}; }
    uint32_t& at(int x, int y) const { return data[size_t(y) * size_t(width) + size_t(x)]; }
};

constexpr uint32_t AccentColor = 0x0a84ff;

// Cover is 0 to 255.
inline void blend(uint32_t& pixel, uint32_t color, uint32_t cover) {
    const auto mix = [&](int shift) {
        return ((pixel >> shift & 255) * (255 - cover) + (color >> shift & 255) * cover + 127) / 255 << shift;
    };
    pixel = mix(16) | mix(8) | mix(0);
}

void fill(const Pixels& target, Box box, uint32_t color);
// 20% darker, except inside the box.
void dimOutside(const Pixels& target, Box box);

// Shapes collect until paint() colours them together: where they overlap, their soft edges do not add up.
class Painter {
public:
    void begin(const Pixels& target);
    void segment(Point a, Point b, double radius);
    void ring(Point center, double radius, double halfWidth);
    void triangle(Point a, Point b, Point c);
    void rounded(const Box& box, double radius); // With Core Animation's continuous corners, as macOS has them.
    void rim(const Box& box, double radius, double width); // Its edge, inside the box.
    // Of a box, which is `drop` above it. Left out where the box will cover it.
    void shadow(const Box& box, double radius, double drop, double blur);
    // A grey picture, scaled down to the size.
    void mask(const uint8_t* coverage, int side, Point center, double size);
    void paint(uint32_t color, double opacity = 1) {
        const Paint paint{color, uint32_t(opacity * 256 + 0.5)};
        paintEach([&](int, int) { return paint; });
    }

    struct Paint {
        uint32_t color;
        uint32_t strength; // Of 256.
    };
    template <typename Source> // Paint for the pixel (x, y).
    void paintEach(Source source);

private:
    template <typename Distance>
    void cover(int y, double left, double right, Distance distance);
    template <typename Distance>
    void coverBox(double left, double top, double right, double bottom, Distance distance);
    int row(double y) const;

    Pixels m_target;
    std::vector<uint8_t> m_coverage; // Of each pixel; all 0 between two paint().
    Box m_touched;
};

template <typename Source>
void Painter::paintEach(Source source) {
    for (int y = m_touched.top; y < m_touched.bottom; ++y) {
        uint8_t* const coverage = m_coverage.data() + size_t(y) * size_t(m_target.width);
        for (int x = m_touched.left; x < m_touched.right; ++x) {
            if (coverage[x] == 0)
                continue;
            const Paint paint = source(x, y);
            blend(m_target.at(x, y), paint.color, coverage[x] * paint.strength >> 8);
            coverage[x] = 0;
        }
    }
    m_touched = {m_target.width, m_target.height, 0, 0};
}

} // namespace snag
