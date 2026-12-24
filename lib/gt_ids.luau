-- Named IDs for gang territories. JSON and scripts use these names, not raw hashes.

local Ids = {}

Ids.PedModel = {
    ie_gange_m_00 = "0x43824AC80C07459E",
    ie_gange_m_01 = "0x44AFA1663D7F14B7",
    ie_gange_m_02 = "0x909B55A2813E2660",
    ie_gangi_m_00 = "0xF579563AA27E13C6",
    ie_gangi_m_01 = "0xE536778459B4F7D7",
    cmp_ccart_m_00 = "0x108784DACF931E96",
    cmp_ccart_m_01 = "0xC6B3819144CF441A",
    cmp_ccart_m_02 = "0xB4CF8F8E15A66567",
    s_m_x_aa_securityguard_00 = "0x0F020235CF8C75C3",
    s_m_x_aa_securityguardwarehouse_00 = "0x51048E72E85EB5C5",
}

Ids.Weapon = {
    BAT = 0x29E48687,
    PISTOL_38 = 0xA0F6D6A7,
    PISTOL = 0x63701876,
    SHOTGUN = 0xF6A49C8C,
    SMG = 0x9B877501,
    SMG_HEAVY = 0x42A2194A,
    RIFLE = 0x298D4E30,
}

Ids.RelGroup = {
    PLAYER = 0x6F0783F5,
    GANG_GROVE = vise.joaat("GANG_GROVE"),
    GANG_BALLAS = vise.joaat("GANG_BALLAS"),
    GANG_VAGOS = vise.joaat("GANG_VAGOS"),
}

Ids.Rel = {
    RESPECT = 0,
    LIKE = 1,
    IGNORE = 3,
    HATE = 5,
}

Ids.BlipStyle = {
    AREA = vise.joaat("BLIP_STYLE_AREA"),
}

Ids.Volume = {
    BOX = vise.joaat("volBox"),
}

Ids.Combat = {
    FLAGS = 0,
    THREAT_RESPONSE = 16,
}

Ids.Gang = {
    BALLAS = "BALLAS",
    GROVE = "GROVE",
    VAGOS = "VAGOS",
}

Ids.WarGang = { "BALLAS", "GROVE", "VAGOS" }
Ids.RivalGang = { "BALLAS", "VAGOS" }

Ids.War = {
    NOT_IN_WAR = "NOT_IN_WAR",
    PRE_FIRST_WAVE = "PRE_FIRST_WAVE",
    FIRST_WAVE = "FIRST_WAVE",
    PRE_SECOND_WAVE = "PRE_SECOND_WAVE",
    SECOND_WAVE = "SECOND_WAVE",
    PRE_THIRD_WAVE = "PRE_THIRD_WAVE",
    THIRD_WAVE = "THIRD_WAVE",
}

Ids.Defend = {
    NO_ATTACK = "NO_ATTACK",
    WAR_NOTIFIED = "WAR_NOTIFIED",
    PLAYER_CAME_TO_WAR = "PLAYER_CAME_TO_WAR",
}

Ids.Radar = {
    HIDDEN = 0,
    SOLID = 1,
    PULSE = 2,
}

Ids.Const = {
    STRENGTH_MAX = 255,
    GANG_AREA_MIN = 21,
    PROVOKE_START = 2.1,
    PROVOKE_DECAY_MS = 2000,
    WAVE_GAP_MS = 10000,
    LEAVE_WARN_MS = 10000,
    LEAVE_FAIL_MS = 30000,
    LEAVE_PAD = 50,
    WAVE_NEAR = 45,
    WAVE_IGNORE = 1,
    DEFEND_ARRIVE = 70,
    DEFEND_STREAM = 150,
    ATTACK_MIN_MS = 648000,
    ATTACK_MAX_MS = 1620000,
    GROVE_CAP = 55,
    ENEMY_ATTACK_MIN = 20,
    GROVE_NEIGHBOR_MIN = 16,
    NEIGHBOR_DIST = 10,
    RESPECT_WIN = 45,
    RESPECT_LOSE_DEFENSE = 30,
    WAVE1_TAKE = 0.3,
    WAVE2_TAKE = 0.3,
    WAVE3_TAKE = 1.0,
    STRENGTH_SNAP = 4,
    DEFEND_GAIN = 30,
    DEFEND_SUCCESS = 10,
}

Ids.WeaponByFerocity = {
    [0] = { "BAT", "PISTOL_38" },
    [1] = { "PISTOL_38", "PISTOL" },
    [2] = { "PISTOL", "SMG" },
    [3] = { "SMG", "SMG_HEAVY" },
    [4] = { "SMG", "SMG_HEAVY", "RIFLE" },
    [5] = { "SMG", "SMG_HEAVY", "RIFLE" },
}

Ids.DefendWeapons = { "PISTOL", "SMG", "SHOTGUN", "SMG_HEAVY" }

function Ids.lookup(enum, name: any, kind: string)
    if type(name) ~= "string" then
        vise.log("[gang_territories] " .. kind .. " id must be a name")
        return nil
    end
    local value = enum[name]
    if value == nil then
        vise.log("[gang_territories] unknown " .. kind .. " " .. name)
    end
    return value
end

return Ids
