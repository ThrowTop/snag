// The tools at the top of a monitor, the colour and Undo beside them, each with a number to press.
#pragma once

#include "draw/View.h"
#include "ui/Glass.h"
#include "ui/Text.h"

#include <optional>

namespace snag {

class Toolbar {
public:
    static constexpr int Tools = 6; // In the order of Tool; the others come after them.
    static constexpr int Color = Tools, Undo = Tools + 1;

    void place(const Box& monitor, double scale);
    bool contains(Point window) const {
        return m_tools.contains(window) || m_color.contains(window) || m_undo.contains(window);
    }
    Box box() const { return {m_tools.left, m_tools.top, m_undo.right, m_undo.bottom}; }
    const Box& colorBox() const { return m_color; }
    std::optional<int> buttonAt(Point window) const;
    static std::optional<int> buttonFor(WPARAM key);
    struct State {
        Tool active = Tool::Select;
        uint32_t color = 0;
        bool canUndo = false;
    };
    // True while the mark still glides to the active tool.
    bool draw(const Pixels& target, Painter& painter, Text& text, const State& state, Point pointer);

private:
    Box buttonBox(int index) const;

    Box m_tools, m_color, m_undo;
    StillGlass m_toolsGlass, m_colorGlass, m_undoGlass;
    double m_scale = 1;
    std::optional<Tool> m_active;      // As last drawn.
    double m_mark = 0, m_markFrom = 0; // The mark's place, in buttons.
    ULONGLONG m_glideStart = 0;
};

} // namespace snag
