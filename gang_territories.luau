-- Gang Territories: SA-style strength, wars, and Key Lento polygons.
-- Data: vise-scripts/.data/gang_territories.json

local WorldNav = require("world_nav")
local Data = require("gt_data")
local Map = require("gt_map")
local Spawn = require("gt_spawn")
local Combat = require("gt_combat")
local Ped = require("gt_ped")
local Zones = require("gt_zones")
local Pop = require("gt_pop")
local War = require("gt_war")
local Recruit = require("gt_recruit")
local Info = require("gt_info")

local data = Data.load()
local zone_states = {}
local world = nil
local initialized = false
local check_accum = 0.0
local clock = 0.0
local save_accum = 0.0

if data ~= nil then
    Combat.configure(data.config)
    world = War.new(data)
    Spawn.set_ready(function(job, ped, _state)
        War.on_ready(world, job, ped)
    end)
end

local function refresh_combat(player: string)
    for _, state in ipairs(zone_states) do
        if state.active and state.owner ~= data.config.player_gang then
            for i = #state.defenders, 1, -1 do
                local ped = state.defenders[i]
                if world.recruited_set[ped] then
                    table.remove(state.defenders, i)
                elseif Ped.exists(ped) and not Ped.dead(ped) then
                    Combat.fight_if_needed(ped, player, state.group, state.def.id)
                else
                    Spawn.unclaim(ped)
                    table.remove(state.defenders, i)
                end
            end
        end
    end
    for _, ped in ipairs(world.wave_peds) do
        if Ped.exists(ped) and not Ped.dead(ped) then
            local group = 0
            local gang = if world.attacker ~= nil then data.gangs[world.attacker] else nil
            if gang ~= nil then
                group = gang.group_hash
            end
            Combat.fight_if_needed(ped, player, group, if world.fight ~= nil then world.fight.def.id else "war")
        end
    end
end

local function cleanup()
    if world ~= nil then
        for _, ped in ipairs(world.wave_peds) do
            Ped.delete(ped)
        end
        world.wave_peds = {}
        Combat.hold_police(false)
    end
    Spawn.clear_all(zone_states)
    Map.cleanup()
    zone_states = {}
end

vise.on_tick(function(dt: number)
    if data == nil or world == nil then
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
        War.recompute(world, zone_states)
        vise.log(string.format(
            "[gang_territories] territory %.0f%% grove=%d ballas=%d vagos=%d",
            world.territory_pct * 100, world.grove_zones, world.ballas_zones, world.vagos_zones
        ))
        return
    end

    local player = Ped.player()
    if player == nil then
        return
    end

    Spawn.tick(zone_states, data, player, clock)

    local current = Zones.smallest(zone_states, x, y, z)
    War.tick(world, data, zone_states, player, x, y, z, dt, clock, current)
    Pop.tick(zone_states, data, x, y, clock)
    Recruit.tick(world, data, zone_states, player, current)
    Recruit.income(world, data, dt)

    check_accum += dt
    if check_accum >= data.config.zone_check_interval then
        check_accum = 0.0
        for _, state in ipairs(zone_states) do
            if Map.contains(state, x, y, z) then
                if not state.active then
                    state.active = true
                    local owner = Info.dominant(state.def) or "NONE"
                    vise.log("[gang_territories] entered " .. state.def.id .. " held by " .. owner)
                end
            elseif state.active then
                state.active = false
                vise.log("[gang_territories] left " .. state.def.id)
            end
        end
        if current ~= nil then
            refresh_combat(player)
        end
    end

    save_accum += dt
    if world.dirty or save_accum >= 15.0 then
        save_accum = 0.0
        world.dirty = false
        Data.persist(data, world)
    end
end)

vise.on_unload(function(reason)
    if reason ~= "shutdown" then
        cleanup()
    end
end)
