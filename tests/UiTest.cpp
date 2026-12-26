// The toolbar and its colours with a mouse, without a window, and what a picture with everything on it costs.

#include "Test.h"
#include "ui/Drawing.h"
#include "ui/Magnifier.h"
#include "ui/RegionInfo.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>

using namespace snag;

namespace {

constexpr int Width = 1920, Height = 1080;

struct Screen {
    std::vector<uint32_t> data = std::vector<uint32_t>(size_t(Width) * Height, 0x808080);
    Pixels pixels{data.data(), Width, Height};
    View view{Width, Height, 1, {Width / 2.0, Height / 2.0}};
};

void picking() {
    Screen screen;
    Painter painter;
    Text text;
    Drawing drawing(Tool::Rectangle);
    drawing.place(screen.pixels.box(), 1);
    const auto drag = [&](Point from, Point to) {
        drawing.press(from, screen.view);
        drawing.move(to, screen.view);
        drawing.release();
    };
    drag({300, 500}, {500, 700});
    CHECK(drawing.shapes().size() == 1 && drawing.shapes()[0].color == FirstColor);

    // Below its button; the keys count on after the tools.
    const Box toolbar = drawing.toolbarBox();
    const Point square{toolbar.right - 82.0, toolbar.bottom + 100.0};
    CHECK(!drawing.overToolbar(square) && drawing.key('7', false) && drawing.overToolbar(square));
    // To the top right corner and beyond, then to the top left: the hue of red, then white.
    drag(square, {square.x + 1000, 0});
    CHECK(drawing.shapes().size() == 1 && drawing.shapes()[0].color == 0xff0000);
    drag(square, {0, 0});
    CHECK(drawing.shapes()[0].color == 0xffffff);
    CHECK(drawing.key('8', false) && drawing.shapes()[0].color == 0xff0000);

    // A press elsewhere closes it and draws with the new colour, but with select it does nothing more.
    drag({800, 500}, {900, 600});
    CHECK(!drawing.overToolbar(square) && drawing.shapes().size() == 2 && drawing.shapes()[1].color == 0xffffff);
    drawing.key('1', false);
    drawing.key('7', false);
    CHECK(drawing.takesPress({100, 1000}, screen.view) && drawing.press({100, 1000}, screen.view) && !drawing.busy());
    CHECK(!drawing.takesPress({100, 1000}, screen.view) && !drawing.press({100, 1000}, screen.view));
    drawing.key('7', false);
    CHECK(drawing.dismiss({350, 550}, screen.view) && drawing.shapes().size() == 2 && !drawing.overToolbar(square));
}

void keptGlass() {
    Screen fresh, kept;
    Painter painter;
    StillGlass glass;
    const Box box{5, 20, 300, 70}; // Its shadow reaches over the edge.
    const auto same = [&](uint32_t behind) {
        for (Screen* screen : {&fresh, &kept}) {
            fill(screen->pixels, screen->pixels.box(), 0x808080);
            fill(screen->pixels, {100, 0, 200, 60}, behind);
        }
        paintGlass(fresh.pixels, painter, box, 25, 1);
        glass.paint(kept.pixels, painter, box, 25, 1);
        return fresh.data == kept.data;
    };
    // The shadow is left out below the glass, but not where the glass is partly transparent: at its edge.
    fill(fresh.pixels, fresh.pixels.box(), 0xffffff);
    paintGlass(fresh.pixels, painter, {400, 300, 700, 348}, 24, 1);
    int uneven = 0;
    for (int x = 425; x < 675; ++x)
        uneven =
            std::max(uneven, std::abs(int(fresh.pixels.at(x, 347) & 255) - int(fresh.pixels.at(x + 1, 347) & 255)));
    CHECK(uneven <= 8);
    CHECK(same(0xffffff) && same(0xffffff) && same(0x204060) && same(0x204060));
}

void speed() {
    Screen screen;
    Painter painter;
    Text text;
    Drawing drawing(Tool::Pen);
    drawing.place(screen.pixels.box(), 1);
    const auto measure = [&](const char* what, auto draw) {
        draw(); // The fonts load.
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 100; ++i)
            draw();
        const double time = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::printf("%s: %.2f ms\n", what, time / 100);
    };
    const auto clear = [&] { fill(screen.pixels, screen.pixels.box(), 0x808080); };
    measure("(clearing the screen)", clear);
    const auto toolbar = [&] {
        clear();
        drawing.draw(screen.pixels, painter, text, screen.view, {5, 5}, true);
    };
    measure("toolbar", toolbar);
    drawing.key('7', false);
    measure("toolbar and colours", toolbar);
    measure("region and magnifier", [&] {
        const Point pointer{900, 700};
        const Box obstacles[]{Magnifier::place(screen.pixels.box(), pointer, 1)};
        dimOutside(screen.pixels, {300, 300, 900, 700});
        drawRegionInfo(screen.pixels, painter, text, {300, 300, 900, 700}, {}, screen.pixels.box(), obstacles, 1);
        Magnifier().draw(screen.pixels, painter, text, screen.pixels, screen.pixels.box(), pointer,
            {L"900, 700", L"#808080", 0x808080}, 1);
    });
}

} // namespace

void testUi() {
    picking();
    keptGlass();
    speed();
}
