// The file and the clipboard. The clipboard is one of an own window station: the owner's stays as it is.

#include "platform/Output.h"
#include "Test.h"
#include "platform/Screen.h"

#include <chrono>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <thread>

using namespace snag;

namespace {

double milliseconds(auto&& work) {
    const auto start = std::chrono::steady_clock::now();
    work();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

void files(const std::vector<uint8_t>& png) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "snag-tests";
    std::error_code error;
    std::filesystem::remove_all(folder, error);
    const std::filesystem::path saved = savePicture(png, folder.wstring() + L"\\", L"brave");
    CHECK(saved.parent_path().parent_path() == folder);
    CHECK(saved.filename().wstring().starts_with(L"brave_") && saved.filename().wstring().size() == 20);
    {
        std::ifstream file(saved, std::ios::binary);
        const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
        CHECK(!bytes.empty() && bytes == png);
    }
    SYSTEMTIME now;
    GetLocalTime(&now);
    CHECK(saved.parent_path().filename() == std::format("{:04}-{:02}", now.wYear, now.wMonth));
    const std::filesystem::path spaces = savePicture(png, folder.wstring(), L"T3 Code (Beta)");
    CHECK(spaces.filename().wstring().starts_with(L"T3_Code_(Beta)_"));
    const std::filesystem::path unknown = savePicture(png, folder.wstring(), L"");
    CHECK(unknown.filename().wstring().starts_with(std::format(L"{:02}_", now.wDay)));
    std::filesystem::remove_all(folder, error);
    CHECK(savePicture(png, L"C:\\Windows\\win.ini", L"brave").empty()); // A file cannot be the folder.
}

const std::vector<uint8_t>* promised = nullptr;

LRESULT CALLBACK ownerProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (promised && (message == WM_RENDERFORMAT || message == WM_RENDERALLFORMATS)) {
        givePng(window, message, *promised);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

// Whether the clipboard has exactly this PNG.
bool clipboardHas(const std::vector<uint8_t>& png) {
    const HANDLE data = GetClipboardData(RegisterClipboardFormatW(L"PNG"));
    return data && GlobalSize(data) >= png.size() && std::memcmp(GlobalLock(data), png.data(), png.size()) == 0;
}

void clipboard(const Pixels& picture, const std::vector<uint8_t>& png) {
    const HWINSTA station = CreateWindowStationW(nullptr, 0, WINSTA_ALL_ACCESS, nullptr);
    CHECK(station && SetProcessWindowStation(station));
    const HDESK desktop = CreateDesktopW(L"snag-tests", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!station || !desktop || !SetThreadDesktop(desktop)) {
        CHECK(!"no window station of our own; the clipboard was not tested");
        return;
    }
    WNDCLASSW ownerClass{};
    ownerClass.lpfnWndProc = ownerProc;
    ownerClass.lpszClassName = L"snag-tests";
    RegisterClassW(&ownerClass);
    const auto createOwner = [] {
        return CreateWindowExW(0, L"snag-tests", L"", 0, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr);
    };
    promised = &png;
    HWND window = createOwner();
    CHECK(window && copyPicture(window, picture));
    CHECK(OpenClipboard(window));
    const auto* header = static_cast<const BITMAPINFOHEADER*>(GlobalLock(GetClipboardData(CF_DIB)));
    CHECK(header && header->biWidth == picture.width && header->biHeight == picture.height);
    if (header) {
        // The last row comes first.
        const auto* bytes = reinterpret_cast<const uint8_t*>(header + 1);
        const uint32_t pixel = picture.at(0, picture.height - 1);
        CHECK(bytes[0] == (pixel & 255) && bytes[1] == (pixel >> 8 & 255) && bytes[2] == (pixel >> 16 & 255));
    }
    CHECK(clipboardHas(png)); // Made for the one who asks.
    CloseClipboard();
    CHECK(copyPicture(window, picture));
    DestroyWindow(window);
    CHECK(OpenClipboard(nullptr));
    CHECK(IsClipboardFormatAvailable(CF_DIB) && clipboardHas(png)); // Given when the program ends.
    CloseClipboard();
    // What another program copied in the meantime stays.
    window = createOwner();
    const HWND other = createOwner();
    CHECK(copyPicture(window, picture) && copyText(other, L"other"));
    DestroyWindow(window);
    CHECK(OpenClipboard(other));
    CHECK(IsClipboardFormatAvailable(CF_UNICODETEXT) && !clipboardHas(png));
    CloseClipboard();
    window = other;

    CHECK(copyText(window, L"12ab9f"));
    CHECK(OpenClipboard(window));
    const auto* text = static_cast<const wchar_t*>(GlobalLock(GetClipboardData(CF_UNICODETEXT)));
    CHECK(text && std::wcscmp(text, L"12ab9f") == 0);
    CHECK(!IsClipboardFormatAvailable(CF_DIB));
    CloseClipboard();
}

} // namespace

void testOutput() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const RECT all = allMonitors();
    Canvas screen;
    CHECK(screen.create(all.right - all.left, all.bottom - all.top));
    std::vector<uint8_t> png;
    bool captured = false;
    const double captureTime = milliseconds([&] { captured = capture(screen, all); });
    const double encodeTime = milliseconds([&] { png = encodePng(screen.pixels); });
    CHECK(captured);
    CHECK(png.size() > 8 && std::memcmp(png.data(), "\x89PNG\r\n\x1a\n", 8) == 0);
    std::printf("all monitors, %dx%d: %.0f ms to capture, %.0f ms to make the PNG (%zu KB)\n", screen.pixels.width,
        screen.pixels.height, captureTime, encodeTime, png.size() / 1024);
    files(png);
    // COM has a window on this thread, which ties it to its desktop.
    std::thread([&] { clipboard(screen.pixels, png); }).join();
}
