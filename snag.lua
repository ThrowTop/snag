-- Optional helper for HyprWin: each function returns one for a key. The options of a call win over the table's.
--
--   local snag = dofile("C:/custom/code/snag/snag.lua")
--   snag.folder = "C:/custom/media/screenshots"
--   hw.register_hotkey("PRINTSCREEN", snag.shot())

local here = debug.getinfo(1, "S").source:match("^@(.*[/\\])") or ""

local snag = {
    path = here .. "build/release/snag.exe",
    folder = nil, -- Where shot() saves; without one it only copies.
}

local function launcher(mode, names)
    return function(options)
        options = options or {}
        return function()
            -- Read at the key press, so the table may be set after the bind.
            local args = { mode }
            for _, name in ipairs(names) do
                local value = options[name] or snag[name]
                if value then
                    -- A backslash before the closing quote would escape it.
                    args[#args + 1] = ('--%s "%s"'):format(name, (tostring(value):gsub("\\", "/")))
                end
            end
            hw.launch(options.path or snag.path, table.concat(args, " "))
        end
    end
end

snag.zoom = launcher("zoom", {})
snag.shot = launcher("shot", { "folder" })
snag.text = launcher("text", {})
snag.color = launcher("color", {})

return snag
