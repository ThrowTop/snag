#include "ui/Glass.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace snag {

namespace {

using Color = std::array<float, 3>; // Blue, green, red.

constexpr int Shrink = 4; // The blur works on a smaller picture, which already does a part of it.
constexpr int Margin = 6; // Around the box, in pixels of the smaller picture.
constexpr float Tint = 28, TintAmount = 0.74f;

class Backdrop {
public:
    Backdrop(const Pixels& source, const Box& box)
        : m_left(box.left - Margin * Shrink),
          m_top(box.top - Margin * Shrink),
          m_width(box.width() / Shrink + 2 * Margin + 2),
          m_height(box.height() / Shrink + 2 * Margin + 2),
          m_colors(size_t(m_width) * size_t(m_height)) {
        for (int y = 0; y < m_height; ++y) {
            for (int x = 0; x < m_width; ++x) {
                Color sum{};
                for (int i = 0; i < Shrink * Shrink; ++i) {
                    const uint32_t pixel = source.at(std::clamp(m_left + x * Shrink + i % Shrink, 0, source.width - 1),
                        std::clamp(m_top + y * Shrink + i / Shrink, 0, source.height - 1));
                    for (int c = 0; c < 3; ++c)
                        sum[size_t(c)] += float(pixel >> 8 * c & 255);
                }
                for (float& channel : sum)
                    channel /= Shrink * Shrink;
                at(x, y) = sum;
            }
        }
        // Three averages in a row are close to a Gaussian.
        for (int pass = 0; pass < 3; ++pass) {
            for (int y = 0; y < m_height; ++y)
                average(&at(0, y), m_width, 1);
            for (int x = 0; x < m_width; ++x)
                average(&at(x, 0), m_height, m_width);
        }
    }

    Color sample(int x, int y) const {
        const float column = (float(x - m_left) + 0.5f) / Shrink - 0.5f,
                    row = (float(y - m_top) + 0.5f) / Shrink - 0.5f;
        const int left = int(column), top = int(row);
        const float right = column - float(left), bottom = row - float(top);
        const Color* const colors = m_colors.data() + top * m_width + left;
        Color result;
        for (size_t c = 0; c < 3; ++c)
            result[c] = (colors[0][c] * (1 - right) + colors[1][c] * right) * (1 - bottom) +
                        (colors[m_width][c] * (1 - right) + colors[m_width + 1][c] * right) * bottom;
        return result;
    }

private:
    Color& at(int x, int y) { return m_colors[size_t(y) * size_t(m_width) + size_t(x)]; }

    void average(Color* line, int count, int stride) {
        constexpr int Radius = 2;
        m_line.resize(size_t(count));
        for (int i = 0; i < count; ++i)
            m_line[size_t(i)] = line[i * stride];
        for (int i = 0; i < count; ++i) {
            Color sum{};
            for (int j = i - Radius; j <= i + Radius; ++j)
                for (size_t c = 0; c < 3; ++c)
                    sum[c] += m_line[size_t(std::clamp(j, 0, count - 1))][c];
            for (float& channel : sum)
                channel /= 2 * Radius + 1;
            line[i * stride] = sum;
        }
    }

    int m_left, m_top, m_width, m_height;
    std::vector<Color> m_colors, m_line;
};

} // namespace

void paintGlass(const Pixels& target, Painter& painter, const Box& box, double radius, double scale) {
    const Backdrop backdrop(target, box);
    painter.begin(target);
    painter.shadow(box, radius, std::lround(5 * scale), 20 * scale);
    painter.paint(0, 0.42);
    // Sets it off from a background of its own brightness.
    painter.rounded({box.left - 1, box.top - 1, box.right + 1, box.bottom + 1}, radius + 1);
    painter.paint(0, 0.35);

    const auto height = float(box.height());
    painter.rounded(box, radius);
    painter.paintEach([&](int x, int y) {
        const Color behind = backdrop.sample(x, y);
        const float light = 12 * std::max(0.0f, 1 - float(y - box.top) / (0.6f * height));
        uint32_t color = 0;
        for (int c = 0; c < 3; ++c) {
            const float value = behind[size_t(c)] * (1 - TintAmount) + Tint * TintAmount + light;
            color |= uint32_t(std::min(value + 0.5f, 255.0f)) << 8 * c;
        }
        return Painter::Paint{color, 256};
    });
    // All the way round, a little brighter at the top.
    painter.rim(box, radius, std::max(1.0, scale));
    painter.paintEach([&](int, int y) {
        const float from = std::clamp(float(y - box.top) / height, 0.0f, 1.0f);
        return Painter::Paint{0xffffff, uint32_t((0.34f - 0.14f * from) * 256)};
    });
}

void StillGlass::paint(const Pixels& target, Painter& painter, const Box& box, double radius, double scale) {
    if (box != m_box || radius != m_radius || scale != m_scale) {
        // Nothing is kept of the first one: it has to be on the screen soon.
        m_box = box;
        m_radius = radius;
        m_scale = scale;
        m_painted.clear();
        paintGlass(target, painter, box, radius, scale);
        return;
    }
    // All that the blur reads and the shadow darkens.
    const int around = std::max((Margin + 3) * Shrink, int(24 * scale));
    const Box area =
        Box{box.left - around, box.top - around, box.right + around, box.bottom + around}.clipped(target.box());
    const auto rowBytes = size_t(area.width()) * sizeof(uint32_t);
    const auto keep = [&](std::vector<uint32_t>& pixels) {
        pixels.resize(size_t(area.width()) * size_t(area.height()));
        for (int y = 0; y < area.height(); ++y)
            std::memcpy(&pixels[size_t(y) * size_t(area.width())], &target.at(area.left, area.top + y), rowBytes);
    };
    bool same = !m_painted.empty();
    for (int y = 0; same && y < area.height(); ++y)
        same = std::memcmp(
                   &m_behind[size_t(y) * size_t(area.width())], &target.at(area.left, area.top + y), rowBytes) == 0;
    if (same) {
        for (int y = 0; y < area.height(); ++y)
            std::memcpy(&target.at(area.left, area.top + y), &m_painted[size_t(y) * size_t(area.width())], rowBytes);
        painter.begin(target);
        return;
    }
    keep(m_behind);
    paintGlass(target, painter, box, radius, scale);
    keep(m_painted);
}

} // namespace snag
