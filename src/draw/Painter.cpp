#include "draw/Painter.h"

#include <algorithm>
#include <cmath>

namespace snag {

namespace {

// Core Animation's continuous corner, as traced for AppleUIKit (its clip.hlsl).
class RoundedBox {
public:
    static constexpr double Longer = 1.5286649; // Than a circular corner of the radius.

    RoundedBox(const Box& box, double radius)
        : m_halfWidth(box.width() / 2.0),
          m_halfHeight(box.height() / 2.0),
          m_center{box.left + m_halfWidth, box.top + m_halfHeight},
          m_radius(std::clamp(radius, 0.0, std::min(m_halfWidth, m_halfHeight))) {
        if (m_radius <= 0)
            return;
        // Where a side is too short for the longer curve, it becomes circular.
        const auto circular = [&](double half) {
            return std::clamp((2 * Longer * m_radius - 2 * half) / ((2 * Longer - 2) * m_radius), 0.0, 1.0);
        };
        m_circularX = circular(m_halfWidth);
        m_circularY = circular(m_halfHeight);
    }

    // Negative inside. In true pixels near the edge: the curve's formula grows at another rate, which made lines thinner
    // on corners.
    double distance(Point point) const {
        const double distance = curve(point);
        const double reach = m_radius * Longer;
        if (std::abs(distance) > 2 || std::abs(point.x - m_center.x) <= m_halfWidth - reach ||
            std::abs(point.y - m_center.y) <= m_halfHeight - reach)
            return distance;
        const double x = curve({point.x + 0.5, point.y}) - curve({point.x - 0.5, point.y});
        const double y = curve({point.x, point.y + 0.5}) - curve({point.x, point.y - 0.5});
        return distance / std::max(std::sqrt(x * x + y * y), 1e-6);
    }

private:
    double curve(Point point) const {
        const double x = std::abs(point.x - m_center.x) - m_halfWidth;
        const double y = std::abs(point.y - m_center.y) - m_halfHeight;
        const double reach = m_radius * Longer;
        if (m_radius <= 0 || x <= -reach || y <= -reach)
            return std::max(x, y);
        const double inset = std::lerp(reach, m_radius, std::max(m_circularX, m_circularY));
        const double ax = (x + reach) / reach, ay = (y + reach) / reach;
        const double larger = std::max(ax, ay), t = larger > 0 ? std::min(ax, ay) / larger : 0;
        const double length = std::sqrt(ax * ax + ay * ay);
        const double curve = (((-0.926054 * t + 3.15601) * t - 3.64122) * t + 1.26803) * t + 0.268531;
        const double continuous = length + 1 - 1 / (1 - t * t * std::min(length, 1.0) * curve);
        const double cx = std::max(0.0, ax * Longer - 0.528665), cy = std::max(0.0, ay * Longer - 0.528665);
        const double circular = 0.6541656 * std::sqrt(cx * cx + cy * cy) + 0.3458344;
        const double side = std::clamp(ay > ax ? t - 0.5 : 1.5 - t, 0.0, 1.0);
        const double edge =
            std::lerp(std::lerp(continuous, circular, m_circularX), std::lerp(continuous, circular, m_circularY), side);
        return std::min(std::max(x, y) + inset, 0.0) + reach * (edge - 1);
    }

