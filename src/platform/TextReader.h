// Reads the text in a picture with the recognition that comes with Windows, on this PC.
#pragma once

#include "draw/Painter.h"

#include <optional>
#include <string>

namespace snag {

// With \r\n between the lines. Empty when there is no text; nothing when Windows cannot read any.
std::optional<std::wstring> readText(const Pixels& picture);

} // namespace snag
