// Frosted glass, the material of everything that lies over the screen: what is behind it blurred and darkened, a
// bright line inside its edge and a soft shadow.
#pragma once

#include "draw/Painter.h"

#include <vector>

namespace snag {

void paintGlass(const Pixels& target, Painter& painter, const Box& box, double radius, double scale);

// For a piece that stays in its place: painted again only when something behind it has changed.
class StillGlass {
public:
    void paint(const Pixels& target, Painter& painter, const Box& box, double radius, double scale);

private:
    Box m_box;
    double m_radius = 0, m_scale = 0;
    std::vector<uint32_t> m_behind, m_painted;
};

} // namespace snag
