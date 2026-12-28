-- next.py's code for lockstep.py: a game with random inputs, from one room, with a log
-- of the state before each pass. The random numbers and the inputs come from here.
--   BL_ROOM, BL_SEED, BL_MODE (as in test/rules), BL_LOG, BL_PASSES
local k = N.keep
local at = N.at
local BRUCE = at.figure + 36
if not k.started then
    k.started = true
    k.room, k.mode, k.left = tonumber(os.getenv("BL_ROOM")), tonumber(os.getenv("BL_MODE")), tonumber(os.getenv("BL_PASSES"))
    k.seed = tonumber(os.getenv("BL_SEED"))
    k.out = assert(io.open(os.getenv("BL_LOG"), "w"))
    k.out:setvbuf("line")
    k.pass, k.late, k.worst = 0, 0, 0
    k.rnd = function(n) k.seed = (k.seed * 1103515245 + 12345) & 0x7fffffff; return (k.seed >> 12) % n end
    local plans = { { 1, 40 }, { 2, 40 }, { 8, 30 }, { 4, 25 }, { 9, 20 }, { 10, 20 }, { 16, 10 }, { 17, 16 }, { 18, 16 }, { 0, 8 }, { 1, 90 }, { 2, 90 }, { 8, 60 } }
    local held = { { 0, 0 }, { 0, 0 } }
    local function wish(n)
        local h = held[n]
        if h[2] == 0 then local p = plans[1 + k.rnd(#plans)]; h[1] = p[1]; h[2] = 3 + k.rnd(p[2]) end
        h[2] = h[2] - 1
        return h[1]
    end
    local function hex(a, n) return (N.mem:read_range(a, a + n - 1, 8):gsub(".", function(c) return string.format("%02x", c:byte()) end)) end
    local ranges = { { at.figure, 54 }, { at.room, 1 }, { at.player, 1 }, { at.rooms, 2 }, { at.taken, 64 }, { at.sparks, 18 }, { at.runners, 15 }, { at.movers, 72 },
        { at.best, 6 }, { at.falls, 2 }, { at.score, 12 }, { at.flow, 1 }, { at.life_lit, 1 }, { at.area, 0x300 } }
    k.taps = {}
    local function pc() return N.cpu.state["CURPC"].value end
    -- the start: the room of BL_ROOM, and Bruce where he starts again in it
    if k.room > 0 then
        k.taps[1] = N.mem:install_write_tap(BRUCE + 6, BRUCE + 7, "place", function(a, v)
            if k.moved or N.r8(at.room) ~= 255 then return end
            k.p = k.p or N.ram(60, 0x400 + 2 * k.room, 2)
            local h = k.p:byte(1) + 256 * k.p:byte(2) - 0x6000
            return N.ram(60 + (h >> 13), (h & 0x1fff) + 8 + a - BRUCE - 6, 1):byte()
        end)
        k.taps[2] = N.mem:install_write_tap(at.rooms, at.rooms + 1, "rooms", function(a, v) if not k.moved then if a == at.rooms then k.moved = true end; return k.room end end)
    end
    k.taps[3] = N.mem:install_write_tap(at.two_players, at.two_players, "two", function() return k.mode & 1 end)
    k.taps[4] = N.mem:install_write_tap(at.human_yamo, at.human_yamo, "human", function() return k.mode >> 1 & 1 end)
    k.taps[5] = N.mem:install_write_tap(at.input_a, at.input_b, "inputs", function(a, v)
        if k.want and pc() > 0x8000 and pc() < 0xc000 then return a == at.input_a and k.want[1] or k.want[2] end
    end)
    k.taps[6] = N.mem:install_read_tap(at.inputs_read, at.inputs_read, "pass", function()
        if pc() ~= at.inputs_read or k.done then return end
        local t = {}
        for _, r in ipairs(ranges) do t[#t + 1] = hex(r[1], r[2]) end
        k.out:write("S ", table.concat(t, " "), "\n")
        if k.pass == 0 then
            local f = assert(io.open(os.getenv("BL_LOG") .. ".layer2", "wb"))
            for p = 0, 5 do f:write(N.ram(2 * N.reg(0x12) + p, 0, 0x2000)) end
            f:close()
        end
        local now = N.machine.time:as_double()
        -- a pass in each frame: a longer time is a late one, or a new room, a death, a wait
        if k.then_ and k.room_then == N.r8(at.room) and N.r8(BRUCE + 10) == k.dying then
            local d = (now - k.then_) / 0.02
            if d > k.worst and d < 6 then k.worst = d end
            if d > 1.5 and d < 6 then k.late = k.late + 1 end
        end
        k.then_, k.room_then, k.dying = now, N.r8(at.room), N.r8(BRUCE + 10)
        k.want = { wish(1), k.mode & 2 ~= 0 and wish(2) or 0 }
        local r = k.rnd(128)
        N.w8(at.random_now, 0x3e); N.w8(at.random_now + 1, r)
        k.out:write(string.format("I %d %d %d\n", k.want[1], k.want[2], r))
        k.pass = k.pass + 1
        if k.pass > k.left then
            k.done = true; k.out:close()
            N.say(string.format("%d passes, %d late, the longest %.2f frames", k.pass, k.late, k.worst))
            N.machine:exit()
        end
    end)
end
if N.r8(at.room) == 255 or N.r8(at.falls) == 0 then
    local f = math.floor(N.time * 50) % 40
    N.key("enter", f < 8)
else
    N.key("enter", false)
end
