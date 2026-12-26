// Waits for the shortcuts where nothing else does, and starts snag anew for each: the modes stay as they are, and
// nothing they load or draw is kept in between.
#pragma once

#include "platform/Settings.h"
#include "ui/Overlay.h"

#include <windows.h>

#include <string>

namespace snag {

class Listen {
public:
    // Without a file it is the user's own, made when there is none.
    Listen(const Options& options, const std::wstring& file);
    int run();

private:
    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT onMessage(UINT message, WPARAM wparam, LPARAM lparam);
    void load(); // The settings, also again after a change.
    void start(size_t mode);
    void showIcon();
    void notify(const std::wstring& text);
    void openMenu();

    Options m_options;
    std::wstring m_file;
    Settings m_settings;
    HWND m_window = nullptr;
    UINT m_taskbarCreated = 0;
};

} // namespace snag
