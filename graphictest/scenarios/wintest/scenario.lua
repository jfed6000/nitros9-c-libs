-- Fixed primitives, palette isolation, window selection and key sensing.
local g = require "gxtest"
local screen
for _, candidate in pairs(manager.machine.screens) do screen = candidate; break end
assert(screen, "no screen")

local function press(name)
    local key
    for _, port in pairs(manager.machine.ioport.ports) do
        if port.fields[name] then key = port.fields[name]; break end
    end
    assert(key, "missing key: " .. name)
    key:set_value(1)
    g.wait(1)
    key:clear_value()
    g.wait(1)
end

local exact = { compare = "pixel", max_delta = 0, max_diff_pct = 0 }
g.wait(3)
g.snapshot("01-window-a", exact)
press("UP")
g.snapshot("02-palette-changed", exact)
press("RIGHT")
g.snapshot("03-window-b", exact)
press("LEFT")
g.snapshot("04-window-a-restored", exact)
press("DOWN")
g.snapshot("05-palette-restored", exact)
press("SPACE")
-- A unique marker name proves the caller shell resumed after SPACE. The
-- probe contains no spaces, so it cannot itself trigger the SPACE exit key.
local token = assert(os.getenv("GXTEST_RUN_TOKEN"), "missing run token")
g.type("\r")
local command = "mfree>w" .. token .. "\r"
local nk = manager.machine.natkeyboard
for first = 1, #command, 8 do
    nk:post(command:sub(first, first + 7))
    g.wait(2)
end
g.wait(2)