    double m_halfWidth, m_halfHeight;
    Point m_center;
    double m_radius, m_circularX = 0, m_circularY = 0;
};

} // namespace

Box Box::clipped(const Box& to) const {
    return {std::max(left, to.left), std::max(top, to.top), std::min(right, to.right), std::min(bottom, to.bottom)};
}

void fill(const Pixels& target, Box box, uint32_t color) {
    box = box.clipped(target.box());
    for (int y = box.top; y < box.bottom && box.left < box.right; ++y)
        std::fill_n(&target.at(box.left, y), box.width(), color);
}

void dimOutside(const Pixels& target, Box box) {
    box = box.clipped(target.box());
    const auto dim = [&](int y, int from, int to) {
        uint32_t* const row = target.data + size_t(y) * size_t(target.width);
        for (int x = from; x < to; ++x) {
            const uint32_t pixel = row[x];
            row[x] = ((pixel & 0xff00ff) * 205 >> 8 & 0xff00ff) | ((pixel & 0x00ff00) * 205 >> 8 & 0x00ff00);
        }
    };
    for (int y = 0; y < target.height; ++y) {
        if (box.empty() || y < box.top || y >= box.bottom) {
            dim(y, 0, target.width);
        } else {
            dim(y, 0, box.left);
            dim(y, box.right, target.width);
        }
    }
}

void Painter::begin(const Pixels& target) {
    m_target = target;
    m_coverage.resize(size_t(target.width) * size_t(target.height));
    m_touched = {target.width, target.height, 0, 0};
}

int Painter::row(double y) const { return int(std::clamp(std::floor(y), 0.0, double(m_target.height))); }

// The distance is to the edge of the shape, in pixels, negative inside.
template <typename Distance>
void Painter::cover(int y, double left, double right, Distance distance) {
    const int from = int(std::clamp(std::floor(left), 0.0, double(m_target.width)));
    const int to = int(std::clamp(std::ceil(right), 0.0, double(m_target.width)));
    if (from >= to)
        return;
    m_touched = {std::min(m_touched.left, from), std::min(m_touched.top, y), std::max(m_touched.right, to),
        std::max(m_touched.bottom, y + 1)};
    uint8_t* const coverage = m_coverage.data() + size_t(y) * size_t(m_target.width);
    for (int x = from; x < to; ++x) {
        const double covered = std::clamp(0.5 - distance(Point{x + 0.5, y + 0.5}), 0.0, 1.0);
        coverage[x] = std::max(coverage[x], uint8_t(covered * 255 + 0.5));
    }
}

template <typename Distance>
void Painter::coverBox(double left, double top, double right, double bottom, Distance distance) {
    for (int y = row(top - 1), end = row(bottom + 2); y < end; ++y)
        cover(y, left - 1, right + 1, distance);
}

// Everything within the radius of the segment, so ends and joints are round.
void Painter::segment(Point a, Point b, double radius) {
    const double reach = radius + 0.5;
    const double dx = b.x - a.x, dy = b.y - a.y, lengthSquared = dx * dx + dy * dy;
    const auto distance = [&](Point p) {
        const double px = p.x - a.x, py = p.y - a.y;
        const double along = lengthSquared > 0 ? std::clamp((px * dx + py * dy) / lengthSquared, 0.0, 1.0) : 0;
        const double x = px - along * dx, y = py - along * dy;
        return std::sqrt(x * x + y * y) - radius;
    };
    for (int y = row(std::min(a.y, b.y) - reach), end = row(std::max(a.y, b.y) + reach + 1); y < end; ++y) {
        double left = std::min(a.x, b.x) - reach, right = std::max(a.x, b.x) + reach;
        if (std::abs(dy) > 1e-6) {
            // Only the part of the row that is near the line: a long diagonal has a huge box around it.
            const double middle = a.x + (y + 0.5 - a.y) * dx / dy;
            const double half = reach * std::sqrt(lengthSquared) / std::abs(dy);
            left = std::max(left, middle - half);
            right = std::min(right, middle + half);
        }
        cover(y, left, right, distance);
    }
}

void Painter::ring(Point center, double radius, double halfWidth) {
    const double reach = radius + halfWidth;
    coverBox(center.x - reach, center.y - reach, center.x + reach, center.y + reach,
        [&](Point p) { return std::abs(std::hypot(p.x - center.x, p.y - center.y) - radius) - halfWidth; });
}

void Painter::triangle(Point a, Point b, Point c) {
    if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) < 0)
        std::swap(b, c);
    const auto outside = [](Point p, Point from, Point to) {
        const double dx = to.x - from.x, dy = to.y - from.y;
        return (dy * (p.x - from.x) - dx * (p.y - from.y)) / std::max(std::hypot(dx, dy), 1e-9);
    };
    coverBox(std::min({a.x, b.x, c.x}), std::min({a.y, b.y, c.y}), std::max({a.x, b.x, c.x}), std::max({a.y, b.y, c.y}),
        [&](Point p) { return std::max({outside(p, a, b), outside(p, b, c), outside(p, c, a)}); });
}

void Painter::rounded(const Box& box, double radius) {
    const RoundedBox shape(box, radius);
    coverBox(box.left, box.top, box.right, box.bottom, [&](Point p) { return shape.distance(p); });
}

void Painter::rim(const Box& box, double radius, double width) {
    const RoundedBox shape(box, radius);
    coverBox(box.left, box.top, box.right, box.bottom,
        [&](Point p) { return std::abs(shape.distance(p) + width / 2) - width / 2; });
}

void Painter::shadow(const Box& box, double radius, double drop, double blur) {
    const double halfWidth = box.width() / 2.0, halfHeight = box.height() / 2.0, reach = blur * 0.75;
    const Point center{box.left + halfWidth, box.top + halfHeight + drop};
    radius = std::min({radius, halfWidth, halfHeight});
    // Circular corners: nobody sees the difference in a blur.
    const auto distance = [&](Point p) {
        const double x = std::abs(p.x - center.x) - halfWidth + radius,
                     y = std::abs(p.y - center.y) - halfHeight + radius;
        const double corner = x > 0 && y > 0 ? std::sqrt(x * x + y * y) : std::max(x, y);
        const double t = std::clamp((reach - corner + radius) / blur, 0.0, 1.0);
        return 0.5 - t * t * (3 - 2 * t); // As cover() turns distances into coverage.
    };
    const double left = box.left - reach, right = box.right + reach;
    for (int y = row(box.top + drop - reach), end = row(box.bottom + drop + reach + 1); y < end; ++y) {
        const double inside = std::min(y + 0.5 - box.top, box.bottom - y - 0.5);
        if (inside <= 0) {
            cover(y, left, right, distance);
            continue;
        }
        // Up to the box's curve in this row, and some more: its soft edge lets the shadow through.
        const double corner = radius * RoundedBox::Longer, rise = std::max(corner - inside, 0.0);
        const double under = corner - std::sqrt(corner * corner - rise * rise) + 3;
        if (under >= halfWidth) {
            cover(y, left, right, distance);
            continue;
        }
        cover(y, left, box.left + under, distance);
        cover(y, box.right - under, right, distance);
    }
}

void Painter::mask(const uint8_t* coverage, int side, Point center, double size) {
    const double left = center.x - size / 2, top = center.y - size / 2, step = side / size;
    coverBox(left, top, left + size, top + size, [&](Point p) {
        // The average of the part of the picture that the pixel covers.
        const double x0 = std::max((p.x - 0.5 - left) * step, 0.0), y0 = std::max((p.y - 0.5 - top) * step, 0.0);
        const double x1 = std::min((p.x + 0.5 - left) * step, double(side));
        const double y1 = std::min((p.y + 0.5 - top) * step, double(side));
        double sum = 0;
        for (int y = int(y0); y < y1; ++y) {
            const double height = std::min(y + 1.0, y1) - std::max(double(y), y0);
            for (int x = int(x0); x < x1; ++x)
                sum += coverage[y * side + x] * height * (std::min(x + 1.0, x1) - std::max(double(x), x0));
        }
        return 0.5 - sum / (255 * step * step);
    });
}

} // namespace snag
