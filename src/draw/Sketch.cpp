#include "draw/Sketch.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace snag {

namespace {

constexpr double SmallestText = 6;

struct Bounds {
    double left, top, right, bottom;
};

Bounds boundsOf(const Shape& shape) {
    Bounds bounds{1e9, 1e9, -1e9, -1e9};
    for (const Point& point : shape.points)
        bounds = {std::min(bounds.left, point.x), std::min(bounds.top, point.y), std::max(bounds.right, point.x),
            std::max(bounds.bottom, point.y)};
    return bounds;
}

double distanceToSegment(Point p, Point a, Point b) {
    const double dx = b.x - a.x, dy = b.y - a.y, lengthSquared = dx * dx + dy * dy;
    const double along =
        lengthSquared > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / lengthSquared, 0.0, 1.0) : 0;
    return std::hypot(p.x - a.x - along * dx, p.y - a.y - along * dy);
}

bool isBox(const Shape& shape) {
    return shape.tool == Tool::Rectangle || shape.tool == Tool::Text || hides(shape.tool);
}

// A box anywhere inside, lines only near them.
bool touches(const Shape& shape, Point p, double reach) {
    const Bounds box = boundsOf(shape);
    if (p.x < box.left - reach || p.x > box.right + reach || p.y < box.top - reach || p.y > box.bottom + reach)
        return false;
    if (isBox(shape))
        return true;
    for (size_t i = 1; i < shape.points.size(); ++i)
        if (distanceToSegment(p, shape.points[i - 1], shape.points[i]) <= reach)
            return true;
    return false;
}

Shape changed(const Shape& shape, const Grip& grip, double dx, double dy) {
    Shape result = shape;
    if (grip.kind == Grip::Kind::End) {
        Point& end = result.points[size_t(grip.x)];
        end = {end.x + dx, end.y + dy};
        return result;
    }
    const Bounds from = boundsOf(shape);
    const bool body = grip.kind == Grip::Kind::Body;
    if (shape.tool == Tool::Text && !body) {
        // Letters keep their proportions: only the part of the way along the diagonal counts.
        const double width = from.right - from.left, height = from.bottom - from.top;
        const double wanted = 1 + (grip.x * dx * width + grip.y * dy * height) / (width * width + height * height);
        const double factor = std::max(wanted, SmallestText / textSize(shape));
        dx = grip.x * width * (factor - 1);
        dy = grip.y * height * (factor - 1);
    }
    const Bounds to{from.left + (body || grip.x < 0 ? dx : 0), from.top + (body || grip.y < 0 ? dy : 0),
        from.right + (body || grip.x > 0 ? dx : 0), from.bottom + (body || grip.y > 0 ? dy : 0)};
    const auto map = [](double value, double low, double high, double toLow, double toHigh) {
        return high > low ? toLow + (value - low) / (high - low) * (toHigh - toLow) : toLow;
    };
    for (Point& point : result.points)
        point = {map(point.x, from.left, from.right, to.left, to.right),
            map(point.y, from.top, from.bottom, to.top, to.bottom)};
    return result;
}

} // namespace

std::vector<Grip> gripsOf(const Shape& shape, double reach) {
    std::vector<Grip> grips;
    if (shape.points.size() < 2 || (shape.tool == Tool::Text && shape.text.empty()))
        return grips;
    if (shape.tool == Tool::Arrow) {
        for (int i = 0; i < 2; ++i)
            grips.push_back({Grip::Kind::End, i, 0, shape.points[size_t(i)]});
        return grips;
    }
    const Bounds box = boundsOf(shape);
    const double width = box.right - box.left, height = box.bottom - box.top;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            // On a short side the corners need the room, and a text has no other.
            if ((shape.tool == Tool::Text && x * y == 0) || (x == 0 && y == 0) || (x == 0 && width < 5 * reach) ||
                (y == 0 && height < 5 * reach))
                continue;
            grips.push_back({Grip::Kind::Side, x, y, {box.left + width * (x + 1) / 2, box.top + height * (y + 1) / 2}});
        }
    }
    return grips;
}

void drawGrips(
    const Pixels& target, Painter& painter, const View& view, const Shape& shape, double reach, double scale) {
    painter.begin(target);
    if (hides(shape.tool) || shape.tool == Tool::Pen || shape.tool == Tool::Text) {
        const Bounds box = boundsOf(shape);
        const Point a = view.toWindow({box.left, box.top}), b = view.toWindow({box.right, box.bottom});
        painter.segment(a, {b.x, a.y}, 0.5);
        painter.segment({b.x, a.y}, b, 0.5);
        painter.segment(b, {a.x, b.y}, 0.5);
        painter.segment({a.x, b.y}, a, 0.5);
        painter.paint(AccentColor);
    }
    const std::vector<Grip> grips = gripsOf(shape, reach);
    for (const Grip& grip : grips)
        painter.segment(view.toWindow(grip.at), view.toWindow(grip.at), 5.5 * scale);
    painter.paint(AccentColor);
    for (const Grip& grip : grips)
        painter.segment(view.toWindow(grip.at), view.toWindow(grip.at), 3.5 * scale);
    painter.paint(0xffffff);
}

void Sketch::setTool(Tool tool) {
    end();
    if (tool != Tool::Select)
        deselect();
    m_tool = tool;
}

