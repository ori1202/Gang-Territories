// Gang Territories: San Andreas style strength, wars, and Key Lento polygons.
// ViceHook ASI. Data: GangTerritories/gang_territories.json beside this plugin.

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "main.h"
#include "natives.h"
#include "json.hpp"
#include "vise/game_ui.hpp"

namespace {

constexpr uint32_t PLAYER_GROUP = 0x6F0783F5;
constexpr int REL_LIKE = 1;
constexpr int REL_HATE = 5;
constexpr int COMBAT_FLAGS = 0;
constexpr int COMBAT_THREAT = 16;
constexpr int STRENGTH_MAX = 255;
constexpr int GANG_AREA_MIN = 21;
constexpr float PROVOKE_START = 2.1f;
constexpr float PROVOKE_DECAY_MS = 2000.f;
constexpr float WAVE_GAP_MS = 10000.f;
constexpr float LEAVE_WARN_MS = 10000.f;
constexpr float LEAVE_FAIL_MS = 30000.f;
constexpr float LEAVE_PAD = 50.f;
constexpr float WAVE_NEAR = 45.f;
constexpr int WAVE_IGNORE = 1;
constexpr float DEFEND_ARRIVE = 70.f;
constexpr int GROVE_CAP = 55;
constexpr int ENEMY_ATTACK_MIN = 20;
constexpr int GROVE_NEIGHBOR_MIN = 16;
constexpr int RESPECT_WIN = 45;
constexpr int RESPECT_LOSE_DEFENSE = 30;
constexpr int STRENGTH_SNAP = 4;
constexpr int DEFEND_GAIN = 30;
constexpr int DEFEND_SUCCESS = 10;

enum class Offense { None, Pre1, Wave1, Pre2, Wave2, Pre3, Wave3 };
enum class Defense { None, Notified, Fighting };

struct Part {
    float x, y, z, rot, sx, sy, sz;
};

struct Gang {
    std::string id, name;
    uint32_t group = 0;
    int color[3] = {255, 255, 255};
    std::vector<uint64_t> models;
    uint64_t fallback = 0;
    std::vector<uint32_t> weapons;
};

struct Zone {
    std::string id, infoId, name;
    bool warEligible = true;
    int defenders = 3;
    int strength[3] = {0, 0, 0};  // BALLAS, GROVE, VAGOS
    std::vector<Part> parts;
    int volume = 0;
    int blip = 0;
    int badge = 0;
    bool active = false;
    bool pulse = false;
    bool spawned = false;
    std::string shown;
    std::vector<Ped> peds;
};

struct Config {
    bool gangsActive = true;
    std::string playerGang = "GROVE";
    float zoneCheck = 0.5f;
    float spawnRange = 220.f;
    float despawnRange = 280.f;
    float neighborDist = 80.f;
    float attackMinMs = 648000.f;
    float attackMaxMs = 1620000.f;
    float incomeEvery = 60.f;
    int incomeBase = 50;
    std::vector<std::pair<float, float>> spawnOffsets;
};

FILE* g_log = nullptr;
std::wstring g_dir;
std::mt19937 g_rng{std::random_device{}()};
Config g_cfg;
std::map<std::string, Gang> g_gangs;
std::vector<Zone> g_zones;
std::vector<int> g_volumes;
std::vector<Ped> g_wave;
std::vector<Ped> g_recruits;
std::map<uint64_t, bool> g_counted;
std::map<uint64_t, std::string> g_hurt;

Offense g_offense = Offense::None;
Defense g_defense = Defense::None;
int g_fight = -1;
std::string g_attacker;
float g_provocation = 0;
int g_ferocity = 0;
float g_difficulty = 0;
float g_waveWait = 0;
float g_leaveMs = 0;
bool g_leaveWarned = false;
float g_nextAttackMs = 0;
float g_fightTimerMs = 0;
float g_respect = 0;
int g_cash = 0;
float g_territoryPct = 0;
int g_groveZones = 0, g_ballasZones = 0, g_vagosZones = 0;
float g_incomeAccum = 0;
float g_saveAccum = 0;
float g_checkAccum = 0;
bool g_dirty = false;
bool g_ready = false;
int g_savedWanted = -1;
bool g_combatLogged = false;

uint64_t nowMs() { return GetTickCount64(); }

void logf(const char* fmt, ...) {
    char line[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    if (!g_log) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_log, "%02d:%02d:%02d.%03d %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, line);
    fflush(g_log);
}

uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
        h += uint8_t(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

uint64_t rotl64(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
uint64_t fmix64(uint64_t k) {
    k ^= k >> 33;
    k *= 0xFF51AFD7ED558CCDull;
    k ^= k >> 33;
    k *= 0xC4CEB9FE1A85EC53ull;
    return k ^ (k >> 33);
}

uint64_t modelKey(const std::string& name) {
    std::string s = name;
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
    const uint8_t* d = reinterpret_cast<const uint8_t*>(s.data());
    const size_t len = s.size();
    const uint64_t c1 = 0x87C37B91114253D5ull, c2 = 0x4CF5AD432745937Full;
    uint64_t h1 = 0, h2 = 0;
    const size_t blocks = len / 16;
    for (size_t i = 0; i < blocks; ++i) {
        uint64_t k1, k2;
        memcpy(&k1, d + i * 16, 8);
        memcpy(&k2, d + i * 16 + 8, 8);
        k1 *= c1, k1 = rotl64(k1, 31), k1 *= c2, h1 ^= k1;
        h1 = rotl64(h1, 27), h1 += h2, h1 = h1 * 5 + 0x52DCE729;
        k2 *= c2, k2 = rotl64(k2, 33), k2 *= c1, h2 ^= k2;
        h2 = rotl64(h2, 31), h2 += h1, h2 = h2 * 5 + 0x38495AB5;
    }
    const uint8_t* tail = d + blocks * 16;
    uint64_t k1 = 0, k2 = 0;
    const size_t rest = len & 15;
    for (size_t i = rest; i > 8; --i) k2 ^= uint64_t(tail[i - 1]) << ((i - 9) * 8);
    if (rest > 8) k2 *= c2, k2 = rotl64(k2, 33), k2 *= c1, h2 ^= k2;
    for (size_t i = std::min(rest, size_t(8)); i > 0; --i) k1 ^= uint64_t(tail[i - 1]) << ((i - 1) * 8);
    if (rest > 0) k1 *= c1, k1 = rotl64(k1, 31), k1 *= c2, h1 ^= k1;
    h1 ^= len, h2 ^= len;
    h1 += h2, h2 += h1;
    h1 = fmix64(h1), h2 = fmix64(h2);
    h1 += h2;
    return h1;
}

int gangIndex(const std::string& id) {
    if (id == "BALLAS") return 0;
    if (id == "GROVE") return 1;
    if (id == "VAGOS") return 2;
    return -1;
}

const char* gangName(int i) {
    static const char* names[] = {"BALLAS", "GROVE", "VAGOS"};
    return (i >= 0 && i < 3) ? names[i] : "NONE";
}

int strengthOf(const Zone& z, const char* gang) {
    int i = gangIndex(gang);
    return i < 0 ? 0 : z.strength[i];
}

int strengthSum(const Zone& z) { return z.strength[0] + z.strength[1] + z.strength[2]; }
int enemyStrength(const Zone& z) { return z.strength[0] + z.strength[2]; }

bool playerControls(const Zone& z) {
    return z.strength[1] != 0 && z.strength[1] >= enemyStrength(z);
}

std::string dominant(const Zone& z) {
    if (z.strength[1] > z.strength[0] + z.strength[2]) return "GROVE";
    if (z.strength[0] > z.strength[2]) return "BALLAS";
    if (z.strength[2] > z.strength[0]) return "VAGOS";
    return "";
}

int clampByte(int n) { return std::max(0, std::min(STRENGTH_MAX, n)); }

int playerGain(Zone& z, float removeMult) {
    int enemyLeft = 0;
    for (int i : {0, 2}) {
        int old = z.strength[i];
        int kept = int(std::floor((1.f - removeMult) * old));
        if (kept < STRENGTH_SNAP) kept = 0;
        z.strength[i] = kept;
        z.strength[1] = clampByte(z.strength[1] + (old - kept));
        enemyLeft += kept;
    }
    return enemyLeft;
}

void enemyGain(Zone& z, const std::string& gang, int amount) {
    int i = gangIndex(gang);
    if (i < 0 || strengthSum(z) == 0) return;
    z.strength[i] = clampByte(z.strength[i] + amount);
}

void defendSuccess(Zone& z) {
    if (z.strength[1] < GROVE_CAP) z.strength[1] = std::min(GROVE_CAP, z.strength[1] + DEFEND_SUCCESS);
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

std::string readFile(const std::wstring& path) {
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in) return {};
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool writeFile(const std::wstring& path, const std::string& text) {
    std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << text;
    return true;
}

Ped me() { return PLAYER::PLAYER_PED_ID(); }
bool exists(const Ped& p) { return p.valid() && ENTITY::DOES_ENTITY_EXIST(p); }
bool killed(const Ped& p) {
    if (!exists(p) || ENTITY::IS_ENTITY_DEAD(p)) return true;
    return ENTITY::GET_ENTITY_HEALTH(p) <= 20 && ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE) > 60;
}
Vector3 coords(const Ped& p) { return ENTITY::GET_ENTITY_COORDS(p, FALSE); }
Vector3 vec(float x, float y, float z) {
    Vector3 v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}
float dist2(float ax, float ay, float bx, float by) {
    float dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}

void removeBlip(int& blip) {
    if (!blip) return;
    alignas(16) uint64_t cell[2] = {uint64_t(uint32_t(blip)), 0};
    HUD::REMOVE_BLIP(reinterpret_cast<uint64_t>(cell));
    blip = 0;
}

void deletePed(Ped p) {
    if (!exists(p) || p == me()) return;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    alignas(16) Ped ref = p;
    PED::DELETE_PED(reinterpret_cast<uint64_t>(&ref));
    if (exists(p)) {
        ref = p;
        ENTITY::DELETE_ENTITY(reinterpret_cast<uint64_t>(&ref));
    }
}

void setRel(uint32_t group, int rel) {
    PED::SET_RELATIONSHIP_BETWEEN_GROUPS(rel, group, PLAYER_GROUP);
    PED::SET_RELATIONSHIP_BETWEEN_GROUPS(rel, PLAYER_GROUP, group);
}

void enroll(Ped p, uint32_t group, bool friendly) {
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    alignas(16) uint64_t out[2] = {};
    PED::ADD_RELATIONSHIP_GROUP(int(group), reinterpret_cast<uint64_t>(out));
    setRel(group, friendly ? REL_LIKE : REL_HATE);
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, group);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
}

void arm(Ped p, uint32_t weapon, int accuracy) {
    if (weapon) giveWeapon(p, weapon);
    if (accuracy > 0) PED::SET_PED_ACCURACY(p, accuracy);
}

void attack(Ped p, Ped player, uint32_t group) {
    enroll(p, group, false);
    TASK::TASK_COMBAT_PED(p, player, COMBAT_FLAGS, COMBAT_THREAT, 0, 0);
    PED::SET_PED_KEEP_TASK(p, TRUE);
}

void holdPolice(bool on) {
    if (on) {
        if (g_savedWanted < 0) g_savedWanted = PLAYER::GET_MAX_WANTED_LEVEL();
        PLAYER::SET_MAX_WANTED_LEVEL(0);
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me());
    } else if (g_savedWanted >= 0) {
        PLAYER::SET_MAX_WANTED_LEVEL(g_savedWanted);
        g_savedWanted = -1;
    }
}

bool pointInParts(const Zone& z, float px, float py) {
    for (const Part& part : z.parts) {
        float dx = px - part.x, dy = py - part.y;
        float rad = -part.rot * 3.14159265f / 180.f;
        float lx = dx * std::cos(rad) - dy * std::sin(rad);
        float ly = dx * std::sin(rad) + dy * std::cos(rad);
        if (std::fabs(lx) <= part.sx * 0.5f && std::fabs(ly) <= part.sy * 0.5f) return true;
    }
    return false;
}

bool contains(const Zone& z, const Vector3& p) {
    if (z.volume) return VOLUME::IS_POINT_IN_VOLUME(z.volume, p);
    return pointInParts(z, p.x, p.y);
}

bool inFight(const Zone& z, const Vector3& p) {
    if (contains(z, p)) return true;
    for (const Part& part : z.parts) {
        float reach = std::max(part.sx, part.sy) * 0.5f + LEAVE_PAD;
        if (dist2(p.x, p.y, part.x, part.y) <= reach * reach) return true;
    }
    return false;
}

float zoneArea(const Zone& z) {
    float total = 0;
    for (const Part& part : z.parts) total += part.sx * part.sy;
    return total;
}

void zoneAabb(const Zone& z, float& x1, float& y1, float& x2, float& y2) {
    x1 = y1 = 1e9f;
    x2 = y2 = -1e9f;
    for (const Part& part : z.parts) {
        float h = std::max(part.sx, part.sy) * 0.5f;
        x1 = std::min(x1, part.x - h);
        y1 = std::min(y1, part.y - h);
        x2 = std::max(x2, part.x + h);
        y2 = std::max(y2, part.y + h);
    }
}

float zoneGap(const Zone& a, const Zone& b) {
    float ax1, ay1, ax2, ay2, bx1, by1, bx2, by2;
    zoneAabb(a, ax1, ay1, ax2, ay2);
    zoneAabb(b, bx1, by1, bx2, by2);
    float dx = 0, dy = 0;
    if (ax2 < bx1) dx = bx1 - ax2;
    else if (bx2 < ax1) dx = ax1 - bx2;
    if (ay2 < by1) dy = by1 - ay2;
    else if (by2 < ay1) dy = ay1 - by2;
    if (dx == 0 && dy == 0) return 0;
    return std::sqrt(dx * dx + dy * dy);
}

int smallestZone(const Vector3& p) {
    int best = -1;
    float bestArea = 1e12f;
    for (int i = 0; i < int(g_zones.size()); ++i) {
        if (!contains(g_zones[i], p)) continue;
        float area = zoneArea(g_zones[i]);
        if (area < bestArea) {
            best = i;
            bestArea = area;
        }
    }
    return best;
}

void logColor(const Zone& z) {
    int ballas = z.strength[0], grove = z.strength[1], vagos = z.strength[2];
    int sum = ballas + grove + vagos;
    int r = 255, g = 0, b = 0, a = 160, mode = 2;
    if (!z.pulse) {
        auto ch = [&](int i) {
            int bc = g_gangs["BALLAS"].color[i], gc = g_gangs["GROVE"].color[i], vc = g_gangs["VAGOS"].color[i];
            return (bc * ballas + gc * grove + vc * vagos) / std::max(1, sum);
        };
        r = ch(0);
        g = ch(1);
        b = ch(2);
        a = std::max(55, std::min(120, sum * 3));
        mode = (sum > 0 && g_cfg.gangsActive && z.warEligible) ? 1 : 0;
    }
    std::string owner = dominant(z);
    logf("%s owner=%s rgba=%d,%d,%d,%d mode=%d", z.id.c_str(), owner.empty() ? "NONE" : owner.c_str(), r, g, b, a, mode);
}

void clearZonePeds(Zone& z) {
    for (Ped p : z.peds) deletePed(p);
    z.peds.clear();
    z.spawned = false;
}

Vector3 zoneCenter(const Zone& z) {
    float x = 0, y = 0, zz = 0;
    for (const Part& part : z.parts) {
        x += part.x;
        y += part.y;
        zz += part.z;
    }
    float n = float(std::max<size_t>(1, z.parts.size()));
    return vec(x / n, y / n, zz / n);
}

float zoneRadius(const Zone& z) {
    Vector3 c = zoneCenter(z);
    float radius = 35.f;
    for (const Part& part : z.parts) {
        float reach = std::sqrt(dist2(part.x, part.y, c.x, c.y)) + 0.5f * std::sqrt(part.sx * part.sx + part.sy * part.sy);
        radius = std::max(radius, reach);
    }
    return radius;
}

const char* ownerCircle(const std::string& owner, bool pulse) {
    if (pulse) return "blip_style_objective";
    if (owner == "GROVE") return "blip_style_companion";
    if (owner == "BALLAS") return "blip_style_activity";
    if (owner == "VAGOS") return "blip_style_friendly";
    return "blip_style_store";
}

uint32_t ownerBadgeColour(const std::string& owner, bool pulse) {
    if (pulse) return 0xFF2E3A;
    if (owner == "GROVE") return 0x22E5D4;
    if (owner == "BALLAS") return 0x6F86FF;
    if (owner == "VAGOS") return 0x6EC6FF;
    return 0xA9B0BA;
}

const char* ownerTag(const std::string& owner) {
    if (owner == "GROVE") return "GR";
    if (owner == "BALLAS") return "BA";
    if (owner == "VAGOS") return "VA";
    return "?";
}

vise_gameui_api_v1 g_ui{};
bool g_uiReady = false;
std::map<std::string, uint32_t> g_badgeStyle;

std::vector<uint8_t> makeBadge(uint32_t rgb, const char* text) {
    constexpr int side = 128;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = side;
    bi.bmiHeader.biHeight = -side;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    HDC dc = CreateCompatibleDC(nullptr);
    void* bits = nullptr;
    HBITMAP bmp = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    if (!bmp || !bits) {
        if (dc) DeleteDC(dc);
        return {};
    }
    HGDIOBJ was = SelectObject(dc, bmp);
    int r = int(rgb >> 16 & 0xFF), g = int(rgb >> 8 & 0xFF), b = int(rgb & 0xFF);
    HBRUSH brush = CreateSolidBrush(RGB(r, g, b));
    RECT all{0, 0, side, side};
    FillRect(dc, &all, brush);
    DeleteObject(brush);
    HFONT font = CreateFontW(-64, 0, 0, 0, FW_HEAVY, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Arial Black");
    SelectObject(dc, font);
    std::wstring wide(text, text + std::strlen(text));
    SIZE size{};
    GetTextExtentPoint32W(dc, wide.c_str(), int(wide.size()), &size);
    SetBkMode(dc, TRANSPARENT);
    int x = (side - size.cx) / 2, y = (side - size.cy) / 2;
    SetTextColor(dc, RGB(10, 10, 14));
    for (int dx = -2; dx <= 2; dx += 2)
        for (int dy = -2; dy <= 2; dy += 2)
            if (dx || dy) TextOutW(dc, x + dx, y + dy, wide.c_str(), int(wide.size()));
    SetTextColor(dc, RGB(255, 255, 255));
    TextOutW(dc, x, y, wide.c_str(), int(wide.size()));
    GdiFlush();
    std::vector<uint8_t> out(size_t(side) * side * 4);
    const uint8_t* p = static_cast<const uint8_t*>(bits);
    for (size_t i = 0; i < size_t(side) * side; ++i) {
        out[i * 4] = p[i * 4 + 2];
        out[i * 4 + 1] = p[i * 4 + 1];
        out[i * 4 + 2] = p[i * 4];
        out[i * 4 + 3] = 255;
    }
    SelectObject(dc, was);
    DeleteObject(font);
    DeleteObject(bmp);
    DeleteDC(dc);
    return out;
}

uint32_t addBadgeStyle(const char* name, uint32_t colour, const char* tag) {
    if (!g_uiReady || !g_ui.map_sprite_add || !g_ui.map_style_add) return 0;
    std::vector<uint8_t> px = makeBadge(colour, tag);
    if (px.empty()) return 0;
    vise_gameui_map_sprite_v1 sprite{};
    sprite.size = sizeof(sprite);
    sprite.flags = VISE_GAMEUI_MAP_SPRITE_RIM | VISE_GAMEUI_MAP_SPRITE_RIM_COLOR;
    sprite.name = name;
    sprite.rgba = px.data();
    sprite.width = sprite.height = 128;
    sprite.shape = VISE_GAMEUI_MAP_SPRITE_SHAPE_CIRCLE;
    sprite.fit = VISE_GAMEUI_MAP_SPRITE_FIT_COVER;
    sprite.rim_width = 8;
    sprite.rim_color = 0xFFFFFF;
    uint32_t spriteHash = 0;
    if (g_ui.map_sprite_add(g_ui.ctx, &sprite, &spriteHash) != VISE_OK || !spriteHash) return 0;
    vise_gameui_map_style_v1 style{};
    style.size = sizeof(style);
    style.name = name;
    style.parent_style = 0xFA79D23F;
    style.sprite = spriteHash;
    style.flags = VISE_GAMEUI_MAP_STYLE_SCALE;
    style.scale = 1.5f;
    uint32_t out = 0;
    if (g_ui.map_style_add(g_ui.ctx, &style, &out) != VISE_OK) {
        style.flags = 0;
        style.scale = 0;
        if (g_ui.map_style_add(g_ui.ctx, &style, &out) != VISE_OK) return 0;
    }
    return out;
}

void showZone(Zone& z);

void setupMapLooks() {
    if (g_uiReady) return;
    static uint64_t next = 0;
    static int tries = 0;
    if (nowMs() < next) return;
    next = nowMs() + 2000;
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    if (!core) {
        if (++tries >= 30) logf("map badges off: VISE is not running");
        return;
    }
    auto getApi = reinterpret_cast<int (*)(void*, uint32_t)>(GetProcAddress(core, "vise_core_get_gameui_api"));
    vise_gameui_api_v1 ui{};
    if (!getApi || !getApi(&ui, sizeof(ui)) || !ui.available || !ui.map_style_add || !ui.map_sprite_add) {
        if (++tries >= 30) logf("map badges off: VISE game UI is not ready");
        return;
    }
    g_ui = ui;
    g_uiReady = true;
    g_badgeStyle["GROVE"] = addBadgeStyle("gt_grove", ownerBadgeColour("GROVE", false), "GR");
    g_badgeStyle["BALLAS"] = addBadgeStyle("gt_ballas", ownerBadgeColour("BALLAS", false), "BA");
    g_badgeStyle["VAGOS"] = addBadgeStyle("gt_vagos", ownerBadgeColour("VAGOS", false), "VA");
    g_badgeStyle["WAR"] = addBadgeStyle("gt_war", ownerBadgeColour("", true), "!");
    logf("map badges ready");
    for (Zone& z : g_zones) {
        z.shown.clear();
        showZone(z);
    }
}

void showZone(Zone& z) {
    std::string owner = dominant(z);
    std::string key = owner + (z.pulse ? ":war" : ":hold");
    if (z.shown == key && z.blip) return;
    removeBlip(z.blip);
    removeBlip(z.badge);
    Vector3 center = zoneCenter(z);
    float radius = zoneRadius(z);
    z.blip = MAP::BLIP_ADD_FOR_RADIUS(joaat(ownerCircle(owner, z.pulse)), center, radius, FALSE);
    uint32_t badge = 0;
    if (z.pulse) badge = g_badgeStyle["WAR"];
    else if (g_badgeStyle.count(owner)) badge = g_badgeStyle[owner];
    if (badge) z.badge = MAP::BLIP_ADD_FOR_COORDS(badge, center);
    z.shown = key;
    logf("map %s owner=%s circle=%s radius=%.0f blip=%d badge=%d", z.id.c_str(),
         owner.empty() ? "NONE" : owner.c_str(), ownerCircle(owner, z.pulse), radius, z.blip, z.badge);
}

void refreshMaps() {
    for (Zone& z : g_zones) showZone(z);
}

float textWidth(const std::string& s, float size) { return float(s.size()) * size * 0.28f * (16.f / 9.f) / 1.777f; }

void drawPanel(const char* title, const std::string& l1, const std::string& l2, uint32_t accent) {
    const float x = 0.015f, y = 0.60f;
    const float w = std::max({0.28f, textWidth(l1, 0.021f) + 0.024f, textWidth(l2, 0.018f) + 0.024f});
    drawRect(x, y, w, 0.085f, 0x0D0A1AC8);
    drawRect(x, y, 0.004f, 0.085f, accent);
    drawText(title, x + 0.011f, y + 0.004f, 0.019f, 0x9B8DB8FF, 0);
    drawText(l1.c_str(), x + 0.011f, y + 0.029f, 0.021f, 0xF5EFFFFF, 0);
    drawText(l2.c_str(), x + 0.011f, y + 0.055f, 0.018f, 0xF5EFFFC0, 0);
}

std::string gangLabel(const std::string& id) {
    auto it = g_gangs.find(id);
    return it == g_gangs.end() ? id : it->second.name;
}

void drawHud(int here) {
    char a[160], b[192];
    if (g_offense != Offense::None && g_fight >= 0) {
        const Zone& z = g_zones[g_fight];
        int wave = g_offense == Offense::Wave1 || g_offense == Offense::Pre1 ? 1
                 : g_offense == Offense::Wave2 || g_offense == Offense::Pre2 ? 2 : 3;
        snprintf(a, sizeof(a), "%s vs %s", z.name.c_str(), gangLabel(g_attacker).c_str());
        if (g_leaveMs > 0) snprintf(b, sizeof(b), "Back into the turf! %.0f s", std::max(0.f, (LEAVE_FAIL_MS - g_leaveMs) / 1000.f));
        else snprintf(b, sizeof(b), "Wave %d/3  |  %d left  |  Grove %d  enemy %d", wave, int(g_wave.size()), z.strength[1], enemyStrength(z));
        drawPanel("GANG WAR", a, b, 0xFF4747FF);
        return;
    }
    if (g_defense != Defense::None && g_fight >= 0) {
        const Zone& z = g_zones[g_fight];
        snprintf(a, sizeof(a), "%s is attacking %s", gangLabel(g_attacker).c_str(), z.name.c_str());
        if (g_defense == Defense::Notified) snprintf(b, sizeof(b), "Get there in %.0f s", std::max(0.f, g_fightTimerMs / 1000.f));
        else snprintf(b, sizeof(b), "%d attackers left", int(g_wave.size()));
        drawPanel("UNDER ATTACK", a, b, 0xFF4747FF);
        return;
    }
    if (here < 0) {
        snprintf(a, sizeof(a), "Grove %d   Ballas %d   Vagos %d", g_groveZones, g_ballasZones, g_vagosZones);
        snprintf(b, sizeof(b), "%.0f%% held  |  cash %d  |  respect %.0f", g_territoryPct * 100.f, g_cash, g_respect);
        drawPanel("TERRITORY", a, b, 0x22E5D4FF);
        return;
    }
    const Zone& z = g_zones[here];
    std::string owner = dominant(z);
    bool ours = playerControls(z);
    snprintf(a, sizeof(a), "%s: %s", z.name.c_str(), owner.empty() ? "Contested" : gangLabel(owner).c_str());
    if (ours) {
        snprintf(b, sizeof(b), "Yours  |  Grove %d  Ballas %d  Vagos %d", z.strength[1], z.strength[0], z.strength[2]);
    } else if (g_provocation > 0.f) {
        snprintf(b, sizeof(b), "Rival  |  B %d  G %d  V %d  |  war heat %.1f / 3", z.strength[0], z.strength[1], z.strength[2], g_provocation);
    } else {
        snprintf(b, sizeof(b), "Rival turf  |  Ballas %d  Grove %d  Vagos %d", z.strength[0], z.strength[1], z.strength[2]);
    }
    drawPanel("TURF", a, b, ours ? 0x22E5D4FF : 0xFF8C42FF);
}

void drawZones() {
    for (Zone& z : g_zones) {
        removeBlip(z.blip);
        removeBlip(z.badge);
        z.shown.clear();
        z.volume = 0;
        std::vector<int> boxes;
        for (const Part& part : z.parts) {
            int vol = VOLUME::_CREATE_VOLUME_BY_HASH(
                joaat("volBox"), vec(part.x, part.y, part.z), vec(0, 0, part.rot), vec(part.sx, part.sy, part.sz));
            if (vol && vol != -1) {
                boxes.push_back(vol);
                g_volumes.push_back(vol);
            }
        }
        if (boxes.empty()) {
            logf("failed to create volumes for %s", z.id.c_str());
            continue;
        }
        int drawn = boxes[0];
        if (boxes.size() > 1) {
            int agg = VOLUME::CREATE_VOLUME_AGGREGATE();
            if (agg && agg != -1) {
                g_volumes.push_back(agg);
                for (int vol : boxes) VOLUME::_ADD_BOUNDS_TO_AGGREGATE_VOLUME(agg, vol);
                drawn = agg;
            }
        }
        z.volume = drawn;
        showZone(z);
        logColor(z);
    }
}

void cleanupWorld() {
    for (Ped p : g_wave) deletePed(p);
    g_wave.clear();
    for (Zone& z : g_zones) {
        clearZonePeds(z);
        removeBlip(z.blip);
        removeBlip(z.badge);
    }
    for (int vol : g_volumes) VOLUME::DELETE_VOLUME(vol);
    g_volumes.clear();
    holdPolice(false);
}

bool loadData() {
    std::string text = readFile(g_dir + L"\\GangTerritories\\gang_territories.json");
    Json root;
    if (text.empty() || !jsonParse(text, root) || root.type != Json::OBJ) {
        logf("missing GangTerritories/gang_territories.json");
        return false;
    }
    const Json* cfg = root.get("config");
    const Json* gangs = root.get("gangs");
    const Json* zones = root.get("zones");
    if (!cfg || !gangs || !zones) {
        logf("gang_territories.json is missing config, gangs, or zones");
        return false;
    }
    g_cfg.gangsActive = cfg->flag("gangs_active", true);
    g_cfg.playerGang = cfg->str("player_gang", "GROVE");
    g_cfg.zoneCheck = float(cfg->num("zone_check_interval", 0.5));
    g_cfg.spawnRange = float(cfg->num("spawn_range", 220));
    g_cfg.despawnRange = float(cfg->num("despawn_range", 280));
    g_cfg.neighborDist = float(cfg->num("neighbor_dist", 80));
    g_cfg.attackMinMs = float(cfg->num("attack_min_ms", 648000));
    g_cfg.attackMaxMs = float(cfg->num("attack_max_ms", 1620000));
    g_cfg.incomeEvery = float(cfg->num("income_every_s", 60));
    g_cfg.incomeBase = int(cfg->num("income_base", 50));
    if (const Json* offs = cfg->get("spawn_offsets")) {
        for (const Json& o : offs->a)
            g_cfg.spawnOffsets.push_back({float(o.num("dx")), float(o.num("dy"))});
    }
    if (g_cfg.spawnOffsets.empty()) g_cfg.spawnOffsets.push_back({0, 0});

    for (const auto& [id, node] : gangs->o) {
        Gang g;
        g.id = id;
        g.name = node.str("name", id.c_str());
        g.group = joaat(node.str("group", id.c_str()).c_str());
        if (const Json* color = node.get("color")) {
            for (int i = 0; i < 3 && i < int(color->a.size()); ++i) g.color[i] = int(color->a[i].n);
        }
        if (const Json* models = node.get("models")) {
            for (const Json& m : models->a) g.models.push_back(modelKey(m.s));
        }
        g.fallback = modelKey(node.str("fallback"));
        if (const Json* weapons = node.get("weapons")) {
            for (const Json& w : weapons->a) {
                uint32_t hash = weaponHash(w.s);
                if (!hash) {
                    logf("unknown weapon %s", w.s.c_str());
                    return false;
                }
                g.weapons.push_back(hash);
            }
        }
        if (g.models.empty() || !g.fallback) {
            logf("gang %s has no models", id.c_str());
            return false;
        }
        g_gangs[id] = std::move(g);
    }

    for (const Json& node : zones->a) {
        Zone z;
        z.id = node.str("id");
        z.infoId = node.str("info_id", z.id.c_str());
        z.name = node.str("name", z.id.c_str());
        z.warEligible = node.flag("war_eligible", true);
        z.defenders = std::max(1, int(node.num("defenders", 3)));
        if (const Json* st = node.get("strength")) {
            z.strength[0] = clampByte(int(st->num("BALLAS")));
            z.strength[1] = clampByte(int(st->num("GROVE")));
            z.strength[2] = clampByte(int(st->num("VAGOS")));
        }
        if (const Json* parts = node.get("parts")) {
            for (const Json& p : parts->a) {
                z.parts.push_back({float(p.num("x")), float(p.num("y")), float(p.num("z")), float(p.num("rot_z")),
                                   float(p.num("sx")), float(p.num("sy")), float(p.num("sz"))});
            }
        }
        if (z.id.empty() || z.parts.empty()) {
            logf("zone is missing id or parts");
            return false;
        }
        g_zones.push_back(std::move(z));
    }
    return !g_zones.empty();
}

void loadSave() {
    std::string text = readFile(g_dir + L"\\GangTerritories\\save.json");
    Json save;
    if (text.empty() || !jsonParse(text, save)) return;
    g_respect = float(save.num("respect"));
    g_cash = int(save.num("cash"));
    g_territoryPct = float(save.num("territory_pct"));
    if (save.get("next_attack_ms")) g_nextAttackMs = float(save.num("next_attack_ms"));
    const Json* zones = save.get("zones");
    if (!zones) return;
    for (const Json& row : zones->a) {
        std::string id = row.str("info_id");
        const Json* st = row.get("strength");
        if (!st) continue;
        for (Zone& z : g_zones) {
            if (z.infoId != id) continue;
            z.strength[0] = clampByte(int(st->num("BALLAS")));
            z.strength[1] = clampByte(int(st->num("GROVE")));
            z.strength[2] = clampByte(int(st->num("VAGOS")));
        }
    }
    logf("loaded save cash=%d respect=%.0f", g_cash, g_respect);
}

void saveNow() {
    std::ostringstream ss;
    ss << "{\n  \"respect\": " << g_respect << ",\n  \"cash\": " << g_cash
       << ",\n  \"territory_pct\": " << g_territoryPct << ",\n  \"next_attack_ms\": " << g_nextAttackMs
       << ",\n  \"zones\": [\n";
    for (size_t i = 0; i < g_zones.size(); ++i) {
        const Zone& z = g_zones[i];
        ss << "    {\"info_id\": \"" << z.infoId << "\", \"strength\": {\"BALLAS\": " << z.strength[0]
           << ", \"GROVE\": " << z.strength[1] << ", \"VAGOS\": " << z.strength[2] << "}}";
        ss << (i + 1 < g_zones.size() ? ",\n" : "\n");
    }
    ss << "  ]\n}\n";
    if (!writeFile(g_dir + L"\\GangTerritories\\save.json", ss.str())) logf("could not write save.json");
}

void recompute() {
    g_groveZones = g_ballasZones = g_vagosZones = 0;
    for (const Zone& z : g_zones) {
        if (z.strength[1] > z.strength[0] + z.strength[2]) ++g_groveZones;
        else if (z.strength[0] > z.strength[2]) ++g_ballasZones;
        else if (z.strength[2] > z.strength[0]) ++g_vagosZones;
    }
    int denom = g_groveZones + g_ballasZones + g_vagosZones;
    g_territoryPct = denom ? float(g_groveZones) / float(denom) : 0;
    g_difficulty = g_territoryPct;
}

bool spawnOne(uint64_t model, uint64_t fallback, Vector3 pos, Ped* out) {
    if (spawnPed(model, pos, 0.f, out) && out->valid()) return true;
    if (fallback && fallback != model && spawnPed(fallback, pos, 0.f, out) && out->valid()) return true;
    return false;
}

void spawnAmbient(Zone& z) {
    if (z.spawned || strengthSum(z) < GANG_AREA_MIN) return;
    std::string owner = dominant(z);
    auto it = g_gangs.find(owner);
    if (it == g_gangs.end()) return;
    const Gang& gang = it->second;
    const Part& anchor = z.parts[0];
    bool hostile = owner != g_cfg.playerGang;
    for (int i = 0; i < z.defenders; ++i) {
        auto off = g_cfg.spawnOffsets[i % g_cfg.spawnOffsets.size()];
        Vector3 pos = vec(anchor.x + off.first, anchor.y + off.second, anchor.z);
        Ped ped;
        uint64_t model = gang.models[i % gang.models.size()];
        if (!spawnOne(model, gang.fallback, pos, &ped)) {
            logf("spawn failed for %s", z.id.c_str());
            continue;
        }
        ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
        ENTITY::SET_ENTITY_ALPHA(ped, 255, FALSE);
        ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(ped, FALSE);
        uint32_t gun = gang.weapons.empty() ? 0 : gang.weapons[i % gang.weapons.size()];
        arm(ped, gun, 40);
        enroll(ped, gang.group, !hostile);
        if (!hostile) TASK::TASK_WANDER_IN_AREA(ped, pos, 28.f, 2.f, 4.f, FALSE);
        z.peds.push_back(ped);
        logf("ambient ready in %s", z.id.c_str());
    }
    z.spawned = !z.peds.empty();
    if (z.spawned) logf("%s has %d gang ped(s)", z.id.c_str(), int(z.peds.size()));
}

void spawnWave(bool defend) {
    if (g_fight < 0) return;
    auto it = g_gangs.find(g_attacker);
    if (it == g_gangs.end()) return;
    const Gang& gang = it->second;
    Zone& z = g_zones[g_fight];
    int count = int(std::floor(10.f * (0.4f * g_difficulty + 0.6f) + (defend ? 0.f : 0.5f)));
    count = std::max(1, count);
    int extra = 0;
    if (g_offense == Offense::Wave2) extra = 1;
    if (g_offense == Offense::Wave3) extra = 2;
    const Part& anchor = z.parts[0];
    for (int i = 0; i < count; ++i) {
        float ang = float(i) / float(count) * 6.2831853f;
        Vector3 pos = vec(anchor.x + std::cos(ang) * 18.f, anchor.y + std::sin(ang) * 18.f, anchor.z);
        Ped ped;
        if (!spawnOne(gang.models[i % gang.models.size()], gang.fallback, pos, &ped)) continue;
        ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
        ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(ped, FALSE);
        arm(ped, defend ? defendWeapon(i) : waveWeapon(g_ferocity + extra, i), int(90.f - g_difficulty * 60.f));
        enroll(ped, gang.group, false);
        g_wave.push_back(ped);
    }
    logf("%s wave spawning %d", g_attacker.c_str(), count);
}

void releaseWave() {
    for (Ped p : g_wave) deletePed(p);
    g_wave.clear();
}

void endOffense(bool won) {
    releaseWave();
    holdPolice(false);
    if (g_fight >= 0) {
        g_zones[g_fight].pulse = false;
        logColor(g_zones[g_fight]);
    }
    if (won) {
        g_respect += RESPECT_WIN;
        g_nextAttackMs = std::min(g_nextAttackMs - 240000.f, 30000.f);
        logf("territory is yours");
        showNotification("Territory is yours");
    } else {
        logf("gang war failed");
        showNotification("Gang war failed");
    }
    g_offense = Offense::None;
    g_fight = -1;
    g_attacker.clear();
    g_leaveMs = 0;
    g_leaveWarned = false;
    g_dirty = true;
    recompute();
}

void startOffense(int zoneIndex) {
    if (zoneIndex < 0 || !g_zones[zoneIndex].warEligible) {
        g_provocation = 0;
        return;
    }
    if (g_defense != Defense::None) return;
    Zone& z = g_zones[zoneIndex];
    std::string gang1 = z.strength[0] >= z.strength[2] ? "BALLAS" : "VAGOS";
    if (dominant(z) != "BALLAS" && dominant(z) != "VAGOS") {
        g_provocation = 0;
        return;
    }
    gang1 = dominant(z);
    g_ferocity = std::min(strengthSum(z) / 15, 2);
    g_difficulty = g_territoryPct;
    g_fight = zoneIndex;
    g_attacker = gang1;
    g_provocation = 0;
    g_offense = Offense::Pre1;
    g_waveWait = WAVE_GAP_MS;
    g_leaveMs = 0;
    g_leaveWarned = false;
    z.pulse = true;
    logColor(z);
    holdPolice(true);
    logf("gang war started in %s vs %s", z.id.c_str(), gang1.c_str());
    showNotification("Gang war started");
}

void noteKill(const std::string& gang, int current) {
    if (!g_cfg.gangsActive) return;
    if (gang != "BALLAS" && gang != "VAGOS") return;
    if (current >= 0 && strengthOf(g_zones[current], gang.c_str()) == 0) return;
    g_provocation += 1.f;
    logf("provocation %.1f after %s kill", g_provocation, gang.c_str());
    if (g_offense == Offense::None && g_provocation > PROVOKE_START) startOffense(current);
}

void scanKills(Ped player, int current) {
    for (Zone& z : g_zones) {
        std::string owner = dominant(z);
        for (Ped p : z.peds) {
            uint64_t key = p.a ^ (p.b << 1);
            if (g_counted[key]) continue;
            if (exists(p) && ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, player, TRUE, TRUE)) g_hurt[key] = owner;
            if (killed(p)) {
                g_counted[key] = true;
                if (g_hurt.count(key)) noteKill(g_hurt[key], current);
            }
        }
    }
}

int livingWave(Ped player, int* nearOut) {
    int living = 0, nearCount = 0;
    Vector3 pc = coords(player);
    for (int i = int(g_wave.size()) - 1; i >= 0; --i) {
        if (killed(g_wave[i])) {
            g_wave.erase(g_wave.begin() + i);
            continue;
        }
        ++living;
        Vector3 c = coords(g_wave[i]);
        if (dist2(c.x, c.y, pc.x, pc.y) <= WAVE_NEAR * WAVE_NEAR) ++nearCount;
    }
    if (nearOut) *nearOut = nearCount;
    return living;
}

bool waveOvercome(Ped player) {
    int nearCount = 0;
    int living = livingWave(player, &nearCount);
    return living <= WAVE_IGNORE && nearCount == 0;
}

void tickOffense(Ped player, const Vector3& pos, float dtMs) {
    if (g_offense == Offense::None) return;
    holdPolice(true);
    if (killed(player)) {
        endOffense(false);
        return;
    }
    if (g_fight >= 0 && !inFight(g_zones[g_fight], pos)) {
        g_leaveMs += dtMs;
        if (!g_leaveWarned && g_leaveMs >= LEAVE_WARN_MS) {
            g_leaveWarned = true;
            logf("return to the fight or the war fails");
            showNotification("Return to the fight");
        }
        if (g_leaveMs >= LEAVE_FAIL_MS) {
            endOffense(false);
            return;
        }
    } else {
        g_leaveMs = 0;
        g_leaveWarned = false;
    }

    if (g_offense == Offense::Pre1 || g_offense == Offense::Pre2 || g_offense == Offense::Pre3) {
        g_waveWait -= dtMs;
        if (g_waveWait <= 0) {
            if (g_offense == Offense::Pre1) g_offense = Offense::Wave1;
            else if (g_offense == Offense::Pre2) g_offense = Offense::Wave2;
            else g_offense = Offense::Wave3;
            spawnWave(false);
        }
        return;
    }
    if (!waveOvercome(player) || g_fight < 0) return;
    Zone& z = g_zones[g_fight];
    if (g_offense == Offense::Wave1 || g_offense == Offense::Wave2) {
        int left = playerGain(z, 0.3f);
        g_dirty = true;
        logf("wave taken, enemy strength left %d grove %d", left, z.strength[1]);
        logColor(z);
        z.shown.clear();
        showZone(z);
        if (left == 0) {
            endOffense(true);
            return;
        }
        g_waveWait = WAVE_GAP_MS;
        g_offense = g_offense == Offense::Wave1 ? Offense::Pre2 : Offense::Pre3;
        return;
    }
    if (g_offense == Offense::Wave3) {
        playerGain(z, 1.f);
        g_dirty = true;
        endOffense(true);
    }
}

void endDefense(bool won) {
    releaseWave();
    holdPolice(false);
    if (g_fight >= 0) {
        g_zones[g_fight].pulse = false;
        if (won) {
            defendSuccess(g_zones[g_fight]);
            logf("defended %s", g_zones[g_fight].id.c_str());
        }
        logColor(g_zones[g_fight]);
    }
    g_defense = Defense::None;
    g_fight = -1;
    g_attacker.clear();
    g_dirty = true;
    recompute();
}

void startDefense(const Vector3& pos) {
    std::uniform_real_distribution<float> dist(g_cfg.attackMinMs, g_cfg.attackMaxMs);
    g_nextAttackMs = dist(g_rng);
    int enemy = -1, grove = -1;
    for (int i = 0; i < int(g_zones.size()); ++i) {
        if (g_zones[i].warEligible && enemyStrength(g_zones[i]) >= ENEMY_ATTACK_MIN) {
            enemy = i;
            break;
        }
    }
    if (enemy < 0) return;
    for (int i = 0; i < int(g_zones.size()); ++i) {
        if (g_zones[i].warEligible && g_zones[i].strength[1] >= GROVE_NEIGHBOR_MIN &&
            zoneGap(g_zones[i], g_zones[enemy]) < g_cfg.neighborDist) {
            grove = i;
            break;
        }
    }
    if (grove < 0) return;
    const Part& anchor = g_zones[grove].parts[0];
    if (dist2(pos.x, pos.y, anchor.x, anchor.y) <= 60.f * 60.f) return;
    g_fight = grove;
    g_attacker = g_zones[enemy].strength[0] >= g_zones[enemy].strength[2] ? "BALLAS" : "VAGOS";
    g_fightTimerMs = std::sqrt(dist2(pos.x, pos.y, anchor.x, anchor.y)) * 200.f + 240000.f;
    g_defense = Defense::Notified;
    g_zones[grove].pulse = true;
    logColor(g_zones[grove]);
    logf("%s attacking %s", g_attacker.c_str(), g_zones[grove].id.c_str());
    showNotification("Your turf is under attack");
}

void tickDefense(Ped player, const Vector3& pos, float dtMs) {
    if (g_offense != Offense::None) return;
    if (g_defense == Defense::None) {
        if (!g_cfg.gangsActive) return;
        g_nextAttackMs -= dtMs;
        if (g_nextAttackMs < 0) startDefense(pos);
        return;
    }
    if (g_fight < 0) {
        g_defense = Defense::None;
        return;
    }
    const Part& anchor = g_zones[g_fight].parts[0];
    if (g_defense == Defense::Notified) {
        if (dist2(pos.x, pos.y, anchor.x, anchor.y) > DEFEND_ARRIVE * DEFEND_ARRIVE) {
            g_fightTimerMs -= dtMs;
            if (g_fightTimerMs < 0) {
                enemyGain(g_zones[g_fight], g_attacker, DEFEND_GAIN);
                g_respect = std::max(0.f, g_respect - RESPECT_LOSE_DEFENSE);
                logf("defense failed, turf lost");
                endDefense(false);
            }
        } else {
            spawnWave(true);
            g_fightTimerMs += 30000.f;
            g_defense = Defense::Fighting;
            holdPolice(true);
        }
        return;
    }
    holdPolice(true);
    if (killed(player) || g_fightTimerMs < 0) {
        int living = livingWave(player, nullptr);
        enemyGain(g_zones[g_fight], g_attacker, 3 * living);
        g_respect = std::max(0.f, g_respect - RESPECT_LOSE_DEFENSE);
        endDefense(false);
        return;
    }
    if (waveOvercome(player)) {
        endDefense(true);
        return;
    }
    g_fightTimerMs -= dtMs;
}

void tickPop(const Vector3& pos) {
    for (Zone& z : g_zones) {
        std::string owner = dominant(z);
        const Part& anchor = z.parts[0];
        float d2 = dist2(pos.x, pos.y, anchor.x, anchor.y);
        if (d2 <= g_cfg.spawnRange * g_cfg.spawnRange) spawnAmbient(z);
        else if (z.spawned && d2 > g_cfg.despawnRange * g_cfg.despawnRange) clearZonePeds(z);
        (void)owner;
    }
}

int recruitCap() {
    if (g_respect > 80) return 7;
    if (g_respect > 60) return 6;
    if (g_respect > 40) return 5;
    if (g_respect > 20) return 4;
    if (g_respect > 10) return 3;
    if (g_respect > 1) return 2;
    return 0;
}

void tickRecruit(Ped player, int current) {
    int cap = recruitCap();
    if (current >= 0 && playerControls(g_zones[current]) && int(g_recruits.size()) < cap) {
        Zone& z = g_zones[current];
        Vector3 pc = coords(player);
        for (int i = int(z.peds.size()) - 1; i >= 0 && int(g_recruits.size()) < cap; --i) {
            Ped p = z.peds[i];
            if (killed(p)) continue;
            Vector3 c = coords(p);
            if (dist2(c.x, c.y, pc.x, pc.y) > 64.f) continue;
            g_recruits.push_back(p);
            z.peds.erase(z.peds.begin() + i);
            logf("recruited a Grove member");
        }
    }
    for (int i = int(g_recruits.size()) - 1; i >= 0; --i) {
        Ped p = g_recruits[i];
        if (killed(p)) {
            g_recruits.erase(g_recruits.begin() + i);
            g_respect = std::max(0.f, g_respect - 5.f);
            logf("a recruit died, respect now %.0f", g_respect);
            g_dirty = true;
            continue;
        }
        TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(p, player, vec(0, -2, 0), 2.f, -1, 2.f, TRUE, FALSE, FALSE, FALSE, FALSE);
        PED::SET_PED_KEEP_TASK(p, TRUE);
    }
}

void tickCombat(Ped player, int current) {
    if (current >= 0) {
        Zone& z = g_zones[current];
        std::string owner = dominant(z);
        if (owner != g_cfg.playerGang) {
            auto it = g_gangs.find(owner);
            uint32_t group = it == g_gangs.end() ? 0 : it->second.group;
            for (Ped p : z.peds) {
                if (!killed(p) && !PED::IS_PED_IN_COMBAT(p, player)) {
                    attack(p, player, group);
                    if (!g_combatLogged) {
                        g_combatLogged = true;
                        logf("a defender is in combat with you in %s", z.id.c_str());
                    }
                }
            }
        }
    }
    auto it = g_gangs.find(g_attacker);
    uint32_t group = it == g_gangs.end() ? 0 : it->second.group;
    for (Ped p : g_wave) {
        if (!killed(p) && !PED::IS_PED_IN_COMBAT(p, player)) attack(p, player, group);
    }
}

void mainFiber() {
    uint64_t last = nowMs();
    while (true) {
        WAIT(0);
        uint64_t now = nowMs();
        float dt = float(now - last) / 1000.f;
        last = now;
        if (dt <= 0.f || dt > 0.25f) dt = 0.016f;

        Ped player = me();
        if (!player.valid()) continue;
        Vector3 pos = coords(player);
        if (pos.x == 0 && pos.y == 0 && pos.z == 0) continue;

        if (!g_ready) {
            logf("player at (%.1f, %.1f, %.1f)", pos.x, pos.y, pos.z);
            drawZones();
            recompute();
            if (g_nextAttackMs <= 0) {
                std::uniform_real_distribution<float> dist(g_cfg.attackMinMs, g_cfg.attackMaxMs);
                g_nextAttackMs = dist(g_rng);
            }
            logf("territory %.0f%% grove=%d ballas=%d vagos=%d", g_territoryPct * 100.f, g_groveZones, g_ballasZones,
                 g_vagosZones);
            g_ready = true;
            continue;
        }

        int current = smallestZone(pos);
        g_provocation = std::max(0.f, g_provocation - (dt * 1000.f) / PROVOKE_DECAY_MS);
        scanKills(player, current);
        if (g_cfg.gangsActive) {
            tickOffense(player, pos, dt * 1000.f);
            tickDefense(player, pos, dt * 1000.f);
        }
        tickPop(pos);
        tickRecruit(player, current);
        setupMapLooks();
        refreshMaps();
        drawHud(current);

        g_incomeAccum += dt;
        if (g_incomeAccum >= g_cfg.incomeEvery) {
            g_incomeAccum = 0;
            int add = g_cfg.gangsActive ? g_cfg.incomeBase * g_groveZones : 0;
            if (add > 0) {
                g_cash += add;
                g_dirty = true;
                logf("home income +%d cash=%d", add, g_cash);
            }
        }

        g_checkAccum += dt;
        if (g_checkAccum >= g_cfg.zoneCheck) {
            g_checkAccum = 0;
            for (Zone& z : g_zones) {
                bool inside = contains(z, pos);
                if (inside && !z.active) {
                    z.active = true;
                    std::string owner = dominant(z);
                    logf("entered %s held by %s", z.id.c_str(), owner.empty() ? "NONE" : owner.c_str());
                } else if (!inside && z.active) {
                    z.active = false;
                    logf("left %s", z.id.c_str());
                }
            }
            tickCombat(player, current);
        }

        g_saveAccum += dt;
        if (g_dirty || g_saveAccum >= 15.f) {
            g_saveAccum = 0;
            g_dirty = false;
            saveNow();
        }
    }
}

}  // namespace

HMODULE g_module = nullptr;
bool g_started = false;

void startPlugin() {
    if (g_started || !g_module) return;
    g_started = true;
    CreateDirectoryW((g_dir + L"\\GangTerritories").c_str(), nullptr);
    g_log = _wfopen((g_dir + L"\\GangTerritories.log").c_str(), L"w");
    logf("Gang Territories C++ loaded");
    if (loadData()) {
        loadSave();
        scriptRegister(g_module, mainFiber);
    }
}

extern "C" __declspec(dllexport) void ViceHookOnLoad() {
    startPlugin();
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        g_module = module;
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(module, path, MAX_PATH);
        g_dir = path;
        g_dir.resize(g_dir.find_last_of(L"\\/"));
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_module) scriptUnregister(g_module);
        if (g_log) fclose(g_log);
        g_log = nullptr;
    }
    return TRUE;
}
