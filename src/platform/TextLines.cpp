#include "platform/TextLines.h"

#include <algorithm>
#include <cwctype>
#include <functional>
#include <map>

namespace snag {

namespace {

constexpr double ColumnGap = 8; // In heights of the text: further apart are columns, not a row.

bool isDigit(wchar_t c) { return c >= L'0' && c <= L'9'; }
bool isMark(wchar_t c) { return c < 128 && !std::iswalnum(c); }

// Code fonts have a line through the zero, which it reads as a Danish letter.
void repairZeros(std::wstring& word) {
    if (!std::ranges::any_of(word, isDigit))
        return;
    std::ranges::replace_if(word, [](wchar_t c) { return c == 0xd8 || c == 0xf8; }, L'0');
    for (size_t i = 0; i + 2 < word.size(); ++i)
        if ((word[i] == L'O' || word[i] == L'o') && word[i + 1] == L'x' && isDigit(word[i + 2]) &&
            (i == 0 || isMark(word[i - 1])))
            word[i] = L'0';
    if (word.size() > 2 && word[0] == L'e' && word[1] == L'.' && isDigit(word[2]))
        word[0] = L'0';
}

double width(const Word& word) { return word.right - word.left; }
double height(const Word& word) { return word.bottom - word.top; }
double sharedWidth(const Word& a, const Word& b) {
    return std::max(0.0, std::min(a.right, b.right) - std::max(a.left, b.left));
}

// By the middle of the smaller one, or a comma would not be beside its word.
bool sameRow(const Word& a, const Word& b) {
    const Word &small = height(a) < height(b) ? a : b, &large = height(a) < height(b) ? b : a;
    const double middle = (small.top + small.bottom) / 2, reach = height(large) / 10;
    return middle > large.top - reach && middle < large.bottom + reach;
}

bool samePlace(const Word& a, const Word& b) {
    return sameRow(a, b) && sharedWidth(a, b) > 0.85 * std::max(width(a), width(b));
}

Word around(const Line& line) {
    Word all = line[0];
    for (const Word& word : line) {
        all.left = std::min(all.left, word.left);
        all.top = std::min(all.top, word.top);
        all.right = std::max(all.right, word.right);
        all.bottom = std::max(all.bottom, word.bottom);
    }
    return all;
}

// Where nothing is yet, or instead of pieces of the same word.
void fillIn(std::vector<Line>& lines, const Word& word) {
    double covered = 0;
    bool cuts = false;
    for (const Line& line : lines) {
        for (const Word& other : line) {
            if (!sameRow(word, other))
                continue;
            const double shared = sharedWidth(word, other);
            covered += shared;
            cuts |= shared > 0.1 * width(other) && shared < 0.7 * width(other);
        }
    }
    if (covered > 0.6 * width(word) || (cuts && covered > 0.15 * width(word)))
        return;
    for (Line& line : lines)
        std::erase_if(line,
            [&](const Word& other) { return sameRow(word, other) && sharedWidth(word, other) > 0.5 * width(other); });
    std::erase_if(lines, [](const Line& line) { return line.empty(); });
    lines.push_back({word});
}

} // namespace

std::vector<Line> combine(const std::vector<std::vector<Line>>& readings) {
    std::vector<Line> result = readings[0];
    for (size_t i = 1; i < readings.size(); ++i)
        for (const Line& line : readings[i])
            for (const Word& word : line)
                fillIn(result, word);
    for (Line& line : result) {
        for (Word& word : line) {
            std::map<std::wstring, int> votes;
            for (const auto& reading : readings)
                for (const Line& other : reading)
                    for (const Word& read : other)
                        if (samePlace(word, read))
                            ++votes[read.text];
            for (const auto& [text, count] : votes)
                if (count > votes[word.text])
                    word.text = text;
        }
    }
    return result;
}

std::wstring joinLines(std::vector<Line> lines) {
    std::erase_if(lines, [](const Line& line) { return line.empty(); });
    // The longest first: what is missing in a row finds it better than another small piece.
    std::ranges::stable_sort(lines, std::greater(), [](const Line& line) { return width(around(line)); });
    for (size_t i = 0; i < lines.size(); ++i) {
        for (size_t j = i + 1; j < lines.size(); ++j) {
            const Word a = around(lines[i]), b = around(lines[j]);
            const double gap = std::max(a.left, b.left) - std::min(a.right, b.right);
            if (!sameRow(a, b) || gap > ColumnGap * std::max(height(a), height(b)))
                continue;
            lines[i].insert(lines[i].end(), lines[j].begin(), lines[j].end());
            std::ranges::stable_sort(lines[i], {}, &Word::left);
            lines.erase(lines.begin() + ptrdiff_t(j));
            j = i; // It is longer now, so look at all others again.
        }
    }
    std::ranges::stable_sort(lines, {}, [](const Line& line) { return around(line).top; });
    std::wstring result;
    for (const Line& line : lines) {
        double total = 0, characters = 0;
        for (const Word& word : line) {
            total += width(word);
            characters += double(word.text.size());
        }
        if (!result.empty())
            result += L"\r\n";
        std::wstring part = line[0].text;
        for (size_t i = 1; i < line.size(); ++i) {
            // In a code font a dot has much room around it, but less than a space.
            const bool narrow = line[i].left - line[i - 1].right < 0.48 * total / characters;
            if (!narrow || !(isMark(line[i - 1].text.back()) || isMark(line[i].text.front()))) {
                repairZeros(part);
                result += part + L" ";
                part.clear();
            }
            part += line[i].text;
        }
        repairZeros(part);
        result += part;
    }
    return result;
}

} // namespace snag
