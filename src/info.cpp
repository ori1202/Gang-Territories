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
    return dominant(z) == g_cfg.playerGang;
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

int zoneDensity(const Zone& z) {
    return gt::density(strengthOf(z, dominant(z)));
}

int zonesHeld(const std::string& gang) {
    auto it = g_zoneCounts.find(gang);
    return it == g_zoneCounts.end() ? 0 : it->second;
}

int clampByte(int n) { return std::max(0, std::min(STRENGTH_MAX, n)); }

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
}

std::string gangLabel(const std::string& id) {
    auto it = g_gangs.find(id);
    return it == g_gangs.end() ? id : it->second.name;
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

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Give a zone bike only to a street gang that has unlocked it. 2027-01-01.
bool zoneWantsBike(const std::string& owner) {
    if (zoneBikeCount() <= 0) return false;
    auto gang = g_gangs.find(owner);
    if (gang == g_gangs.end()) return true;
    return gt::gangUsesBike(gang->second.kind);
}
// LLM PROMPT [end]

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Spend respect on stash supplies only while the current tier stays. 2027-01-01.
int stashRespectCost() {
    int tier = respectTier();
    float floor = 0.f;
    if (tier >= 4) floor = 80.f;
    else if (tier >= 3) floor = 60.f;
    else if (tier >= 2) floor = 40.f;
    else if (tier >= 1) floor = 20.f;
    else return 0;
    if (g_respect < 25.f || g_respect - 5.f < floor) return 0;
    return 5;
}
// LLM PROMPT [end]

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Give each gang a stable member name and street weapon mix. 2027-01-01.
std::string memberLabel(const std::string& gangId, uint64_t key) {
    static const std::map<std::string, std::vector<const char*>> names = {
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Give each gang a larger stable name pool. 2027-01-01.
        {"SAN4SAN", {"Big Dog", "Mario", "Jake", "Luis", "Nico", "Rosa", "Tito", "Mina", "Dez", "Kali", "Omar", "Lupe", "Vince", "Sasha", "Rio", "Nell"}},
        {"PTT", {"Lil Tone", "Dre", "Kiki", "Bo", "Nia", "Reese", "June", "Peso", "Trey", "Mika", "Dash", "Lani", "Kobe", "Zee", "Remy", "Ivy"}},
        {"FINAL_CHAPTER", {"Crow", "Pike", "Bess", "Rook", "Holt", "Wren", "Mace", "Della", "Ash", "Boone", "Sable", "Dirk", "Lark", "Hale", "Vesper", "Quinn"}},
        {"MARABUNTA", {"Chino", "Lalo", "Yesi", "Omar", "Paco", "Luz", "Beto", "Nena", "Memo", "Cuca", "Tavo", "Lila", "Rafi", "Nilo", "Pili", "Cheo"}},
        {"KOLT", {"Grant", "Elle", "Voss", "Quinn", "Shaw", "Blair", "Kent", "Noa", "Reed", "Wynn", "Cole", "Sloane", "Hart", "Lane", "Brooks", "Eden"}},
        {"GUARDIA", {"Sal", "Rina", "Enzo", "Gia", "Vito", "Lina", "Marco", "Pia", "Nico", "Rosa", "Aldo", "Cara", "Luca", "Tina", "Dino", "Vera"}},
        {"POLILLA", {"Moth", "Seda", "Cruz", "Ala", "Noche", "Fina", "Rio", "Sol", "Luz", "Vela", "Dusk", "Mar", "Cielo", "Bruma", "Ocaso", "Luna"}},
        {"KINGFISHERS", {"Heron", "Gull", "Skua", "Tern", "Reed", "Kite", "Willet", "Sora", "Finch", "Plover", "Egret", "Linnet", "Martin", "Osprey", "Pipit", "Teal"}},
        {"BALKAN", {"Dardan", "Burim", "Arben", "Leka", "Drita", "Besar", "Teuta", "Ilir", "Agron", "Blerim", "Flaka", "Gent", "Lindita", "Valon", "Zana", "Ardian"}},
        // LLM PROMPT [end]
    };
    auto gang = g_gangs.find(gangId);
    std::string tag = gang == g_gangs.end() || gang->second.tag.empty() ? gangId : gang->second.tag;
    auto pool = names.find(gangId);
    const char* name = "Member";
    if (pool != names.end() && !pool->second.empty())
        name = pool->second[size_t(key % pool->second.size())];
    return std::string(name) + " [" + tag + "]";
}

uint32_t streetWeapon(const std::string& gangId, int index) {
    auto gang = g_gangs.find(gangId);
    if (gang != g_gangs.end() && !gang->second.weapons.empty() && index % 2 == 0)
        return gang->second.weapons[size_t(index / 2) % gang->second.weapons.size()];
    return respectWeapon(index);
}
// LLM PROMPT [end]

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
