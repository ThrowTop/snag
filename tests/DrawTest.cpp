// The view's geometry, what is drawn, and the shapes a sketch keeps.

#include "Test.h"
#include "draw/Color.h"
#include "draw/Sketch.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace snag;

namespace {

bool near(double a, double b) { return std::abs(a - b) < 1e-6; }

View viewOf(int width, int height, double notches) {
    View view{width, height, 1, {}};
    view.lookAt({width / 2.0, height / 2.0});
    view.zoomBy(notches, {width / 2.0, height / 2.0});
    return view;
}

void geometry() {
    View view = viewOf(1920, 1080, 5);
    CHECK(near(view.zoom, std::pow(1.15, 5)));

    const Point anchor{700, 300};
    const Point before = view.toPicture(anchor);
    view.zoomBy(3, anchor);
    CHECK(near(view.toPicture(anchor).x, before.x) && near(view.toPicture(anchor).y, before.y));
    const Point back = view.toWindow(view.toPicture(anchor));
    CHECK(near(back.x, anchor.x) && near(back.y, anchor.y));

    const double x = view.center.x;
    view.pan(10, 0);
    CHECK(near(view.center.x, x + 10 / view.zoom));

    view.pan(-1e6, -1e6);
    CHECK(near(view.toPicture({0, 0}).x, 0) && near(view.toPicture({0, 0}).y, 0));
    view.pan(1e6, 1e6);
    CHECK(near(view.toPicture({1920, 1080}).x, 1920) && near(view.toPicture({1920, 1080}).y, 1080));

    view.zoomBy(1000, anchor);
    CHECK(near(view.zoom, 32));
    view.zoomBy(-1000, anchor);
    CHECK(near(view.zoom, 1) && near(view.center.x, 960) && near(view.center.y, 540));
}

void pictures() {
    constexpr int width = 64, height = 48;
    const auto of = [](std::vector<uint32_t>& data) { return Pixels{data.data(), width, height}; };
    std::vector<uint32_t> picture(width * height), pixels(width * height);
    for (size_t i = 0; i < picture.size(); ++i) {
        picture[i] = uint32_t(i);
    }
    Renderer renderer;
    View view = viewOf(width, height, 0);
    renderer.draw(view, of(picture), {}, of(pixels));
    CHECK(pixels == picture);

    view.zoom = 4;
    view.lookAt({0, 0});
    renderer.draw(view, of(picture), {}, of(pixels));
    bool squares = true;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            squares = squares && pixels[size_t(y * width + x)] == picture[size_t(y / 4 * width + x / 4)];
        }
    }
    CHECK(squares);

    std::vector<uint32_t> white(width * height, 0xffffff);
    view = viewOf(width, height, 0);
    const std::vector<Shape> line{{Tool::Pen, {{10, 20}, {50, 20}}}};
    renderer.draw(view, of(white), line, of(pixels));
    const auto at = [&](int x, int y) { return pixels[size_t(y * width + x)]; };
    CHECK(at(30, 18) == 0xff0000 && at(30, 21) == 0xff0000); // Four pixels thick.
    CHECK(at(30, 17) == 0xffffff && at(30, 22) == 0xffffff);
    CHECK(at(5, 20) == 0xffffff && at(55, 20) == 0xffffff);

    // Many small steps look the same as one long one, soft edges included.
    std::vector<Shape> diagonal{{Tool::Pen, {{5, 5}, {45, 35}}}}, steps(1);
    for (int i = 0; i <= 400; ++i) {
        steps[0].points.push_back({5 + i * 0.1, 5 + i * 0.075});
    }
    std::vector<uint32_t> longLine(pixels.size());
    renderer.draw(view, of(white), diagonal, of(longLine));
    renderer.draw(view, of(white), steps, of(pixels));
    int worst = 0;
    for (size_t i = 0; i < pixels.size(); ++i) {
        worst = std::max(worst, std::abs(int(pixels[i] & 255) - int(longLine[i] & 255)));
    }
    CHECK(worst <= 1);

    // Lines far outside and single points draw nothing and break nothing.
    renderer.draw(view, of(white), {{Tool::Pen, {{-1e7, -1e7}, {-1e6, 1e7}}}, {Tool::Pen, {{20, 20}}}}, of(pixels));
    CHECK(pixels == white);
}

