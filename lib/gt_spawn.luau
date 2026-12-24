-- Spawns gang peds with the-contractor model wait and find timing.

local Ped = require("gt_ped")
local Combat = require("gt_combat")
local Data = require("gt_data")
local Map = require("gt_map")

local Spawn = {}

local jobs = {}
local claimed: { [string]: boolean } = {}
local ready_cb = nil

local function dist2(ax: number, ay: number, bx: number, by: number): number
    local dx = ax - bx
    local dy = ay - by
    return dx * dx + dy * dy
end

local function ground_point(x: number, y: number, z: number): (number, number, number)
    local ok, nx, ny, nz = pcall(vise.native.call, "PATH::_FIND_CLOSEST_NAVMESH_POINT", "v3,f32,i32->v3", x, y, z, 8.0, 3)
    if ok and type(nz) == "number" and not (nx == 0 and ny == 0) and dist2(nx, ny, x, y) < 256.0 then
        return nx, ny, nz
    end
    return x, y, z
end

local function zone_by_id(states, id: string)
    for _, state in ipairs(states) do
        if state.def.id == id then
            return state
        end
    end
    return nil
end

function Spawn.set_ready(cb)
    ready_cb = cb
end

function Spawn.claimed(ped: string): boolean
    return claimed[ped] == true
end

function Spawn.claim(ped: string)
    claimed[ped] = true
end

function Spawn.unclaim(ped: string)
    claimed[ped] = nil
end

function Spawn.reset()
    jobs = {}
    claimed = {}
end

function Spawn.pending(zone_id: string?): boolean
    for _, job in ipairs(jobs) do
        if (zone_id == nil or job.zone_id == zone_id) and (job.st == "load" or job.st == "find") then
            return true
        end
    end
    return false
end

function Spawn.queue_ped(opts)
    local gx, gy, gz = ground_point(opts.x, opts.y, opts.z)
    table.insert(jobs, {
        zone_id = opts.zone_id,
        gang_id = opts.gang_id,
        role = opts.role,
        hostile = opts.hostile == true,
        weapon = opts.weapon,
        accuracy = opts.accuracy,
        model = Ped.hash64(opts.model) or opts.model,
        fallback = Ped.hash64(opts.fallback) or opts.fallback,
        used_fallback = false,
        x = gx,
        y = gy,
        z = gz,
        st = "load",
        t = opts.clock,
        look_at = 0.0,
    })
end

