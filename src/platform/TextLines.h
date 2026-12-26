// Makes text of the words that recognition finds, by where they are.
#pragma once

#include <string>
#include <vector>

namespace snag {

struct Word {
    std::wstring text;
    double left = 0, top = 0, right = 0, bottom = 0;
};

using Line = std::vector<Word>;

// Several readings of one picture, the most trusted first. Each misses other words, so they fill each other's gaps, and
// where they read a word differently the majority decides.
std::vector<Line> combine(const std::vector<std::vector<Line>>& readings);

// With \r\n between the rows. Recognition splits rows, and puts spaces into code.
std::wstring joinLines(std::vector<Line> lines);

} // namespace snag
