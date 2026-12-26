// The toolbar for README.md, drawn large by its own code: `./dev.ps1 -Task picture`.

#include "platform/Output.h"
#include "platform/Screen.h"
#include "ui/Toolbar.h"

#include <cmath>
#include <cstdio>

using namespace snag;

int wmain(int count, wchar_t** arguments) {
    constexpr double Scale = 4;
    constexpr int Width = 2000, Height = 304;
    Canvas canvas;
    if (count != 2 || !canvas.create(Width, Height))
        return 1;
    for (int y = 0; y < Height; ++y) {
        for (int x = 0; x < Width; ++x) {
            const double along = (x + 0.6 * y) / (Width + 0.6 * Height);
            const auto mix = [&](int from, int to) { return uint32_t(std::lround(std::lerp(from, to, along))); };
            canvas.pixels.data[size_t(y) * Width + size_t(x)] = mix(0xe0, 0x5a) << 16 | mix(0x6a, 0x50) << 8 | mix(0x5a, 0xb4);
        }
    }
    Painter painter;
    Text text;
    Toolbar toolbar;
    toolbar.place(canvas.pixels.box(), Scale);
    toolbar.draw(canvas.pixels, painter, text, {.active = Tool::Arrow, .color = FirstColor, .canUndo = true}, {-1, -1});
    GdiFlush();
    const auto png = encodePng(canvas.pixels);
    std::FILE* file = nullptr;
    if (png.empty() || _wfopen_s(&file, arguments[1], L"wb") != 0)
        return 1;
    const bool written = std::fwrite(png.data(), 1, png.size(), file) == png.size();
    return std::fclose(file) == 0 && written ? 0 : 1;
}
