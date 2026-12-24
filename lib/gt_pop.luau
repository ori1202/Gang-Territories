-- Ambient gang population from zone strength.

local Info = require("gt_info")
local Spawn = require("gt_spawn")
local Map = require("gt_map")

local Pop = {}

function Pop.sync_owner(state, data)
    local owner = Info.dominant(state.def)
    if state.owner ~= owner then
        Spawn.clear_zone(state)
        state.owner = owner
        local gang = if owner ~= nil then data.gangs[owner] else nil
        state.group = if gang ~= nil then gang.group_hash else 0
        Map.refresh_color(state, data, state.pulse == true)
    end
end

function Pop.tick(states, data, x: number, y: number, clock: number)
    local spawn_range2 = data.config.spawn_range * data.config.spawn_range
    local despawn_range2 = data.config.despawn_range * data.config.despawn_range
    for _, state in ipairs(states) do
        Pop.sync_owner(state, data)
        local ax, ay = Map.anchor(state.def)
        local dx = x - ax
        local dy = y - ay
        local d2 = dx * dx + dy * dy
        if Info.is_gang_area(state.def) and d2 <= spawn_range2 then
            Spawn.queue(state, data, clock)
        elseif state.spawned and d2 > despawn_range2 then
            Spawn.clear_zone(state)
        end
    end
end

return Pop