std::optional<size_t> Sketch::shapeAt(Point picture, double reach) const {
    // The smallest box wins, or one inside another could not be reached; lines count as smaller than any.
    std::optional<size_t> found;
    double smallest = 0;
    for (size_t i = m_shapes.size(); i-- > 0;) {
        if (!touches(m_shapes[i], picture, reach) || (m_tool == Tool::Text && m_shapes[i].tool != Tool::Text))
            continue;
        if (!isBox(m_shapes[i]))
            return i;
        const Bounds box = boundsOf(m_shapes[i]);
        const double area = (box.right - box.left) * (box.bottom - box.top);
        if (!found || area < smallest) {
            found = i;
            smallest = area;
        }
    }
    return found;
}

std::optional<Grab> Sketch::grabAt(Point picture, double reach) const {
    if (m_selected) {
        for (const Grip& grip : gripsOf(m_shapes[*m_selected], reach))
            if (std::hypot(grip.at.x - picture.x, grip.at.y - picture.y) <= reach)
                return Grab{*m_selected, grip};
        if (m_tool != Tool::Select && touches(m_shapes[*m_selected], picture, reach))
            return Grab{*m_selected, {}};
    }
    if (m_tool != Tool::Select && m_tool != Tool::Text)
        return std::nullopt;
    if (const auto index = shapeAt(picture, reach))
        return Grab{*index, {}};
    return std::nullopt;
}

void Sketch::begin(Point picture) {
    end();
    deselect();
    m_before = m_shapes;
    m_shapes.push_back({m_tool, {picture}, m_color});
    m_action = Action::Draw;
}

void Sketch::grab(const Grab& grab, Point picture) {
    end();
    m_before = m_shapes;
    m_selected = grab.shape;
    m_grip = grab.grip;
    m_from = picture;
    m_action = Action::Change;
}

void Sketch::extend(Point picture) {
    if (m_action == Action::Change) {
        m_shapes[*m_selected] = changed(m_before[*m_selected], m_grip, picture.x - m_from.x, picture.y - m_from.y);
    } else if (m_action == Action::Draw) {
        std::vector<Point>& points = m_shapes.back().points;
        if (m_shapes.back().tool != Tool::Pen && points.size() == 2)
            points.back() = picture;
        else
            points.push_back(picture);
    }
}

void Sketch::beginText(Point picture, double size) {
    end();
    m_before = m_shapes;
    const double half = size * TextLine / 2, padding = size * TextPadding;
    m_shapes.push_back(
        {Tool::Text, {{picture.x - padding, picture.y - half}, {picture.x + padding, picture.y + half}}, m_color});
    m_selected = m_shapes.size() - 1;
    m_action = Action::Type;
}

void Sketch::editText() {
    end();
    m_before = m_shapes;
    m_action = Action::Type;
}

void Sketch::setText(std::wstring text, double width) {
    if (!typing())
        return;
    Shape& shape = m_shapes[*m_selected];
    const double size = textSize(shape);
    const Point from = shape.points.front();
    shape.points.back() = {from.x + (width + 2 * TextPadding) * size, from.y + lineCount(text) * TextLine * size};
    shape.text = std::move(text);
}

uint32_t Sketch::color() const {
    const Shape* const shape = selected();
    return shape && !hides(shape->tool) ? shape->color : m_color;
}

void Sketch::pick() {
    end();
    m_before = m_shapes;
    m_colorBefore = m_color;
    m_action = Action::Pick;
}

void Sketch::setColor(uint32_t color) {
    m_color = color;
    if (m_selected && !hides(m_shapes[*m_selected].tool))
        m_shapes[*m_selected].color = color;
}

void Sketch::end() {
    const Action action = std::exchange(m_action, Action::None);
    if (action == Action::None)
        return;
    if (action == Action::Draw) {
        const std::vector<Point>& points = m_shapes.back().points;
        // A click that drew nothing must not cost an undo.
        if (std::ranges::all_of(points, [&](const Point& point) { return point == points.front(); })) {
            m_shapes = std::move(m_before);
            return;
        }
        // The next line may start on this one.
        if (m_shapes.back().tool != Tool::Pen)
            m_selected = m_shapes.size() - 1;
    }
    if (action == Action::Type && m_shapes[*m_selected].text.find_first_not_of(L" \n") == std::wstring::npos) {
        m_shapes.erase(m_shapes.begin() + ptrdiff_t(*m_selected));
        deselect();
    }
    if (m_shapes != m_before)
        m_history.push_back(std::move(m_before));
}

void Sketch::cancel() {
    if (m_action == Action::None)
        return;
    if (m_action == Action::Draw || m_action == Action::Type)
        deselect();
    if (m_action == Action::Pick)
        m_color = m_colorBefore;
    m_action = Action::None;
    m_shapes = std::move(m_before);
}

void Sketch::remove(size_t index) {
    end();
    m_history.push_back(m_shapes);
    m_shapes.erase(m_shapes.begin() + ptrdiff_t(index));
    deselect();
}

bool Sketch::removeAt(Point picture, double reach) {
    const auto index = shapeAt(picture, reach);
    if (index)
        remove(*index);
    return index.has_value();
}

void Sketch::removeSelected() {
    if (m_selected)
        remove(*m_selected);
}

void Sketch::undo() {
    if (m_action != Action::None) {
        cancel();
    } else if (!m_history.empty()) {
        m_shapes = std::move(m_history.back());
        m_history.pop_back();
        deselect();
    }
}

void Sketch::clear() {
    if (m_shapes.empty() || (m_action != Action::None && m_action != Action::Draw))
        return;
    if (m_action == Action::None) {
        m_history.push_back(std::exchange(m_shapes, {}));
        deselect();
        return;
    }
    m_shapes.erase(m_shapes.begin(), m_shapes.end() - 1);
    std::vector<Point>& points = m_shapes.back().points;
    if (m_shapes.back().tool == Tool::Pen)
        points.erase(points.begin(), points.end() - 1);
}

} // namespace snag
