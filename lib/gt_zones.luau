-- Smallest-zone lookup, padded fight bounds, and neighbor gaps.

local Map = require("gt_map")

local Zones = {}

function Zones.area(zone): number
    local total = 0
    for _, part in ipairs(zone.parts) do
        total += (part.sx or 0) * (part.sy or 0)
    end
    return total
end

function Zones.aabb(zone)
    local x1, y1, x2, y2 = math.huge, math.huge, -math.huge, -math.huge
    for _, part in ipairs(zone.parts) do
        local hx = math.max(part.sx, part.sy) * 0.5
        x1 = math.min(x1, part.x - hx)
        y1 = math.min(y1, part.y - hx)
        x2 = math.max(x2, part.x + hx)
        y2 = math.max(y2, part.y + hx)
    end
    return x1, y1, x2, y2
end

function Zones.gap(a, b): number
    local ax1, ay1, ax2, ay2 = Zones.aabb(a)
    local bx1, by1, bx2, by2 = Zones.aabb(b)
    local dx = 0
    if ax2 < bx1 then
        dx = bx1 - ax2
    elseif bx2 < ax1 then
        dx = ax1 - bx2
    end
    local dy = 0
    if ay2 < by1 then
        dy = by1 - ay2
    elseif by2 < ay1 then
        dy = ay1 - by2
    end
    if dx == 0 and dy == 0 then
        return 0
    end
    return math.sqrt(dx * dx + dy * dy)
end

function Zones.smallest(states, px: number, py: number, pz: number)
    local best = nil
    local best_area = math.huge
    for _, state in ipairs(states) do
        if Map.contains(state, px, py, pz) then
            local area = Zones.area(state.def)
            if area < best_area then
                best = state
                best_area = area
            end
        end
    end
    return best
end

function Zones.in_fight(state, px: number, py: number, pz: number, pad: number): boolean
    if Map.contains(state, px, py, pz) then
        return true
    end
    for _, part in ipairs(state.def.parts) do
        local dx = px - part.x
        local dy = py - part.y
        local reach = math.max(part.sx, part.sy) * 0.5 + pad
        if dx * dx + dy * dy <= reach * reach then
            return true
        end
    end
    return false
end

function Zones.by_id(states, id: string)
    for _, state in ipairs(states) do
        if state.def.id == id then
            return state
        end
    end
    return nil
end

return Zones
