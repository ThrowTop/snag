// Draws and changes shapes with the mouse, for every mode that has a toolbar.
#pragma once

#include "draw/Sketch.h"
#include "platform/Screen.h"
#include "ui/ColorPicker.h"
#include "ui/Text.h"
#include "ui/Toolbar.h"

namespace snag {

class Drawing {
public:
    explicit Drawing(Tool tool) : m_sketch(tool) {}

    const std::vector<Shape>& shapes() const { return m_sketch.shapes(); }
    Tool tool() const { return m_sketch.tool(); }
    void setTool(Tool tool) { m_sketch.setTool(tool); }
    bool busy() const { return m_sketch.busy(); }

    void place(const Box& monitor, double scale);
    Box toolbarBox() const { return m_toolbar.box(); }
    // Or over what it has opened.
    bool overToolbar(Point window) const {
        return (!busy() || m_sketch.picking()) && (m_toolbar.contains(window) || m_picker.contains(window));
    }
    bool takesPress(Point window, const View& view) const;

    // False when there is nothing to do: the select tool on an empty place.
    bool press(Point window, const View& view);
    void move(Point window, const View& view);
    void release() { m_sketch.end(); }
    // For the right button: stops what the mouse does, closes the colours, or removes what is under it.
    bool dismiss(Point window, const View& view);
    bool key(WPARAM key, bool control);

    HCURSOR cursor(Point window, const View& view, HCURSOR otherwise) const;
    // True when the next picture will differ without any input.
    bool draw(const Pixels& target, Painter& painter, Text& text, const View& view, Point pointer, bool toolbar);

private:
    void run(int button);
    double reach(const View& view) const { return 8 * m_scale / view.zoom; }

    Sketch m_sketch;
    Toolbar m_toolbar;
    ColorPicker m_picker;
    double m_scale = 1;
};

} // namespace snag
