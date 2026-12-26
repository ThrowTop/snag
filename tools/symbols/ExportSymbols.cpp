// Writes SF Symbols as one column of square cells into a grey picture, drawn by AppleUIKit's CPU path. A cell is 96
// pixels for 1.6 times the point size, so the symbols keep their sizes to each other. Run by export.ps1.

#include "assets/assets.h"
#include "base/string.h"
#include "platform/platform.h"
#include "symbols/symbols.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace aui;
using namespace aui::detail;

namespace {

std::vector<unsigned char> catalog;

} // namespace

// AppleUIKit's own is a table of files in its library, with only the symbols it uses.
aui::detail::Asset aui::detail::assetFind(Str) { return {catalog.data(), catalog.size()}; }

// One thread; the real one comes with all of the window code.
void aui::detail::Mutex::lock() {}
void aui::detail::Mutex::unlock() {}

int main(int count, char** arguments) {
    constexpr int Cell = 96;
    constexpr float PointSize = Cell / 1.6f;
    if (count < 4)
        return 2; // <catalog> <picture> <name>...
    if (FILE* file = std::fopen(arguments[1], "rb")) {
        std::fseek(file, 0, SEEK_END);
        catalog.resize(size_t(std::ftell(file)));
        std::rewind(file);
        if (std::fread(catalog.data(), 1, catalog.size(), file) != catalog.size())
            return 1;
        std::fclose(file);
    }
    std::vector<unsigned char> cells;
    for (int i = 3; i < count; ++i) {
        const Str name = strFromCString(arguments[i]);
        const SymbolRecord* record = symbolFind(name);
        const SymbolVariant* variant = record ? symbolVariant(record, symbolWeightCode(400), 2) : nullptr;
        if (!variant) {
            std::fprintf(stderr, "%s is not in AppleUIKit's catalog\n", arguments[i]);
            return 1;
        }
        // The rasterizer fits a symbol into the square it gets: ask for the square of our point size.
        const Vec2 frame = symbolFrameSize(*variant, PointSize);
        const int side = int(std::lround(std::fmax(frame.x, frame.y)));
        const Rgba white[3] = {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}};
        std::vector<unsigned char> pixels(size_t(side) * size_t(side) * 4);
        if (side > Cell || !symbolRasterize(name, SymbolRenderingMode::Monochrome, white, true, side, pixels.data())) {
            std::fprintf(stderr, "%s does not fit (%d pixels)\n", arguments[i], side);
            return 1;
        }
        const int margin = (Cell - side) / 2;
        for (int y = 0; y < Cell; ++y) {
            for (int x = 0; x < Cell; ++x) {
                const int column = x - margin, row = y - margin;
                const bool inside = column >= 0 && column < side && row >= 0 && row < side;
                cells.push_back(inside ? pixels[size_t(row * side + column) * 4 + 3] : 0);
            }
        }
    }
    FILE* file = std::fopen(arguments[2], "wb");
    if (!file)
        return 1;
    // The header's length is fixed, so the program can skip it.
    std::fprintf(file, "P5\n%4d %4d 255\n", Cell, Cell * (count - 3));
    std::fwrite(cells.data(), 1, cells.size(), file);
    return std::fclose(file) == 0 ? 0 : 1;
}