void shapes() {
    constexpr int width = 96, height = 96;
    std::vector<uint32_t> picture(width * height), data(picture.size());
    for (size_t i = 0; i < picture.size(); ++i)
        picture[i] = i % 2 ? 0xffffff : 0;
    const Pixels in{picture.data(), width, height}, out{data.data(), width, height};
    Renderer renderer;
    const View view = viewOf(width, height, 0);

    // Dragged from the bottom right on purpose.
    renderer.draw(view, in, {{Tool::Rectangle, {{80, 70}, {10, 20}}}}, out);
    CHECK(out.at(10, 40) == 0xff0000 && out.at(79, 40) == 0xff0000 && out.at(40, 20) == 0xff0000);
    CHECK(out.at(40, 45) == in.at(40, 45) && out.at(5, 40) == in.at(5, 40));

    renderer.draw(view, in, {{Tool::Arrow, {{10, 50}, {80, 50}}}}, out);
    CHECK(out.at(20, 50) == 0xff0000 && out.at(20, 55) == in.at(20, 55));
    CHECK(out.at(64, 55) == 0xff0000 && out.at(64, 44) == 0xff0000); // The head is wider than the line.
    CHECK(out.at(82, 50) == in.at(82, 50));

    // Every touched pixel is hidden, none outside, and a line stays above it.
    renderer.draw(view, in, {{Tool::Pen, {{30, 40}, {60, 40}}}, {Tool::Pixelate, {{20.5, 30}, {70, 60}}}}, out);
    bool hidden = true, kept = true;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const bool inside = x >= 20 && x < 70 && y >= 30 && y < 60;
            const uint32_t pixel = out.at(x, y);
            if (inside && std::abs(y - 40) > 4)
                hidden = hidden && pixel == 0x7f7f7f;
            else if (!inside)
                kept = kept && pixel == in.at(x, y);
        }
    }
    CHECK(hidden && kept && out.at(45, 40) == 0xff0000);

    // Black is black for every colour, also where a pixelated area placed later overlaps it; each line has its own.
    renderer.draw(view, in,
        {{Tool::Redact, {{70, 60}, {20.5, 30}}, 0x00ff00}, {Tool::Pixelate, {{10, 30}, {50, 60}}},
            {Tool::Pen, {{30, 40}, {60, 40}}, 0x00ff00}, {Tool::Pen, {{30, 52}, {60, 52}}, 0x0000ff}},
        out);
    bool black = true;
    for (int y = 30; y < 60; ++y)
        for (int x = 20; x < 70; ++x)
            black = black && (std::abs(y - 40) <= 4 || std::abs(y - 52) <= 4 || out.at(x, y) == 0);
    CHECK(black && out.at(19, 45) == 0x7f7f7f && out.at(70, 45) == in.at(70, 45));
    CHECK(out.at(45, 40) == 0x00ff00 && out.at(45, 52) == 0x0000ff);

    dimOutside(in, {10, 10, 20, 20});
    CHECK(in.at(11, 10) == 0xffffff && in.at(9, 10) == 0xcccccc && in.at(21, 19) == 0xcccccc);

    // Partly and fully outside must not write outside.
    Painter painter;
    painter.begin(out);
    painter.rounded({-50, -50, 300, 20}, 8);
    painter.ring({0, 95}, 40, 2);
    painter.triangle({-200, -5}, {90, 500}, {95, 95});
    painter.paint(0x00ff00);
    fill(out, {-10, 90, 400, 400}, 0x123456);
    CHECK(out.at(0, 0) == 0x00ff00 && out.at(95, 95) == 0x123456);
}

