-- Gang Territories mod: polygonal map zones + hostile NPCs in zones
-- Hot-reloads automatically when you edit and save this file (enable_luau_watch = true).
-- Zone definitions live in vise-scripts/lib/zones.luau.
-- Spawn and combat follow the-contractor (VISE::_CREATE_PED, hate groups, TASK_COMBAT_PED + keep-task).

local WorldNav = require("world_nav")
local Zones = require("zones")

-- Verified 1.0.2.1 area blip style (from scripts/lib/game_ui_styles.luau).
local ZONE_STYLE = vise.joaat("BLIP_STYLE_AREA")

-- Verified 1.0.2.1 volume type hash from VOLUME::_CREATE_VOLUME_BY_HASH (0x9FDE1AC6).
local VOL_BOX = vise.joaat("volBox")

local ZERO_HANDLE = string.rep("\0", 16)
local ZONE_CHECK_INTERVAL = 0.5
local SCAN_RADIUS = 35.0
local SPAWN_RANGE = 220.0
local DESPAWN_RANGE = 280.0
local LOAD_WAIT = 6.0
local FIND_WAIT = 12.0
local LOOK_EVERY = 0.25
local FIND_RADIUS = 6.0
local PLAYER_GROUP = 0x6F0783F5
local REL_HATE = 5
local REL_IGNORE = 3

-- Probe offsets around the player so PED::GET_CLOSEST_PED picks up multiple NPCs in the zone.
local PROBE_OFFSETS = {
    { dx = 0.0,   dy = 0.0 },
    { dx = 18.0,  dy = 0.0 },
    { dx = -18.0, dy = 0.0 },
    { dx = 0.0,   dy = 18.0 },
    { dx = 0.0,   dy = -18.0 },
    { dx = 14.0,  dy = 14.0 },
    { dx = -14.0, dy = -14.0 },
}

local SPAWN_OFFSETS = {
    { dx = 0.0,  dy = 0.0 },
    { dx = 4.0,  dy = 2.5 },
    { dx = -4.0, dy = 3.0 },
    { dx = 3.0,  dy = -4.5 },
    { dx = -3.5, dy = -3.0 },
}

type ZoneRuntime = {
    def: Zones.TerritoryZone,
    volume: number?,
    active: boolean,
    group: number,
    spawned: boolean,
    spawn_queued: boolean,
    spawn_failed: boolean,
    defenders: { string },
}

type SpawnJob = {
    zone_id: string,
    model: string,
    fallback: string,
    used_fallback: boolean,
    x: number,
    y: number,
    z: number,
    heading: number,
    st: string,
    t: number,
    look_at: number,
}

local active_blips: { number } = {}
local active_volumes: { number } = {}
local zone_states: { ZoneRuntime } = {}
local claimed: { [string]: boolean } = {}
local aggro_peds: { [string]: string } = {}
local spawn_jobs: { SpawnJob } = {}
local groups_ready: { [number]: boolean } = {}
local initialized = false
local check_accum = 0.0
local clock = 0.0
local combat_logged = false

local function is_valid_handle(h: any): boolean
    return type(h) == "string" and #h == 16 and h ~= ZERO_HANDLE
end

local function yes(v: any): boolean
    return v == true or (type(v) == "number" and v ~= 0)
end

