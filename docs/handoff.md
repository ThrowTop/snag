# Handoff

Where snag stands and what comes next. Rewrite it before a session ends: the present only, no history.
Updated 2026-12-26.

## Where it stands

- Four modes: `zoom`, `shot`, `text`, `color`; `README.md` has what each does.
- `snag listen`, also a start without a mode, waits in the tray and starts the others for its own shortcuts. For the owner's
  laptop. `%APPDATA%\snag\snag.ini`, written the first time, read again when it is saved. Tested without its icon, menu and
  notifications, and with posted messages instead of keys.
- `snag.lua` builds the options for HyprWin. The owner's config uses it: SUPER+1 zoom, PrintScreen shot, Shift+PrintScreen
  color. `snag.text()` is not bound there yet; ShareX has its OCR on Alt+PrintScreen.
- `shot` follows the owner's ShareX: 20% darker outside, 13 pixel round magnifier with crosshair, whole windows only
  (its `DetectControls` is off), the mouse pointer in the picture, done on release, side buttons, file names
  (`%y-%mo` folders, `%pn_%ra{10}`, without a program `%d_%ra{10}`, `_` for spaces).
- `text` uses Windows' own recognition, as ShareX did up to 22.4. ShareX 22.5 brings PaddleOCR with its models; the owner
  prefers the built-in one, without large files. Alone it loses parts of coloured or lined up text (the owner's Lua config:
  58% of the characters wrong). So four readings run at once, grey at 2x and 3x and black on white at 2x and 4x, and `TextLines`
  puts them together by the places of the words: 2% there, 3 to 4% in code, 0.3% in sentences. Still weak: `l`/`1`/`I`, `O`/`0`,
  `100` as `lee` in Consolas, a lost comma. Indentation and wide gaps become nothing and one space.
- `shot` puts the picture on the clipboard first and only promises the PNG, which it gives when asked or when it ends.
- Drawing (pen, rectangle, arrow, pixelate, black out, text) is shared by `zoom` and `shot`, with a toolbar and the keys 1 to 9
  (owner: numbers, not letters). Shapes can be moved, resized, removed (right click, as in the owner's ShareX) and undone. A tool
  only holds the shape just placed; select holds any. In `shot` you draw
  first and select last, so a plain screenshot costs no extra click.
- The toolbar and labels are frosted glass; the mark glides to the active tool. The owner found flat ones "basic". An
  even line runs inside the whole edge: the owner found AppleUIKit's Liquid Glass light, bright only at the top and
  bottom, wrong for this. `RoundedBox::distance` is corrected near the edge, or lines get thinner on corners.
- A typed text (key 7) has the current colour and 24 pixels on the screen at first; it is part of the picture, so it grows with
  the zoom, unlike lines. Its box follows from the letters and shows while typing (owner), a corner scales it in proportion. While typing all keys are
  letters, so a click elsewhere only ends it: a new one begun there would swallow the tools' numbers. The caret is always
  at the end and does not blink. No paste, no fonts. Texts are above everything else. `src/draw/` knows their boxes,
  `Drawing` draws them, with `Text`.
- `assets/numbers.svg`: private memory after half a minute in the tray, `snag listen` 1.55 MB, ShareX 22.2 150.9 (a portable
  copy, default settings, window closed; 204 with its window open). How fast ShareX opens is not measured: that takes over the owner's screen.
- `.github/workflows/release.yml` follows beam's: started by hand, it builds, tests without windows and publishes `snag.exe`.
  Not run yet. Unsure there: whether GitHub's Windows Server gets the English text recognition the tests need.
- There is no license file yet (beam has MIT), and the repository is private: the README's badges need it public.
- The tray menu is dark when Windows is, through uxtheme's functions 135 and 136 without names, as in HyprWin.
- The colour fills the inner circle of its button, without its number (owner); 8 still opens it.
- A box is held anywhere inside, as in ShareX (owner); lines come first, then the smallest box. So in `shot` a region has
  to start outside a drawn rectangle.
- The colour's popover follows AppleUIKit's (`docs/specs/color-picker-popover-spec.md` there). It changes the next lines and
  the shape with grips; one drag is one undo. A press outside closes it: a tool draws at once, select does nothing more,
  or it would take the screenshot. Every start begins with red.
- A selection shows its position at its top left corner and its size below, each moved when the magnifier, the toolbar or
  the edge of the monitor is in the way. A hovered window shows them too.
- The wheel changes how much the round magnifier shows, in `shot` and `color`.
- Lines are above what is hidden, and black is above pixelated areas: pixelate reads the picture, so it would show again
  what black covers. Pixelate averages blocks of 12 pixels.
- The icon: the corners of a selection around an S drawn with the red pen, on a near-black tile like rgb's and beam's.
- A right click closes when the button is released, or the window below would open its menu. The same for the side
  buttons, which would go back a page.

## Measured

- From the start of the process, one monitor, medians of 40 runs taken in turn with the version before: the picture is
  shown after 23 ms (`zoom`, was 30), 30 (`shot`, was 35), 24 (`color`, was 31) and 26 (`text`), and on the desktop
  3 later. The window is made and put up once, hidden, while the screen is copied; the copy itself ends 1 to 3 later for
  it, at 21. Drawing once in advance as well gained nothing. Not measured: the time from the key to the start of the
  process, and the modes over both monitors, as the owner starts them.
- Reading text: about 100 ms for a region, 0.6 s for a monitor and 0.8 s for both, full of it.
- Drawing at 1920x1080: the picture 0.5 ms, the toolbar 0.8, the open colours 1, region numbers and magnifier 2. In a new
  piece of glass the blur was the cheap part (an eighth), the shadow half of it: it is not drawn below the piece now.
  `StillGlass` keeps a piece until something behind it changes, because the frozen picture does not.
- Two threads capture no faster than one. Listing the windows takes 0.4 ms.
- The PNG of both monitors takes about 90 ms, after the window is gone and the picture can be pasted.

## Not tested

Tests leave the owner's mouse, front window and primary monitor alone. Not confirmed: `shot`, `text` and `color` over both
monitors at once, a real paste into other programs (the clipboard is tested on a window station of its own), the
pointer returning to its place, the shortcut closing an open one, monitors with different scaling.

## Next

1. The first release: run the workflow once with "publish" off.
2. The time from the key to the start of the process, in HyprWin: suggested to the owner, not measured.
3. `snag.lua` gets each new mode and option: `docs/hyprwin.md`.

Suggested to the owner from ShareX, not decided: line width, remembering the colour, numbered steps, highlighter, the
last region again, another language for `text` (Swedish is installed), moving a region with Space while dragging. Older idea: copy from inside zoom, drawings included.
