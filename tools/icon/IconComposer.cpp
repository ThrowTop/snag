// snag's icon. A colour pass on the left and the white silhouette of the tile on the right, both on black, captured from
// its own window into capture.png. package.ps1 makes the icon of it. As in the owner's rgb and beam.
#include "aui.h"

using namespace aui;

namespace {

constexpr CGFloat TileSize = 352, PassWidth = 400, Middle = TileSize / 2;
constexpr RoundedRectangle Tile{76, RoundedCornerStyle::Continuous};
constexpr Color Red{1.0f, 0.23f, 0.19f};

// The four corners of a selection.
void corners() {
    constexpr CGFloat Half = 108, Arm = 62, Radius = 40;
    Path([](Path& path) {
        for (const CGFloat x : {-1.0f, 1.0f}) {
            for (const CGFloat y : {-1.0f, 1.0f}) {
                const auto at = [&](CGFloat inX, CGFloat inY) {
                    return CGPoint{Middle + x * (Half - inX), Middle + y * (Half - inY)};
                };
                path.move(at(0, Arm));
                path.addLine(at(0, Radius));
                path.addCurve(at(Radius, 0), at(0, Radius * 0.4f), at(Radius * 0.4f, 0));
                path.addLine(at(Arm, 0));
            }
        }
    }).stroke(Color::White, {.lineWidth = 24, .lineCap = CGLineCap::Round, .lineJoin = CGLineJoin::Round});
}

// An S, drawn with snag's red pen.
void letter() {
    Path([](Path& path) {
        path.move({232, 132});
        path.addCurve({140, 150}, {206, 106}, {140, 108});
        path.addCurve({212, 202}, {140, 186}, {212, 166});
        path.addCurve({120, 220}, {212, 244}, {146, 246});
    }).stroke(Red, {.lineWidth = 25, .lineCap = CGLineCap::Round, .lineJoin = CGLineJoin::Round});
}

void iconTile() {
    ZStack([] {
        Tile.fill(
            LinearGradient(Color{0.17f, 0.18f, 0.21f}, Color{0.04f, 0.04f, 0.055f}, UnitPoint::Top, UnitPoint::Bottom));
        corners();
        ZStack([] { letter(); }).frame({.width = TileSize, .height = TileSize}).shadow(Red.withOpacity(0.8f), 18, 0, 0);
        Tile.strokeBorder(Color::White.withOpacity(0.13f), 2.5f);
    }).frame({.width = TileSize, .height = TileSize});
}

struct IconComposer : App<IconComposer> {
    void body() {
        WindowGroup("snag icon composer",
            [] {
                HStack({.spacing = 0},
                    [] {
                        ZStack([] { iconTile(); }).frame({.width = PassWidth});
                        Tile.fill(Color::White)
                            .frame({.width = TileSize, .height = TileSize})
                            .frame({.width = PassWidth});
                    })
                    .frame({.maxWidth = infinity, .maxHeight = infinity})
                    .background(Color::Black)
                    .ignoresSafeArea()
                    .onAppear([] {
                        DispatchQueue::main.asyncAfter(
                            DispatchTime::now() + 0.5, [] { WindowDiagnostics::capture("capture.png"); });
                        DispatchQueue::main.asyncAfter(DispatchTime::now() + 1.5, [] { NSApplication::terminate(); });
                    });
            })
            .defaultSize(2 * PassWidth, 408)
            .windowStyle(WindowStyle::HiddenTitleBar)
            .preferredColorScheme(ColorScheme::Dark);
    }
};

} // namespace

int main() { return IconComposer::main(); }
