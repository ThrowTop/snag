#include "ui/Symbols.h"

namespace snag {

namespace {

constexpr int HeaderSize = 17, Cell = 96;
constexpr double CellPerPoint = 1.6;

constexpr unsigned char File[] = {
#embed "Symbols.pgm"
};
static_assert(sizeof File == HeaderSize + Cell * Cell * (size_t(Symbol::Undo) + 1));

} // namespace

void addSymbol(Painter& painter, Symbol symbol, Point center, double pointSize) {
    painter.mask(File + HeaderSize + Cell * Cell * int(symbol), Cell, center, pointSize * CellPerPoint);
}

} // namespace snag
