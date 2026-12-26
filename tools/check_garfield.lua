-- Local regression check for the converted set. Run the emulator with
-- garfield -video none -sound none -nothrottle -autoboot_delay 0
-- -autoboot_script tools/check_garfield.lua -seconds_to_run 22
-- A successful run prints "Garfield checks passed" and exits.
local m = manager.machine
local ram = m.devices[":maincpu"].spaces["program"]
local n, failures = 0, 0
local function check(a, v)
    local got = ram:read_u16(a)
    if got ~= v then
        print(string.format("Frame %d address %04x expected %04x got %04x", n, a, v, got))
        failures = failures + 1
    end
end
local function set(key, down)
    for _, port in pairs(m.ioport.ports) do
        for name, field in pairs(port.fields) do
            if name == "P1 " .. key then field:set_value(down and 1 or 0) end
        end
    end
end
local events = {}
local function hold(key, a, b)
    events[a] = function() set(key, true) end
    events[b] = function() set(key, false) end
end
hold("Button 1", 200, 212)
hold("Down", 500, 640)
hold("Up", 660, 800)
hold("Right", 820, 960)
hold("Button 2", 1000, 1006)

emu.register_frame_done(function()
    n = n + 1
    if events[n] then events[n]() end
    if n == 520 then
        check(0x10a, 2)
        check(0x1ca, 0x5c00) -- Garfield moved down
        check(0x1f8, 0x6600) -- Odie stayed put
    elseif n == 900 then
        check(0x4388, 0x650)
        check(0x438a, 0x651)
        check(0x438c, 0x650)
        check(0x438e, 0x651)
    elseif n == 1020 then
        check(0x1cc, 0x10a0) -- Garfield jumped
        check(0x1fa, 0)
    elseif n == 1050 then
        check(0x1cc, 0)
        print(failures == 0 and "Garfield checks passed" or "Garfield checks FAILED")
        m:exit()
    end
end, "Garfield checks")
