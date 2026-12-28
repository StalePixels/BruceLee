-- next.py's code: goes from room to room, BL_STAY seconds in each. BL_ROOMS is a list.
local k = N.keep
local at, B = N.at, N.at.figure + 36
if not k.list then
    k.list, k.stay = {}, tonumber(os.getenv("BL_STAY") or "3")
    for n in (os.getenv("BL_ROOMS") or "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19"):gmatch("%d+") do k.list[#k.list + 1] = tonumber(n) end
    k.i, k.t = 0, 0
end
if N.r8(at.room) == 255 or N.r8(at.falls) == 0 then
    N.key("enter", math.floor(N.time * 50) % 40 < 8)
    return
end
N.key("enter", false)
if N.time - k.t < k.stay then return end
k.i, k.t = k.i + 1, N.time
local r = k.list[k.i]
if not r then N.machine:exit(); return end
local p = N.ram(60, 0x400 + 2 * r, 2)
local h = p:byte(1) + 256 * p:byte(2) - 0x6000
local x, y = N.ram(60 + (h >> 13), (h & 0x1fff) + 8, 2):byte(1, 2)
for n = 0, 8 do N.w8(at.area + 0x12 + 3 * n, r); N.w8(at.area + 0x13 + 3 * n, x); N.w8(at.area + 0x14 + 3 * n, y) end
-- out of the room: past its left edge
N.w8(B + 3, 1); N.w8(B, 9); N.w8(B + 6, 0x90); N.w8(B + 10, 0)
N.w8(at.falls, 0x30); N.w8(at.falls + 1, 0x39)
N.say(string.format("%.2f room %d", N.time, r))
