// Magnifies the monitor under the pointer and lets you draw on it.
#pragma once

#include "ui/Drawing.h"
#include "ui/Overlay.h"

namespace snag {

class Zoom : public Overlay {
public:
    explicit Zoom(const Options& options) : Overlay(options, Area::Monitor) {}

protected:
    void opening() override;
    void draw() override;
    bool handle(UINT message, WPARAM wparam, LPARAM lparam) override;
    bool stepBack() override;
    HCURSOR cursor() const override;
    void closing() override;

private:
    void setDrawMode(bool draw);
    void holdPointer(bool hold);
    void onRawInput(HRAWINPUT handle);
    void onKey(WPARAM key);

    View m_view;
    Renderer m_renderer;
    Drawing m_drawing{Tool::Pen};
    Point m_pointer;         // Only known in draw mode.
    bool m_panning = false;  // The select tool drags the view.
    bool m_drawMode = false; // Otherwise the mouse moves the view.
};

} // namespace snag
