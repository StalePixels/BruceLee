-- Runs the original in a 48K Spectrum in MAME, from its unpacked memory, and
-- writes its state at each pass. test/rules/run.py starts it.
--   BL_IMAGE  the memory from 0x5B00   BL_LOG  the file to write
--   BL_ROOM   the room to start in     BL_SEED, BL_PASSES
--   BL_MODE   bit 0 two players, bit 1 a player for Yamo, bit 2 no sound,
--             bit 3 Bruce goes to a lamp every 24 passes, and never runs out of falls
-- The lines: "P" a pass begins, with the state; "A" cells that changed; "T" an
-- interrupt, with the two inputs; "R" a room loads; "V" a random number.
-- The game has no menu here, and gets its keys and random numbers from this script.
-- With BL_REAL nothing else is different, and the lines have the time.
local out = assert(io.open(os.getenv("BL_LOG"), "w"))
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem = cpu.spaces["program"]
local f = assert(io.open(os.getenv("BL_IMAGE"), "rb")); local image = f:read("a"); f:close()
local ROOM, PASSES, MODE = tonumber(os.getenv("BL_ROOM")), tonumber(os.getenv("BL_PASSES")), tonumber(os.getenv("BL_MODE") or "0")
local seed = tonumber(os.getenv("BL_SEED") or "1")
local real = os.getenv("BL_REAL")
local function rnd(n) seed = (seed * 1103515245 + 12345) & 0x7fffffff; return (seed >> 12) % n end
local function put(a, ...) for i, v in ipairs { ... } do mem:write_u8(a + i - 1, v) end end
local function hex(a, n) return (mem:read_range(a, a + n - 1, 8):gsub(".", function(c) return string.format("%02x", c:byte()) end)) end

local pass, stopped, last, going = 0, false, nil, false
local function finish(why)
    if stopped then return end
    stopped = true; out:write(why, "\n"); out:close(); m:exit()
end