void sketch() {
    Sketch sketch(Tool::Pen);
    sketch.begin({1, 1});
    sketch.end();
    CHECK(sketch.shapes().empty()); // A click draws nothing.
    sketch.begin({1, 1});
    sketch.extend({2, 2});
    sketch.extend({3, 3});
    sketch.clear(); // Goes on from here.
    sketch.extend({4, 4});
    sketch.end();
    CHECK(sketch.shapes().size() == 1 && sketch.shapes()[0].points.size() == 2);
    CHECK(near(sketch.shapes()[0].points[0].x, 3));
    sketch.setTool(Tool::Arrow);
    sketch.begin({1, 1});
    sketch.extend({2, 2});
    sketch.extend({9, 9});
    sketch.end();
    CHECK(sketch.shapes().size() == 2 && sketch.shapes()[1].points.size() == 2);
    CHECK(near(sketch.shapes()[1].points[1].x, 9));
    sketch.undo();
    CHECK(sketch.shapes().size() == 1 && sketch.shapes()[0].tool == Tool::Pen);
    sketch.undo();
    sketch.undo();
    sketch.extend({5, 5});
    CHECK(sketch.shapes().empty() && !sketch.canUndo());
}

void changes() {
    Sketch sketch(Tool::Pixelate);
    const auto drag = [&](Point from, Point to) {
        const auto grab = sketch.grabAt(from, 8);
        if (grab)
            sketch.grab(*grab, from);
        else
            sketch.begin(from);
        sketch.extend(to);
        sketch.end();
    };
    const auto is = [&](size_t index, Point from, Point to) {
        const std::vector<Point>& points = sketch.shapes()[index].points;
        return near(points.front().x, from.x) && near(points.front().y, from.y) && near(points.back().x, to.x) &&
               near(points.back().y, to.y);
    };
    drag({100, 100}, {300, 200});
    drag({200, 130}, {210, 150}); // Just placed: held anywhere inside, with the tool still on.
    CHECK(sketch.shapes().size() == 1 && is(0, {110, 120}, {310, 220}));
    drag({310, 220}, {410, 320}); // A corner, then a side, then a corner across the opposite one.
    CHECK(is(0, {110, 120}, {410, 320}));
    drag({110, 220}, {60, 500});
    CHECK(is(0, {60, 120}, {410, 320}));
    drag({60, 120}, {500, 400});
    CHECK(is(0, {500, 400}, {410, 320}));
    for (int i = 0; i < 4; ++i)
        sketch.undo();
    CHECK(is(0, {100, 100}, {300, 200}));

    sketch.setTool(Tool::Arrow);
    drag({150, 150}, {250, 150}); // Another tool draws on top of it.
    CHECK(sketch.shapes().size() == 2);
    drag({250, 150}, {250, 180}); // One end.
    CHECK(is(1, {150, 150}, {250, 180}));

    sketch.setTool(Tool::Pen);
    drag({400, 400}, {450, 400});
    drag({450, 400}, {450, 450}); // The next line may start on the last one.
    CHECK(sketch.shapes().size() == 4);

    sketch.setTool(Tool::Select);
    drag({425, 400}, {425, 410});
    CHECK(is(2, {400, 410}, {450, 410}));
    CHECK(!sketch.grabAt({600, 600}, 8));

    // Above the pixelated area the arrow is hit first; removing can be undone.
    CHECK(sketch.removeAt({200, 165}, 8) && sketch.shapes().size() == 3);
    CHECK(sketch.removeAt({200, 165}, 8) && sketch.shapes().size() == 2 && !sketch.removeAt({200, 165}, 8));
    sketch.undo();
    sketch.undo();
    CHECK(sketch.shapes().size() == 4 && sketch.shapes()[1].tool == Tool::Arrow);
    sketch.clear();
    CHECK(sketch.shapes().empty());
    sketch.undo();
    CHECK(sketch.shapes().size() == 4);

    // Held and then dropped: as if nothing happened.
    sketch.grab(*sketch.grabAt({120, 180}, 8), {120, 180});
    sketch.extend({500, 500});
    sketch.cancel();
    CHECK(is(0, {100, 100}, {300, 200}));
}

