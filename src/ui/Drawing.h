// Draws and changes shapes with the mouse, and types texts, for every mode that has a toolbar.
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
    bool typing() const { return m_sketch.typing(); } // Then Escape is for key() and the letters for type().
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
    void release();
    // For the right button: stops what the mouse does, closes the colours, or removes what is under it.
    bool dismiss(Point window, const View& view);
    bool key(WPARAM key, bool control);
    bool type(wchar_t character, Text& text);

    HCURSOR cursor(Point window, const View& view, HCURSOR otherwise) const;
    // The picture with the shapes, as it is saved.
    void drawPicture(const Pixels& target, Text& text, const View& view, const Pixels& picture);
    // What is needed to change them. True when the next picture will differ without any input.
    bool draw(const Pixels& target, Painter& painter, Text& text, const View& view, Point pointer, bool toolbar);

private:
    void run(int button);
    void drawCaret(const Pixels& target, Painter& painter, Text& text, const View& view) const;
    double reach(const View& view) const { return 8 * m_scale / view.zoom; }

    Sketch m_sketch;
    Toolbar m_toolbar;
    ColorPicker m_picker;
    Renderer m_renderer;
    double m_scale = 1;
    std::optional<Point> m_clicked; // A text, which is edited unless the mouse drags it.
};

} // namespace snag
