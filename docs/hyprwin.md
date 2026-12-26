# snag and HyprWin

HyprWin is the owner's window manager for Windows, configured in Lua (LuaJIT). It starts snag for a key. **This project
knows about HyprWin; the program must not:** nothing in `src/` detects, calls or needs it. snag gets command line options
and works the same from a terminal, a shortcut or AutoHotkey. Everything about HyprWin stays in `snag.lua` and the docs.

## Where things are

- Workspace: `C:\custom\code\hw`, with its own rules in `AGENTS.md`. Read it freely; change HyprWin only when the owner
  asks for that.
- Lua API: `C:\custom\code\hw\LUA_API.md`, signatures in `hyprwin\hw_annotations.lua`. Launching: `hyprwin\src\win\launch.cpp`.
- The owner's config: `C:\custom\code\hw\hyprwin\build\output\hyprwin.lua`. Private: never copy it into this repository.
  It points at `build/release/snag.exe` here, so a build is live at the next key press. A new path or option there needs
  a config reload.

## Keys

- `hw.bind("1", fn)` is SUPER+1. HyprWin's keyboard hook handles it and swallows the key. One call per press, no repeat.
  While SUPER is held, other keys do not reach snag either, Escape included.
- `hw.register_hotkey("PRINTSCREEN", fn)` is a key without SUPER, through Windows' `RegisterHotKey`. It returns `false`
  and a reason when another program has the key; ShareX must be closed. New in 2.4.5, not released yet.
- Callbacks run on HyprWin's Lua thread and are cut off after 50 ms. `hw.launch` returns at once.

## Starting snag: `hw.launch(path, args)`

- `args` is one string, put behind the quoted path as it is. Whoever builds it does the quoting.
- HyprWin runs as administrator but starts snag as the normal user, without a console: nobody sees printed output.
- The working directory is HyprWin's config folder, so paths in options must be absolute.
- It then waits up to 3 s for a window and puts it in front, which Windows often refuses to a new program itself. The
  window must be visible, not cloaked, and without `WS_EX_NOACTIVATE`.
- It takes any new window in those 3 s, also another program's. If snag ends without showing one, such as when the
  shortcut closes an open snag, a window that happens to open just then gets the front. Harmless so far.
- `hw.run` starts through Explorer and does not put the window in front. Do not use it.

## `snag.lua`

An optional file at the root of this repository; the owner's config uses it. `scale` below is planned. A table of settings, and one function per mode that returns
a function for a key. It only builds the options and calls `hw.launch`.

```lua
local snag = dofile("C:/custom/code/snag/snag.lua")
snag.folder = "C:/custom/media/screenshots"

hw.register_hotkey("PRINTSCREEN",       snag.shot())
hw.register_hotkey("SHIFT+PRINTSCREEN", snag.color())
hw.register_hotkey("ALT+PRINTSCREEN",   snag.text())
hw.bind("1",                            snag.zoom({ scale = 2 }))
```

PrintScreen then runs `snag.exe shot --folder "C:/custom/media/screenshots"`.

- Options given to a mode win over the table's, so two keys can do different things.
- Read the table when the key is pressed, not when it is bound, so the order in the config does not matter.
- Only set options are passed; the defaults are the program's. No config file for the modes and no Lua inside snag (owner agreed):
  it would only slow the start.
- `dofile` because `require` looks in HyprWin's config folder only. With the file copied beside `hyprwin.lua`,
  `require("snag")` works too; it must not depend on where it is loaded from, except for finding `snag.exe` by default.
- A quoted path that ends in a backslash would escape its closing quote, so backslashes become slashes.
