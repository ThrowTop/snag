// The shortcuts and the file of `snag listen`.

#include "platform/Settings.h"
#include "Test.h"

#include <filesystem>

using namespace snag;

void testSettings() {
    CHECK(parseShortcut(L"PrintScreen") == Shortcut(0, VK_SNAPSHOT));
    CHECK(parseShortcut(L" ctrl + SHIFT+f12 ") == Shortcut(MOD_CONTROL | MOD_SHIFT, VK_F12));
    CHECK(parseShortcut(L"Super+a") == Shortcut(MOD_WIN, 'A'));
    CHECK(parseShortcut(L"Alt+1") == Shortcut(MOD_ALT, '1'));
    CHECK(parseShortcut(L"Shift+Insert") == Shortcut(MOD_SHIFT, VK_INSERT));
    // These would take a key away that is needed for typing.
    for (const wchar_t* const text : {L"a", L"Shift+a", L"1", L"Space", L"Shift+Space", L"Delete"})
        CHECK(!parseShortcut(text));
    for (const wchar_t* const text : {L"", L"Ctrl", L"Ctrl+", L"+", L"Ctrl+Foo", L"Foo+a", L"F25", L"F0", L"F1x"})
        CHECK(!parseShortcut(text));

    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "snag-tests-settings";
    std::error_code error;
    std::filesystem::remove_all(folder, error);
    const std::wstring file = (folder / "new" / "snag.ini").wstring();
    const std::wstring pictures = L"C:\\Bilder \u00e5\u00e4\u00f6 \u65e5\\Screenshots";
    CHECK(createSettings(file, pictures));
    CHECK(!createSettings(file, L"C:\\other")); // Never replaces what the user wrote.
    const Settings settings = readSettings(file);
    CHECK(settings.folder == pictures);
    for (const std::wstring& shortcut : settings.shortcuts)
        CHECK(parseShortcut(shortcut));
    CHECK(settings.shortcuts[0] == L"PrintScreen");
    std::filesystem::remove_all(folder, error);

    // Under a key of its own, not the one Windows starts programs from.
    constexpr wchar_t Key[] = L"Software\\snag-tests";
    CHECK(!startsAtLogin(Key));
    setStartsAtLogin(true, Key);
    CHECK(startsAtLogin(Key));
    setStartsAtLogin(false, Key);
    CHECK(!startsAtLogin(Key));
    RegDeleteKeyW(HKEY_CURRENT_USER, Key);
}
