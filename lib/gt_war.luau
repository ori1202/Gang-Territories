-- Provocation, offensive waves, defensive attacks, and strength transfer.

local Ids = require("gt_ids")
local Info = require("gt_info")
local Zones = require("gt_zones")
local Spawn = require("gt_spawn")
local Combat = require("gt_combat")
local Ped = require("gt_ped")
local Map = require("gt_map")
local Data = require("gt_data")

local War = {}

local function dist2(ax, ay, bx, by)
    local dx = ax - bx
    local dy = ay - by
    return dx * dx + dy * dy
end

local function rand_ms(lo: number, hi: number): number
    return lo + math.random() * (hi - lo)
end

function War.new(data)
    local save = data.save or {}
    local world = {
        provocation = 0.0,
        offensive = Ids.War.NOT_IN_WAR,
        defensive = Ids.Defend.NO_ATTACK,
        fight = nil,
        attacker = nil,
        defender = nil,
        ferocity = 0,
        difficulty = 0.0,
        wave_wait = 0.0,
        leave_ms = 0.0,
        leave_warned = false,
        wave_peds = {},
        counted = {},
        hurt = {},
        next_attack_ms = save.next_attack_ms or rand_ms(
            data.config.attack_min_ms or Ids.Const.ATTACK_MIN_MS,
            data.config.attack_max_ms or Ids.Const.ATTACK_MAX_MS
        ),
        fight_timer_ms = 0.0,
        territory_pct = save.territory_pct or 0.0,
        respect = save.respect or 0.0,
        recruited = {},
        recruited_set = {},
        recruited_count = save.recruited_count or 0,
        cash = save.cash or 0,
        grove_zones = 0,
        ballas_zones = 0,
        vagos_zones = 0,
        totals_accum = 0.0,
        dirty = false,
    }
    return world
end

function War.recompute(world, states)
    local grove, ballas, vagos = 0, 0, 0
    for _, state in ipairs(states) do
        local g = Info.get(state.def, "GROVE")
        local b = Info.get(state.def, "BALLAS")
        local v = Info.get(state.def, "VAGOS")
        if g > b + v then
            grove += 1
        elseif b > v and not (g > b + v) then
            ballas += 1
        elseif v > b and not (g > b + v) then
            vagos += 1
        end
    end
    world.grove_zones = grove
    world.ballas_zones = ballas
    world.vagos_zones = vagos
    local denom = grove + ballas + vagos
    world.territory_pct = if denom > 0 then grove / denom else 0
    world.difficulty = world.territory_pct
end

