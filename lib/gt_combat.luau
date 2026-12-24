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
local rel_like = Ids.Rel.LIKE
local saved_wanted: number? = nil

function Combat.configure(config)
    player_group = config.player_group
    rel_hate = config.rel_hate
    rel_ignore = config.rel_ignore
    rel_like = config.rel_like or Ids.Rel.LIKE
    groups_ready = {}
    groups_failed = {}
    combat_logged = false
end

local function set_rel(group: number, rel: number)
    pcall(vise.native.call, "PED::SET_RELATIONSHIP_BETWEEN_GROUPS", "i32,u32,u32->", rel, group, player_group)
    pcall(vise.native.call, "PED::SET_RELATIONSHIP_BETWEEN_GROUPS", "i32,u32,u32->", rel, player_group, group)
end

local function ensure_group(group: number, rel: number): boolean
    if groups_failed[group] then
        return false
    end
    if not groups_ready[group] then
        local ok_was, was = pcall(vise.native.call, "PED::_IS_RELATIONSHIP_GROUP_ADDED", "u32->b", group)
        if not (ok_was and Ped.yes(was)) then
            pcall(vise.native.call, "PED::ADD_RELATIONSHIP_GROUP", "u32,buf->b", group, buffer.create(16))
        end
        local ok_now, now = pcall(vise.native.call, "PED::_IS_RELATIONSHIP_GROUP_ADDED", "u32->b", group)
        local made = (ok_was and Ped.yes(was)) or (ok_now and Ped.yes(now))
        if made then
            groups_ready[group] = true
            vise.log(string.format("[gang_territories] gang group %08x ready", group))
        else
            groups_failed[group] = true
            vise.log(string.format("[gang_territories] could not make gang group %08x", group))
            return false
        end
    end
    set_rel(group, rel)
    return true
end

function Combat.enroll(ped: string, group: number, friendly: boolean?)
    pcall(vise.native.call, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", ped, true, true)
    local rel = if friendly then rel_like else rel_hate
    if ensure_group(group, rel) then
        pcall(vise.native.call, "PED::SET_PED_RELATIONSHIP_GROUP_HASH", "h,u32->", ped, group)
    end
    pcall(vise.native.call, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", ped, false)
end

function Combat.arm(ped: string, weapon: number?, accuracy: number?)
    if weapon ~= nil then
        pcall(vise.native.call, "VISE::_GIVE_ITEM_TO_PED", "h,u32,i32,i32->i32", ped, weapon, 1, 2)
    end
    if accuracy ~= nil then
        pcall(vise.native.call, "PED::SET_PED_ACCURACY", "h,i32->", ped, math.floor(accuracy))
    end
end

function Combat.wander(ped: string, x: number, y: number, z: number, radius: number)
    pcall(
        vise.native.call,
        "TASK::TASK_WANDER_IN_AREA",
        "h,v3,f32,f32,f32,b->",
        ped, x, y, z, radius, 2.0, 4.0, false
    )
end

function Combat.follow(ped: string, player: string)
    pcall(
        vise.native.call,
        "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY",
        "h,h,v3,f32,i32,f32,b,b,b,b,b->",
        ped, player, 0.0, -2.0, 0.0, 2.0, -1, 2.0, true, false, false
    )
    pcall(vise.native.call, "PED::SET_PED_KEEP_TASK", "h,b->", ped, true)
end

function Combat.attack(ped: string, player: string, group: number): boolean
    Combat.enroll(ped, group, false)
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

function Combat.hold_police(on: boolean)
    if on then
        if saved_wanted == nil then
            local ok, level = pcall(vise.native.call, "PLAYER::GET_MAX_WANTED_LEVEL", "->i32")
            saved_wanted = if ok and type(level) == "number" then level else 5
        end
        pcall(vise.native.call, "PLAYER::SET_MAX_WANTED_LEVEL", "i32->", 0)
        local player = Ped.player()
        if player ~= nil then
            pcall(vise.native.call, "PLAYER::CLEAR_PLAYER_WANTED_LEVEL", "h->", player)
        end
    elseif saved_wanted ~= nil then
        pcall(vise.native.call, "PLAYER::SET_MAX_WANTED_LEVEL", "i32->", saved_wanted)
        saved_wanted = nil
    end
end

return Combat
