-- Draws polygonal territory volumes and tests whether the player is inside.

local Data = require("gt_data")
local Ids = require("gt_ids")
local Info = require("gt_info")

local Map = {}

local ZONE_STYLE = Ids.BlipStyle.AREA
local VOL_BOX = Ids.Volume.BOX

local blips: { number } = {}
local volumes: { number } = {}

local function remove_blip(id: number)
    local b = buffer.create(4)
    buffer.writei32(b, 0, id)
    pcall(vise.native.call, "MAP::REMOVE_BLIP", "buf->", b)
end

local function add_blip(vol: number): number?
    local ok, id = pcall(vise.native.call, "MAP::_BLIP_ADD_FOR_VOLUME", "u32,i32,b->i32", ZONE_STYLE, vol, false)
    if not ok or type(id) ~= "number" or id == 0 then
        return nil
    end
    table.insert(blips, id)
    return id
end

local function add_box(part): number?
    local ok, vol = pcall(
        vise.native.call,
        "VOLUME::_CREATE_VOLUME_BY_HASH",
        "u32,v3,v3,v3->i32",
        VOL_BOX,
        part.x, part.y, part.z,
        0.0, 0.0, part.rot_z,
        part.sx, part.sy, part.sz
    )
    if not ok or type(vol) ~= "number" or vol == 0 or vol == -1 then
        return nil
    end
    table.insert(volumes, vol)
    return vol
end

local function point_in_parts(zone, px: number, py: number): boolean
    for _, part in ipairs(zone.parts) do
        local dx = px - part.x
        local dy = py - part.y
        local rad = -math.rad(part.rot_z)
        local lx = dx * math.cos(rad) - dy * math.sin(rad)
        local ly = dx * math.sin(rad) + dy * math.cos(rad)
        if math.abs(lx) <= part.sx * 0.5 and math.abs(ly) <= part.sy * 0.5 then
            return true
        end
    end
    return false
end

function Map.cleanup()
    for _, id in ipairs(blips) do
        remove_blip(id)
    end
    blips = {}
    for _, vol in ipairs(volumes) do
        pcall(vise.native.call, "VOLUME::DELETE_VOLUME", "i32->", vol)
    end
    volumes = {}
end

function Map.refresh_color(state, data, pulse: boolean)
    local color = Info.color(
        state.def,
        data.gangs,
        data.config.gangs_active ~= false,
        state.def.war_eligible,
        pulse
    )
    state.color = color
    local owner = Info.dominant(state.def) or "NONE"
    vise.log(string.format(
        "[gang_territories] %s owner=%s rgba=%d,%d,%d,%d mode=%d",
        state.def.id, owner, color.r, color.g, color.b, color.a, color.mode
    ))
end

function Map.draw(data)
    Map.cleanup()
    local states = {}
    for _, zone in ipairs(data.zones) do
        local owner = Info.dominant(zone)
        local gang = if owner ~= nil then Data.gang(data, owner) else nil
        local gang_name = if gang ~= nil then gang.name else "None"
        local state = {
            def = zone,
            volume = nil,
            active = false,
            group = if gang ~= nil then gang.group_hash else 0,
            owner = owner,
            spawned = false,
            spawn_queued = false,
            spawn_failed = false,
            defenders = {},
            color = nil,
        }

        local boxes = {}
        for _, part in ipairs(zone.parts) do
            local vol = add_box(part)
            if vol ~= nil then
                table.insert(boxes, vol)
            end
        end
        if #boxes == 0 then
            vise.log("[gang_territories] failed to create any box volumes for " .. zone.id)
            table.insert(states, state)
            continue
        end

        local drawn = false
        if #boxes > 1 then
            local ok, agg = pcall(vise.native.call, "VOLUME::CREATE_VOLUME_AGGREGATE", "->i32")
            if ok and type(agg) == "number" and agg ~= 0 and agg ~= -1 then
                table.insert(volumes, agg)
                for _, vol in ipairs(boxes) do
                    pcall(vise.native.call, "VOLUME::_ADD_BOUNDS_TO_AGGREGATE_VOLUME", "i32,i32->", agg, vol)
                end
                state.volume = agg
                local blip = add_blip(agg)
                if blip ~= nil then
                    vise.log(string.format(
                        "[gang_territories] drew %s (%s) as aggregate polygon (%d boxes, vol=%d, blip=%d)",
                        zone.id, gang_name, #boxes, agg, blip
                    ))
                    drawn = true
                end
            end
        end

        if not drawn then
            state.volume = boxes[1]
            local count = 0
            for _, vol in ipairs(boxes) do
                if add_blip(vol) ~= nil then
                    count += 1
                end
            end
            vise.log(string.format("[gang_territories] drew %s (%s) as %d box volume blips", zone.id, gang_name, count))
        end
        Map.refresh_color(state, data, false)
        table.insert(states, state)
    end
    return states
end

function Map.contains(state, px: number, py: number, pz: number): boolean
    if state.volume ~= nil then
        local ok, inside = pcall(vise.native.call, "VOLUME::IS_POINT_IN_VOLUME", "i32,v3->b", state.volume, px, py, pz)
        if ok and type(inside) == "boolean" then
            return inside
        end
    end
    return point_in_parts(state.def, px, py)
end

function Map.anchor(zone): (number, number, number)
    local part = zone.parts[1]
    return part.x, part.y, part.z
end

return Map
