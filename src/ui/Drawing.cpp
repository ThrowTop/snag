#include "ui/Drawing.h"

namespace snag {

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
    if (const auto grab = m_sketch.grabAt(at, reach(view))) {
        m_sketch.grab(*grab, at);
        return true;
    }
    if (m_sketch.tool() == Tool::Select) {
        m_sketch.deselect();
        return false;
    }
    m_sketch.begin(at);
    return true;
}

void Drawing::move(Point window, const View& view) {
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
    if (m_picker.isOpen()) {
        m_picker.close();
        return true;
    }
    return !overToolbar(window) && m_sketch.removeAt(view.toPicture(window), reach(view));
}

bool Drawing::key(WPARAM key, bool control) {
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

HCURSOR Drawing::cursor(Point window, const View& view, HCURSOR otherwise) const {
    if (overToolbar(window))
        return LoadCursorW(nullptr, IDC_ARROW);
    const auto grab = m_sketch.grabAt(view.toPicture(window), reach(view));
    if (!grab)
        return otherwise;
    const Grip& grip = grab->grip;
    const wchar_t* name = IDC_SIZEALL;
    if (grip.kind == Grip::Kind::Side)
        name = grip.y == 0 ? IDC_SIZEWE : grip.x == 0 ? IDC_SIZENS : grip.x == grip.y ? IDC_SIZENWSE : IDC_SIZENESW;
    return LoadCursorW(nullptr, name);
}

bool Drawing::draw(const Pixels& target, Painter& painter, Text& text, const View& view, Point pointer, bool toolbar) {
    if (const Shape* shape = m_sketch.selected())
        drawGrips(target, painter, view, *shape, reach(view), m_scale);
    if (!toolbar || (busy() && !m_sketch.picking()))
        return false;
    const bool animating =
        m_toolbar.draw(target, painter, text, {tool(), m_sketch.color(), m_sketch.canUndo()}, pointer);
    m_picker.draw(target, painter, m_sketch.color());
    return animating;
}

} // namespace snag
