// Reading text. Windows does the reading, so only what every version of it should manage is expected.

#include "Test.h"
#include "platform/Screen.h"
#include "platform/TextLines.h"
#include "platform/TextReader.h"

#include <chrono>

using namespace snag;

namespace {

// Words of ten wide characters and twenty high, each after a gap.
Line line(double left, double top, std::initializer_list<std::pair<const wchar_t*, double>> words) {
    Line result;
    for (const auto& [text, gap] : words) {
        left += gap;
        const double right = left + 10 * double(std::wcslen(text));
        result.push_back({text, left, top, right, top + 20});
        left = right;
    }
    return result;
}

void joining() {
    // Room around a dot is no space, a space beside one is.
    CHECK(joinLines({line(0, 0, {{L"a", 0}, {L"=", 11}, {L"bounds.", 11}, {L"left;", 4}})}) == L"a = bounds.left;");
    CHECK(joinLines({line(0, 0, {{L"end.", 0}, {L"Next", 6}})}) == L"end. Next");
    CHECK(joinLines({line(0, 0, {{L"fox", 0}, {L"jumps", 3}})}) == L"fox jumps");
    // One row that came in parts, in any order; columns and other rows stay apart.
    CHECK(joinLines({line(300, 2, {{L"three", 0}}), line(0, 0, {{L"one", 0}, {L"two", 10}}),
              line(0, 30, {{L"four", 0}})}) == L"one two\r\nthree\r\nfour");
    CHECK(joinLines({line(80, 2, {{L"three", 0}}), line(0, 0, {{L"one", 0}, {L"two", 10}}),
              line(0, 30, {{L"four", 0}})}) == L"one two three\r\nfour");
    // As code is lined up, and a comma, which is lower than its row and lies inside it.
    Line comma = line(30, 14, {{L",", 0}});
    comma[0].bottom = 24;
    CHECK(joinLines({line(150, 0, {{L"dsp", 0}}), comma, line(0, 0, {{L"\"V\"", 0}})}) == L"\"V\", dsp");
    // Zeros with a line through them, but not a name.
    CHECK(joinLines(
              {line(0, 0, {{L"(\u00f8x8\u00d8\u00d8", 0}, {L"Ox1f", 10}, {L"e.25", 10}, {L"K\u00f8benhavn", 10}})}) ==
          L"(0x800 0x1f 0.25 K\u00f8benhavn");
    CHECK(joinLines({}).empty() && joinLines({{}}).empty());
}

void combining() {
    const Line whole = line(0, 0, {{L"hw.bind", 0}, {L"dsp", 40}});
    // A missing word, and one of which only a piece was read.
    CHECK(joinLines(combine({{line(0, 0, {{L"hw.bind", 0}})}, {whole}})) == L"hw.bind dsp");
    CHECK(joinLines(combine({{line(0, 0, {{L"hw.", 0}, {L"dsp", 80}})}, {whole}})) == L"hw.bind dsp");
    // Two words that another reading took for one stay two.
    CHECK(joinLines(combine({{line(0, 0, {{L"fox", 0}, {L"jumps", 3}})}, {line(0, 0, {{L"foxjumps", 0}})}})) ==
          L"fox jumps");
    // The majority, and without one the first.
    const std::vector<Line> wrong{line(0, 0, {{L"tine", 0}})}, right{line(0, 0, {{L"time", 0}})};
    CHECK(joinLines(combine({wrong, right, right})) == L"time");
    CHECK(joinLines(combine({right, wrong})) == L"time");
}

void reading() {
    Canvas canvas;
    CHECK(canvas.create(500, 80));
    fill(canvas.pixels, canvas.pixels.box(), 0x1e1e1e);
    const HFONT font = CreateFontW(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    SelectObject(canvas.dc, font);
    SetBkMode(canvas.dc, TRANSPARENT);
    SetTextColor(canvas.dc, 0xe0e0e0);
    const std::wstring first = L"The quick brown fox", second = L"jumps over the lazy dog";
    TextOutW(canvas.dc, 0, 0, first.c_str(), int(first.size())); // Touching the edge.
    TextOutW(canvas.dc, 0, 30, second.c_str(), int(second.size()));
    GdiFlush();
    const auto start = std::chrono::steady_clock::now();
    const auto text = readText(canvas.pixels);
    const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
    std::printf("reading two lines: %.0f ms\n", time.count());
    CHECK(text && *text == first + L"\r\n" + second);
    // Code in the colours of an editor, lined up: Windows alone reads it as columns and loses parts.
    fill(canvas.pixels, canvas.pixels.box(), 0x282c34);
    SelectObject(canvas.dc, CreateFontW(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Consolas"));
    int row = 8;
    for (const wchar_t* const name : {L"\"left\"", L"\"right\""}) {
        int x = 8;
        for (const auto& [part, color] : std::initializer_list<std::pair<const wchar_t*, COLORREF>>{
                 {L"window.", RGB(0xab, 0xb2, 0xbf)}, {L"focus", RGB(0x61, 0xaf, 0xef)}, {L"(", RGB(0xab, 0xb2, 0xbf)},
                 {name, RGB(0x98, 0xc3, 0x79)}, {L")", RGB(0xab, 0xb2, 0xbf)}}) {
            SetTextColor(canvas.dc, color);
            const int length = int(std::wcslen(part));
            TextOutW(canvas.dc, x, row, part, length);
            SIZE size{};
            GetTextExtentPoint32W(canvas.dc, part, length, &size);
            x += size.cx;
        }
        row += 26;
    }
    GdiFlush();
    CHECK(readText(canvas.pixels) == L"window.focus(\"left\")\r\nwindow.focus(\"right\")");
    fill(canvas.pixels, canvas.pixels.box(), 0xffffff);
    CHECK(readText(canvas.pixels) == L"");
    CHECK(readText({canvas.pixels.data, 1, 1}) == L"");
}

} // namespace

void testRead() {
    joining();
    combining();
    reading();
}
