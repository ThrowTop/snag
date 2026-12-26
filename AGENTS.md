# snag

A screen magnifier to draw on, a screenshot tool, a text reader and a colour picker, one mode per start, started for a shortcut, by HyprWin
on the owner's PC. `README.md` describes it for users. Read `docs/handoff.md` when a session starts and rewrite it
before it ends. After the context was compacted, read the code you work on or learn from again: the summary is not enough (owner).

- Nothing stays running where HyprWin has the shortcuts (owner). Only `snag listen`, for the owner's laptop without it, has
  a tray icon, shortcuts and a settings file; it starts snag anew for each, so the modes know nothing of it. Escape ends a mode, or first a text being typed.
- Quick startup matters most (owner). After a change to the start or the libraries run `dev.ps1 -Task startup`:
  about 23 ms from the start of the process to zoom's first picture of one monitor on the owner's PC, about 15 of them
  the screen capture. The window is made during the capture, which mostly waits. What only a finished result needs
  (ole32, the PNG encoder, the Windows Runtime) loads when there is one.
- It draws on the CPU for that reason: the first Direct2D frame alone took 170 ms, the graphics driver loading.
  A picture takes under 1 ms at 1920x1080. No UI library either: `Painter` draws the shapes, icons and panels, GDI only
  the text (four times larger, `Text` shrinks it: smoother than GDI's own), everything again for each picture.
- It should look like macOS, as the owner's AppleUIKit does, but never use that library (owner: too heavy). Take from it
  what works on the CPU: the continuous corners, and the toolbar symbols drawn beforehand into `src/ui/Symbols.pgm` by
  `tools/symbols/export.ps1`, which reads its checkout and changes nothing there.
  The icon is drawn with it too, `tools/icon/export.ps1`, as in the owner's rgb and beam.
- C++ and plain Win32 only, runtime linked in.
- `src/draw/` has no Windows in it, so tests cover it: `Painter` (soft-edged shapes), `Color`, `View` (what is visible, and
  drawing it), `Sketch` (the shapes, changing them, undo). `src/platform/`: `Screen` (capture, monitors, windows), `Output`
  (PNG, file, clipboard), `TextReader` (Windows' recognition, four times) `TextLines` (one text of that) and `Settings` (of `listen`). `src/ui/`: `Overlay` (window, message loop; a mode derives from it), `Drawing`
  (mouse, keys and typing for a `Sketch`, and its texts, the `Toolbar` and its `ColorPicker`), `Selection` (a window or region), `Magnifier`, `RegionInfo`,
  `Glass` (their material), `Text`, `Symbols`.
  `src/modes/`: one class per mode, `Listen` without an overlay. `UpdateLayeredWindow` puts up the first picture before the window is shown, so it
  never flashes empty.
- Code style is the owner's, as in `C:\custom\code\keetv2`: camelCase functions, PascalCase types, files and constants,
  `m_` for private members, includes from `src/`, comments only for the why, no exceptions or RTTI. `.clang-format`.
- The project knows HyprWin, the program does not (owner): nothing in `src/` detects, calls or needs it. How HyprWin starts
  snag, what its window needs for that, and `snag.lua` are in `docs/hyprwin.md`. Read it before a change to
  the window, the command line or the Lua helper.
- Test only through `dev.ps1 -Task test` or `--test <x> <y>`: second monitor, posted messages, the owner's mouse,
  keyboard, clipboard and front window left alone. Test pictures show a backdrop, never what the owner has open.
  A normal start takes the pointer: leave that to the owner.
- Build and test through `dev.ps1`. Keep owner guidance here or in `docs/`, never in an agent's own memory.
- A release: raise the version in `CMakeLists.txt`, push, then Actions > Release > Run workflow (`release.yml`), by the owner.
- `README.md` shows only the toolbar, large and explained, no made-up scenes (owner). `dev.ps1 -Task picture` draws it: again after a
  change to its look. `assets/numbers.svg` has measured numbers only; correct it when size, memory or start change.
- The owner makes all commits. No co-author line and no mention of an AI tool in them.
