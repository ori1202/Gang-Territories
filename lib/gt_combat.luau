-- Gang hate groups and contractor-style combat orders.

local Ped = require("gt_ped")
local Ids = require("gt_ids")

local Combat = {}

local groups_ready: { [number]: boolean } = {}
local groups_failed: { [number]: boolean } = {}
local combat_logged = false
local player_group = Ids.RelGroup.PLAYER
local rel_hate = Ids.Rel.HATE
local rel_ignore = Ids.Rel.IGNORE

function Combat.configure(config)
    player_group = config.player_group
    rel_hate = config.rel_hate
    rel_ignore = config.rel_ignore
    groups_ready = {}
    groups_failed = {}
    combat_logged = false
end

local function set_rel(group: number, rel: number)
    pcall(vise.native.call, "PED::SET_RELATIONSHIP_BETWEEN_GROUPS", "i32,u32,u32->", rel, group, player_group)
    pcall(vise.native.call, "PED::SET_RELATIONSHIP_BETWEEN_GROUPS", "i32,u32,u32->", rel, player_group, group)
end

local function ensure_group(group: number): boolean
    if groups_ready[group] then
        return true
    end
    if groups_failed[group] then
        return false
    end
    local ok_was, was = pcall(vise.native.call, "PED::_IS_RELATIONSHIP_GROUP_ADDED", "u32->b", group)
    if not (ok_was and Ped.yes(was)) then
        pcall(vise.native.call, "PED::ADD_RELATIONSHIP_GROUP", "u32,buf->b", group, buffer.create(16))
    end
    local ok_now, now = pcall(vise.native.call, "PED::_IS_RELATIONSHIP_GROUP_ADDED", "u32->b", group)
    local made = (ok_was and Ped.yes(was)) or (ok_now and Ped.yes(now))
    if made then
        groups_ready[group] = true
        set_rel(group, rel_hate)
        vise.log(string.format("[gang_territories] gang group %08x hates the player", group))
    else
        groups_failed[group] = true
        vise.log(string.format("[gang_territories] could not make gang group %08x", group))
    end
    return made
end

function Combat.enroll(ped: string, group: number)
    pcall(vise.native.call, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", ped, true, true)
    if ensure_group(group) then
        pcall(vise.native.call, "PED::SET_PED_RELATIONSHIP_GROUP_HASH", "h,u32->", ped, group)
    end
    pcall(vise.native.call, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", ped, false)
end

function Combat.attack(ped: string, player: string, group: number): boolean
    Combat.enroll(ped, group)
    local ok, err = pcall(
        vise.native.call,
        "TASK::TASK_COMBAT_PED",
        "h,h,u32,i32,i32,i32->",
        ped,
        player,
        Ids.Combat.FLAGS,
        Ids.Combat.THREAT_RESPONSE,
        0,
        0
    )
    pcall(vise.native.call, "PED::SET_PED_KEEP_TASK", "h,b->", ped, true)
    if not ok then
        vise.log("[gang_territories] TASK_COMBAT_PED failed: " .. tostring(err))
        return false
    end
    return true
end

function Combat.fighting(ped: string, player: string): boolean
    local ok, fighting = pcall(vise.native.call, "PED::IS_PED_IN_COMBAT", "h,h->b", ped, player)
    return ok and Ped.yes(fighting)
end

function Combat.fight_if_needed(ped: string, player: string, group: number, zone_id: string)
    if not Ped.exists(ped) or Ped.dead(ped) then
        return
    end
    if Combat.fighting(ped, player) then
        if not combat_logged then
            combat_logged = true
            vise.log("[gang_territories] a defender is in combat with you in " .. zone_id)
        end
        return
    end
    Combat.attack(ped, player, group)
end

function Combat.release(group: number)
    if group ~= 0 then
        set_rel(group, rel_ignore)
    end
end

return Combat
