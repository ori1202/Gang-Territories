-- Territory definitions for gang_territories.luau.
-- Loaded via `require("zones")` from vise-scripts/lib/zones.luau.

export type BoxPart = {
    x: number,
    y: number,
    z: number,
    rot_z: number,
    sx: number,
    sy: number,
    sz: number,
}

export type GangDef = {
    name: string,
    group: string,
    models: { string },
    fallback: string,
}

export type TerritoryZone = {
    id: string,
    gang: string,
    defenders: number,
    parts: { BoxPart },
}

local Zones = {}

-- 64-bit ped hashes from the 1.0.2.1 vise-menu model list. Gang models first;
-- contractor-verified security/cartel hashes are the fallback if a gang model
-- does not stream.
Zones.GANGS = {
    grove = {
        name = "Grove",
        group = "GANG_GROVE",
        models = {
            "0x43824AC80C07459E", -- ie_gange_m_00
            "0x44AFA1663D7F14B7", -- ie_gange_m_01
            "0x909B55A2813E2660", -- ie_gange_m_02
        },
        fallback = "0x0F020235CF8C75C3", -- s_m_x_aa_securityguard_00
    },
    ballas = {
        name = "Ballas",
        group = "GANG_BALLAS",
        models = {
            "0xF579563AA27E13C6", -- ie_gangi_m_00
            "0xE536778459B4F7D7", -- ie_gangi_m_01
            "0x43824AC80C07459E", -- ie_gange_m_00
        },
        fallback = "0x51048E72E85EB5C5", -- s_m_x_aa_securityguardwarehouse_00
    },
    vagos = {
        name = "Vagos",
        group = "GANG_VAGOS",
        models = {
            "0x108784DACF931E96", -- cmp_ccart_m_00
            "0xC6B3819144CF441A", -- cmp_ccart_m_01
            "0xB4CF8F8E15A66567", -- cmp_ccart_m_02
        },
        fallback = "0x0F020235CF8C75C3", -- s_m_x_aa_securityguard_00
    },
} :: { [string]: GangDef }

-- Polygonal Key Lento territories built from rotated box sub-volumes (L-shapes / angled blocks).
Zones.ZONES = {
    {
        -- L-shaped block around Jason's House (-2351.6, -5522.8)
        id = "key_lento_west",
        gang = "grove",
        defenders = 3,
        parts = {
            { x = -2355.0, y = -5515.0, z = 8.4, rot_z = 18.0, sx = 145.0, sy = 70.0, sz = 60.0 },
            { x = -2400.0, y = -5575.0, z = 8.4, rot_z = 18.0, sx = 65.0,  sy = 95.0, sz = 60.0 },
        },
    },
    {
        -- Angled dogleg block around Chuck's Tackle & Shot (-2143.3, -5533.0)
        id = "key_lento_east",
        gang = "ballas",
        defenders = 3,
        parts = {
            { x = -2140.0, y = -5525.0, z = 5.9, rot_z = -12.0, sx = 150.0, sy = 72.0, sz = 60.0 },
            { x = -2095.0, y = -5470.0, z = 5.9, rot_z = -12.0, sx = 70.0,  sy = 80.0, sz = 60.0 },
        },
    },
    {
        -- Bent coastal strip along Key Lento Waterfront (-2275.6, -5709.0)
        id = "key_lento_south",
        gang = "vagos",
        defenders = 3,
        parts = {
            { x = -2265.0, y = -5705.0, z = 4.3, rot_z = 25.0,  sx = 180.0, sy = 65.0, sz = 60.0 },
            { x = -2195.0, y = -5750.0, z = 4.3, rot_z = -20.0, sx = 90.0,  sy = 55.0, sz = 60.0 },
        },
    },
} :: { TerritoryZone }

return Zones
