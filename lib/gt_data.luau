-- Loads gang territory data from vise-scripts/.data/gang_territories.json.

local Ids = require("gt_ids")
local Info = require("gt_info")

local Data = {}

local function resolve_models(names)
    local hashes = {}
    if type(names) ~= "table" then
        return hashes
    end
    for _, name in ipairs(names) do
        local hash = Ids.lookup(Ids.PedModel, name, "ped model")
        if hash ~= nil then
            table.insert(hashes, hash)
        end
    end
    return hashes
end

local function resolve_weapons(names)
    local hashes = {}
    if type(names) ~= "table" then
        return hashes
    end
    for _, name in ipairs(names) do
        local hash = Ids.lookup(Ids.Weapon, name, "weapon")
        if hash ~= nil then
            table.insert(hashes, hash)
        end
    end
    return hashes
end

local function apply_save(zones, save)
    if type(save) ~= "table" or type(save.zones) ~= "table" then
        return
    end
    local by_id = {}
    for _, row in ipairs(save.zones) do
        if type(row) == "table" and type(row.info_id) == "string" then
            by_id[row.info_id] = row
        end
    end
    for _, zone in ipairs(zones) do
        local row = by_id[zone.info_id]
        if row ~= nil then
            zone.strength = Info.copy(row.strength)
        end
    end
end

function Data.load()
    local config = vise.storage.get("config")
    local gangs = vise.storage.get("gangs")
    local zones = vise.storage.get("zones")
    if type(config) ~= "table" or type(gangs) ~= "table" or type(zones) ~= "table" then
        vise.log("[gang_territories] missing gang_territories.json data")
        return nil
    end

    config.player_group = Ids.lookup(Ids.RelGroup, config.player_group, "relationship group")
    config.rel_hate = Ids.lookup(Ids.Rel, config.rel_hate, "relationship")
    config.rel_ignore = Ids.lookup(Ids.Rel, config.rel_ignore, "relationship")
    config.rel_like = Ids.lookup(Ids.Rel, config.rel_like or "LIKE", "relationship")
    config.player_gang = config.player_gang or "GROVE"
    if config.player_group == nil or config.rel_hate == nil or config.rel_ignore == nil or config.rel_like == nil then
        return nil
    end
    if gangs[config.player_gang] == nil then
        vise.log("[gang_territories] unknown player gang " .. tostring(config.player_gang))
        return nil
    end

    for id, gang in pairs(gangs) do
        gang.id = id
        gang.group_hash = Ids.lookup(Ids.RelGroup, gang.group, "relationship group")
        gang.model_hashes = resolve_models(gang.models)
        gang.fallback_hash = Ids.lookup(Ids.PedModel, gang.fallback, "ped model")
        gang.weapon_hashes = resolve_weapons(gang.weapons)
        if type(gang.color) ~= "table" then
            gang.color = { 255, 255, 255 }
        end
        if gang.group_hash == nil or gang.fallback_hash == nil or #gang.model_hashes == 0 then
            vise.log("[gang_territories] gang " .. tostring(id) .. " has unresolved ids")
            return nil
        end
    end

    for _, zone in ipairs(zones) do
        zone.info_id = zone.info_id or zone.id
        zone.war_eligible = zone.war_eligible ~= false
        zone.strength = Info.copy(zone.strength)
        zone.defenders = math.max(1, tonumber(zone.defenders) or 3)
    end

    local save = vise.storage.get("save")
    apply_save(zones, save)

    return {
        config = config,
        gangs = gangs,
        zones = zones,
        save = if type(save) == "table" then save else nil,
    }
end

function Data.gang(data, id: string)
    return data.gangs[id]
end

function Data.persist(data, world)
    local rows = {}
    local seen = {}
    for _, zone in ipairs(data.zones) do
        if not seen[zone.info_id] then
            seen[zone.info_id] = true
            table.insert(rows, {
                info_id = zone.info_id,
                strength = Info.copy(zone.strength),
            })
        end
    end
    local payload = {
        gangs_active = data.config.gangs_active ~= false,
        zones = rows,
        respect = world.respect,
        recruited_count = world.recruited_count,
        territory_pct = world.territory_pct,
        next_attack_ms = world.next_attack_ms,
        cash = world.cash,
    }
    local ok, saved = pcall(vise.storage.set, "save", payload)
    if not ok or saved == false then
        vise.log("[gang_territories] could not persist turf save")
        return false
    end
    return true
end

return Data
