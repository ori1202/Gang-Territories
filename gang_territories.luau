-- Gang Territories: map zones from JSON, hostile defenders in those zones.
-- Data: vise-scripts/.data/gang_territories.json

local WorldNav = require("world_nav")
local Data = require("gt_data")
local Map = require("gt_map")
local Spawn = require("gt_spawn")
local Combat = require("gt_combat")
local Ped = require("gt_ped")

local data = Data.load()
local zone_states = {}
local aggro_peds: { [string]: string } = {}
local initialized = false
local check_accum = 0.0
local clock = 0.0

if data ~= nil then
    Combat.configure(data.config)
end

local function zone_by_id(id: string)
    for _, state in ipairs(zone_states) do
        if state.def.id == id then
            return state
        end
    end
    return nil
end

local function dist2(ax: number, ay: number, bx: number, by: number): number
    local dx = ax - bx
    local dy = ay - by
    return dx * dx + dy * dy
end

local function aggro_nearby(state, px: number, py: number, pz: number, player: string)
    local newly = 0
    for _, off in ipairs(data.config.probe_offsets) do
        local ped = Ped.closest(px + off.dx, py + off.dy, pz, data.config.scan_radius, player)
        if ped ~= nil and not Spawn.claimed(ped) and aggro_peds[ped] == nil and Ped.exists(ped) and not Ped.dead(ped) then
            aggro_peds[ped] = state.def.id
            Spawn.claim(ped)
            Combat.attack(ped, player, state.group)
            newly += 1
        end
    end
    if newly > 0 then
        vise.log(string.format("[gang_territories] turned %d nearby NPC(s) hostile in %s", newly, state.def.id))
    end
end

local function refresh_combat(player: string)
    for _, state in ipairs(zone_states) do
        if state.active then
            for i = #state.defenders, 1, -1 do
                local ped = state.defenders[i]
                if Ped.exists(ped) and not Ped.dead(ped) then
                    Combat.fight_if_needed(ped, player, state.group, state.def.id)
                else
                    Spawn.unclaim(ped)
                    table.remove(state.defenders, i)
                end
            end
        end
    end
    for ped, zone_id in pairs(aggro_peds) do
        local state = zone_by_id(zone_id)
        if state ~= nil and Ped.exists(ped) and not Ped.dead(ped) then
            Combat.fight_if_needed(ped, player, state.group, zone_id)
        else
            aggro_peds[ped] = nil
            Spawn.unclaim(ped)
        end
    end
end

local function cleanup()
    Spawn.clear_all(zone_states)
    Map.cleanup()
    zone_states = {}
    aggro_peds = {}
end

vise.on_tick(function(dt: number)
    if data == nil then
        return
    end
    clock += dt
    local ok, x, y, z = WorldNav.player_coords()
    if not ok or (x == 0 and y == 0 and z == 0) then
        return
    end

    if not initialized then
        initialized = true
        vise.log(string.format("[gang_territories] player at (%.1f, %.1f, %.1f)", x, y, z))
        zone_states = Map.draw(data)
        return
    end

    local player = Ped.player()
    if player == nil then
        return
    end

    Spawn.tick(zone_states, data, player, clock)

    check_accum += dt
    if check_accum < data.config.zone_check_interval then
        return
    end
    check_accum = 0.0

    local current = nil
    local spawn_range2 = data.config.spawn_range * data.config.spawn_range
    local despawn_range2 = data.config.despawn_range * data.config.despawn_range
    for _, state in ipairs(zone_states) do
        local ax, ay = Map.anchor(state.def)
        local d2 = dist2(x, y, ax, ay)
        if d2 <= spawn_range2 then
            Spawn.queue(state, data, clock)
        elseif state.spawned and d2 > despawn_range2 then
            Spawn.clear_zone(state)
        end

        if Map.contains(state, x, y, z) then
            current = state
            if not state.active then
                state.active = true
                vise.log("[gang_territories] entered " .. state.def.id)
            end
        elseif state.active then
            state.active = false
            vise.log("[gang_territories] left " .. state.def.id)
        end
    end

    if current ~= nil then
        refresh_combat(player)
        if current.spawn_failed or #current.defenders == 0 then
            aggro_nearby(current, x, y, z, player)
        end
    else
        for ped in pairs(aggro_peds) do
            Spawn.unclaim(ped)
        end
        aggro_peds = {}
    end
end)

vise.on_unload(function(reason)
    if reason ~= "shutdown" then
        cleanup()
    end
end)
