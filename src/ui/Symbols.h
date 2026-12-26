// The toolbar's SF Symbols, drawn beforehand by tools/symbols/export.ps1.
#pragma once

#include "draw/Painter.h"

namespace snag {

enum class Symbol { Pointer, Scribble, Rectangle, Arrow, Checkerboard, Filled, Letters, Undo }; // As in Symbols.pgm.

void addSymbol(Painter& painter, Symbol symbol, Point center, double pointSize);

} // namespace snag
