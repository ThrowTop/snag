// Copies and saves a region or a window. What is drawn before is in the picture.
#pragma once

#include "ui/Drawing.h"
#include "ui/Overlay.h"
#include "ui/Selection.h"

#include <vector>

namespace snag {

class Shot : public Overlay {
public:
    explicit Shot(const Options& options) : Overlay(options, Area::AllMonitors) {}

protected:
    void opening() override;
    void captured() override { capturePointer(picture(), bounds()); }
    void draw() override;
    bool handle(UINT message, WPARAM wparam, LPARAM lparam) override;
    bool stepBack() override;
    HCURSOR cursor() const override;

private:
    bool selecting() const; // A press would begin a selection.
    void finish(const Selection::Target& target);

    View m_view;
    Renderer m_renderer;
    Drawing m_drawing{Tool::Select};
    Selection m_selection;
    std::vector<uint8_t> m_png; // For the clipboard, which may ask for it later.
};

} // namespace snag
