#include "platform/Output.h"

#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <format>
#include <random>

namespace snag {

namespace {

using Microsoft::WRL::ComPtr;

HGLOBAL globalCopy(const void* data, size_t size) {
    const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    if (memory) {
        std::memcpy(GlobalLock(memory), data, size);
        GlobalUnlock(memory);
    }
    return memory;
}

// 24 bits: programs disagree on what the unused byte of 32 means, and some paste a transparent picture.
std::vector<uint8_t> dib(const Pixels& picture) {
    const size_t stride = (size_t(picture.width) * 3 + 3) / 4 * 4;
    BITMAPINFOHEADER header{sizeof(BITMAPINFOHEADER), picture.width, picture.height, 1, 24, BI_RGB,
        DWORD(stride * size_t(picture.height)), 0, 0, 0, 0};
    std::vector<uint8_t> bytes(sizeof header + header.biSizeImage);
    std::memcpy(bytes.data(), &header, sizeof header);
    for (int y = 0; y < picture.height; ++y) {
        uint8_t* out = bytes.data() + sizeof header + stride * size_t(picture.height - 1 - y);
        for (int x = 0; x < picture.width; ++x, out += 3) {
            const uint32_t pixel = picture.at(x, y);
            out[0] = uint8_t(pixel);
            out[1] = uint8_t(pixel >> 8);
            out[2] = uint8_t(pixel >> 16);
        }
    }
    return bytes;
}

UINT pngFormat() { return RegisterClipboardFormatW(L"PNG"); }

// Another program, such as a clipboard history, may be reading it.
bool openClipboard(HWND window) {
    for (int tries = 0; tries < 50; ++tries) {
        if (OpenClipboard(window))
            return true;
        Sleep(10);
    }
    return false;
}

struct Content {
    UINT format;
    HGLOBAL memory;
};

bool copy(HWND window, const Content& content, UINT promised = 0) {
    if (!openClipboard(window))
        return false;
    EmptyClipboard();
    const bool done = content.memory && SetClipboardData(content.format, content.memory);
    if (promised)
        SetClipboardData(promised, nullptr);
    CloseClipboard();
    return done;
}

} // namespace

std::vector<uint8_t> encodePng(const Pixels& picture) {
    (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IWICBitmap> bitmap;
    const auto width = UINT(picture.width), height = UINT(picture.height);
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    STATSTG size{};
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
        FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) ||
        FAILED(frame->SetSize(width, height)) || FAILED(frame->SetPixelFormat(&format)) ||
        FAILED(factory->CreateBitmapFromMemory(width, height, GUID_WICPixelFormat32bppBGR, width * 4,
            width * height * 4, reinterpret_cast<BYTE*>(picture.data), &bitmap)) ||
        FAILED(frame->WriteSource(bitmap.Get(), nullptr)) || FAILED(frame->Commit()) || FAILED(encoder->Commit()) ||
        FAILED(stream->Stat(&size, STATFLAG_NONAME)))
        return {};
    std::vector<uint8_t> bytes(size_t(size.cbSize.QuadPart));
    ULONG read = 0;
    if (FAILED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) ||
        FAILED(stream->Read(bytes.data(), ULONG(bytes.size()), &read)) || read != bytes.size())
        return {};
    return bytes;
}

std::wstring savePicture(const std::vector<uint8_t>& png, const std::wstring& folder, const std::wstring& program) {
    SYSTEMTIME now;
    GetLocalTime(&now);
    const std::filesystem::path month =
        std::filesystem::path(folder) / std::format(L"{:04}-{:02}", now.wYear, now.wMonth);
    std::error_code error;
    std::filesystem::create_directories(month, error);

    constexpr std::wstring_view Characters = L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    std::random_device random;
    std::wstring start = program.empty() ? std::format(L"{:02}", now.wDay) : program;
    std::ranges::replace(start, L' ', L'_');
    std::wstring path;
    HANDLE file = INVALID_HANDLE_VALUE;
    do {
        std::wstring name = start + L"_";
        for (int i = 0; i < 10; ++i)
            name += Characters[random() % Characters.size()];
        path = (month / (name + L".png")).wstring();
        file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    } while (file == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_EXISTS);
    if (file == INVALID_HANDLE_VALUE)
        return {};
    DWORD written = 0;
    const bool done = WriteFile(file, png.data(), DWORD(png.size()), &written, nullptr) && written == png.size();
    CloseHandle(file);
    if (!done)
        DeleteFileW(path.c_str());
    return done ? path : std::wstring();
}

bool copyPicture(HWND window, const Pixels& picture) {
    const std::vector<uint8_t> bitmap = dib(picture);
    return copy(window, {CF_DIB, globalCopy(bitmap.data(), bitmap.size())}, pngFormat());
}

void givePng(HWND window, UINT message, const std::vector<uint8_t>& png) {
    if (png.empty())
        return;
    if (message == WM_RENDERFORMAT) { // Whoever wants it has the clipboard open.
        SetClipboardData(pngFormat(), globalCopy(png.data(), png.size()));
    } else if (openClipboard(window)) {
        // Something else may have been copied since.
        if (GetClipboardOwner() == window)
            SetClipboardData(pngFormat(), globalCopy(png.data(), png.size()));
        CloseClipboard();
    }
}

bool copyText(HWND window, const std::wstring& text) {
    return copy(window, {CF_UNICODETEXT, globalCopy(text.c_str(), (text.size() + 1) * sizeof(wchar_t))});
}

} // namespace snag