function Spawn.queue(state, data, clock: number)
    if state.spawn_queued or state.spawned then
        return
    end
    local gang_id = state.owner
    local gang = if gang_id ~= nil then Data.gang(data, gang_id) else nil
    if gang == nil then
        state.spawn_failed = true
        return
    end
    state.spawn_queued = true
    local ax, ay, az = Map.anchor(state.def)
    local count = math.max(1, state.def.defenders)
    local offsets = data.config.spawn_offsets
    local hostile = gang_id ~= data.config.player_gang
    for i = 1, count do
        local off = offsets[((i - 1) % #offsets) + 1]
        local model = gang.model_hashes[((i - 1) % #gang.model_hashes) + 1]
        local weapon = nil
        if #gang.weapon_hashes > 0 then
            weapon = gang.weapon_hashes[((i - 1) % #gang.weapon_hashes) + 1]
        end
        Spawn.queue_ped({
            zone_id = state.def.id,
            gang_id = gang_id,
            role = "ambient",
            hostile = hostile,
            weapon = weapon,
            accuracy = 40,
            model = model,
            fallback = gang.fallback_hash,
            x = ax + off.dx,
            y = ay + off.dy,
            z = az,
            clock = clock,
        })
    end
    vise.log(string.format("[gang_territories] spawning %d %s in %s", count, gang_id, state.def.id))
end

local function finish(state)
    if Spawn.pending(state.def.id) then
        return
    end
    if #state.defenders > 0 then
        state.spawned = true
        vise.log(string.format("[gang_territories] %s has %d gang ped(s)", state.def.id, #state.defenders))
    else
        state.spawn_failed = true
        vise.log("[gang_territories] spawn failed for " .. state.def.id)
    end
end

local function find_spawned(job, player: string, radius: number): string?
    local ped = Ped.closest(job.x, job.y, job.z, radius, player)
    if ped == nil or claimed[ped] or not Ped.exists(ped) then
        return nil
    end
    local px, py = Ped.coords(ped)
    if px == nil or py == nil or dist2(px, py, job.x, job.y) > 6.25 then
        return nil
    end
    if Ped.model(ped) ~= job.model then
        return nil
    end
    return ped
end

local function fail_or_fallback(job, states, clock: number)
    if not job.used_fallback and job.fallback ~= job.model then
        job.model = job.fallback
        job.used_fallback = true
        job.st = "load"
        job.t = clock
        return
    end
    job.st = "failed"
    pcall(vise.native.call, "STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", job.model)
    local state = zone_by_id(states, job.zone_id)
    if state ~= nil and job.role == "ambient" then
        finish(state)
    end
    if ready_cb ~= nil then
        ready_cb(job, nil, state)
    end
end

function Spawn.tick(states, data, player: string, clock: number)
    if #jobs == 0 then
        return
    end
    local config = data.config
    for _, job in ipairs(jobs) do
        if job.st == "load" then
            pcall(vise.native.call, "STREAMING::REQUEST_MODEL", "u64->", job.model)
        end
    end

    local job = nil
    for _, candidate in ipairs(jobs) do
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
        if (ok_loaded and Ped.yes(loaded)) or clock - job.t > config.load_wait then
            if not (ok_loaded and Ped.yes(loaded)) then
                vise.log(string.format(
                    "[gang_territories] model %s had not loaded after %.0fs, creating anyway",
                    job.model, config.load_wait
                ))
            end
            local ok, accepted = pcall(vise.native.call, "VISE::_CREATE_PED", "u64,v3,f32->i32", job.model, job.x, job.y, job.z, 0.0)
            if ok and accepted == 1 then
                job.st = "find"
                job.t = clock
                job.look_at = clock
            else
                vise.log(string.format(
                    "[gang_territories] VISE::_CREATE_PED rejected %s (%s)",
                    job.model, tostring(ok and accepted or "error")
                ))
                fail_or_fallback(job, states, clock)
            end
        end
        return
    end

    if clock < job.look_at then
        return
    end
    job.look_at = clock + config.look_every
    local ped = find_spawned(job, player, config.find_radius)
    if ped ~= nil then
        job.st = "have"
        claimed[ped] = true
        pcall(vise.native.call, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", ped, true)
        pcall(vise.native.call, "ENTITY::SET_ENTITY_ALPHA", "h,i32,b->", ped, 255, false)
        pcall(vise.native.call, "ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", "h,b->b", ped, false)
        pcall(vise.native.call, "STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", job.model)
        Combat.arm(ped, job.weapon, job.accuracy)
        local state = zone_by_id(states, job.zone_id)
        local gang = if job.gang_id ~= nil then Data.gang(data, job.gang_id) else nil
        local group = if gang ~= nil then gang.group_hash else 0
        if job.hostile then
            Combat.enroll(ped, group, false)
        else
            Combat.enroll(ped, group, true)
            Combat.wander(ped, job.x, job.y, job.z, 28.0)
        end
        if state ~= nil and job.role == "ambient" then
            table.insert(state.defenders, ped)
        end
        vise.log(string.format(
            "[gang_territories] %s ready in %s (%.1fs, %s)",
            job.role, job.zone_id, clock - job.t, job.model
        ))
        if ready_cb ~= nil then
            ready_cb(job, ped, state)
        end
        if state ~= nil and job.role == "ambient" then
            finish(state)
        end
        return
    end

    if clock - job.t > config.find_wait then
        vise.log(string.format(
            "[gang_territories] %s %s not found after %.0fs in %s",
            job.role, job.model, config.find_wait, job.zone_id
        ))
        fail_or_fallback(job, states, clock)
    end
end

function Spawn.clear_zone(state)
    for _, ped in ipairs(state.defenders) do
        Ped.delete(ped)
        claimed[ped] = nil
    end
    state.defenders = {}
    state.spawned = false
    state.spawn_queued = false
    state.spawn_failed = false
end

function Spawn.clear_all(states)
    for _, state in ipairs(states) do
        Spawn.clear_zone(state)
        Combat.release(state.group)
    end
    Spawn.reset()
end

return Spawn
