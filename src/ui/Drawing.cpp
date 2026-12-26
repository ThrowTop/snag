#include "ui/Drawing.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace snag {

namespace {

constexpr double TextSize = 24, Baseline = 1.08; // The first at 100% scaling; the second for size 1.
constexpr double DragDistance = 4;

// Calls with each line and the left end of its baseline, in the picture.
template <typename Use>
void eachLine(const Shape& shape, Use use) {
    const double size = textSize(shape);
    Point at{shape.points.front().x + TextPadding * size, shape.points.front().y + Baseline * size};
    std::wstring_view rest = shape.text;
    while (true) {
        const size_t end = rest.find(L'\n');
        use(rest.substr(0, end), at);
        if (end == std::wstring_view::npos)
            return;
        rest.remove_prefix(end + 1);
        at.y += TextLine * size;
    }
}

} // namespace

void Drawing::place(const Box& monitor, double scale) {
    m_scale = scale;
    m_toolbar.place(monitor, scale);
    m_picker.place(m_toolbar.colorBox(), monitor, scale);
}

bool Drawing::takesPress(Point window, const View& view) const {
    return busy() || m_picker.isOpen() || overToolbar(window) ||
           m_sketch.grabAt(view.toPicture(window), reach(view)).has_value();
}

void Drawing::run(int button) {
    if (button == Toolbar::Undo) {
        m_sketch.undo();
    } else if (button == Toolbar::Color) {
        m_sketch.end();
        m_picker.toggle();
    } else {
        m_picker.close();
        m_sketch.setTool(Tool(button));
    }
}

bool Drawing::press(Point window, const View& view) {
    if (m_picker.contains(window)) {
        if (m_picker.press(window, m_sketch.color())) {
            m_sketch.pick();
            m_sketch.setColor(m_picker.drag(window));
        }
        return true;
    }
    if (overToolbar(window)) {
        if (const auto button = m_toolbar.buttonAt(window))
            run(*button);
        return true;
    }
    if (m_picker.isOpen()) {
        m_picker.close();
        // A tool draws at once with the new colour. Select would take a screenshot.
        if (m_sketch.tool() == Tool::Select)
            return true;
    }
    const Point at = view.toPicture(window);
    const bool typed = typing();
    m_sketch.end();
    if (const auto grab = m_sketch.grabAt(at, reach(view))) {
        if (tool() == Tool::Text && grab->grip.kind == Grip::Kind::Body)
            m_clicked = window;
        m_sketch.grab(*grab, at);
        return true;
    }
    if (typed)
        return true; // Only ends it. With another one begun, the keys of the tools would type into that.
    if (tool() == Tool::Text) {
        m_sketch.beginText(at, TextSize * m_scale / view.zoom);
        return true;
    }
    if (m_sketch.tool() == Tool::Select) {
        m_sketch.deselect();
        return false;
    }
    m_sketch.begin(at);
    return true;
}

void Drawing::release() {
    const bool click = std::exchange(m_clicked, std::nullopt).has_value();
    if (!busy())
        return;
    if (click) {
        m_sketch.cancel(); // The hand may have moved it a little.
        m_sketch.editText();
    } else {
        m_sketch.end();
    }
}

void Drawing::move(Point window, const View& view) {
    if (m_clicked && std::hypot(window.x - m_clicked->x, window.y - m_clicked->y) > DragDistance * m_scale)
        m_clicked.reset();
    if (m_sketch.picking())
        m_sketch.setColor(m_picker.drag(window));
    else
        m_sketch.extend(view.toPicture(window));
}

bool Drawing::dismiss(Point window, const View& view) {
    if (busy()) {
        m_sketch.cancel();
        return true;
    }
    if (typing()) {
        m_sketch.end();
        return true;
    }
    if (m_picker.isOpen()) {
        m_picker.close();
        return true;
    }
    return !overToolbar(window) && m_sketch.removeAt(view.toPicture(window), reach(view));
}

