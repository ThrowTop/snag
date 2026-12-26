<div align="center">

<img src="assets/icon.png" width="112" alt="snag icon">

# snag

**Freeze the screen. Zoom in, draw on it, take a screenshot, copy text or pick a colour.**

One small program for a few shortcuts. It starts when you press one and ends when it is done.

[![Latest release](https://img.shields.io/github/v/release/ThrowTop/snag?style=for-the-badge&label=latest&color=ff3b30)](../../releases/latest)
[![Downloads](https://img.shields.io/github/downloads/ThrowTop/snag/total?style=for-the-badge&color=30a14e)](../../releases)
[![Windows 10 | 11](https://img.shields.io/badge/Windows-10%20%7C%2011%20x64-6e7681?style=for-the-badge)](#install)
[![Released](https://img.shields.io/github/release-date/ThrowTop/snag?style=for-the-badge&label=released&color=6e7681)](../../releases/latest)

<a href="../../releases/latest/download/snag.exe"><img src="https://img.shields.io/badge/Download_for_Windows-ff3b30?style=for-the-badge&logo=windows&logoColor=white" height="44" alt="Download for Windows"></a>

<br><br>

<img src="screenshots/toolbar.png" width="900" alt="snag's toolbar: select, pen, rectangle, arrow, pixelate, black out, text, colour and undo">

</div>

| Key | | |
|---|---|---|
| 1 | **Select** | move and resize what is drawn; in a screenshot, take a window or region; in zoom, drag the view |
| 2 | **Pen** | draw freely |
| 3 | **Rectangle** | put a box around something |
| 4 | **Arrow** | point at something |
| 5 | **Pixelate** | make an area unreadable |
| 6 | **Black out** | cover an area; nothing of it is left in the picture |
| 7 | **Text** | click and type; Enter begins a new line, Escape or a click elsewhere ends it, a click on a text goes on with it |
| 8 | **Colour** | of what you draw next, and of the selected shape |
| 9 | **Undo** | or Ctrl+Z; also a move, a removal or a colour |

A right click on a shape, or Delete, removes it, and C removes everything. What you just placed can be moved and resized at once, without going back to select. Hold a box or a text anywhere inside, an arrow
or a line on it; of boxes inside each other the smallest is held.

## Small and fast

<div align="center">
<img src="assets/numbers.svg" width="760" alt="Memory while waiting: 0 MB when HyprWin starts snag, 1.6 MB in the tray, ShareX 151 MB. Opening: 21 to 25 ms. The whole program is 820 KB.">
</div>

<sub>Ryzen 7 7800X3D, Windows 11. Memory is private memory, both in the tray with no window open: snag 0.1.0, and ShareX 22.2 with fresh settings.
Opening is the median of 30 starts on one 1920x1080 monitor.</sub>

## With HyprWin: nothing runs until you need it

[HyprWin](https://github.com/ThrowTop/hyprwin) is a small window manager for Windows with shortcuts in Lua. Let it start snag, and snag is not even in the
tray: no process, no memory. A key starts it, it does its job, and it is gone. Use [snag.lua](snag.lua):

```lua
local snag = dofile("C:/tools/snag.lua")
snag.path = "C:/tools/snag.exe" -- not needed in a checkout of this repository that you built
snag.folder = "C:/screenshots"

hw.bind("1", snag.zoom())
hw.register_hotkey("PRINTSCREEN", snag.shot())
hw.register_hotkey("SHIFT+PRINTSCREEN", snag.color())
hw.register_hotkey("ALT+PRINTSCREEN", snag.text())
```

`hw.register_hotkey` needs HyprWin 2.4.5; `hw.bind`, for Super and a key, works in older ones too.

Anything else that can start a program works as well, such as AutoHotkey:

```
snag                           # wait in the tray for shortcuts of its own, as does snag listen
snag zoom                      # magnify the monitor under the pointer and draw on it
snag shot --folder C:\shots    # copy a region or a window, and save it as a PNG; without a folder it is only copied
snag text                      # copy the text in a region or a window
snag color                     # copy the colour of a pixel
```

## Shot

Click a window or drag a region. The picture is on the clipboard at once, and saved as a PNG if you gave a folder.

| | |
|---|---|
| Click | take the outlined window |
| Drag | take a region, with its position and size beside it; done when you let go |
| Wheel | enlarge or shrink what the round magnifier shows |
| Side buttons | back: all monitors; forward: the one under the pointer |
| Right button | drop the region, remove the shape under it, back from drawing to selecting, or close |

Pictures are saved as `<folder>\2026-12\brave_fy8olynFpz.png`: the month, the program (`_` for a
space; the day where there is none), and random characters, as ShareX names them.

## Zoom

| | |
|---|---|
| Move the mouse | move the view |
| Wheel | zoom, 1x to 32x; while drawing, around the pointer |
| Left button, or the key of a tool | start drawing |
| Right button | remove the shape under it; otherwise back from drawing to moving; once more closes |

## Text

Click a window or drag a region, as in a screenshot, and its text is on the clipboard. Windows' own text recognition
reads it, on this PC, in English; without English installed, in a language of yours. It is good with sentences and
less so with single characters: check a password or a code, where `l`, `1`, `O` and `0` look alike.

## Color

A click copies `209060`, Ctrl+click `32, 144, 96`. The wheel works as in a screenshot.

## Install

1. Download `snag.exe` from the [latest release](../../releases/latest) and put it where it can stay.
2. Double-click it. It waits in the tray, and the menu of its icon starts it with Windows.

| | |
|---|---|
| PrintScreen | shot |
| Alt+PrintScreen | text |
| Shift+PrintScreen | color |
| Ctrl+PrintScreen | zoom |

"Edit shortcuts and folder" in the menu opens `%APPDATA%\snag\snag.ini`; saving it is enough. If PrintScreen opens
Windows' own tool instead, turn that off in Settings > Accessibility > Keyboard.

Escape, or a shortcut again, closes it in every mode; while you type a text, Escape only ends the text.

snag is not signed yet, so Windows may show "Windows protected your PC": **More info**, then **Run anyway**.

Windows 10 or 11, x64.

## Build it

Needs Windows, PowerShell 7, LLVM (Clang), the Windows SDK, CMake 4.3 and Ninja.

```powershell
./dev.ps1                 # build/release/snag.exe
./dev.ps1 -Task test
./dev.ps1 -Task startup   # milliseconds until the first picture, for each mode
```
