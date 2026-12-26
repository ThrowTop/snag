#include "modes/Listen.h"

#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <iterator>

namespace snag {

namespace {

constexpr wchar_t ClassName[] = L"snag-listen";
constexpr wchar_t TestClassName[] = L"snag-listen-test";
constexpr UINT IconMessage = WM_APP, StartedAgain = WM_APP + 1;
enum Command : UINT_PTR { Edit = 1, Login, Quit };

std::wstring screenshotsFolder() {
    PWSTR path = nullptr;
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Screenshots, KF_FLAG_CREATE, nullptr, &path)))
        result = path;
    CoTaskMemFree(path);
    return result;
}

// Nothing of it is kept: the program runs on by itself. Its id, or 0.
DWORD startProgram(std::wstring command) {
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process))
        return 0;
    // This process got the key press, so it may hand on the right to be in front.
    AllowSetForegroundWindow(process.dwProcessId);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return process.dwProcessId;
}

// Menus are light otherwise, also when Windows is dark. The functions have no names, only these numbers, since 2019;
// Explorer uses them too.
void followDarkMode() {
    const HMODULE themes = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!themes)
        return;
    const auto setPreferredAppMode = reinterpret_cast<int(WINAPI*)(int)>(GetProcAddress(themes, MAKEINTRESOURCEA(135)));
    const auto flushMenuThemes = reinterpret_cast<void(WINAPI*)()>(GetProcAddress(themes, MAKEINTRESOURCEA(136)));
    if (setPreferredAppMode && flushMenuThemes) {
        setPreferredAppMode(1); // As Windows is set.
        flushMenuThemes();
    }
}

} // namespace

Listen::Listen(const Options& options, const std::wstring& file)
    : m_options(options), m_file(file.empty() ? settingsFile() : std::filesystem::absolute(file).wstring()) {}

LRESULT CALLBACK Listen::windowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* const self = reinterpret_cast<Listen*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return self ? self->onMessage(message, wparam, lparam) : DefWindowProcW(window, message, wparam, lparam);
}

LRESULT Listen::onMessage(UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == m_taskbarCreated) { // Explorer started, maybe after us or again.
        showIcon();
        return 0;
    }
    switch (message) {
    case WM_HOTKEY:
        if (wparam < Settings::Modes.size())
            start(wparam);
        return 0;
    case IconMessage:
        if (lparam == WM_LBUTTONUP || lparam == WM_RBUTTONUP)
            openMenu();
        return 0;
    case StartedAgain: notify(L"snag is already running. Its icon has a menu."); return 0;
    case WM_CLOSE: DestroyWindow(m_window); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(m_window, message, wparam, lparam);
}

void Listen::load() {
    m_settings = readSettings(m_file);
    // A backslash before the closing quote would escape it.
    while (m_settings.folder.ends_with(L'\\'))
        m_settings.folder.pop_back();
    std::wstring problems;
    for (size_t i = 0; i < Settings::Modes.size(); ++i) {
        UnregisterHotKey(m_window, int(i));
        const std::wstring& text = m_settings.shortcuts[i];
        if (text.empty())
            continue;
        const auto shortcut = parseShortcut(text);
        const wchar_t* const problem =
            !shortcut ? L" is not a shortcut.\n"
            : RegisterHotKey(m_window, int(i), shortcut->modifiers | MOD_NOREPEAT, shortcut->key)
                ? nullptr
                : L" is already used by something else.\n";
        if (problem)
            problems += std::wstring(Settings::Modes[i]) + L": " + text + problem;
    }
    if (m_options.test) {
        std::ranges::replace(problems, L'\n', L' ');
        printLine(problems.empty() ? L"ready" : problems);
        std::fflush(stdout);
    } else if (!problems.empty()) {
        notify(problems);
    }
}