-- A player that walks, climbs and fights at random, and goes on in one way for a while.
local plans = { { 1, 40 }, { 2, 40 }, { 8, 30 }, { 4, 25 }, { 9, 20 }, { 10, 20 }, { 16, 10 }, { 17, 16 }, { 18, 16 }, { 0, 8 }, { 1, 90 }, { 2, 90 }, { 8, 60 } }
local held = { { 0, 0 }, { 0, 0 } }
local function wish(n)
    local h = held[n]
    if h[2] == 0 then local p = plans[1 + rnd(#plans)]; h[1] = p[1]; h[2] = 3 + rnd(p[2]) end
    h[2] = h[2] - 1
    return h[1]
end

local RANGES = { { 0xcb1c, 18 }, { 0xcbbe, 18 }, { 0xcca5, 18 }, { 0xfe03, 4 }, { 0xfe0e, 2 }, { 0xfe20, 32 }, { 0xfe60, 18 }, { 0xfe72, 15 },
    { 0xfe95, 1 }, { 0xfe99, 1 }, { 0xfe9b, 2 }, { 0xfec2, 6 }, { 0xfed0, 2 }, { 0xfef2, 12 }, { 0xdaf9, 6 }, { 0xdba4, 12 }, { 0xdcbe, 48 }, { 0xdd07, 6 } }
-- The cells of the lamps that are in the room.
local function lamps()
    local t, cells = {}, mem:read_range(0x6040, 0x62ff, 8)
    for i = 1, #cells do
        local c = cells:byte(i)
        if c >= 0x10 and c < 0x17 then t[#t + 1] = i + 63 end
    end
    return t
end
local function pass_start()
    if stopped then return end
    if MODE & 8 ~= 0 and pass % 24 == 23 then
        local t = lamps()
        if #t > 0 then
            local at = t[1 + rnd(#t)]
            local x, y = math.max(0, at % 32 - rnd(2)), math.max(3, (at >> 5) - rnd(3))
            put(0xcca5, 1); put(0xcca7, 1); put(0xcca9, 0); put(0xccab, x, y); put(0xccaf, 0); put(0xccb3, 0); put(0xfed0, 0x30, 0x39)
            out:write("W ", x, " ", y, "\n")
        end
    end
    local cells = mem:read_range(0x6000, 0x62ff, 8)
    if cells ~= last then
        local t = { "A" }
        for i = 1, #cells do
            if not last or cells:byte(i) ~= last:byte(i) then t[#t + 1] = string.format("%x:%x", i - 1, cells:byte(i)) end
        end
        out:write(table.concat(t, " "), "\n"); last = cells
    end
    local t = { "P", tostring(pass) }
    if real then t[#t + 1] = string.format("%.6f", m.time:as_double()) else for _, r in ipairs(RANGES) do t[#t + 1] = hex(r[1], r[2]) end end
    out:write(table.concat(t, " "), "\n")
    pass = pass + 1
    if pass > PASSES then finish("DONE") end
end

local function start()
    for i = 1, #image do mem:write_u8(0x5b00 + i - 1, image:byte(i)) end
    local h = mem:read_u16(0x6400 + 2 * ROOM)
    put(0xc4bd, 0xc3, 0x14, 0xc7)                                   -- no menu
    put(0xc4b9, MODE & 4 ~= 0 and 0 or 1)
    put(0xc007, 0, 0, 0)                                            -- the interrupt reads no keys
    if real then put(0xc7a4, 0, 0, 0) else                          -- nor does the loop
        -- interrupts only while it waits, so that each one is before or after a pass
        put(0xc7a4, 0xfb, 0, 0)
        put(0x5b10, 0xf3, 0x3a, 0x0b, 0xfe, 0xc9); put(0xc7b2, 0xcd, 0x10, 0x5b)
        put(0x9608, 0); put(0xc2b0, 0)
        put(0x5b20, 0xcd, 0x9c, 0xc2, 0xfb, 0xc9); put(0xd9a5, 0xcd, 0x20, 0x5b)
        put(0x5b18, 0xcd, 0x60, 0xc9, 0xfb, 0xc9); put(0xca60, 0xcd, 0x18, 0x5b)
    end
    put(0xdd9a, 0, 0, 0)                                            -- no tune at the end
    if ROOM ~= 0 then put(0xc73d, mem:read_u8(h + 8), mem:read_u8(h + 9)) end
    put(0xc78b, ROOM, ROOM)
    put(0xcac5, 0, 0, 0); put(0xcac8, 0x18, 0xfe)                    -- the end of a game: stay
    put(0x5b00, 0x3a, 0x2f, 0x5b, 0xe6, 3, 0xc9)
    put(0xd768, 0xcd, 0x00, 0x5b, 0)
    put(0xfe07, MODE & 1, MODE >> 1 & 1)
    local W = function(a, name, fn) return mem:install_write_tap(a, a, name, fn) end
    t1 = W(0xfe0c, "pass", function(_, v) if v == 0 and cpu.state["CURPC"].value < 0xd000 then pass_start(); going = true end end)
    t2 = W(0xfe06, "tick", function()
        if stopped or cpu.state["CURPC"].value ~= 0xc014 then return end
        local a, b = wish(1), MODE & 2 ~= 0 and wish(2) or 0
        mem:write_u8(0xfe11, a); mem:write_u8(0xfe12, b)
        if not real then out:write("T ", a, " ", b, "\n") else out:write("T\n") end
    end)
    t3 = W(0xfe03, "room", function() if not stopped then out:write("R\n") end end)
    t4 = mem:install_read_tap(0x5b2f, 0x5b2f, "random", function() local v = rnd(4); if not stopped then out:write("V ", v, "\n") end; return v end)
    cpu.state["SP"].value = 0xffff; cpu.state["IY"].value = 0x5c3a
    cpu.state["IFF1"].value = 0
    cpu.state["PC"].value = 0xe200

end

local frames, seen, since = 0, 0, 0
notify = emu.add_machine_frame_notifier(function()
    frames = frames + 1
    if frames == 100 then start() end
    if pass ~= seen then seen, since = pass, frames end
    if frames > 100 and frames - math.max(since, 100) > 400 then finish("STOPPED " .. string.format("%04x", cpu.state["PC"].value)) end
end)
