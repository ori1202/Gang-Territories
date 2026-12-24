-- Starter Gang Territories mod (Milestone 1: draw polygonal territory zones on the map)
-- Hot-reloads automatically when you edit and save this file (enable_luau_watch = true).
-- API & native signatures verified against sdk/luau/vise.d.luau + 1.0.2.1 native wrappers.

local WorldNav = require("world_nav")

-- Verified 1.0.2.1 area blip styles (from scripts/lib/game_ui_styles.luau):
--   BLIP_STYLE_AREA                (0x4A60B7C0) -- shaded zone fill, no center marker
--   BLIP_STYLE_AREA_BOUNDS         (0xEEF34897) -- shaded zone with border
--   BLIP_STYLE_AREA_BOUNDS_OVERLAY (0xDE0E8279) -- overlay shaded zone with border
local ZONE_STYLE = vise.joaat("BLIP_STYLE_AREA")

-- Verified 1.0.2.1 volume type hash from VOLUME::_CREATE_VOLUME_BY_HASH (0x9FDE1AC6).
local VOL_BOX = vise.joaat("volBox")

-- Colours are HudColorMgr joaat32 hashes (used by MAP::_BLIP_OVERRIDE_COLOUR).
local GANGS = {
    grove  = { name = "Grove",  color = vise.joaat("COLOR_GREEN") },
    ballas = { name = "Ballas", color = vise.joaat("COLOR_PURPLE") },
    vagos  = { name = "Vagos",  color = vise.joaat("COLOR_YELLOW") },
}

type BoxPart = {
    x: number,
    y: number,
    z: number,
    rot_z: number,
    sx: number,
    sy: number,
    sz: number,
}

type TerritoryZone = {
    id: string,
    gang: string,
    parts: { BoxPart },
}

-- Polygonal Key Lento territories built from rotated box sub-volumes (L-shapes / angled blocks).
local FIXED_ZONES: { TerritoryZone } = {
    {
        -- L-shaped block around Jason's House (-2351.6, -5522.8)
        id = "key_lento_west",
        gang = "grove",
        parts = {
            { x = -2355.0, y = -5515.0, z = 8.4, rot_z = 18.0, sx = 145.0, sy = 70.0, sz = 60.0 },
            { x = -2400.0, y = -5575.0, z = 8.4, rot_z = 18.0, sx = 65.0,  sy = 95.0, sz = 60.0 },
        },
    },
    {
        -- Angled dogleg block around Chuck's Tackle & Shot (-2143.3, -5533.0)
        id = "key_lento_east",
        gang = "ballas",
        parts = {
            { x = -2140.0, y = -5525.0, z = 5.9, rot_z = -12.0, sx = 150.0, sy = 72.0, sz = 60.0 },
            { x = -2095.0, y = -5470.0, z = 5.9, rot_z = -12.0, sx = 70.0,  sy = 80.0, sz = 60.0 },
        },
    },
    {
        -- Bent coastal strip along Key Lento Waterfront (-2275.6, -5709.0)
        id = "key_lento_south",
        gang = "vagos",
        parts = {
            { x = -2265.0, y = -5705.0, z = 4.3, rot_z = 25.0,  sx = 180.0, sy = 65.0, sz = 60.0 },
            { x = -2195.0, y = -5750.0, z = 4.3, rot_z = -20.0, sx = 90.0,  sy = 55.0, sz = 60.0 },
        },
    },
}

local active_blips: { number } = {}
local active_volumes: { number } = {}
local spawned = false

local function remove_blip(id: number)
    local b = buffer.create(4)
    buffer.writei32(b, 0, id)
    pcall(vise.native.call, "MAP::REMOVE_BLIP", "buf->", b)
end

local function cleanup()
    for _, id in ipairs(active_blips) do
        remove_blip(id)
    end
    active_blips = {}

    for _, vol in ipairs(active_volumes) do
        pcall(vise.native.call, "VOLUME::DELETE_VOLUME", "i32->", vol)
    end
    active_volumes = {}
end

local function add_volume_blip(vol: number, color_hash: number): number?
    local ok, id = pcall(
        vise.native.call,
        "MAP::_BLIP_ADD_FOR_VOLUME",
        "u32,i32,b->i32",
        ZONE_STYLE,
        vol,
        false
    )
    if not ok or type(id) ~= "number" or id == 0 then
        return nil
    end
    pcall(vise.native.call, "MAP::_BLIP_OVERRIDE_COLOUR", "i32,b,u32->b", id, true, color_hash)
    table.insert(active_blips, id)
    return id
end

local function create_box_volume(part: BoxPart): number?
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
    table.insert(active_volumes, vol)
    return vol
end

local function add_zone(zone: TerritoryZone)
    local gang = GANGS[zone.gang]
    local sub_vols: { number } = {}
    for _, part in ipairs(zone.parts) do
        local v = create_box_volume(part)
        if v ~= nil then
            table.insert(sub_vols, v)
        end
    end

    if #sub_vols == 0 then
        vise.log("[gang_territories] failed to create any box volumes for " .. zone.id)
        return
    end

    -- First try combining the rotated boxes into a single aggregate volume so the map
    -- renders one merged polygon; fall back to one volume blip per box if needed.
    if #sub_vols > 1 then
        local ok_agg, agg = pcall(vise.native.call, "VOLUME::CREATE_VOLUME_AGGREGATE", "->i32")
        if ok_agg and type(agg) == "number" and agg ~= 0 and agg ~= -1 then
            table.insert(active_volumes, agg)
            for _, sv in ipairs(sub_vols) do
                pcall(vise.native.call, "VOLUME::_ADD_BOUNDS_TO_AGGREGATE_VOLUME", "i32,i32->", agg, sv)
            end
            local agg_blip = add_volume_blip(agg, gang.color)
            if agg_blip ~= nil then
                vise.log(string.format(
                    "[gang_territories] drew %s (%s) as aggregate polygon (%d boxes, vol=%d, blip=%d)",
                    zone.id, gang.name, #sub_vols, agg, agg_blip
                ))
                return
            end
        end
    end

    local count = 0
    for _, sv in ipairs(sub_vols) do
        if add_volume_blip(sv, gang.color) ~= nil then
            count += 1
        end
    end
    vise.log(string.format(
        "[gang_territories] drew %s (%s) as %d box volume blips",
        zone.id, gang.name, count
    ))
end

local function draw_territories()
    cleanup()
    for _, zone in ipairs(FIXED_ZONES) do
        add_zone(zone)
    end
end

-- Natives may only be called inside vise.on_tick (per the SDK).
vise.on_tick(function(_dt: number)
    if spawned then
        return
    end
    local ok, x, y, z = WorldNav.player_coords()
    if not ok or (x == 0 and y == 0 and z == 0) then
        return
    end
    spawned = true
    vise.log(string.format("[gang_territories] player at (%.1f, %.1f, %.1f)", x, y, z))
    draw_territories()
end)

vise.on_unload(function(reason)
    if reason ~= "shutdown" then
        cleanup()
    end
end)
