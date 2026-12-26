// The shapes drawn so far, the tool for the next one, and changing them afterwards. No Windows in here.
#pragma once

#include "draw/View.h"

#include <optional>
#include <vector>

namespace snag {

// What of a shape the mouse holds: all of it, one of the ends of an arrow, or a side or corner of the box around it.
struct Grip {
    enum class Kind { Body, End, Side };
    Kind kind = Kind::Body;
    int x = 0, y = 0; // Of a side: -1, 0 or 1, from the middle. Of an end: x is the point's index.
    Point at;
};

struct Grab {
    size_t shape = 0;
    Grip grip;
};

class Sketch {
public:
    explicit Sketch(Tool tool) : m_tool(tool) {}

    Tool tool() const { return m_tool; }
    void setTool(Tool tool);
    const std::vector<Shape>& shapes() const { return m_shapes; }
    uint32_t color() const; // Of the selected lines, otherwise of the next ones.
    const Shape* selected() const { return m_selected ? &m_shapes[*m_selected] : nullptr; }
    void deselect() { m_selected.reset(); }
    // The mouse draws, changes a shape or picks a colour.
    bool busy() const { return m_action != Action::None && m_action != Action::Type; }
    bool typing() const { return m_action == Action::Type; } // Into the selected text.
    bool picking() const { return m_action == Action::Pick; }
    bool canUndo() const { return m_action != Action::None || !m_history.empty(); }

    // What a press there would hold. While drawing only the shape just placed, so shapes can still start on others; the
    // text tool holds every text.
    std::optional<Grab> grabAt(Point picture, double reach) const;

    void begin(Point picture);
    void grab(const Grab& grab, Point picture);
    void extend(Point picture);
    void beginText(Point picture, double size);    // From the left, around the middle of the line.
    void editText();                               // The selected one.
    void setText(std::wstring text, double width); // The width is for size 1.
    void pick();                                   // Until end(), all setColor() are one change.
    void setColor(uint32_t color);
    void end();
    void cancel();

    bool removeAt(Point picture, double reach);
    void removeSelected();
    void undo();
    void clear(); // A line being drawn goes on from here.

private:
    enum class Action { None, Draw, Change, Type, Pick };
    void remove(size_t index);
    std::optional<size_t> shapeAt(Point picture, double reach) const;

    std::vector<Shape> m_shapes;
    std::vector<std::vector<Shape>> m_history; // Before each change.
    std::vector<Shape> m_before;               // The current action.
    std::optional<size_t> m_selected;
    Tool m_tool;
    uint32_t m_color = FirstColor, m_colorBefore = FirstColor;
    Action m_action = Action::None;
    Grip m_grip;
    Point m_from; // Where the grab began.
};

std::vector<Grip> gripsOf(const Shape& shape, double reach);
void drawGrips(
    const Pixels& target, Painter& painter, const View& view, const Shape& shape, double reach, double scale);

} // namespace snag
