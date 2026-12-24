-- Zone strength, ownership, radar color, and transfer.

local Ids = require("gt_ids")

local Info = {}

local function clamp_byte(n: number): number
    if n < 0 then
        return 0
    end
    if n > Ids.Const.STRENGTH_MAX then
        return Ids.Const.STRENGTH_MAX
    end
    return math.floor(n)
end

function Info.blank(): { [string]: number }
    return { GROVE = 0, BALLAS = 0, VAGOS = 0 }
end

function Info.copy(src): { [string]: number }
    local out = Info.blank()
    if type(src) ~= "table" then
        return out
    end
    for _, gang in ipairs(Ids.WarGang) do
        out[gang] = clamp_byte(tonumber(src[gang]) or 0)
    end
    return out
end

function Info.get(info, gang: string): number
    if info == nil or info.strength == nil then
        return 0
    end
    return info.strength[gang] or 0
end

function Info.sum(info): number
    local total = 0
    for _, gang in ipairs(Ids.WarGang) do
        total += Info.get(info, gang)
    end
    return total
end

function Info.enemy(info): number
    return Info.get(info, "BALLAS") + Info.get(info, "VAGOS")
end

function Info.player_controls(info): boolean
    local grove = Info.get(info, "GROVE")
    return grove ~= 0 and grove >= Info.enemy(info)
end

function Info.dominant(info): string?
    local grove = Info.get(info, "GROVE")
    local ballas = Info.get(info, "BALLAS")
    local vagos = Info.get(info, "VAGOS")
    if grove > ballas + vagos then
        return "GROVE"
    end
    if ballas > vagos then
        return "BALLAS"
    end
    if vagos > ballas then
        return "VAGOS"
    end
    return nil
end

function Info.is_gang_area(info): boolean
    return Info.sum(info) >= Ids.Const.GANG_AREA_MIN
end

function Info.gang_frac(info): number
    return math.min(0.5, Info.sum(info) / 100)
end

function Info.color(info, gangs, gangs_active: boolean, war_eligible: boolean, pulse: boolean)
    local ballas = Info.get(info, "BALLAS")
    local grove = Info.get(info, "GROVE")
    local vagos = Info.get(info, "VAGOS")
    local sum = ballas + grove + vagos
    if pulse then
        return { r = 255, g = 0, b = 0, a = 160, mode = Ids.Radar.PULSE }
    end
    local function channel(i: number): number
        local b = gangs.BALLAS.color[i] or 0
        local g = gangs.GROVE.color[i] or 0
        local v = gangs.VAGOS.color[i] or 0
        return math.floor((b * ballas + g * grove + v * vagos) / math.max(1, sum))
    end
    local alpha = math.clamp(sum * 3, 55, 120)
    local mode = Ids.Radar.HIDDEN
    if sum > 0 and gangs_active and war_eligible then
        mode = Ids.Radar.SOLID
    end
    return { r = channel(1), g = channel(2), b = channel(3), a = alpha, mode = mode }
end

function Info.player_gain(info, remove_mult: number): number
    local before = Info.player_controls(info)
    local enemy_left = 0
    for _, gang in ipairs(Ids.WarGang) do
        if gang ~= "GROVE" then
            local old = Info.get(info, gang)
            local kept = math.floor((1 - remove_mult) * old)
            if kept < Ids.Const.STRENGTH_SNAP then
                kept = 0
            end
            info.strength[gang] = kept
            info.strength.GROVE = clamp_byte(Info.get(info, "GROVE") + (old - kept))
            enemy_left += kept
        end
    end
    info.taken = (not before) and Info.player_controls(info)
    return enemy_left
end

function Info.enemy_gain(info, gang: string, amount: number)
    if Info.get(info, "BALLAS") + Info.get(info, "GROVE") + Info.get(info, "VAGOS") == 0 then
        return
    end
    local before = Info.player_controls(info)
    info.strength[gang] = clamp_byte(Info.get(info, gang) + amount)
    info.lost = before and not Info.player_controls(info)
end

function Info.defend_success(info)
    local grove = Info.get(info, "GROVE")
    if grove < Ids.Const.GROVE_CAP then
        info.strength.GROVE = math.min(Ids.Const.GROVE_CAP, grove + Ids.Const.DEFEND_SUCCESS)
    end
end

function Info.top_two(info): (string?, number, string?, number)
    local ranked = {}
    for _, gang in ipairs(Ids.WarGang) do
        table.insert(ranked, { id = gang, n = Info.get(info, gang) })
    end
    table.sort(ranked, function(a, b)
        return a.n > b.n
    end)
    return ranked[1].id, ranked[1].n, ranked[2].id, ranked[2].n
end

return Info
