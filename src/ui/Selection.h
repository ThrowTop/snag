// Choosing a window with a click or a region by dragging, with its numbers and the magnifier.
#pragma once

#include "platform/Screen.h"
#include "ui/Magnifier.h"
#include "ui/Text.h"

#include <span>
#include <vector>

namespace snag {

class Selection {
public:
    struct Target {
        Box box; // In our window.
        HWND window = nullptr;
    };

    // Lists the windows on the screen, before there is one of ours.
    void open(const RECT& bounds, POINT pointer);

    void move(Point pointer); // Also from outside our window, while a button is held.
    void press();
    void release() { m_pressed = m_dragged = false; }
    void zoomBy(double notches) { m_magnifier.zoomBy(notches); }

    Point pointer() const { return m_pointer; }
    bool pressed() const { return m_pressed; }
    Target selected() const;
    Target monitor() const { return {monitorAround(m_bounds, m_pointer), windowAt(m_pointer).window}; }
    Target everything() const { return {all(), windowAt(m_pointer).window}; }

    // In this order, with what lies between them.
    void drawArea(const Pixels& frame, double scale) const;
    void drawNumbers(const Pixels& frame, Painter& painter, Text& text, std::span<const Box> obstacles,
        double scale) const; // And the lines through the pointer.
    void drawMagnifier(const Pixels& frame, Painter& painter, Text& text, const Pixels& picture, double scale) const;

private:
    Box all() const { return {0, 0, m_bounds.right - m_bounds.left, m_bounds.bottom - m_bounds.top}; }
    Target windowAt(Point point) const;

    RECT m_bounds{};
    std::vector<VisibleWindow> m_windows;
    Magnifier m_magnifier;
    Point m_pointer, m_anchor;
    bool m_pressed = false;
    bool m_dragged = false; // Far enough to be a region, not a click on a window.
};

std::vector<uint32_t> cutOut(const Pixels& picture, const Box& box);

} // namespace snag