local function weapon_for(ferocity: number, index: number): number?
    local names = Ids.WeaponByFerocity[math.clamp(ferocity, 0, 5)] or Ids.WeaponByFerocity[0]
    local name = names[((index - 1) % #names) + 1]
    return Ids.Weapon[name]
end

local function defend_weapon(index: number): number?
    local name = Ids.DefendWeapons[((index - 1) % #Ids.DefendWeapons) + 1]
    return Ids.Weapon[name]
end

local function spawn_wave(world, data, clock: number, extra: number, defend: boolean)
    local state = world.fight
    if state == nil then
        return false
    end
    local gang = Data.gang(data, world.attacker)
    if gang == nil then
        return false
    end
    local count = math.floor(10 * (0.4 * world.difficulty + 0.6) + 0.5)
    if defend then
        count = math.floor(10 * (0.4 * world.difficulty + 0.6))
    end
    count = math.max(1, count)
    local ax, ay, az = Map.anchor(state.def)
    local ferocity = world.ferocity + extra
    for i = 1, count do
        local ang = (i / count) * math.pi * 2
        local model = gang.model_hashes[((i - 1) % #gang.model_hashes) + 1]
        Spawn.queue_ped({
            zone_id = state.def.id,
            gang_id = world.attacker,
            role = if defend then "defend" else "wave",
            hostile = true,
            weapon = if defend then defend_weapon(i) else weapon_for(ferocity, i),
            accuracy = 90 - world.difficulty * 60,
            model = model,
            fallback = gang.fallback_hash,
            x = ax + math.cos(ang) * 18.0,
            y = ay + math.sin(ang) * 18.0,
            z = az,
            clock = clock,
        })
    end
    vise.log(string.format(
        "[gang_territories] %s wave ferocity %d spawning %d",
        world.attacker, ferocity, count
    ))
    return true
end

function War.on_ready(world, job, ped)
    if job.role == "wave" or job.role == "defend" then
        if ped ~= nil then
            table.insert(world.wave_peds, ped)
        end
    end
end

local function living_wave(world, player: string)
    local living, near = 0, 0
    local px, py = Ped.coords(player)
    for i = #world.wave_peds, 1, -1 do
        local ped = world.wave_peds[i]
        if not Ped.exists(ped) or Ped.dead(ped) then
            table.remove(world.wave_peds, i)
        else
            living += 1
            if px ~= nil then
                local x, y = Ped.coords(ped)
                if x ~= nil and dist2(x, y, px, py) <= Ids.Const.WAVE_NEAR * Ids.Const.WAVE_NEAR then
                    near += 1
                end
            end
        end
    end
    return living, near
end

local function wave_overcome(world, player: string): boolean
    if Spawn.pending(if world.fight ~= nil then world.fight.def.id else nil) then
        return false
    end
    local living, near = living_wave(world, player)
    return living <= Ids.Const.WAVE_IGNORE and near == 0
end

local function release_wave(world)
    for _, ped in ipairs(world.wave_peds) do
        Spawn.unclaim(ped)
        Ped.delete(ped)
    end
    world.wave_peds = {}
end

local function end_offense(world, data, won: boolean)
    release_wave(world)
    Combat.hold_police(false)
    if world.fight ~= nil then
        world.fight.pulse = false
        Map.refresh_color(world.fight, data, false)
    end
    if won then
        world.respect += Ids.Const.RESPECT_WIN
        world.next_attack_ms = math.min(world.next_attack_ms - 240000, 30000)
        vise.log("[gang_territories] territory is yours")
    else
        vise.log("[gang_territories] gang war failed")
    end
    world.offensive = Ids.War.NOT_IN_WAR
    world.fight = nil
    world.attacker = nil
    world.leave_ms = 0
    world.leave_warned = false
    world.dirty = true
end

local function start_offense(world, data, current)
    if current == nil or not current.def.war_eligible then
        world.provocation = 0
        return
    end
    if world.defensive ~= Ids.Defend.NO_ATTACK then
        return
    end
    local gang1, n1, gang2, n2 = Info.top_two(current.def)
    if gang1 ~= "BALLAS" and gang1 ~= "VAGOS" then
        world.provocation = 0
        return
    end
    if n1 <= n2 / 3 then
        -- keep second gang only when strengths are close; attacker stays the leader
    end
    world.ferocity = math.min(math.floor(Info.sum(current.def) / 15), 2)
    world.difficulty = world.territory_pct
    world.fight = current
    world.attacker = gang1
    world.provocation = 0
    world.offensive = Ids.War.PRE_FIRST_WAVE
    world.wave_wait = Ids.Const.WAVE_GAP_MS / 1000
    world.leave_ms = 0
    world.leave_warned = false
    current.pulse = true
    Map.refresh_color(current, data, true)
    Combat.hold_police(true)
    vise.log("[gang_territories] gang war started in " .. current.def.id .. " vs " .. gang1)
end

function War.note_kill(world, data, ped_gang: string, current)
    if data.config.gangs_active == false then
        return
    end
    if ped_gang ~= "BALLAS" and ped_gang ~= "VAGOS" then
        return
    end
    if current ~= nil and Info.get(current.def, ped_gang) == 0 then
        return
    end
    world.provocation += 1
    vise.log(string.format("[gang_territories] provocation %.1f after %s kill", world.provocation, ped_gang))
    if world.offensive == Ids.War.NOT_IN_WAR and world.provocation > Ids.Const.PROVOKE_START then
        start_offense(world, data, current)
    end
end

function War.scan_kills(world, data, states, player: string, current)
    for _, state in ipairs(states) do
        for _, ped in ipairs(state.defenders) do
            if world.counted[ped] ~= true then
                if Ped.exists(ped) and Ped.damaged_by(ped, player) then
                    world.hurt[ped] = state.owner or ""
                end
                local gone = (not Ped.exists(ped)) or Ped.dead(ped)
                if gone then
                    world.counted[ped] = true
                    if world.hurt[ped] ~= nil then
                        War.note_kill(world, data, world.hurt[ped], current)
                    end
                end
            end
        end
    end
    for _, ped in ipairs(world.wave_peds) do
        if world.counted[ped] ~= true and ((not Ped.exists(ped)) or Ped.dead(ped)) then
            world.counted[ped] = true
        end
    end
end

local function tick_offense(world, data, player: string, x: number, y: number, z: number, dt: number, clock: number)
    if world.offensive == Ids.War.NOT_IN_WAR then
        return
    end
    Combat.hold_police(true)
    if Ped.dead(player) then
        end_offense(world, data, false)
        return
    end
    local fight = world.fight
    if fight ~= nil and not Zones.in_fight(fight, x, y, z, Ids.Const.LEAVE_PAD) then
        world.leave_ms += dt * 1000
        if not world.leave_warned and world.leave_ms >= Ids.Const.LEAVE_WARN_MS then
            world.leave_warned = true
            vise.log("[gang_territories] return to the fight or the war fails")
        end
        if world.leave_ms >= Ids.Const.LEAVE_FAIL_MS then
            end_offense(world, data, false)
            return
        end
    else
        world.leave_ms = 0
        world.leave_warned = false
    end

    if world.offensive == Ids.War.PRE_FIRST_WAVE
        or world.offensive == Ids.War.PRE_SECOND_WAVE
        or world.offensive == Ids.War.PRE_THIRD_WAVE then
        world.wave_wait -= dt
        if world.wave_wait <= 0 then
            local extra = 0
            if world.offensive == Ids.War.PRE_SECOND_WAVE then
                extra = 1
            elseif world.offensive == Ids.War.PRE_THIRD_WAVE then
                extra = 2
            end
            if spawn_wave(world, data, clock, extra, false) then
                if world.offensive == Ids.War.PRE_FIRST_WAVE then
                    world.offensive = Ids.War.FIRST_WAVE
                elseif world.offensive == Ids.War.PRE_SECOND_WAVE then
                    world.offensive = Ids.War.SECOND_WAVE
                else
                    world.offensive = Ids.War.THIRD_WAVE
                end
            else
                world.wave_wait = 1.0
            end
        end
        return
    end

    if not wave_overcome(world, player) then
        return
    end
    if fight == nil then
        end_offense(world, data, false)
        return
    end
    if world.offensive == Ids.War.FIRST_WAVE or world.offensive == Ids.War.SECOND_WAVE then
        local left = Info.player_gain(fight.def, Ids.Const.WAVE1_TAKE)
        world.dirty = true
        vise.log(string.format(
            "[gang_territories] wave taken, enemy strength left %d grove %d",
            left, Info.get(fight.def, "GROVE")
        ))
        if left == 0 then
            end_offense(world, data, true)
            return
        end
        world.wave_wait = Ids.Const.WAVE_GAP_MS / 1000
        world.offensive = if world.offensive == Ids.War.FIRST_WAVE
            then Ids.War.PRE_SECOND_WAVE
            else Ids.War.PRE_THIRD_WAVE
        return
    end
    if world.offensive == Ids.War.THIRD_WAVE then
        Info.player_gain(fight.def, Ids.Const.WAVE3_TAKE)
        world.dirty = true
        end_offense(world, data, true)
    end
end

local function pick_defense(world, data, states, px: number, py: number)
    local neighbor = data.config.neighbor_dist or Ids.Const.NEIGHBOR_DIST
    local enemy = nil
    for _, state in ipairs(states) do
        if state.def.war_eligible and Info.enemy(state.def) >= Ids.Const.ENEMY_ATTACK_MIN then
            enemy = state
            break
        end
    end
    if enemy == nil then
        return nil, nil
    end
    local grove = nil
    for _, state in ipairs(states) do
        if state.def.war_eligible
            and Info.get(state.def, "GROVE") >= Ids.Const.GROVE_NEIGHBOR_MIN
            and Zones.gap(state.def, enemy.def) < neighbor then
            grove = state
            break
        end
    end
    if grove == nil then
        return nil, nil
    end
    local ax, ay = Map.anchor(grove.def)
    if dist2(px, py, ax, ay) <= 60 * 60 then
        return nil, nil
    end
    local attacker = if Info.get(enemy.def, "BALLAS") >= Info.get(enemy.def, "VAGOS") then "BALLAS" else "VAGOS"
    return grove, attacker
end

local function end_defense(world, data, won: boolean)
    release_wave(world)
    Combat.hold_police(false)
    if world.fight ~= nil then
        world.fight.pulse = false
        Map.refresh_color(world.fight, data, false)
        if won then
            Info.defend_success(world.fight.def)
            vise.log("[gang_territories] defended " .. world.fight.def.id)
        end
    end
    world.defensive = Ids.Defend.NO_ATTACK
    world.fight = nil
    world.attacker = nil
    world.dirty = true
end

local function start_defense(world, data, states, px: number, py: number)
    world.next_attack_ms = rand_ms(
        data.config.attack_min_ms or Ids.Const.ATTACK_MIN_MS,
        data.config.attack_max_ms or Ids.Const.ATTACK_MAX_MS
    )
    local grove, attacker = pick_defense(world, data, states, px, py)
    if grove == nil then
        return
    end
    local ax, ay = Map.anchor(grove.def)
    world.fight = grove
    world.attacker = attacker
    world.defender = "GROVE"
    world.fight_timer_ms = math.sqrt(dist2(px, py, ax, ay)) * 200 + 240000
    world.defensive = Ids.Defend.WAR_NOTIFIED
    grove.pulse = true
    Map.refresh_color(grove, data, true)
    vise.log("[gang_territories] " .. attacker .. " attacking " .. grove.def.id)
end

local function tick_defense(world, data, states, player: string, x: number, y: number, dt: number, clock: number)
    if world.offensive ~= Ids.War.NOT_IN_WAR then
        return
    end
    if world.defensive == Ids.Defend.NO_ATTACK then
        if data.config.gangs_active == false then
            return
        end
        world.next_attack_ms -= dt * 1000
        if world.next_attack_ms < 0 then
            start_defense(world, data, states, x, y)
        end
        return
    end
    local fight = world.fight
    if fight == nil then
        world.defensive = Ids.Defend.NO_ATTACK
        return
    end
    local ax, ay = Map.anchor(fight.def)
    if world.defensive == Ids.Defend.WAR_NOTIFIED then
        if dist2(x, y, ax, ay) > Ids.Const.DEFEND_ARRIVE * Ids.Const.DEFEND_ARRIVE then
            world.fight_timer_ms -= dt * 1000
            if world.fight_timer_ms < 0 then
                Info.enemy_gain(fight.def, world.attacker, Ids.Const.DEFEND_GAIN)
                world.respect = math.max(0, world.respect - Ids.Const.RESPECT_LOSE_DEFENSE)
                vise.log("[gang_territories] defense failed, turf lost")
                end_defense(world, data, false)
            end
        elseif spawn_wave(world, data, clock, 0, true) then
            world.fight_timer_ms += 30000
            world.defensive = Ids.Defend.PLAYER_CAME_TO_WAR
            Combat.hold_police(true)
        end
        return
    end
    if world.defensive == Ids.Defend.PLAYER_CAME_TO_WAR then
        Combat.hold_police(true)
        if Ped.dead(player) then
            local living = living_wave(world, player)
            Info.enemy_gain(fight.def, world.attacker, 3 * living)
            world.respect = math.max(0, world.respect - Ids.Const.RESPECT_LOSE_DEFENSE)
            end_defense(world, data, false)
            return
        end
        if wave_overcome(world, player) then
            end_defense(world, data, true)
            return
        end
        world.fight_timer_ms -= dt * 1000
        if world.fight_timer_ms < 0 then
            local living = living_wave(world, player)
            Info.enemy_gain(fight.def, world.attacker, 3 * living)
            world.respect = math.max(0, world.respect - Ids.Const.RESPECT_LOSE_DEFENSE)
            end_defense(world, data, false)
        end
    end
end

function War.tick(world, data, states, player: string, x: number, y: number, z: number, dt: number, clock: number, current)
    world.provocation = math.max(0, world.provocation - (dt * 1000) / Ids.Const.PROVOKE_DECAY_MS)
    War.scan_kills(world, data, states, player, current)
    if data.config.gangs_active ~= false then
        tick_offense(world, data, player, x, y, z, dt, clock)
        tick_defense(world, data, states, player, x, y, dt, clock)
    end
    world.totals_accum += dt
    if world.totals_accum >= 5.0 then
        world.totals_accum = 0
        War.recompute(world, states)
    end
end

return War
