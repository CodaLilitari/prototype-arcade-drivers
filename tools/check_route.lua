-- Walks Garfield and Odie through the park and checks that Odie takes all 48 steps.
-- Only the joystick and the jump button are used. The inputs are from Coda's replay.
-- Run the emulator with
-- garfieldr -video none -sound none -nothrottle -autoboot_delay 0
-- -autoboot_script tools/check_route.lua -seconds_to_run 24
-- To watch it, leave out everything but the script.
local m = manager.machine
local ram = m.devices[":maincpu"].spaces["program"]
local n, keys, done = 0, {}, false
for _, port in pairs(m.ioport.ports) do
    for name, field in pairs(port.fields) do
        if name:sub(1, 3) == "P1 " then keys[name:sub(4)] = field end
    end
end
local function set(key, down) keys[key]:set_value(down and 1 or 0) end
-- 1 is up, 5 is right, 9 is down, 13 is left
local function steer(d)
    set("Up", d == 15 or d == 1 or d == 3)
    set("Right", d == 3 or d == 5 or d == 7)
    set("Down", d == 7 or d == 9 or d == 11)
    set("Left", d == 11 or d == 13 or d == 15)
end
local function direction(step)
    if n < 397 then return 7
    elseif step <= 6 then return 5
    elseif step == 7 then return 1
    elseif step <= 10 then return 13
    elseif n < 590 then return 11
    elseif step <= 14 then return 9
    elseif step <= 16 then return 13
    elseif step == 17 then return 15
    elseif step <= 19 then return 11
    elseif step <= 28 then return 5
    elseif step == 29 then return 3
    elseif step <= 32 then return 1
    elseif step == 33 then return 13
    elseif step == 34 then return 11
    elseif step == 35 then return 15
    elseif step == 36 and n < 970 then return 3
    elseif step <= 40 then return 5
    elseif n < 1073 then return 9
    elseif n < 1097 then return 7
    elseif n < 1113 then return 9
    elseif n < 1129 then return 5
    elseif n < 1136 then return 7
    end
    return 5
end

emu.register_frame_done(function()
    n = n + 1
    local step = ram:read_u16(0x8ce) - 0xfbcd
    set("Button 1", n >= 200 and n < 212)
    set("Button 2", (n >= 610 and n < 614) or (n >= 734 and n < 738) or (n >= 1081 and n < 1085))
    if n >= 390 and not done then
        -- After the last step the program puts his next point 32 dots further on
        done = step == 48 and ram:read_u16(0x8c6) == 712 * 64
        steer(done and 0 or direction(step))
        if done then print("Route check passed: 48 steps") end
    end
    if n == 1300 then
        if not done then print("Route check FAILED: Odie is lost at step " .. step) end
        m:exit()
    end
end, "Route check")
