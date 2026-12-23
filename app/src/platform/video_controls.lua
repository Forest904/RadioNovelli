local visible = false
local overlay = mp.create_osd_overlay("ass-events")
local log = require("mp.msg")

local function label(x, y, text)
    return string.format("{\\an5\\pos(%d,%d)\\fs30\\bord4}%s", x, y, text)
end

local function draw()
    if not visible then return end
    overlay.res_x = VIDEO_WIDTH
    overlay.res_y = VIDEO_HEIGHT
    local pause = mp.get_property_bool("pause") and "Riprendi" or "Pausa"
    local elapsed = mp.get_property_osd("time-pos", "--:--")
    local duration = mp.get_property_osd("duration", "--:--")
    overlay.data = table.concat({
        label(VIDEO_BACK_W/2, VIDEO_BACK_H/2, "Indietro"), label(VIDEO_WIDTH/2, 475, elapsed .. " / " .. duration),
        label(VIDEO_CELL_W*1/2, VIDEO_ROW_Y, "-10 s"), label(VIDEO_CELL_W*3/2, VIDEO_ROW_Y, pause),
        label(VIDEO_CELL_W*5/2, VIDEO_ROW_Y, "+10 s"), label(VIDEO_CELL_W*7/2, VIDEO_ROW_Y, "Stop")
    }, "\n")
    local pos = mp.get_property_number("percent-pos")
    if pos and mp.get_property_bool("seekable") then
        local function bar(right, color)
            return string.format("{\\an7\\pos(%d,%d)\\bord1\\1c&H%s&\\p1}m 0 0 l %d 0 %d %d 0 %d", VIDEO_SEEK_X, VIDEO_SEEK_Y, color, right, right, VIDEO_SEEK_H, VIDEO_SEEK_H)
        end
        local width = math.floor(math.max(0, math.min(100, pos)) * VIDEO_SEEK_W / 100)
        overlay.data = overlay.data .. "\n" .. bar(VIDEO_SEEK_W, "555555")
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
local function video_progress()
    if not mp.get_property_number("vid") then return end
    log.info(string.format("LOCAL_VIDEO_PROGRESS position=%.2f vo_dropped=%d decoder_dropped=%d",
        mp.get_property_number("time-pos", -1), mp.get_property_number("frame-drop-count", -1),
        mp.get_property_number("decoder-frame-drop-count", -1)))
end

local progress_timer = mp.add_periodic_timer(10, video_progress)
progress_timer:stop()
mp.register_event("file-loaded", function()
    if not mp.get_property_number("vid") then
        log.info("LOCAL_VIDEO_STREAM no_video=1")
        mp.commandv("quit", 2)
        return
    end
    log.info(string.format("LOCAL_VIDEO_STREAM format=%s codec=%s size=%dx%d fps=%.3f hwdec=%s",
        mp.get_property("file-format", "unknown"), mp.get_property("video-format", "unknown"),
        mp.get_property_number("width", 0), mp.get_property_number("height", 0),
        mp.get_property_number("container-fps", 0), mp.get_property("hwdec-current", "unknown")))
    progress_timer:resume()
end)
mp.register_event("end-file", function(event)
    progress_timer:stop()
    video_progress()
    log.info(string.format("LOCAL_VIDEO_END reason=%s error=%s", event.reason or "unknown",
        event.error or "none"))
end)
