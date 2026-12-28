-- next.py's code for figures.py: a game with random inputs, and what goes to the
-- sprites in each frame. BL_ROOM, BL_SEED, BL_LOG, BL_PASSES as in lockstep.lua, which
-- plays the game.
local k = N.keep
if not k.play then
    k.play = assert(loadfile((os.getenv("BL_CODE"):gsub("figures.lua$", "lockstep.lua"))))
    k.log = assert(io.open(os.getenv("BL_LOG") .. ".sprites", "w"))
    k.pattern, k.slot, k.dirty, k.attr = {}, 0, {}, {}
    local io_ = N.cpu.spaces["io"]
    local F = N.at.figure
    k.t1 = io_:install_write_tap(0, 0xffff, "sprites", function(a, v)
        if a == 0x303b then
            k.slot = (v & 63) * 256 + (v & 128)
            k.attr = {}
        elseif a & 0xff == 0x5b then
            k.pattern[k.slot] = v
            k.dirty[k.slot >> 7] = true
            k.slot = (k.slot + 1) & 0x3fff
        elseif a & 0xff == 0x57 then
            k.attr[#k.attr + 1] = v
            if #k.attr == 60 and N.r8(N.at.room) < 20 then
                for p in pairs(k.dirty) do
                    local t = {}
                    for i = 0, 127 do t[#t + 1] = string.format("%02x", k.pattern[p * 128 + i] or 0) end
                    k.log:write("P ", p, " ", table.concat(t), "\n")
                end
                k.dirty = {}
                local t = {}
                for i = 1, 60 do t[i] = string.format("%02x", k.attr[i]) end
                k.log:write("F ", N.r8(N.at.room), " ", (N.mem:read_range(F, F + 53, 8):gsub(".", function(c) return string.format("%02x", c:byte()) end)), " ", table.concat(t), "\n")
            end
        end
    end)
end
k.play()
if k.done and k.log then k.log:close(); k.log = nil end
