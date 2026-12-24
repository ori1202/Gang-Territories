-- Respect, Grove recruitment, and home income.

local Ped = require("gt_ped")
local Combat = require("gt_combat")
local Spawn = require("gt_spawn")
local Info = require("gt_info")

local Recruit = {}

local CAPS = {
    { respect = 80, cap = 7 },
    { respect = 60, cap = 6 },
    { respect = 40, cap = 5 },
    { respect = 20, cap = 4 },
    { respect = 10, cap = 3 },
    { respect = 1, cap = 2 },
}

function Recruit.cap(respect: number): number
    for _, row in ipairs(CAPS) do
        if respect > row.respect then
            return row.cap
        end
    end
    return 0
end

function Recruit.tick(world, data, states, player: string, current)
    local cap = Recruit.cap(world.respect)
    world.recruited_count = #world.recruited
    if current ~= nil and Info.player_controls(current.def) and cap > #world.recruited then
        for _, ped in ipairs(current.defenders) do
            if #world.recruited >= cap then
                break
            end
            if Ped.exists(ped) and not Ped.dead(ped) and world.recruited_set[ped] ~= true then
                local px, py = Ped.coords(ped)
                local qx, qy = Ped.coords(player)
                if px ~= nil and qx ~= nil then
                    local dx = px - qx
                    local dy = py - qy
                    if dx * dx + dy * dy <= 64.0 then
                        world.recruited_set[ped] = true
                        table.insert(world.recruited, ped)
                        Spawn.unclaim(ped)
                        for i = #current.defenders, 1, -1 do
                            if current.defenders[i] == ped then
                                table.remove(current.defenders, i)
                            end
                        end
                        Combat.follow(ped, player)
                        vise.log("[gang_territories] recruited a Grove member")
                    end
                end
            end
        end
    end

    for i = #world.recruited, 1, -1 do
        local ped = world.recruited[i]
        if not Ped.exists(ped) or Ped.dead(ped) then
            world.recruited_set[ped] = nil
            table.remove(world.recruited, i)
            world.respect = math.max(0, world.respect - 5)
            vise.log("[gang_territories] a recruit died, respect now " .. tostring(world.respect))
        else
            Combat.follow(ped, player)
        end
    end
    world.recruited_count = #world.recruited
end

function Recruit.income(world, data, dt: number)
    world.income_accum = (world.income_accum or 0) + dt
    local every = data.config.income_every_s or 60.0
    if world.income_accum < every then
        return
    end
    world.income_accum = 0
    if data.config.gangs_active == false then
        return
    end
    local add = (data.config.income_base or 50) * (world.grove_zones or 0)
    if add > 0 then
        world.cash = (world.cash or 0) + add
        vise.log(string.format("[gang_territories] home income +%d cash=%d", add, world.cash))
    end
end

return Recruit