bool Drawing::key(WPARAM key, bool control) {
    if (typing() && !(control && key == 'Z')) {
        if (key == VK_ESCAPE)
            m_sketch.end();
        return true;
    }
    if (control) {
        if (key != 'Z')
            return false;
        m_sketch.undo();
    } else if (key == 'C') {
        m_sketch.clear();
    } else if (key == VK_DELETE || key == VK_BACK) {
        m_sketch.removeSelected();
    } else if (const auto button = Toolbar::buttonFor(key)) {
        run(*button);
    } else {
        return false;
    }
    return true;
}

bool Drawing::type(wchar_t character, Text& text) {
    if (!typing())
        return false;
    std::wstring typed = m_sketch.selected()->text;
    if (character == L'\b') {
        if (typed.size() >= 2 && IS_SURROGATE_PAIR(typed[typed.size() - 2], typed.back()))
            typed.pop_back();
        if (!typed.empty())
            typed.pop_back();
    } else if (character == L'\r') {
        typed += L'\n';
    } else if (character >= L' ' && character != 0x7f) { // Ctrl+Backspace
        typed += character;
    }
    double width = 0;
    for (size_t from = 0; from <= typed.size();) {
        const size_t end = std::min(typed.find(L'\n', from), typed.size());
        width = std::max(width, text.typedWidth(std::wstring_view(typed).substr(from, end - from)));
        from = end + 1;
    }
    m_sketch.setText(std::move(typed), width);
    return true;
}

HCURSOR Drawing::cursor(Point window, const View& view, HCURSOR otherwise) const {
    if (overToolbar(window))
        return LoadCursorW(nullptr, IDC_ARROW);
    const auto grab = m_sketch.grabAt(view.toPicture(window), reach(view));
    if (!grab)
        return tool() == Tool::Text ? LoadCursorW(nullptr, IDC_IBEAM) : otherwise;
    const Grip& grip = grab->grip;
    const wchar_t* name = IDC_SIZEALL;
    if (grip.kind == Grip::Kind::Side)
        name = grip.y == 0 ? IDC_SIZEWE : grip.x == 0 ? IDC_SIZENS : grip.x == grip.y ? IDC_SIZENWSE : IDC_SIZENESW;
    return LoadCursorW(nullptr, name);
}

void Drawing::drawPicture(const Pixels& target, Text& text, const View& view, const Pixels& picture) {
    m_renderer.draw(view, picture, shapes(), target);
    for (const Shape& shape : shapes())
        if (shape.tool == Tool::Text)
            eachLine(shape, [&](std::wstring_view line, Point at) {
                text.drawTyped(target, line, view.toWindow(at), textSize(shape) * view.zoom, shape.color);
            });
}

void Drawing::drawCaret(const Pixels& target, Painter& painter, Text& text, const View& view) const {
    const Shape& shape = *m_sketch.selected();
    const double size = textSize(shape);
    Point end;
    eachLine(shape, [&](std::wstring_view line, Point at) { end = {at.x + text.typedWidth(line) * size, at.y}; });
    const Point bottom = view.toWindow({end.x, end.y + size * 0.2}), top = view.toWindow({end.x, end.y - size * 0.95});
    painter.begin(target);
    painter.segment({top.x + 1.5 * m_scale, top.y}, {bottom.x + 1.5 * m_scale, bottom.y}, m_scale);
    painter.paint(AccentColor);
}

bool Drawing::draw(const Pixels& target, Painter& painter, Text& text, const View& view, Point pointer, bool toolbar) {
    // Also around a text while it is typed: the box shows that it can be held.
    if (const Shape* shape = m_sketch.selected())
        drawGrips(target, painter, view, *shape, reach(view), m_scale);
    if (typing())
        drawCaret(target, painter, text, view);
    if (!toolbar || (busy() && !m_sketch.picking()))
        return false;
    const bool animating =
        m_toolbar.draw(target, painter, text, {tool(), m_sketch.color(), m_sketch.canUndo()}, pointer);
    m_picker.draw(target, painter, m_sketch.color());
    return animating;
}

} // namespace snag
