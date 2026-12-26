// Copies the colour of a pixel.
#pragma once

#include "ui/Magnifier.h"
#include "ui/Overlay.h"

namespace snag {

class Color : public Overlay {
public:
    explicit Color(const Options& options) : Overlay(options, Area::AllMonitors) {}

protected:
    void opening() override { m_pointer = toWindow(options().pointer); }
    void draw() override;
    bool handle(UINT message, WPARAM wparam, LPARAM lparam) override;
    HCURSOR cursor() const override { return cross(); }

private:
    void movePointer(LPARAM lparam);
    uint32_t picked() { return picture().pixels.at(int(m_pointer.x), int(m_pointer.y)); }

    Magnifier m_magnifier;
    Point m_pointer;
};

} // namespace snag