local function normalize_hash64(v: any): string?
    if type(v) == "string" and string.match(v, "^0[xX]%x+$") then
        local hex = string.upper(string.sub(v, 3))
        return "0x" .. string.rep("0", 16 - #hex) .. hex
    elseif type(v) == "number" then
        return string.format("0x%016X", math.floor(v))
    end
    return nil
end

local function get_player_ped(): string?
    local ok, ped = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
    if ok and is_valid_handle(ped) then
        return ped
    end
    return nil
end

local function entity_exists(h: string): boolean
    local ok, exists = pcall(vise.native.call, "ENTITY::DOES_ENTITY_EXIST", "h->b", h)
    return ok and yes(exists)
end

local function entity_dead(h: string): boolean
    local ok, dead = pcall(vise.native.call, "ENTITY::IS_ENTITY_DEAD", "h->b", h)
    return ok and yes(dead)
end

local function entity_coords(h: string): (number?, number?, number?)
    local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
    if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then
        return x, y, z
    end
    return nil, nil, nil
end

local function entity_model(h: string): string?
    local ok, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", h)
    if ok then
        return normalize_hash64(model)
    end
    return nil
end

local function in_combat(ped: string, player: string): boolean
    local ok, fighting = pcall(vise.native.call, "PED::IS_PED_IN_COMBAT", "h,h->b", ped, player)
    return ok and yes(fighting)
end

local function remove_blip(id: number)
    local b = buffer.create(4)
    buffer.writei32(b, 0, id)
    pcall(vise.native.call, "MAP::REMOVE_BLIP", "buf->", b)
end

local function delete_ped(h: string)
    if not is_valid_handle(h) or not entity_exists(h) then
        return
    end
    pcall(vise.native.call, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
    local b = buffer.fromstring(h)
    if not pcall(vise.native.call, "PED::DELETE_PED", "buf->", b) or entity_exists(h) then
        pcall(vise.native.call, "ENTITY::DELETE_ENTITY", "buf->", buffer.fromstring(h))
    end
end

local function set_group_rel(group: number, rel: number)
    pcall(vise.native.call, "PED::SET_RELATIONSHIP_BETWEEN_GROUPS", "i32,u32,u32->", rel, group, PLAYER_GROUP)
    pcall(vise.native.call, "PED::SET_RELATIONSHIP_BETWEEN_GROUPS", "i32,u32,u32->", rel, PLAYER_GROUP, group)
end

local function ensure_group(group: number): boolean
    if groups_ready[group] then
        return true
    end
    local ok_was, was = pcall(vise.native.call, "PED::_IS_RELATIONSHIP_GROUP_ADDED", "u32->b", group)
    if not (ok_was and yes(was)) then
        pcall(vise.native.call, "PED::ADD_RELATIONSHIP_GROUP", "u32,buf->b", group, buffer.create(16))
    end
    local ok_now, now = pcall(vise.native.call, "PED::_IS_RELATIONSHIP_GROUP_ADDED", "u32->b", group)
    local made = (ok_was and yes(was)) or (ok_now and yes(now))
    if made then
        groups_ready[group] = true
        set_group_rel(group, REL_HATE)
        vise.log(string.format("[gang_territories] gang group %08x hates the player", group))
    else
        vise.log(string.format("[gang_territories] could not make gang group %08x", group))
    end
    return made
end

local function enroll(ped: string, group: number)
    pcall(vise.native.call, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", ped, true, true)
    if ensure_group(group) then
        pcall(vise.native.call, "PED::SET_PED_RELATIONSHIP_GROUP_HASH", "h,u32->", ped, group)
    end
    pcall(vise.native.call, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", ped, false)
end

-- Contractor attack: unblock events, TASK_COMBAT_PED (flags 0, threat 16), keep the task.
local function attack(ped: string, player: string, group: number): boolean
    enroll(ped, group)
    local ok_combat, combat_err = pcall(
        vise.native.call,
        "TASK::TASK_COMBAT_PED",
        "h,h,u32,i32,i32,i32->",
        ped,
        player,
        0,
        16,
        0,
        0
    )
    pcall(vise.native.call, "PED::SET_PED_KEEP_TASK", "h,b->", ped, true)
    if not ok_combat then
        vise.log("[gang_territories] TASK_COMBAT_PED failed: " .. tostring(combat_err))
        return false
    end
    return true
end

local function cleanup_defenders()
    for _, state in ipairs(zone_states) do
        for _, ped in ipairs(state.defenders) do
            delete_ped(ped)
            claimed[ped] = nil
        end
        state.defenders = {}
        state.spawned = false
        state.spawn_queued = false
        state.spawn_failed = false
        if state.group ~= 0 then
            set_group_rel(state.group, REL_IGNORE)
        end
    end
    spawn_jobs = {}
    aggro_peds = {}
    claimed = {}
end

local function cleanup()
    cleanup_defenders()
    for _, id in ipairs(active_blips) do
        remove_blip(id)
    end
    active_blips = {}

    for _, vol in ipairs(active_volumes) do
        pcall(vise.native.call, "VOLUME::DELETE_VOLUME", "i32->", vol)
    end
    active_volumes = {}
    zone_states = {}
end

local function add_volume_blip(vol: number): number?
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
    table.insert(active_blips, id)
    return id
end

local function create_box_volume(part: Zones.BoxPart): number?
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

local function add_zone(zone: Zones.TerritoryZone): ZoneRuntime
    local sub_vols: { number } = {}
    for _, part in ipairs(zone.parts) do
        local v = create_box_volume(part)
        if v ~= nil then
            table.insert(sub_vols, v)
        end
    end

    local gang = Zones.GANGS[zone.gang]
    local gang_name = if gang ~= nil then gang.name else zone.gang
    local group = if gang ~= nil then vise.joaat(gang.group) else vise.joaat("GANG_" .. string.upper(zone.gang))

    local state: ZoneRuntime = {
        def = zone,
        volume = nil,
        active = false,
        group = group,
        spawned = false,
        spawn_queued = false,
        spawn_failed = false,
        defenders = {},
    }

    if #sub_vols == 0 then
        vise.log("[gang_territories] failed to create any box volumes for " .. zone.id)
        return state
    end

    -- Combine rotated boxes into a single aggregate volume so the map renders one merged polygon.
    if #sub_vols > 1 then
        local ok_agg, agg = pcall(vise.native.call, "VOLUME::CREATE_VOLUME_AGGREGATE", "->i32")
        if ok_agg and type(agg) == "number" and agg ~= 0 and agg ~= -1 then
            table.insert(active_volumes, agg)
            for _, sv in ipairs(sub_vols) do
                pcall(vise.native.call, "VOLUME::_ADD_BOUNDS_TO_AGGREGATE_VOLUME", "i32,i32->", agg, sv)
            end
            state.volume = agg
            local agg_blip = add_volume_blip(agg)
            if agg_blip ~= nil then
                vise.log(string.format(
                    "[gang_territories] drew %s (%s) as aggregate polygon (%d boxes, vol=%d, blip=%d)",
                    zone.id, gang_name, #sub_vols, agg, agg_blip
                ))
                return state
            end
        end
    end

    state.volume = sub_vols[1]
    local count = 0
    for _, sv in ipairs(sub_vols) do
        if add_volume_blip(sv) ~= nil then
            count += 1
        end
    end
    vise.log(string.format(
        "[gang_territories] drew %s (%s) as %d box volume blips",
        zone.id, gang_name, count
    ))
    return state
end

-- Pure-math point-in-rotated-box fallback in case VOLUME::IS_POINT_IN_VOLUME is unavailable.
local function point_in_zone_parts(zone: Zones.TerritoryZone, px: number, py: number): boolean
    for _, part in ipairs(zone.parts) do
        local dx = px - part.x
        local dy = py - part.y
        local rad = -math.rad(part.rot_z)
        local c = math.cos(rad)
        local s = math.sin(rad)
        local lx = dx * c - dy * s
        local ly = dx * s + dy * c
        if math.abs(lx) <= part.sx * 0.5 and math.abs(ly) <= part.sy * 0.5 then
            return true
        end
    end
    return false
end

local function is_player_in_zone(state: ZoneRuntime, px: number, py: number, pz: number): boolean
    if state.volume ~= nil then
        local ok, inside = pcall(
            vise.native.call,
            "VOLUME::IS_POINT_IN_VOLUME",
            "i32,v3->b",
            state.volume,
            px, py, pz
        )
        if ok and type(inside) == "boolean" then
            return inside
        end
    end
    return point_in_zone_parts(state.def, px, py)
end

local function zone_anchor(zone: Zones.TerritoryZone): (number, number, number)
    local part = zone.parts[1]
    return part.x, part.y, part.z
end

local function dist2(ax: number, ay: number, bx: number, by: number): number
    local dx = ax - bx
    local dy = ay - by
    return dx * dx + dy * dy
end

local function ground_point(x: number, y: number, z: number): (number, number, number)
    local ok, nx, ny, nz = pcall(
        vise.native.call,
        "PATH::_FIND_CLOSEST_NAVMESH_POINT",
        "v3,f32,i32->v3",
        x, y, z, 8.0, 3
    )
    if ok and type(nz) == "number" and not (nx == 0 and ny == 0) and dist2(nx, ny, x, y) < 16.0 * 16.0 then
        return nx, ny, nz
    end
    return x, y, z
end

local function find_closest_ped_at(x: number, y: number, z: number, radius: number, player: string): string?
    local out_ped = buffer.create(16)
    local ok, found = pcall(
        vise.native.call,
        "PED::GET_CLOSEST_PED",
        "v3,f32,b,b,buf,b,b,b,b->b",
        x, y, z,
        radius,
        true,
        true,
        out_ped,
        false,
        false,
        false,
        false
    )
    if not ok or not yes(found) then
        return nil
    end
    local ped = buffer.readstring(out_ped, 0, 16)
    if not is_valid_handle(ped) or ped == player then
        return nil
    end
    return ped
end

local function find_spawned_ped(job: SpawnJob, player: string): string?
    local ped = find_closest_ped_at(job.x, job.y, job.z, FIND_RADIUS, player)
    if ped == nil or claimed[ped] or not entity_exists(ped) then
        return nil
    end
    local px, py = entity_coords(ped)
    if px == nil or py == nil or dist2(px, py, job.x, job.y) > 2.5 * 2.5 then
        return nil
    end
    if entity_model(ped) ~= job.model then
        return nil
    end
    return ped
end

local function zone_by_id(id: string): ZoneRuntime?
    for _, state in ipairs(zone_states) do
        if state.def.id == id then
            return state
        end
    end
    return nil
end

local function queue_zone_spawns(state: ZoneRuntime)
    if state.spawn_queued or state.spawned then
        return
    end
    local gang = Zones.GANGS[state.def.gang]
    if gang == nil then
        state.spawn_failed = true
        return
    end
    state.spawn_queued = true
    local ax, ay, az = zone_anchor(state.def)
    local count = state.def.defenders
    if count < 1 then
        count = 1
    end
    for i = 1, count do
        local off = SPAWN_OFFSETS[((i - 1) % #SPAWN_OFFSETS) + 1]
        local model = gang.models[((i - 1) % #gang.models) + 1]
        local gx, gy, gz = ground_point(ax + off.dx, ay + off.dy, az)
        table.insert(spawn_jobs, {
            zone_id = state.def.id,
            model = normalize_hash64(model) or model,
            fallback = normalize_hash64(gang.fallback) or gang.fallback,
            used_fallback = false,
            x = gx,
            y = gy,
            z = gz,
            heading = 0.0,
            st = "load",
            t = clock,
            look_at = 0.0,
        })
    end
    vise.log(string.format("[gang_territories] spawning %d defenders for %s", count, state.def.id))
end

local function finish_zone_spawn(state: ZoneRuntime)
    local pending = false
    for _, job in ipairs(spawn_jobs) do
        if job.zone_id == state.def.id and (job.st == "load" or job.st == "find") then
            pending = true
            break
        end
    end
    if pending then
        return
    end
    if #state.defenders > 0 then
        state.spawned = true
        vise.log(string.format(
            "[gang_territories] %s has %d defender(s)",
            state.def.id, #state.defenders
        ))
    else
        state.spawn_failed = true
        vise.log("[gang_territories] spawn failed for " .. state.def.id .. "; using nearby peds")
    end
end

local function tick_spawns(player: string)
    if #spawn_jobs == 0 then
        return
    end

    for _, job in ipairs(spawn_jobs) do
        if job.st == "load" then
            pcall(vise.native.call, "STREAMING::REQUEST_MODEL", "u64->", job.model)
        end
    end

    local job = nil
    for _, candidate in ipairs(spawn_jobs) do
        if candidate.st == "load" or candidate.st == "find" then
            job = candidate
            break
        end
    end
    if job == nil then
        return
    end

    if job.st == "load" then
        local ok_loaded, loaded = pcall(vise.native.call, "STREAMING::HAS_MODEL_LOADED", "u64->b", job.model)
        if (ok_loaded and yes(loaded)) or clock - job.t > LOAD_WAIT then
            if not (ok_loaded and yes(loaded)) then
                vise.log(string.format(
                    "[gang_territories] model %s had not loaded after %.0fs, creating anyway",
                    job.model, LOAD_WAIT
                ))
            end
            local ok, accepted = pcall(
                vise.native.call,
                "VISE::_CREATE_PED",
                "u64,v3,f32->i32",
                job.model, job.x, job.y, job.z, job.heading
            )
            if ok and accepted == 1 then
                job.st = "find"
                job.t = clock
                job.look_at = clock
            else
                vise.log(string.format(
                    "[gang_territories] VISE::_CREATE_PED rejected %s (%s)",
                    job.model, tostring(ok and accepted or "error")
                ))
                if not job.used_fallback and job.fallback ~= job.model then
                    job.model = job.fallback
                    job.used_fallback = true
                    job.t = clock
                    job.st = "load"
                else
                    job.st = "failed"
                    pcall(vise.native.call, "STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", job.model)
                    local state = zone_by_id(job.zone_id)
                    if state ~= nil then
                        finish_zone_spawn(state)
                    end
                end
            end
        end
        return
    end

    if clock < job.look_at then
        return
    end
    job.look_at = clock + LOOK_EVERY
    local ped = find_spawned_ped(job, player)
    if ped ~= nil then
        job.st = "have"
        claimed[ped] = true
        pcall(vise.native.call, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", ped, true)
        pcall(vise.native.call, "ENTITY::SET_ENTITY_ALPHA", "h,i32,b->", ped, 255, false)
        pcall(vise.native.call, "ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", "h,b->b", ped, false)
        pcall(vise.native.call, "STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", job.model)
        local state = zone_by_id(job.zone_id)
        if state ~= nil then
            table.insert(state.defenders, ped)
            enroll(ped, state.group)
            vise.log(string.format(
                "[gang_territories] defender ready in %s (%.1fs, %s)",
                state.def.id, clock - job.t, job.model
            ))
            finish_zone_spawn(state)
        end
        return
    end

    if clock - job.t > FIND_WAIT then
        vise.log(string.format(
            "[gang_territories] defender %s not found after %.0fs in %s",
            job.model, FIND_WAIT, job.zone_id
        ))
        if not job.used_fallback and job.fallback ~= job.model then
            job.model = job.fallback
            job.used_fallback = true
            job.st = "load"
            job.t = clock
        else
            job.st = "failed"
            pcall(vise.native.call, "STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", job.model)
            local state = zone_by_id(job.zone_id)
            if state ~= nil then
                finish_zone_spawn(state)
            end
        end
    end
end

local function fight_if_needed(ped: string, player: string, group: number, zone_id: string)
    if not entity_exists(ped) or entity_dead(ped) then
        return
    end
    if in_combat(ped, player) then
        if not combat_logged then
            combat_logged = true
            vise.log("[gang_territories] a defender is in combat with you in " .. zone_id)
        end
        return
    end
    attack(ped, player, group)
end

local function aggro_nearby_npcs(state: ZoneRuntime, px: number, py: number, pz: number, player: string)
    local newly_aggroed = 0
    for _, off in ipairs(PROBE_OFFSETS) do
        local ped = find_closest_ped_at(px + off.dx, py + off.dy, pz, SCAN_RADIUS, player)
        if ped ~= nil and not claimed[ped] and aggro_peds[ped] == nil and entity_exists(ped) and not entity_dead(ped) then
            aggro_peds[ped] = state.def.id
            claimed[ped] = true
            attack(ped, player, state.group)
            newly_aggroed += 1
        end
    end
    if newly_aggroed > 0 then
        vise.log(string.format(
            "[gang_territories] turned %d nearby NPC(s) hostile in %s",
            newly_aggroed, state.def.id
        ))
    end
end

local function refresh_combat(player: string)
    for _, state in ipairs(zone_states) do
        if state.active then
            for i = #state.defenders, 1, -1 do
                local ped = state.defenders[i]
                if entity_exists(ped) and not entity_dead(ped) then
                    fight_if_needed(ped, player, state.group, state.def.id)
                else
                    claimed[ped] = nil
                    table.remove(state.defenders, i)
                end
            end
        end
    end
    for ped, zone_id in pairs(aggro_peds) do
        local state = zone_by_id(zone_id)
        if state ~= nil and entity_exists(ped) and not entity_dead(ped) then
            fight_if_needed(ped, player, state.group, zone_id)
        else
            aggro_peds[ped] = nil
            claimed[ped] = nil
        end
    end
end

local function draw_territories()
    cleanup()
    for _, zone in ipairs(Zones.ZONES) do
        table.insert(zone_states, add_zone(zone))
    end
end

-- Natives may only be called inside vise.on_tick (per the SDK).
vise.on_tick(function(dt: number)
    clock += dt
    local ok, x, y, z = WorldNav.player_coords()
    if not ok or (x == 0 and y == 0 and z == 0) then
        return
    end

    if not initialized then
        initialized = true
        vise.log(string.format("[gang_territories] player at (%.1f, %.1f, %.1f)", x, y, z))
        draw_territories()
        return
    end

    local player = get_player_ped()
    if player == nil then
        return
    end

    tick_spawns(player)

    check_accum += dt
    if check_accum < ZONE_CHECK_INTERVAL then
        return
    end
    check_accum = 0.0

    local current: ZoneRuntime? = nil
    for _, state in ipairs(zone_states) do
        local ax, ay = zone_anchor(state.def)
        local near = dist2(x, y, ax, ay) <= SPAWN_RANGE * SPAWN_RANGE
        if near then
            queue_zone_spawns(state)
        elseif state.spawned and dist2(x, y, ax, ay) > DESPAWN_RANGE * DESPAWN_RANGE then
            for _, ped in ipairs(state.defenders) do
                delete_ped(ped)
                claimed[ped] = nil
            end
            state.defenders = {}
            state.spawned = false
            state.spawn_queued = false
            state.spawn_failed = false
        end

        local inside = is_player_in_zone(state, x, y, z)
        if inside then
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
            aggro_nearby_npcs(current, x, y, z, player)
        end
    else
        for ped in pairs(aggro_peds) do
            claimed[ped] = nil
        end
        aggro_peds = {}
    end
end)

vise.on_unload(function(reason)
    if reason ~= "shutdown" then
        cleanup()
    end
end)
