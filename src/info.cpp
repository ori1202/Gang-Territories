#include "common.hpp"

#include <algorithm>
#include <cmath>

int strengthOf(const Zone& z, const std::string& gang) {
    auto it = z.strength.find(gang);
    return it == z.strength.end() ? 0 : it->second;
}

int strengthSum(const Zone& z) {
    int sum = 0;
    for (const auto& [id, value] : z.strength) sum += value;
    return sum;
}

int playerStrength(const Zone& z) { return strengthOf(z, g_cfg.playerGang); }

int enemyStrength(const Zone& z) { return strengthSum(z) - playerStrength(z); }

bool playerControls(const Zone& z) {
    int mine = playerStrength(z);
    return mine != 0 && mine >= enemyStrength(z);
}

std::string dominant(const Zone& z) {
    std::string best;
    int top = 0, ties = 0;
    for (const auto& [id, value] : z.strength) {
        if (value > top) {
            best = id;
            top = value;
            ties = 1;
        } else if (value == top && value > 0) {
            ++ties;
        }
    }
    return ties == 1 ? best : "";
}

std::string leadingGang(const Zone& z) {
    std::string best;
    int top = 0;
    for (const auto& [id, value] : z.strength) {
        if (value > top) {
            best = id;
            top = value;
        }
    }
    return best;
}

std::string strongestRival(const Zone& z) {
    std::string best;
    int top = 0;
    for (const auto& [id, value] : z.strength) {
        if (id == g_cfg.playerGang || value <= top) continue;
        best = id;
        top = value;
    }
    return best;
}

int zonesHeld(const std::string& gang) {
    auto it = g_zoneCounts.find(gang);
    return it == g_zoneCounts.end() ? 0 : it->second;
}

int clampByte(int n) { return std::max(0, std::min(STRENGTH_MAX, n)); }

int playerGain(Zone& z, float removeMult) {
    int enemyLeft = 0;
    int gained = 0;
    for (auto& [id, value] : z.strength) {
        if (id == g_cfg.playerGang) continue;
        int old = value;
        int kept = int(std::floor((1.f - removeMult) * old));
        if (kept < g_bal.strengthSnap) kept = 0;
        value = kept;
        gained += old - kept;
        enemyLeft += kept;
    }
    z.strength[g_cfg.playerGang] = clampByte(playerStrength(z) + gained);
    return enemyLeft;
}

void enemyGain(Zone& z, const std::string& gang, int amount) {
    if (gang.empty() || !g_gangs.count(gang) || strengthSum(z) == 0) return;
    z.strength[gang] = clampByte(strengthOf(z, gang) + amount);
}

void defendSuccess(Zone& z) {
    int mine = playerStrength(z);
    if (mine < g_bal.playerCap) z.strength[g_cfg.playerGang] = std::min(g_bal.playerCap, mine + g_bal.defendSuccess);
}

void recompute() {
    g_zoneCounts.clear();
    int owned = 0;
    for (const Zone& z : g_zones) {
        std::string owner = dominant(z);
        if (owner.empty()) continue;
        ++g_zoneCounts[owner];
        ++owned;
    }
    int mine = zonesHeld(g_cfg.playerGang);
    g_territoryPct = owned ? float(mine) / float(owned) : 0;
    g_difficulty = g_territoryPct;
}

std::string gangLabel(const std::string& id) {
    auto it = g_gangs.find(id);
    return it == g_gangs.end() ? id : it->second.name;
}

uint32_t weaponHash(const std::string& name) {
    if (name == "BAT") return 0x29E48687;
    if (name == "PISTOL_38") return 0xA0F6D6A7;
    if (name == "PISTOL") return 0x63701876;
    if (name == "SHOTGUN") return 0xF6A49C8C;
    if (name == "SMG") return 0x9B877501;
    if (name == "SMG_HEAVY") return 0x42A2194A;
    if (name == "RIFLE") return 0x298D4E30;
    return 0;
}

uint32_t waveWeapon(int ferocity, int index) {
    static const uint32_t table[6][3] = {
        {0x29E48687, 0xA0F6D6A7, 0},
        {0xA0F6D6A7, 0x63701876, 0},
        {0x63701876, 0x9B877501, 0},
        {0x9B877501, 0x42A2194A, 0},
        {0x9B877501, 0x42A2194A, 0x298D4E30},
        {0x9B877501, 0x42A2194A, 0x298D4E30},
    };
    ferocity = std::max(0, std::min(5, ferocity));
    int n = table[ferocity][2] ? 3 : 2;
    return table[ferocity][index % n];
}

uint32_t defendWeapon(int index) {
    static const uint32_t guns[] = {0x63701876, 0x9B877501, 0xF6A49C8C, 0x42A2194A};
    return guns[index % 4];
}

int respectTier() {
    if (g_respect >= 80.f) return 4;
    if (g_respect >= 60.f) return 3;
    if (g_respect >= 40.f) return 2;
    if (g_respect >= 20.f) return 1;
    return 0;
}

int zoneCarCount() {
    return 1 + respectTier();
}

int zoneBikeCount() {
    return g_respect >= 20.f ? 1 : 0;
}

uint32_t respectWeapon(int index) {
    static const uint32_t guns[][2] = {
        {0xA0F6D6A7, 0x63701876},
        {0x63701876, 0xF6A49C8C},
        {0xF6A49C8C, 0x9B877501},
        {0x9B877501, 0x42A2194A},
        {0x42A2194A, 0x298D4E30},
    };
    int tier = respectTier();
    return guns[tier][index % 2];
}
