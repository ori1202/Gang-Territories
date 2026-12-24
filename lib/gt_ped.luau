-- Ped handle helpers for gang territories.

local Ped = {}

Ped.ZERO = string.rep("\0", 16)

function Ped.valid(h: any): boolean
    return type(h) == "string" and #h == 16 and h ~= Ped.ZERO
end

function Ped.yes(v: any): boolean
    return v == true or (type(v) == "number" and v ~= 0)
end

function Ped.hash64(v: any): string?
    if type(v) == "string" and string.match(v, "^0[xX]%x+$") then
        local hex = string.upper(string.sub(v, 3))
        return "0x" .. string.rep("0", 16 - #hex) .. hex
    elseif type(v) == "number" then
        return string.format("0x%016X", math.floor(v))
    end
    return nil
end

function Ped.player(): string?
    local ok, ped = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
    if ok and Ped.valid(ped) then
        return ped
    end
    return nil
end

function Ped.exists(h: string): boolean
    local ok, exists = pcall(vise.native.call, "ENTITY::DOES_ENTITY_EXIST", "h->b", h)
    return ok and Ped.yes(exists)
end

function Ped.dead(h: string): boolean
    local ok, dead = pcall(vise.native.call, "ENTITY::IS_ENTITY_DEAD", "h->b", h)
    return ok and Ped.yes(dead)
end

function Ped.coords(h: string): (number?, number?)
    local ok, x, y = pcall(vise.native.call, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
    if ok and type(x) == "number" and type(y) == "number" then
        return x, y
    end
    return nil, nil
end

function Ped.coords3(h: string): (number?, number?, number?)
    local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
    if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then
        return x, y, z
    end
    return nil, nil, nil
end

function Ped.model(h: string): string?
    local ok, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", h)
    if ok then
        return Ped.hash64(model)
    end
    return nil
end

function Ped.damaged_by(victim: string, attacker: string): boolean
    local ok, hit = pcall(
        vise.native.call,
        "ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY",
        "h,h,b,b->b",
        victim,
        attacker,
        true,
        true
    )
    return ok and Ped.yes(hit)
end

function Ped.closest(x: number, y: number, z: number, radius: number, player: string): string?
    local out = buffer.create(16)
    local ok, found = pcall(
        vise.native.call,
        "PED::GET_CLOSEST_PED",
        "v3,f32,b,b,buf,b,b,b,b->b",
        x, y, z, radius, true, true, out, false, false, false, false
    )
    if not ok or not Ped.yes(found) then
        return nil
    end
    local ped = buffer.readstring(out, 0, 16)
    if not Ped.valid(ped) or ped == player then
        return nil
    end
    return ped
end

function Ped.delete(h: string)
    if not Ped.valid(h) or not Ped.exists(h) then
        return
    end
    pcall(vise.native.call, "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
    if not pcall(vise.native.call, "PED::DELETE_PED", "buf->", buffer.fromstring(h)) or Ped.exists(h) then
        pcall(vise.native.call, "ENTITY::DELETE_ENTITY", "buf->", buffer.fromstring(h))
    end
end

return Ped
