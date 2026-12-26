<img src="assets/icon.png" width="96" alt="">

# snag

Freeze the screen and magnify it, draw on it, take a screenshot, copy text or pick a colour. One small program for a few
shortcuts: it starts when you press one and ends when it is done.

| | |
|---|---|
| `snag` or `snag listen` | wait in the tray for shortcuts of its own |
| `snag zoom` | magnify the monitor under the pointer and draw on it |
| `snag shot --folder <folder>` | copy a region or a window, and save it as a PNG; without a folder it is only copied |
| `snag text` | copy the text in a region or a window |
| `snag color` | copy the colour of a pixel |

## On its own

Double-click `snag.exe`. It waits in the tray, and the menu of its icon starts it with Windows.

| | |
|---|---|
| PrintScreen | shot |
| Alt+PrintScreen | text |
| Shift+PrintScreen | color |
| Ctrl+PrintScreen | zoom |

"Edit shortcuts and folder" in the menu opens `%APPDATA%\snag\snag.ini`; saving it is enough. If PrintScreen opens
Windows' own tool instead, turn that off in Settings > Accessibility > Keyboard.

## Bind it in HyprWin

Then nothing has to run in between.

```lua
local snag = dofile("C:/custom/code/snag/snag.lua")
snag.folder = "C:/screenshots"

hw.bind("1", snag.zoom())
hw.register_hotkey("PRINTSCREEN", snag.shot())
hw.register_hotkey("SHIFT+PRINTSCREEN", snag.color())
hw.register_hotkey("ALT+PRINTSCREEN", snag.text())
```

Escape, or a shortcut again, closes it in every mode; while you type a text, Escape only ends the text.

## Zoom

| | |
|---|---|
| Move the mouse | move the view |
| Wheel | zoom, 1x to 32x; while drawing, around the pointer |
| Left button, or the key of a tool | start drawing |
| Right button | remove the shape under it; otherwise back from drawing to moving; once more closes |

## Shot

| | |
|---|---|
| Click | take the outlined window |
| Drag | take a region, with its position and size beside it; done when you let go |
| Wheel | enlarge or shrink what the round magnifier shows |
| Side buttons | back: all monitors; forward: the one under the pointer |
| Right button | drop the region, remove the shape under it, back from drawing to selecting, or close |

Pictures are saved as `<folder>\2026-12\brave_fy8olynFpz.png`: the month, the program (`_` for a
space; the day where there is none), and random characters, as ShareX names them.

## Draw

In zoom and before you select a screenshot, with the toolbar or a key. In a screenshot it becomes part of the picture.

| | |
|---|---|
| 1 | select: move and resize what is drawn; in a screenshot also take a window or region, in zoom also drag the view |
| 2, 3, 4 | pen, rectangle, arrow |
| 5 | make an area unreadable |
| 6 | black out an area, nothing of it is left in the picture |
| 7 | type a text where you click; Enter begins a new line, Escape or a click elsewhere ends it, a click on a text goes on with it |
| 8 | the colour of the next lines and texts, and of the selected shape |
| 9 or Ctrl+Z | undo, also a move, a removal or a colour |
| Right button on a shape, or Delete | remove it |
| C | remove everything drawn |

What you just placed can be moved and resized at once, without going back to select. Hold a box or a text anywhere inside, an arrow
or a line on it; of boxes inside each other the smallest is held.

## Text

Click a window or drag a region, as in a screenshot, and its text is on the clipboard. Windows' own text recognition
reads it, on this PC, in English; without English installed, in a language of yours. It is good with sentences and
less so with single characters: check a password or a code, where `l`, `1`, `O` and `0` look alike.

## Color

A click copies `209060`, Ctrl+click `32, 144, 96`. The wheel works as in a screenshot.

## Build it

Needs Windows, PowerShell 7, LLVM (Clang), the Windows SDK, CMake 4.3 and Ninja.

```powershell
./dev.ps1                 # build/release/snag.exe
./dev.ps1 -Task test
./dev.ps1 -Task startup   # milliseconds until the first picture, for each mode
```
