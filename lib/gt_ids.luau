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

Ids.RelGroup = {
    PLAYER = 0x6F0783F5,
    GANG_GROVE = vise.joaat("GANG_GROVE"),
    GANG_BALLAS = vise.joaat("GANG_BALLAS"),
    GANG_VAGOS = vise.joaat("GANG_VAGOS"),
}

Ids.Rel = {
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
