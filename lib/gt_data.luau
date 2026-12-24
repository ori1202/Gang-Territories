-- Loads gang territory data from vise-scripts/.data/gang_territories.json.

local Ids = require("gt_ids")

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
    if config.player_group == nil or config.rel_hate == nil or config.rel_ignore == nil then
        return nil
    end

    for id, gang in pairs(gangs) do
        gang.group_hash = Ids.lookup(Ids.RelGroup, gang.group, "relationship group")
        gang.model_hashes = resolve_models(gang.models)
        gang.fallback_hash = Ids.lookup(Ids.PedModel, gang.fallback, "ped model")
        if gang.group_hash == nil or gang.fallback_hash == nil or #gang.model_hashes == 0 then
            vise.log("[gang_territories] gang " .. tostring(id) .. " has unresolved ids")
            return nil
        end
    end

    return {
        config = config,
        gangs = gangs,
        zones = zones,
    }
end

function Data.gang(data, id: string)
    return data.gangs[id]
end

return Data
