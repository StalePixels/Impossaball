-- A probe for pinesy-harness: does the steps in BALL_STAGE, with semicolons between them.
-- T is in seconds from the power, with a + in front from the first call of play_life, or with a *
-- in front from each call of it.
--   T down KEY    T up KEY    T tap KEY       names of MAME's key fields
--   T poke NAME+OFFSET VALUE ...              bytes of a variable, by its name in the link map
--   T print NAME+OFFSET COUNT                 bytes of a variable, to the log
--   T log SECONDS NAME:COUNT ...              the same in each frame, when they change
--   T pass SECONDS NAME:COUNT ...             the same after each pass of the rules
--   T speed SECONDS                           pictures and frames, and the longest wait for one
--   T hold SECONDS NAME+OFFSET VALUE ...      writes the bytes in each frame
--   T player SECONDS SEED                     holds O, P, S, Q and M at random, mostly to the right,
--                                             while a life goes on
--   T notes SECONDS                           the time and the byte of each note of the play
--   T cost SECONDS                            the time from each part of a picture to the next, in ms
--   T sixty                                   60 Hz
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem, io_space = cpu.spaces["program"], cpu.spaces["io"]
local ram = emu.item(m.devices[":ram"].items["0/m_pointer"])     -- page p is at 0x40000 + p * 0x2000
local at, bank, keys, steps, ups, logs = {}, {}, {}, {}, {}, {}
for l in io.lines(os.getenv("BALL_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) bank[n] = tonumber(l:match(", BANK_(%d+),")) end
end
for _, p in pairs(m.ioport.ports) do for n, f in pairs(p.fields) do keys[n] = f end end
local function key(k, v)
    for n, f in pairs(keys) do
        if n:lower() == k:lower() or n:lower():match("^" .. k:lower() .. "%s") then f:set_value(v) end
    end
end
-- the byte in RAM, whatever is mapped
local function where(x)
    local n, o = x:match("^([%w_]+)%+?(%d*)$")
    assert(at[n], "no variable " .. n)
    local a, page = (at[n] & 0xFFFF) + (tonumber(o) or 0)
    if bank[n] then page = bank[n] * 2 + ((a >> 13) & 1) else page = ({ [4] = 4, [5] = 5 })[a >> 13] end
    return 0x40000 + page * 0x2000 + (a & 0x1FFF)
end
local function bytes(x, n)
    local o, a = {}, where(x)
    for i = 0, n - 1 do o[#o + 1] = string.format("%02x", ram:read(a + i)) end
    return table.concat(o, " ")
end
for s in os.getenv("BALL_STAGE"):gmatch("[^;]+") do
    local w = {}
    for x in s:gmatch("%S+") do w[#w + 1] = x end
    if w[1] then w.rel = w[1]:sub(1, 1) == "+"; w.each = w[1]:sub(1, 1) == "*"; w.t = tonumber((w[1]:gsub("%*", ""))); steps[#steps + 1] = w end
end
local began, life, passes, speeds = nil, nil, {}, {}
LIFE = mem:install_read_tap(at.play_life & 0xFFFF, at.play_life & 0xFFFF, "life", function(o, d, mask)
    if mem:read_u8(at.lives) > 0 and mem:read_u8(at.lives) < 10 and cpu.state["PC"].value == at.play_life & 0xFFFF and m.time:as_double() > 15 then
        life = m.time:as_double()
        for _, w in ipairs(steps) do if w.each then w.done = false end end
        if not began then began = life print(string.format("harness: stage began %.3f", began)) end
        print(string.format("harness: stage life at %.2f level %d lives %d", life, mem:read_u8(at.level), mem:read_u8(at.lives)))
    end end)
local function run(w, t)
    if w[2] == "down" then key(w[3], 1)
    elseif w[2] == "up" then key(w[3], 0)
    elseif w[2] == "tap" then key(w[3], 1) ups[#ups + 1] = { t + 0.15, w[3] }
    elseif w[2] == "poke" then for i = 4, #w do ram:write(where(w[3]) + i - 4, tonumber(w[i])) end
    elseif w[2] == "print" then print("harness: stage " .. w[1] .. " " .. w[3] .. " " .. bytes(w[3], tonumber(w[4])))
    elseif w[2] == "log" then
        local l = { stop = t + tonumber(w[3]), last = "" }
        for i = 4, #w do l[#l + 1] = w[i] end
        logs[#logs + 1] = l
    elseif w[2] == "pass" then
        local l = { stop = t + tonumber(w[3]) }
        for i = 4, #w do l[#l + 1] = w[i] end
        passes[#passes + 1] = l
    elseif w[2] == "speed" then speeds[#speeds + 1] = { stop = t + tonumber(w[3]), name = w[1], pictures = 0, first = bytes("frames", 1), frames = 0, most = 0, lost = 0 }
    elseif w[2] == "player" then player = { stop = t + tonumber(w[3]), seed = tonumber(w[4]), next = 0 }
    elseif w[2] == "hold" then holds[#holds + 1] = { stop = t + tonumber(w[3]), w = w }
    elseif w[2] == "cost" then cost = { stop = t + tonumber(w[3]), sum = {}, most = {}, n = {} }
    elseif w[2] == "notes" then notes_stop = t + tonumber(w[3])
    elseif w[2] == "sixty" then
        io_space:write_u8(0x243B, 5) io_space:write_u8(0x253B, io_space:read_u8(0x253B) | 4)
    end
end
-- calls `f` when the CPU starts the function `name` of bank play
local function on_call(name, f)
    local a = at[name] & 0xFFFF
    return mem:install_read_tap(a, a, name, function(o, d, mask)
        if cpu.state["PC"].value == a and mem:read_u8(at.lives) > 0 and began then f(m.time:as_double()) end
    end)
end
local seen_pass = 0
holds = {}
local function taps_on()
CLIP = on_call("clip_play", function(t)
    if notes_stop and t < notes_stop then
        local hl = cpu.state["HL"].value
        print(string.format("harness: log note %.4f %02x", t, mem:read_u8(hl)))
    end
end)
PASSED = on_call("scene_passed", function(t)
    seen_pass = t
    for _, l in ipairs(passes) do
        if t < l.stop then
            local o = {}
            for _, x in ipairs(l) do local n, c = x:match("(.-):(%d+)") o[#o + 1] = bytes(n, tonumber(c)) end
            print(string.format("harness: log pass %.3f %s", t, table.concat(o, " | ")))
        end
    end
end)
PARTS = {}
for _, name in ipairs({ "scene_take", "rules_pass", "scene_passed", "pass_frames", "scene_make", "view_make", "view_send" }) do
    PARTS[name] = on_call(name, function(t)
        if not cost or t > cost.stop then return end
        if cost.last then
            local c, k = (t - cost.at) * 1000, cost.last .. " to " .. name
            cost.sum[k] = (cost.sum[k] or 0) + c
            cost.n[k] = (cost.n[k] or 0) + 1
            if c > (cost.most[k] or 0) then cost.most[k] = c end
        end
        cost.last, cost.at = name, t
    end)
end
SENT = on_call("view_send", function(t)
    for _, s in ipairs(speeds) do
        if t < s.stop then
            s.pictures = s.pictures + 1
            local now = tonumber(bytes("frames", 1), 16)
            if s.last and t - s.at < 0.5 then           -- not over the screens between two lives
                local gone = (now - s.last) & 255
                s.frames = s.frames + gone
                if gone > s.most then s.most = gone end
            end
            s.last, s.at = now, t
            local lost = tonumber(bytes("sprites_lost", 1), 16)
            if lost > s.lost then s.lost = lost end
        end
    end
end)
end
STAGE = emu.add_machine_frame_notifier(function()
    local t = m.time:as_double()
    -- a tap in a bank works only when it is made while the bank is there
    if began and not PASSED and t > began + 0.05 then taps_on() end
    for _, w in ipairs(steps) do
        if not w.done and (not w.rel or began) and (not w.each or life) and t >= w.t + (w.rel and began or w.each and life or 0) then w.done = true run(w, t) end
    end
    if player and t < player.stop then
        local on = t - seen_pass < 0.3 and bytes("dying", 1) == "00"
        if not on then
            for _, k in ipairs({ "o", "p", "s", "q", "m" }) do key(k, 0) end
            player.next = 0
        elseif t > player.next then
            player.next = t + 0.35
            local function r(n) player.seed = (player.seed * 1103515245 + 12345) & 0x7FFFFFFF return (player.seed >> 16) % n end
            local a, d = r(10), r(3)
            key("p", a < 7 and 1 or 0) key("o", a == 9 and 1 or 0)
            key("s", d == 1 and 1 or 0) key("q", d == 2 and 1 or 0) key("m", r(3) == 0 and 1 or 0)
        end
    end
    for _, h in ipairs(holds) do
        if t < h.stop then for i = 5, #h.w do ram:write(where(h.w[4]) + i - 5, tonumber(h.w[i])) end end
    end
    if cost and t > cost.stop and not cost.done then
        cost.done = true
        for k, v in pairs(cost.sum) do
            print(string.format("harness: stage cost %-28s %6.2f mean, %6.2f most, %d times", k, v / cost.n[k], cost.most[k], cost.n[k]))
        end
    end
    for _, s in ipairs(speeds) do
        if t >= s.stop and not s.done then
            s.done = true
            print(string.format("harness: stage %s speed: %d pictures in %d frames, %d at most for one; %d tiles lost at most", s.name, s.pictures, s.frames, s.most, s.lost))
        end
    end
    for _, u in ipairs(ups) do if not u.done and t >= u[1] then u.done = true key(u[2], 0) end end
    for _, l in ipairs(logs) do
        if t < l.stop then
            local o = {}
            for _, x in ipairs(l) do local n, c = x:match("(.-):(%d+)") o[#o + 1] = bytes(n, tonumber(c)) end
            o = table.concat(o, " | ")
            if o ~= l.last then l.last = o print(string.format("harness: log %.3f %s", t, o)) end
        end
    end
end)