void Listen::start(size_t mode) {
    std::wstring command = L"\"" + programFile() + L"\" " + Settings::Modes[mode];
    if (Settings::Modes[mode] == std::wstring_view(L"shot") && !m_settings.folder.empty())
        command += L" --folder \"" + m_settings.folder + L"\"";
    if (m_options.test)
        command += L" --test " + std::to_wstring(m_options.pointer.x) + L" " + std::to_wstring(m_options.pointer.y);
    startProgram(command);
}

void Listen::showIcon() {
    if (m_options.test)
        return;
    NOTIFYICONDATAW icon{};
    icon.cbSize = sizeof icon;
    icon.hWnd = m_window;
    icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    icon.uCallbackMessage = IconMessage;
    icon.hIcon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
    wcscpy_s(icon.szTip, L"snag");
    Shell_NotifyIconW(NIM_ADD, &icon);
}

void Listen::notify(const std::wstring& text) {
    if (m_options.test)
        return;
    NOTIFYICONDATAW icon{};
    icon.cbSize = sizeof icon;
    icon.hWnd = m_window;
    icon.uFlags = NIF_INFO;
    wcscpy_s(icon.szInfoTitle, L"snag");
    text.copy(icon.szInfo, std::size(icon.szInfo) - 1);
    Shell_NotifyIconW(NIM_MODIFY, &icon);
}

void Listen::openMenu() {
    followDarkMode(); // Each time: it may have changed.
    const bool login = startsAtLogin();
    const HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, Edit, L"Edit shortcuts and folder");
    AppendMenuW(menu, MF_STRING | (login ? MF_CHECKED : 0u), Login, L"Start with Windows");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, Quit, L"Quit");
    POINT pointer{};
    GetCursorPos(&pointer);
    SetForegroundWindow(m_window); // Or a click beside the menu would not close it.
    switch (TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pointer.x, pointer.y, 0, m_window, nullptr)) {
    case Edit: startProgram(L"notepad.exe \"" + m_file + L"\""); break;
    case Login: setStartsAtLogin(!login); break;
    case Quit: DestroyWindow(m_window); break;
    }
    DestroyMenu(menu);
}

int Listen::run() {
    const wchar_t* const className = m_options.test ? TestClassName : ClassName;
    if (const HWND other = FindWindowW(className, nullptr)) {
        PostMessageW(other, StartedAgain, 0, 0);
        return 0;
    }
    // Only looked up when it is needed: this creates the folder.
    const bool first = !std::filesystem::exists(m_file) && createSettings(m_file, screenshotsFolder());

    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = windowProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = className;
    RegisterClassW(&windowClass);
    // Never shown. Not a message-only window: those are not told when Explorer starts.
    m_window = CreateWindowExW(
        0, className, L"snag", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, windowClass.hInstance, nullptr);
    if (!m_window)
        return 1;
    m_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    SetWindowLongPtrW(m_window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    showIcon();
    if (first)
        notify(L"Ready. Press PrintScreen for a screenshot; the icon's menu has the other shortcuts.");
    const HANDLE change = FindFirstChangeNotificationW(std::filesystem::path(m_file).parent_path().c_str(), FALSE,
        FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME);
    const DWORD handles = change == INVALID_HANDLE_VALUE ? 0 : 1;
    std::error_code error;
    auto written = std::filesystem::last_write_time(m_file, error);
    load();

    while (true) {
        if (MsgWaitForMultipleObjects(handles, &change, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 && handles) {
            Sleep(100); // The editor may still be writing.
            FindNextChangeNotification(change);
            const auto now = std::filesystem::last_write_time(m_file, error);
            if (!error && now != written) {
                written = now;
                load();
            }
        }
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                if (!m_options.test) {
                    NOTIFYICONDATAW icon{};
                    icon.cbSize = sizeof icon;
                    icon.hWnd = m_window;
                    Shell_NotifyIconW(NIM_DELETE, &icon);
                }
                return int(message.wParam);
            }
            DispatchMessageW(&message);
        }
    }
}

} // namespace snag
