local visible = false
local overlay = mp.create_osd_overlay("ass-events")

local function label(x, y, text)
    return string.format("{\\an5\\pos(%d,%d)\\fs30\\bord4}%s", x, y, text)
end

local function draw()
    if not visible then return end
    overlay.res_x = 1024
    overlay.res_y = 600
    local pause = mp.get_property_bool("pause") and "Riprendi" or "Pausa"
    local elapsed = mp.get_property_osd("time-pos", "--:--")
    local duration = mp.get_property_osd("duration", "--:--")
    overlay.data = table.concat({
        label(94, 44, "Indietro"), label(512, 475, elapsed .. " / " .. duration),
        label(128, 540, "-10 s"), label(384, 540, pause),
        label(640, 540, "+10 s"), label(896, 540, "Stop")
    }, "\n")
    local pos = mp.get_property_number("percent-pos")
    if pos and mp.get_property_bool("seekable") then
        local function bar(right, color)
            return string.format("{\\an7\\pos(64,430)\\bord1\\1c&H%s&\\p1}m 0 0 l %d 0 %d 12 0 12", color, right, right)
        end
        local width = math.floor(math.max(0, math.min(100, pos)) * 8.96)
        overlay.data = overlay.data .. "\n" .. bar(896, "555555")
        if width > 0 then overlay.data = overlay.data .. "\n" .. bar(width, "FFFFFF") end
    end
    overlay:update()
end

mp.register_script_message("controls", function(value)
    visible = value == "on"
    if visible then draw() else overlay:remove() end
end)
mp.register_script_message("seek-percent", function(value)
    local percent = tonumber(value)
    if percent and percent >= 0 and percent <= 100 and mp.get_property_bool("seekable") then
        mp.commandv("seek", percent, "absolute-percent", "exact")
    end
end)
mp.add_periodic_timer(0.5, draw)
mp.register_event("file-loaded", function()
    if not mp.get_property_number("vid") then mp.commandv("quit", 2) end
end)
