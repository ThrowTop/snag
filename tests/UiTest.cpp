// The toolbar and its colours with a mouse, without a window, and what a picture with everything on it costs.

#include "Test.h"
#include "ui/Drawing.h"
#include "ui/Magnifier.h"
#include "ui/RegionInfo.h"

#include <algorithm>
#include <chrono>
#include <cmath>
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
    CHECK(!drawing.overToolbar(square) && drawing.key('8', false) && drawing.overToolbar(square));
    // To the top right corner and beyond, then to the top left: the hue of red, then white.
    drag(square, {square.x + 1000, 0});
    CHECK(drawing.shapes().size() == 1 && drawing.shapes()[0].color == 0xff0000);
    drag(square, {0, 0});
    CHECK(drawing.shapes()[0].color == 0xffffff);
    CHECK(drawing.key('9', false) && drawing.shapes()[0].color == 0xff0000);

    // A press elsewhere closes it and draws with the new colour, but with select it does nothing more.
    drag({800, 500}, {900, 600});
    CHECK(!drawing.overToolbar(square) && drawing.shapes().size() == 2 && drawing.shapes()[1].color == 0xffffff);
    drawing.key('1', false);
    drawing.key('8', false);
    CHECK(drawing.takesPress({100, 1000}, screen.view) && drawing.press({100, 1000}, screen.view) && !drawing.busy());
    CHECK(!drawing.takesPress({100, 1000}, screen.view) && !drawing.press({100, 1000}, screen.view));
    drawing.key('8', false);
    CHECK(drawing.dismiss({350, 550}, screen.view) && drawing.shapes().size() == 2 && !drawing.overToolbar(square));
}

void typing() {
    Screen screen;
    Painter painter;
    Text text;
    Drawing drawing(Tool::Pen);
    drawing.place(screen.pixels.box(), 1);
    const auto click = [&](Point at) {
        drawing.press(at, screen.view);
        drawing.release();
    };
    const auto type = [&](std::wstring_view letters) {
        for (const wchar_t letter : letters)
            drawing.type(letter, text);
    };
    const auto corner = [&](size_t point) { return drawing.shapes()[0].points[point]; };

    CHECK(!drawing.type(L'x', text) && drawing.key('7', false) && drawing.tool() == Tool::Text);
    click({300, 500});
    CHECK(drawing.typing() && !drawing.busy());
    type(L"C17x\b\rlonger line");
    // The keys of the tools are letters now.
    CHECK(drawing.key('1', false) && drawing.key('C', false) && drawing.key(VK_BACK, false) && drawing.typing());
    CHECK(drawing.shapes().size() == 1 && drawing.shapes()[0].text == L"C17\nlonger line");
    CHECK(std::abs(corner(0).x - 300 + 24 * TextPadding) < 0.01 && corner(1).x > 400 &&
          std::abs(corner(1).y - corner(0).y - 2 * 24 * TextLine) < 0.01);

    // Escape ends it, and so does a click elsewhere, which begins nothing. An empty one leaves nothing to undo.
    CHECK(drawing.key(VK_ESCAPE, false) && !drawing.typing() && !drawing.key(VK_ESCAPE, false));
    click({1000, 800});
    CHECK(drawing.typing());
    type(L" ");
    click({1200, 900});
    CHECK(!drawing.typing() && drawing.shapes().size() == 1);

    // A click edits it, a drag moves it, a corner makes it larger in proportion.
    click({350, 510});
    type(L"!");
    CHECK(drawing.typing() && drawing.shapes()[0].text == L"C17\nlonger line!");
    const Point before = corner(0);
    const double width = corner(1).x - corner(0).x, height = corner(1).y - corner(0).y;
    drawing.press({350, 510}, screen.view);
    drawing.move({450, 560}, screen.view);
    drawing.release();
    CHECK(!drawing.typing() && corner(0).x == before.x + 100 && corner(0).y == before.y + 50);
    const Point held = corner(1);
    drawing.press(held, screen.view);
    drawing.move({held.x + width, held.y + height}, screen.view);
    drawing.release();
    CHECK(
        std::abs(textSize(drawing.shapes()[0]) - 48) < 0.01 && std::abs(corner(1).x - corner(0).x - 2 * width) < 0.01);
    drawing.press(corner(1), screen.view);
    drawing.move({0, 0}, screen.view); // Never mirrored.
    drawing.release();
    CHECK(std::abs(textSize(drawing.shapes()[0]) - 6) < 0.01 && corner(0).x == before.x + 100);
    // Back over the two sizes, the move, the edit and the text itself.
    for (int i = 0; i < 4; ++i)
        drawing.key('9', false);
    CHECK(drawing.shapes()[0].text == L"C17\nlonger line" && corner(0) == before);
    drawing.key('9', false);
    CHECK(drawing.shapes().empty());

    // Drawn inside its box, and as wide in every zoom as it was measured.
    click({960, 540});
    type(L"HHHHHHHHHH");
    drawing.key(VK_ESCAPE, false);
    const double measured = corner(1).x - corner(0).x - 2 * 24 * TextPadding;
    std::vector<uint32_t> target(screen.data.size());
    const Pixels out{target.data(), Width, Height};
    for (const double zoom : {1.0, 1.7, 3.0, 5.5}) {
        View view = screen.view;
        view.zoom = zoom;
        view.lookAt({960 + measured / 2, 540});
        drawing.drawPicture(out, text, view, screen.pixels);
        Box ink{Width, Height, 0, 0};
        for (int y = 0; y < Height; ++y)
            for (int x = 0; x < Width; ++x)
                if (out.at(x, y) == FirstColor)
                    ink = {std::min(ink.left, x), std::min(ink.top, y), std::max(ink.right, x + 1),
                        std::max(ink.bottom, y + 1)};
        const Point from = view.toWindow(corner(0)), to = view.toWindow(corner(1));
        CHECK(ink.left >= from.x && ink.right <= to.x && ink.top >= from.y && ink.bottom <= to.y);
        CHECK(ink.width() > (measured - 6) * zoom && std::abs((ink.top + ink.bottom) / 2.0 - Height / 2.0) < 3 * zoom);
    }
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
    drawing.key('8', false);
    measure("toolbar and colours", toolbar);
    drawing.key('7', false);
    drawing.press({200, 540}, screen.view);
    for (const wchar_t letter : std::wstring_view(L"A sentence of about the usual length, typed onto the picture"))
        drawing.type(letter, text);
    std::vector<uint32_t> target(screen.data.size());
    for (const double zoom : {1.0, 4.0, 32.0}) {
        View view = screen.view;
        view.zoom = zoom;
        view.lookAt({300, 540});
        measure(zoom == 1   ? "picture with text"
                : zoom == 4 ? "at 4x"
                            : "at 32x",
            [&] { drawing.drawPicture({target.data(), Width, Height}, text, view, screen.pixels); });
    }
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
    typing();
    keptGlass();
    speed();
}
