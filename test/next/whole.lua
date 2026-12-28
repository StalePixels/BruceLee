-- next.py's code for whole.py: plays the program with the keys, as a player does, and
-- says "ok" or "FAIL" for each thing.
local k, at = N.keep, N.at
local B = at.figure + 36
local function wait(s) local t = N.time + s; while N.time < t do coroutine.yield() end end
local function until_(what, f, s)
    local t = N.time + (s or 10)
    while not f() do
        if N.time > t then N.say("FAIL", what); return false end
        coroutine.yield()
    end
    N.say("ok  ", what)
    return true
end
local function check(what, v) N.say(v and "ok  " or "FAIL", what) end
local function tap(key, s) N.key(key, true); wait(s or 0.12); N.key(key, false); wait(0.2) end
local function room() return N.r8(at.room) end
local function place(x, y) N.w8(B + 6, x); N.w8(B + 7, y); N.w8(B + 4, 0); N.w8(B + 2, 1); N.w8(B, 1) end
local function play()
    local x
    until_("the title, with its tune", function() return room() == 255 and N.r8(at.tune_on) == 1 end, 20)
    wait(1)
    k.speaker = 0
    wait(1)
    check("the tune reaches the DAC: " .. k.speaker .. " changes in a second", k.speaker > 100)
    tap("space")
    until_("a key ends the tune", function() return N.r8(at.tune_on) == 0 end, 2)
    wait(0.5)
    tap("a"); check("A: two players", N.r8(at.two_players) == 1)
    tap("a"); check("A again: one player", N.r8(at.two_players) == 0)
    tap("d"); check("D does nothing with no second player", N.r8(at.control + 1) == 4)
    tap("b"); check("B: a second player for Yamo", N.r8(at.human_yamo) == 1 and N.r8(at.control + 1) == 0)
    tap("d"); check("D: the controls of player 2", N.r8(at.control + 1) == 1)
    tap("b"); check("B again: the computer", N.r8(at.human_yamo) == 0 and N.r8(at.control + 1) == 4)
    tap("c"); check("C: the controls of player 1", N.r8(at.control) == 1)
    tap("c"); tap("c"); tap("c"); check("C goes round to the keyboard", N.r8(at.control) == 0)
    tap("enter")
    until_("ENTER starts in room 0", function() return room() == 0 end, 4)
    wait(0.5)
    x = N.r8(B + 6); N.key("p", true); wait(0.4); N.key("p", false); wait(0.2)
    check("P: to the right", N.r8(B + 6) > x)
    x = N.r8(B + 6); N.key("o", true); wait(0.5); N.key("o", false); wait(0.2)
    check("O: to the left", N.r8(B + 6) < x)
    N.key("a", true); wait(0.3); check("A: lies down", N.r8(B + 2) == 8); N.key("a", false); wait(0.3)
    N.key("z", true); until_("Z: punches", function() local s = N.r8(B + 2); return s == 22 or s == 11 end, 1); N.key("z", false); wait(0.5)
    N.key("q", true); until_("Q: jumps", function() return N.r8(B + 2) == 13 end, 1); N.key("q", false); wait(0.6)
    tap("symbol"); check("SYMBOL SHIFT: no sound", N.r8(at.sound_on) == 0)
    tap("symbol"); check("and sound again", N.r8(at.sound_on) == 1)
    tap("enter"); wait(0.3)
    local a = N.mem:read_range(at.figure, at.figure + 53, 8); wait(1)
    check("ENTER: all stand still", a == N.mem:read_range(at.figure, at.figure + 53, 8))
    tap("enter"); wait(1)
    check("ENTER: they go on", a ~= N.mem:read_range(at.figure, at.figure + 53, 8))
    -- a lamp of the room: a cell of code 0x10
    for c = 64, 0x2ff do if N.r8(at.area + c) == 0x10 then k.lamp = c; break end end
    local s = N.r8(at.score + 3) * 100 + N.r8(at.score + 4) * 10 + N.r8(at.score + 5)
    place(k.lamp % 32, (k.lamp >> 5) - 1)
    until_("a lamp gives 125 points and is gone", function()
        return N.r8(at.area + k.lamp) ~= 0x10 and N.r8(at.score + 3) * 100 + N.r8(at.score + 4) * 10 + N.r8(at.score + 5) == s + 125 end, 2)
    -- the wizard
    for n = 0, 8 do N.w8(at.area + 0x12 + 3 * n, 18); N.w8(at.area + 0x13 + 3 * n, 27); N.w8(at.area + 0x14 + 3 * n, 20) end
    N.w8(B + 3, 1); N.w8(B, 9); N.w8(B + 6, 0x90)
    until_("room 18", function() return room() == 18 end, 2)
    wait(0.3)
    place(28, 18)
    until_("the last lamp: the wizard flashes", function() return N.r8(at.flash) == 1 end, 3)
    until_("room 19, with the message", function() return room() == 19 end, 9)
    until_("the end has its tune", function() return N.r8(at.tune_on) == 1 end, 3)
    wait(1); tap("space")
    until_("and the game goes on in room 0", function() return room() == 0 end, 3)
    check("with the score", N.r8(at.score + 2) > 0x32)
    -- the last fall
    N.w8(at.falls, 0x30); N.w8(at.falls + 1, 0x31)
    wait(0.5); N.w8(B + 10, 1)
    until_("Bruce dies: a sound", function() return N.r8(at.tune_on) == 1 end, 1)
    until_("one fall less", function() return N.r8(at.falls + 1) == 0x30 end, 4)
    wait(2); N.w8(B + 10, 1)
    wait(3); check("the game is over and waits", room() == 0)
    tap("space")
    until_("the title again", function() return room() == 255 and N.r8(at.tune_on) == 1 end, 3)
    tap("space"); wait(0.5); tap("enter")
    until_("a new game", function() return room() == 0 and N.r8(at.falls + 1) == 0x34 end, 4)
    check("with no points", N.r8(at.score + 2) == 0x30)
    check("and all lamps", N.r8(at.area + k.lamp) == 0x10)
    wait(0.5)
    N.key("caps", true); N.key("space", true); wait(0.2); N.key("caps"); N.key("space")
    until_("CAPS SHIFT and SPACE: the title", function() return room() == 255 end, 3)
    N.say("DONE")
    N.machine:exit()
    wait(10)
end
if not k.co then
    k.co = coroutine.create(play)
    k.speaker = 0
    k.t = N.mem:install_read_tap(at.wave, at.wave + 1023, "wave", function(a, v) if v ~= k.v then k.speaker = k.speaker + 1; k.v = v end end)
end
local ok, err = coroutine.resume(k.co)
if not ok and not k.failed then k.failed = true; N.say("FAIL", tostring(err)); N.machine:exit() end
