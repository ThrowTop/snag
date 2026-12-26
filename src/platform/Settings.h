// What `snag listen` remembers. The other modes never read it: they get everything on the command line.
#pragma once

#include <windows.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace snag {

struct Shortcut {
    UINT modifiers = 0, key = 0; // As RegisterHotKey takes them.
    bool operator==(const Shortcut&) const = default;
};

// "Ctrl+Shift+F5". Nothing when it is none, or would take a key that is needed for typing.
std::optional<Shortcut> parseShortcut(std::wstring_view text);

struct Settings {
    static constexpr std::array<const wchar_t*, 4> Modes{L"shot", L"text", L"color", L"zoom"};
    std::array<std::wstring, Modes.size()> shortcuts; // As they are written; empty for none.
    std::wstring folder;
};

std::wstring settingsFile();
// False when there is one already.
bool createSettings(const std::wstring& file, const std::wstring& folder);
Settings readSettings(const std::wstring& file);

inline constexpr wchar_t LoginKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
bool startsAtLogin(const wchar_t* key = LoginKey);
void setStartsAtLogin(bool start, const wchar_t* key = LoginKey);

std::wstring programFile();

} // namespace snag
