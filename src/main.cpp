// snag: freezes the screen for one job and ends. Started for a shortcut, so nothing has to run in between and every
// start counts: `dev.ps1 -Task startup` measures it. If one is open already, a start closes that one instead.
//
//   snag [listen] [--settings <file>]
//                             stay in the tray and start the others for shortcuts of its own
//   snag zoom                 magnify and draw
//   snag shot [--folder <f>]  copy a region or a window, and save it below the folder
//   snag text                 copy the text in a region or a window
//   snag color                copy the colour of a pixel
//   --test <x> <y>            opens on the monitor at that point, leaves the mouse, the front window and the
//                             clipboard alone, and prints the milliseconds from the start of the process until
//                             its code runs, the screen is copied, the first picture is shown, and it is composed

#include "modes/Color.h"
#include "modes/Listen.h"
#include "modes/Read.h"
#include "modes/Shot.h"
#include "modes/Zoom.h"

#include <windows.h>

#include <cstdlib>
#include <string_view>

using namespace snag;

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Options options;
    std::wstring_view mode = L"listen"; // A double click.
    std::wstring settings;
    bool valid = true;
    for (int i = 1; i < __argc; ++i) {
        const std::wstring_view argument = __wargv[i];
        if (i == 1 && !argument.starts_with(L"--")) {
            mode = argument;
        } else if (argument == L"--folder" && i + 1 < __argc) {
            options.folder = __wargv[++i];
        } else if (argument == L"--settings" && i + 1 < __argc) {
            settings = __wargv[++i];
        } else if (argument == L"--test" && i + 2 < __argc) {
            options.test = true;
            options.pointer = {_wtoi(__wargv[i + 1]), _wtoi(__wargv[i + 2])};
            i += 2;
        } else {
            valid = false;
        }
    }
    if (!valid || (mode != L"listen" && mode != L"zoom" && mode != L"shot" && mode != L"text" && mode != L"color")) {
        MessageBoxW(nullptr,
            L"snag [listen] [--settings <file>]\nsnag zoom\nsnag shot [--folder <folder>]\nsnag text\nsnag color",
            L"snag", MB_ICONERROR);
        return 2;
    }
    if (mode == L"listen")
        return Listen(options, settings).run();
    if (!options.test) {
        if (closeOther())
            return 0;
        GetCursorPos(&options.pointer);
    }
    if (mode == L"shot")
        return Shot(options).run();
    if (mode == L"text")
        return Read(options).run();
    if (mode == L"color")
        return Color(options).run();
    return Zoom(options).run();
}
