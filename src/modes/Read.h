// Copies the text in a region or a window.
#pragma once

#include "ui/Overlay.h"
#include "ui/Selection.h"

namespace snag {

class Read : public Overlay {
public:
    explicit Read(const Options& options) : Overlay(options, Area::AllMonitors) {}

protected:
    void opening() override { m_selection.open(bounds(), options().pointer); }
    void draw() override;
    bool handle(UINT message, WPARAM wparam, LPARAM lparam) override;
    bool stepBack() override;
    HCURSOR cursor() const override { return cross(); }

private:
    void finish(const Box& box);

    Selection m_selection;
};

} // namespace snag
