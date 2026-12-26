#include "platform/Settings.h"

#include <cwctype>
#include <filesystem>
#include <utility>

namespace snag {

namespace {

constexpr wchar_t LoginName[] = L"snag";

std::wstring lower(std::wstring_view text) {
    std::wstring result;
    for (const wchar_t c : text)
        if (!std::iswspace(c))
            result += wchar_t(std::towlower(c));
    return result;
}

UINT modifierFor(const std::wstring& name) {
    if (name == L"ctrl" || name == L"control")
        return MOD_CONTROL;
    if (name == L"alt")
        return MOD_ALT;
    if (name == L"shift")
        return MOD_SHIFT;
    return name == L"win" || name == L"super" ? MOD_WIN : 0;
}

// Keys that no text needs.
UINT namedKey(const std::wstring& name) {
    constexpr std::pair<const wchar_t*, UINT> Keys[] = {{L"printscreen", VK_SNAPSHOT}, {L"insert", VK_INSERT},
        {L"pause", VK_PAUSE}, {L"scrolllock", VK_SCROLL}, {L"home", VK_HOME}, {L"end", VK_END}, {L"pageup", VK_PRIOR},
        {L"pagedown", VK_NEXT}, {L"delete", VK_DELETE}, {L"space", VK_SPACE}};
    for (const auto& [key, code] : Keys)
        if (name == key)
            return code;
    if (name.size() >= 2 && name.size() <= 3 && name[0] == L'f' && std::iswdigit(name[1])) {
        wchar_t* end = nullptr;
        const unsigned long number = std::wcstoul(name.c_str() + 1, &end, 10);
        if (*end == 0 && number >= 1 && number <= 24)
            return VK_F1 + UINT(number) - 1;
    }
    return 0;
}

std::wstring value(const std::wstring& file, const wchar_t* section, const wchar_t* name) {
    wchar_t text[1024];
    GetPrivateProfileStringW(section, name, L"", text, DWORD(std::size(text)), file.c_str());
    return text;
}

} // namespace

std::optional<Shortcut> parseShortcut(std::wstring_view text) {
    Shortcut result;
    while (true) {
        const size_t plus = text.find(L'+');
        if (plus == std::wstring_view::npos)
            break;
        const UINT modifier = modifierFor(lower(text.substr(0, plus)));
        if (!modifier)
            return {};
        result.modifiers |= modifier;
        text.remove_prefix(plus + 1);
    }
    const std::wstring name = lower(text);
    result.key = namedKey(name);
    const bool typed = !result.key || result.key == VK_SPACE || result.key == VK_DELETE;
    if (!result.key && name.size() == 1) {
        const SHORT code = VkKeyScanW(name[0]);
        result.key = code == -1 ? 0 : UINT(code & 0xff);
    }
    if (!result.key || (typed && (result.modifiers & (MOD_CONTROL | MOD_ALT | MOD_WIN)) == 0))
        return {};
    return result;
}

std::wstring settingsFile() {
    wchar_t folder[MAX_PATH];
    const DWORD length = GetEnvironmentVariableW(L"APPDATA", folder, DWORD(std::size(folder)));
    return (
        std::filesystem::path(length < std::size(folder) ? std::wstring(folder, length) : L"") / "snag" / "snag.ini")
        .wstring();
}

bool createSettings(const std::wstring& file, const std::wstring& folder) {
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(file).parent_path(), error);
    const HANDLE handle =
        CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return false;
    // UTF-16 with its mark, or Windows would read the folder's name in the system's code page.
    const std::wstring text =
        L"\xfeff; Changes work as soon as you save.\r\n"
        L"; Ctrl, Alt, Shift and Win with a letter, a digit, F1 to F24, PrintScreen, Insert,\r\n"
        L"; Pause, Home, End, PageUp, PageDown, Delete or Space. Leave one empty to turn it off.\r\n"
        L"\r\n[shortcuts]\r\n"
        L"shot=PrintScreen\r\n"
        L"text=Alt+PrintScreen\r\n"
        L"color=Shift+PrintScreen\r\n"
        L"zoom=Ctrl+PrintScreen\r\n"
        L"\r\n"
        L"; Where screenshots are saved. Empty: they are only copied.\r\n"
        L"[screenshots]\r\n"
        L"folder=" +
        folder + L"\r\n";
    DWORD written = 0;
    WriteFile(handle, text.data(), DWORD(text.size() * sizeof(wchar_t)), &written, nullptr);
    CloseHandle(handle);
    return true;
}

Settings readSettings(const std::wstring& file) {
    Settings settings;
    for (size_t i = 0; i < Settings::Modes.size(); ++i)
        settings.shortcuts[i] = value(file, L"shortcuts", Settings::Modes[i]);
    settings.folder = value(file, L"screenshots", L"folder");
    return settings;
}

bool startsAtLogin(const wchar_t* key) {
    return RegGetValueW(HKEY_CURRENT_USER, key, LoginName, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}

void setStartsAtLogin(bool start, const wchar_t* key) {
    if (!start) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, key, LoginName);
        return;
    }
    const std::wstring command = L"\"" + programFile() + L"\" listen";
    RegSetKeyValueW(
        HKEY_CURRENT_USER, key, LoginName, REG_SZ, command.c_str(), DWORD((command.size() + 1) * sizeof(wchar_t)));
}

std::wstring programFile() {
    wchar_t path[1024];
    return std::wstring(path, GetModuleFileNameW(nullptr, path, DWORD(std::size(path))));
}

} // namespace snag
