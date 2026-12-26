// Where a result goes: the clipboard and a file. Nothing in here is loaded before there is a result.
#pragma once

#include "draw/Painter.h"

#include <windows.h>

#include <string>
#include <vector>

namespace snag {

// Empty when it failed.
std::vector<uint8_t> encodePng(const Pixels& picture);

// <folder>\2026-12\<program>_<10 random characters>.png, creating the folders: the names the owner's ShareX gives, with _
// for a space and the day of the month where there is no program. Never replaces a file. Empty when it failed.
std::wstring savePicture(const std::vector<uint8_t>& png, const std::wstring& folder, const std::wstring& program);

// The window becomes the clipboard's owner and may be hidden. It promises a PNG as well, which programs prefer but which
// takes longer: givePng answers the window's WM_RENDERFORMAT, and WM_RENDERALLFORMATS when it is destroyed.
bool copyPicture(HWND window, const Pixels& picture);
void givePng(HWND window, UINT message, const std::vector<uint8_t>& png);
bool copyText(HWND window, const std::wstring& text);

} // namespace snag