void boxes() {
    Sketch sketch(Tool::Rectangle);
    const auto place = [&](Tool tool, Point from, Point to) {
        sketch.setTool(tool);
        sketch.begin(from);
        sketch.extend(to);
        sketch.end();
    };
    const auto shapeAt = [&](Point point) {
        const auto grab = sketch.grabAt(point, 8);
        return grab ? int(grab->shape) : -1;
    };
    place(Tool::Redact, {150, 150}, {250, 250});
    place(Tool::Arrow, {120, 300}, {380, 300});
    place(Tool::Rectangle, {100, 100}, {400, 400});
    CHECK(shapeAt({350, 200}) == 2); // Just placed: anywhere inside.
    sketch.setTool(Tool::Select);
    CHECK(shapeAt({350, 200}) == 2 && shapeAt({200, 200}) == 0 && shapeAt({200, 303}) == 1);
    CHECK(shapeAt({420, 200}) == -1);
    // What lies inside stays within reach while the outer one is selected.
    sketch.grab(*sketch.grabAt({350, 200}, 8), {350, 200});
    sketch.end();
    CHECK(sketch.selected() == &sketch.shapes()[2] && shapeAt({200, 200}) == 0);
}

void colors() {
    bool same = true;
    for (uint32_t color = 0; color < 0x1000000; color += 251)
        same = same && rgbOf(hsbOf(color, {})) == color;
    CHECK(same && rgbOf({0, 1, 1}) == 0xff0000 && rgbOf({1, 1, 1}) == 0xff0000);
    const Hsb black = hsbOf(0, {0.6, 0.5, 1}), grey = hsbOf(0x808080, {0.6, 0.5, 1});
    CHECK(near(black.hue, 0.6) && near(black.saturation, 0.5) && near(grey.hue, 0.6) && near(grey.saturation, 0));

    Sketch sketch(Tool::Rectangle);
    sketch.setColor(0x00ff00);
    sketch.begin({10, 10});
    sketch.extend({90, 90});
    sketch.end();
    CHECK(sketch.shapes()[0].color == 0x00ff00);
    // One drag through the colours is one undo, and cancelling leaves everything as it was.
    sketch.pick();
    sketch.setColor(0x111111);
    sketch.setColor(0x0000ff);
    sketch.end();
    CHECK(sketch.shapes()[0].color == 0x0000ff && sketch.color() == 0x0000ff);
    sketch.pick();
    sketch.setColor(0x111111);
    sketch.clear();
    sketch.cancel();
    CHECK(sketch.shapes().size() == 1 && sketch.shapes()[0].color == 0x0000ff && sketch.color() == 0x0000ff);
    sketch.undo();
    CHECK(sketch.shapes().size() == 1 && sketch.shapes()[0].color == 0x00ff00);
    // Nothing selected: only the next one gets it, and there is nothing to undo.
    sketch.pick();
    sketch.setColor(0xffffff);
    sketch.end();
    CHECK(sketch.shapes()[0].color == 0x00ff00 && sketch.color() == 0xffffff);
    sketch.undo();
    CHECK(sketch.shapes().empty() && !sketch.canUndo());
}

void speed() {
    constexpr int width = 1920, height = 1080;
    const auto of = [](std::vector<uint32_t>& data) { return Pixels{data.data(), width, height}; };
    std::vector<uint32_t> picture(width * height, 0x808080);
    std::vector<uint32_t> pixels(picture.size());
    std::vector<Shape> strokes(1);
    for (int i = 0; i < 5000; ++i) {
        strokes[0].points.push_back({960 + std::cos(i * 0.01) * i * 0.1, 540 + std::sin(i * 0.01) * i * 0.1});
    }
    Renderer renderer;
    const View view = viewOf(width, height, 5);
    const auto measure = [&](const std::vector<Shape>& lines) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 50; ++i) {
            renderer.draw(view, of(picture), lines, of(pixels));
        }
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 50;
    };
    std::printf("1920x1080: %.2f ms a picture, %.2f ms with 5000 points drawn\n", measure({}), measure(strokes));
}

} // namespace

void testDraw() {
    geometry();
    pictures();
    shapes();
    sketch();
    changes();
    boxes();
    colors();
    speed();
}
