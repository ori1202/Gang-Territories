#include "common.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <random>
#include <cstring>
#include <sstream>
#include <vector>

namespace {

constexpr uint32_t kGameBuild = 1794606036;
constexpr uintptr_t kModItemCatalog = 0x0AB83EB8;
constexpr uintptr_t kItemDatabaseBase = 0x0AB83EC0;
constexpr uint32_t kSlotPaint1 = 0xFDB508CB;
constexpr uint32_t kSlotPaint2 = 0x96853611;
constexpr uint32_t kSlotPaint3 = 0x5A3D8325;
constexpr uint32_t kSlotPaintSecondary = 0x32A87BF6;
constexpr uint32_t kTraitPaint = 0x03;
constexpr uint64_t kGetSlotItem = 0x5F92584040AFFA8Bull;
constexpr uint64_t kAddModItem = 0xF8D9720AB9633C40ull;
constexpr uint64_t kRemoveModItem = 0xBAF45734DD937C4Eull;
constexpr uint64_t kPaintRgb = 0xCC9674C536710C5Cull;
constexpr uint64_t kItemSlot = 0xAC7E989CA0303B7Aull;

struct PaintItem {
    uint32_t hash = 0;
    uint32_t slot = 0;
    int r = 0, g = 0, b = 0;
};

std::vector<PaintItem> g_paints;
bool g_paintsTried = false;
std::map<std::pair<uint64_t, uint64_t>, std::string> g_painted;

}  // namespace

static bool carBusy(Vehicle car);

void retireGangCar(Vehicle car, bool despawnMoving) {
    g_painted.erase({car.a, car.b});
    unregisterGangCar(car);
    if (!exists(car)) return;
    if (playerVehicle(me()) == car || (!despawnMoving && carBusy(car))) {
        alignas(16) Vehicle ref = car;
        ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<uint64_t>(&ref));
        return;
    }
    deleteVehicle(car);
}

static void clearZoneCars(Zone& z) {
    for (Vehicle car : z.cars) retireGangCar(car);
    z.cars.clear();
    retireGangCar(z.bike);
    z.bike = Vehicle{};
    z.carFixAt = 0;
}

static std::vector<Ped> g_debugHigh;
static std::map<uint64_t, uint64_t> g_highTry;

// sit_ground_smoke_pipe from the 1.0.2.1 scenario table.
constexpr uint32_t kHighScenario = 0x5ECF315D;

static uint64_t pedKey(Ped p) { return p.a ^ (p.b << 1); }

static Ped g_houseCrack{};
static uint64_t g_houseCrackRetry = 0;
static float g_houseCrackHeading = 0;
static bool g_houseCrackFaced = false;

static bool usingHighScenario(Ped p) {
    return TASK::PED_HAS_USE_SCENARIO_TASK(p) || PED::IS_PED_USING_SCENARIO_HASH(p, kHighScenario);
}

static void holdHigh(Ped p) {
    if (killed(p) || usingHighScenario(p)) return;
    uint64_t key = pedKey(p);
    uint64_t now = nowMs();
    auto it = g_highTry.find(key);
    if (it != g_highTry.end() && now < it->second) return;
    g_highTry[key] = now + 400;
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
    TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
    float heading = ENTITY::GET_ENTITY_HEADING(p);
    if (g_houseCrackFaced && p == g_houseCrack) {
        heading = g_houseCrackHeading;
        ENTITY::SET_ENTITY_HEADING(p, heading);
    }
    TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, kHighScenario, -1, TRUE, 0, heading, FALSE);
}

void clearHouseCrack() {
    if (g_houseCrack.valid()) {
        g_highTry.erase(pedKey(g_houseCrack));
        deletePed(g_houseCrack);
    }
    g_houseCrack = {};
    g_houseCrackRetry = 0;
    g_houseCrackFaced = false;
}

void tickHouseCrack() {
    // Stamped at Jason's House: (-2349.5, -5524.5).
    constexpr float x = -2349.5f, y = -5524.5f;
    constexpr float kPi = 3.14159265f;
    if (g_houseCrack.valid() && !killed(g_houseCrack)) {
        holdHigh(g_houseCrack);
        return;
    }
    if (g_houseCrack.valid()) {
        g_highTry.erase(pedKey(g_houseCrack));
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Delete a dropped house smoker that is still in the world. 2027-01-01.
        if (exists(g_houseCrack)) deletePed(g_houseCrack);
        // LLM PROMPT [end]
        g_houseCrack = {};
        g_houseCrackFaced = false;
    }
    // Same height as the earlier cash pile.
    Vector3 spot = vec(x, y, 1.9f);
    STREAMING::REQUEST_COLLISION_AT_COORD(spot);
    if (nowMs() < g_houseCrackRetry) return;
    g_houseCrackRetry = nowMs() + 200;
    auto gang = g_gangs.find(g_cfg.playerGang);
    if (gang == g_gangs.end() || gang->second.models.empty()) return;
    Vector3 spawnAt = spot;
    spawnAt.z = coords(me()).z;
    Ped ped;
    // This ped is placed at a stamped height, so skip the street ground check
    // that waits for collision and rejects a landing away from the player.
    if (!spawnOne(gang->second.models[0], gang->second.fallback, spawnAt, &ped)) {
        static uint64_t failLogAt = 0;
        if (nowMs() >= failLogAt) {
            failLogAt = nowMs() + 1000;
            logf("house crack head spawn failed");
        }
        return;
    }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped, TRUE, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(ped, spot, FALSE, FALSE, FALSE, 0.f);
    float heading = ENTITY::GET_ENTITY_HEADING(ped) + kPi;
    if (heading > kPi) heading -= 2.f * kPi;
    g_houseCrackHeading = heading;
    g_houseCrackFaced = true;
    g_houseCrack = ped;
    ENTITY::SET_ENTITY_HEADING(ped, heading);
    ENTITY::SET_ENTITY_ALPHA(ped, 255, FALSE);
    enroll(ped, gang->second.group, true);
    g_highTry.erase(pedKey(ped));
    holdHigh(ped);
    logf("house crack head ready at (%.1f, %.1f, %.1f)", spot.x, spot.y, spot.z);
}

void clearDebugHigh() {
    for (Ped p : g_debugHigh) {
        g_highTry.erase(pedKey(p));
        deletePed(p);
    }
    g_debugHigh.clear();
}

bool debugHighPed(Ped p) {
    for (Ped high : g_debugHigh)
        if (high == p) return true;
    return false;
}

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Return the existing Jason's House smoker. 2027-01-01.
Ped houseCrackPed() { return g_houseCrack; }
// LLM PROMPT [end]

void clearZonePeds(Zone& z) {
    for (const auto& member : z.peds) {
        g_highTry.erase(pedKey(member.ped));
        deletePed(member.ped);
    }
    z.peds.clear();
    clearZoneCars(z);
    z.spawned = false;
    z.armedTier = -1;
    z.refillAt = 0;
    z.provoked = false;
    z.memberWant = 0;
    z.squadPlan.clear();
    z.walkAt = 0;
}

// Street groups are usually 3 or 4. A pair shows up sometimes, and a leftover
// of 1 joins the previous group when that group still has room.
static void planSquads(Zone& z, int count) {
    z.squadPlan.clear();
    int left = count;
    if (left >= 4 && std::uniform_int_distribution<int>(0, 2)(g_rng) == 0) {
        z.squadPlan.push_back(2);
        left -= 2;
    }
    while (left > 0) {
        int size = left;
        if (left > 4) size = std::uniform_int_distribution<int>(3, 4)(g_rng);
        if (left - size == 1) size = left - 2;
        if (size < 2) size = left;
        z.squadPlan.push_back(size);
        left -= size;
    }
}

static int openSquad(const Zone& z) {
    std::vector<int> have(z.squadPlan.size(), 0);
    for (const auto& member : z.peds) {
        if (member.squad >= 0 && member.squad < int(have.size()) && !killed(member.ped))
            have[member.squad]++;
    }
    for (int i = 0; i < int(z.squadPlan.size()); ++i)
        if (have[i] < z.squadPlan[i]) return i;
    return z.squadPlan.empty() ? 0 : int(z.squadPlan.size()) - 1;
}

static Ped squadLeader(const Zone& z, int squad) {
    Ped fallback{};
    for (const auto& member : z.peds) {
        if (member.squad != squad || member.high || killed(member.ped)) continue;
        if (member.leader) return member.ped;
        if (!fallback.valid()) fallback = member.ped;
    }
    return fallback;
}

static bool nearMate(const Zone& zone, const Vector3& player, Ped mate, int slot, Vector3& spot) {
    if (!exists(mate)) return false;
    Vector3 base = coords(mate);
    for (int i = 0; i < 10; ++i) {
        float angle = float(slot) * 1.3f + float(i) * 0.62f;
        spot = vec(base.x + 1.8f * std::cos(angle), base.y + 1.8f * std::sin(angle), player.z);
        bool requested = false;
        if (streetSpot(zone, player.z, spot, requested)) return true;
    }
    return false;
}

void walkZone(Zone& z) {
    if (z.provoked || z.pulse || (g_fight >= 0 && &g_zones[g_fight] == &z)) return;
    const bool refresh = nowMs() >= z.walkAt;
    if (refresh) z.walkAt = nowMs() + 5000;
    std::string owner = leadingGang(z);
    bool hostile = owner != g_cfg.playerGang;
    for (auto& member : z.peds) {
        if (member.squad < 0) member.squad = openSquad(z);
    }
    const int squads = std::max(1, int(z.squadPlan.size()));
    for (int squad = 0; squad < squads; ++squad) {
        Ped leader = squadLeader(z, squad);
        if (!leader.valid()) continue;
        for (auto& member : z.peds) {
            if (member.squad != squad || killed(member.ped)) continue;
            member.leader = member.ped == leader;
        }
        if (PED::IS_PED_IN_COMBAT(leader, me())) continue;
        if (refresh) {
            if (hostile) TASK::TASK_WANDER_STANDARD(leader, 10.f, 10);
            else TASK::TASK_WANDER_IN_AREA(leader, coords(leader), 28.f, 2.f, 4.f, FALSE);
        }
        int slot = 0;
        for (const auto& member : z.peds) {
            if (member.squad != squad || member.ped == leader || member.high || killed(member.ped)) continue;
            if (PED::IS_PED_IN_COMBAT(member.ped, me())) continue;
            if (!refresh) continue;
            float side = (slot % 2 == 0) ? 1.1f : -1.1f;
            float back = -1.6f - 0.7f * float(slot / 2);
            TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(member.ped, leader, vec(side, back, 0), 2.f, -1, 2.f,
                                                 TRUE, FALSE, FALSE, FALSE, FALSE);
            PED::SET_PED_KEEP_TASK(member.ped, TRUE);
            ++slot;
        }
    }
}

bool groundZ(float x, float y, float fromZ, float* z) {
    alignas(16) float found[4] = {};
    alignas(16) float normal[4] = {};
    if (!MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(vec(x, y, fromZ), reinterpret_cast<uint64_t>(found),
                                                   reinterpret_cast<uint64_t>(normal)))
        return false;
    *z = found[0];
    return std::isfinite(*z);
}

bool inWater(float x, float y, float ground) {
    alignas(16) float wz[4] = {};
    if (!WATER::GET_WATER_HEIGHT(vec(x, y, ground + 5.f), reinterpret_cast<uint64_t>(wz))) return false;
    return std::isfinite(wz[0]) && wz[0] > ground + 0.3f;
}

static bool nodeIdOk(int id) {
    return id > 0 && (uint32_t(id) & 0xFFFFu) != 0xFFFFu;
}

static bool ptrOk(uint64_t p) { return p >= 0x10000ull && (p >> 47) == 0; }

static bool paintSlot(uint32_t slot) {
    return slot == kSlotPaint1 || slot == kSlotPaint2 || slot == kSlotPaint3 || slot == kSlotPaintSecondary;
}

static bool paintTrait(const uint8_t* entry) {
    uint32_t total = *reinterpret_cast<const uint32_t*>(entry + 0x2C);
    uint32_t start = entry[0x70];
    uint64_t table = *reinterpret_cast<const uint64_t*>(entry + 0x50);
    if (!ptrOk(table) || total <= start || total - start > 64) return false;
    uint32_t n = total - start;
    uint32_t idOff = uint32_t(entry[0x71]) * 4u;
    auto* ids = reinterpret_cast<const uint32_t*>(table + idOff);
    for (uint32_t i = 0; i < n; ++i)
        if (ids[i] == kTraitPaint) return true;
    return false;
}

static bool collectPaintHashes(std::vector<uint32_t>* hashes, uint32_t* catCount) {
    *catCount = 0;
    hashes->clear();
    auto* base = static_cast<uint8_t*>(getGameBase());
    if (!base) return false;
    uint64_t cat = *reinterpret_cast<uint64_t*>(base + kModItemCatalog);
    uint64_t db = *reinterpret_cast<uint64_t*>(base + kItemDatabaseBase);
    if (!ptrOk(cat) || !ptrOk(db)) return false;
    uint32_t count = *reinterpret_cast<uint32_t*>(cat + 0x14);
    uint64_t offsetsPtr = *reinterpret_cast<uint64_t*>(cat + 0x18);
    *catCount = count;
    if (!count || count > 131072 || !ptrOk(offsetsPtr)) return false;
    auto* offsets = reinterpret_cast<uint32_t*>(offsetsPtr);
    hashes->reserve(4096);
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t off = offsets[i];
        if (!off) continue;
        auto* entry = reinterpret_cast<uint8_t*>(db + off);
        if (entry[0x19] != 1) continue;
        uint32_t hash = *reinterpret_cast<uint32_t*>(entry + 0x20);
        if (!hash) continue;
        bool match = false;
        uint64_t meta = *reinterpret_cast<uint64_t*>(entry + 0x10);
        if (ptrOk(meta)) {
            uint32_t slot = *reinterpret_cast<uint32_t*>(meta + 0x0C);
            if (paintSlot(slot)) match = true;
        }
        if (!match) match = paintTrait(entry);
        if (match) hashes->push_back(hash);
    }
    return true;
}

static bool loadPaints() {
    if (!g_paints.empty()) return true;
    uint32_t version = getGameVersion();
    std::vector<uint32_t> hashes;
    uint32_t catCount = 0;
    bool walked = collectPaintHashes(&hashes, &catCount);
    if (!walked || hashes.empty()) {
        if (!g_paintsTried)
            logf("paint catalog walk failed version=%u base=%p count=%u matched=%d", version, getGameBase(),
                 catCount, int(hashes.size()));
        return false;
    }
    std::vector<PaintItem> found;
    found.reserve(hashes.size());
    int n1 = 0, n2 = 0, n3 = 0, nSec = 0;
    for (uint32_t hash : hashes) {
        alignas(16) int rgb[4] = {};
        nativeInit(kPaintRgb);
        nativePush64(hash);
        nativePush64(reinterpret_cast<uint64_t>(&rgb[0]));
        nativePush64(reinterpret_cast<uint64_t>(&rgb[1]));
        nativePush64(reinterpret_cast<uint64_t>(&rgb[2]));
        if ((nativeCall()[0] & 0xFFull) == 0) continue;
        nativeInit(kItemSlot);
        nativePush64(hash);
        uint32_t slot = uint32_t(nativeCall()[0]);
        if (!slot || slot == 0xFFFFFFFFu) continue;
        auto clamp = [](int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); };
        found.push_back({hash, slot, clamp(rgb[0]), clamp(rgb[1]), clamp(rgb[2])});
        if (slot == kSlotPaint1) ++n1;
        else if (slot == kSlotPaint2) ++n2;
        else if (slot == kSlotPaint3) ++n3;
        else if (slot == kSlotPaintSecondary) ++nSec;
    }
    if (found.empty()) {
        if (!g_paintsTried)
            logf("paint catalog had %d candidates but no RGB paints", int(hashes.size()));
        return false;
    }
    g_paints = std::move(found);
    logf("loaded %d vehicle paints from %u catalog items (P1=%d P2=%d P3=%d SEC=%d)", int(g_paints.size()),
         catCount, n1, n2, n3, nSec);
    return true;
}

static uint32_t nearestPaint(uint32_t slot, const int color[3]) {
    uint32_t best = 0;
    int bestD = 0x7fffffff;
    for (const PaintItem& p : g_paints) {
        if (p.slot != slot) continue;
        int dr = p.r - color[0], dg = p.g - color[1], db = p.b - color[2];
        int d = dr * dr + dg * dg + db * db;
        if (d < bestD) {
            bestD = d;
            best = p.hash;
        }
    }
    return best;
}

static uint32_t readSlot(Vehicle car, uint32_t slot) {
    nativeInit(kGetSlotItem);
    nativePush64(car.a);
    nativePush64(car.b);
    nativePush64(slot);
    return uint32_t(nativeCall()[0]);
}

static void addModItem(Vehicle car, uint32_t item) {
    nativeInit(kAddModItem);
    nativePush64(car.a);
    nativePush64(car.b);
    nativePush64(item);
    nativePush64(0);
    nativeCall();
}

static void fitPaint(Vehicle car, uint32_t slot, uint32_t item) {
    if (!item) return;
    uint32_t current = readSlot(car, slot);
    if (current && current != slot && current != item) {
        nativeInit(kRemoveModItem);
        nativePush64(car.a);
        nativePush64(car.b);
        nativePush64(current);
        nativeCall();
    }
    addModItem(car, item);
    addVehiclePart(car, item);
}

static void paintGangCar(Vehicle car, const Zone& z, const std::string& owner) {
    if (!exists(car)) return;
    auto it = g_gangs.find(owner);
    if (it == g_gangs.end()) return;
    if (!loadPaints()) {
        g_paintsTried = true;
        return;
    }
    auto key = std::make_pair(car.a, car.b);
    auto painted = g_painted.find(key);
    if (painted != g_painted.end() && painted->second == owner) return;
    const int* color = it->second.color;
    uint32_t primary = nearestPaint(kSlotPaint1, color);
    uint32_t secondarySlot = kSlotPaint2;
    uint32_t secondary = nearestPaint(kSlotPaint2, color);
    if (!secondary) {
        secondarySlot = kSlotPaintSecondary;
        secondary = nearestPaint(kSlotPaintSecondary, color);
    }
    uint32_t pearl = nearestPaint(kSlotPaint3, color);
    fitPaint(car, kSlotPaint1, primary);
    if (secondary) fitPaint(car, secondarySlot, secondary);
    if (pearl) fitPaint(car, kSlotPaint3, pearl);
    uint32_t now = readSlot(car, kSlotPaint1);
    if (now == primary) g_painted[key] = owner;
    logf("%s painted a gang car %s %d,%d,%d item=%u slot=%u", z.id.c_str(), owner.c_str(),
         color[0], color[1], color[2], primary, now);
}

static bool approvedSpawnGround(const Zone& z, float x, float y, float* ground) {
    float street = z.parts.empty() ? z.zoneZ : z.parts[0].z;
    float high = 0.f, low = 0.f;
    bool gotHigh = groundZ(x, y, street + 40.f, &high);
    bool gotLow = groundZ(x, y, street + 2.5f, &low);
    float gz = 0.f;
    if (gotLow && (!gotHigh || high > low + 2.8f)) gz = low;
    else if (gotHigh) gz = high;
    else if (!groundZ(x, y, 80.f, &gz)) return false;
    if (inWater(x, y, gz)) return false;
    *ground = gz;
    return true;
}

struct SpawnMark {
    float x = 0, y = 0;
    long long at = 0;
};
std::vector<SpawnMark> g_spawnMarks;
bool g_spawnMarksLoaded = false;

static void loadSpawnMarks() {
    if (g_spawnMarksLoaded) return;
    g_spawnMarksLoaded = true;
    std::istringstream in(readFile(g_dir + L"\\GangTerritories\\car_spawns.txt"));
    SpawnMark mark;
    while (in >> mark.x >> mark.y >> mark.at) g_spawnMarks.push_back(mark);
}

static void saveSpawnMarks() {
    std::ostringstream out;
    long long now = static_cast<long long>(std::time(nullptr));
    for (const SpawnMark& mark : g_spawnMarks) {
        if (now - mark.at > 6 * 3600) continue;
        out << mark.x << ' ' << mark.y << ' ' << mark.at << '\n';
    }
    writeFile(g_dir + L"\\GangTerritories\\car_spawns.txt", out.str());
}

static bool liveGangCarNear(float x, float y) {
    for (const Zone& z : g_zones) {
        for (Vehicle car : z.cars) {
            if (!exists(car)) continue;
            Vector3 c = coords(car);
            if (dist2(c.x, c.y, x, y) <= 7.f * 7.f) return true;
        }
        if (exists(z.bike)) {
            Vector3 c = coords(z.bike);
            if (dist2(c.x, c.y, x, y) <= 7.f * 7.f) return true;
        }
    }
    return false;
}

static bool spawnBlocked(float x, float y) {
    loadSpawnMarks();
    long long now = static_cast<long long>(std::time(nullptr));
    for (const SpawnMark& mark : g_spawnMarks) {
        if (now - mark.at > 6 * 3600) continue;
        if (dist2(x, y, mark.x, mark.y) > 7.f * 7.f) continue;
        // A mark only blocks while a gang car is still sitting on that spawn.
        // Otherwise a zone can put its own cars back after they despawn.
        if (liveGangCarNear(mark.x, mark.y)) return true;
    }
    return false;
}

static void rememberSpawn(float x, float y) {
    loadSpawnMarks();
    g_spawnMarks.push_back({x, y, static_cast<long long>(std::time(nullptr))});
    saveSpawnMarks();
}

static bool nearOtherCar(const Zone& z, float x, float y, Vehicle skip) {
    if (nearEventCar(x, y)) return true;
    for (Vehicle car : z.cars) {
        if (!exists(car) || car == skip) continue;
        Vector3 c = coords(car);
        if (dist2(c.x, c.y, x, y) < 36.f) return true;
    }
    if (exists(z.bike) && z.bike != skip) {
        Vector3 c = coords(z.bike);
        if (dist2(c.x, c.y, x, y) < 36.f) return true;
    }
    return false;
}

static bool spawnCoordsForNode(int nodeId, const Vector3& towards, Vector3* pos, float* heading) {
    if (!nodeIdOk(nodeId)) return false;
    alignas(16) float p[4] = {};
    alignas(16) float h[4] = {};
    PATHFIND::_GET_SPAWN_DATA_FOR_ROAD_NODE(nodeId, towards, reinterpret_cast<uint64_t>(p),
                                           reinterpret_cast<uint64_t>(h));
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]) || !std::isfinite(h[0])) return false;
    if (std::hypot(p[0], p[1]) < 1.f) return false;
    *pos = vec(p[0], p[1], p[2]);
    *heading = h[0];
    return true;
}

static bool roadNode(const Vector3& probe, Vector3* pos, float* heading) {
    alignas(16) float p[8] = {};
    alignas(16) float h[4] = {};
    if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(probe, reinterpret_cast<uint64_t>(p), reinterpret_cast<uint64_t>(h),
                                                        1, 3.f, FALSE))
        return false;
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]) || !std::isfinite(h[0])) return false;
    if (std::hypot(p[0], p[1]) < 1.f) return false;
    *pos = vec(p[0], p[1], p[2]);
    *heading = h[0] * 57.2957795f;
    return true;
}

static bool acceptRoadSpot(const Zone& z, const Vector3& road, float heading, Vehicle skip, Vector3* pos,
                           float* face) {
    if (!inCarArea(z, road.x, road.y)) return false;
    float gz = 0.f;
    if (!approvedSpawnGround(z, road.x, road.y, &gz)) return false;
    if (std::fabs(gz - road.z) > 3.5f) return false;
    if (nearOtherCar(z, road.x, road.y, skip)) return false;
    if (spawnBlocked(road.x, road.y)) return false;
    *pos = vec(road.x, road.y, gz + 0.5f);
    *face = heading;
    return true;
}

static bool findCarSpot(const Zone& z, int index, Vector3* pos, float* heading) {
    std::vector<Vector3> probes;
    const std::vector<GridPoint>& area = z.carPoly.size() >= 3 ? z.carPoly : z.polygon;
    if (area.size() >= 3) {
        float cx = 0.f, cy = 0.f, minX = area[0].x, maxX = area[0].x, minY = area[0].y, maxY = area[0].y;
        for (const GridPoint& p : area) {
            cx += p.x;
            cy += p.y;
            minX = std::min(minX, p.x);
            maxX = std::max(maxX, p.x);
            minY = std::min(minY, p.y);
            maxY = std::max(maxY, p.y);
            probes.push_back(vec(p.x, p.y, z.zoneZ));
        }
        probes.push_back(vec(cx / float(area.size()), cy / float(area.size()), z.zoneZ));
        for (float y = minY; y <= maxY; y += 28.f) {
            for (float x = minX; x <= maxX; x += 28.f) {
                if (inPolygon(area, x, y)) probes.push_back(vec(x, y, z.zoneZ));
            }
        }
    } else {
        probes.push_back(zoneCenter(z));
        for (const Part& part : z.parts) probes.push_back(vec(part.x, part.y, part.z));
    }
    int start = 1 + (index % 4);
    for (const Vector3& probe : probes) {
        for (int n = start; n < start + 16; ++n) {
            alignas(16) float headingRad[4] = {};
            alignas(16) int lanes[4] = {};
            int nodeId = PATHFIND::GET_NTH_CLOSEST_VEHICLE_NODE_ID_WITH_HEADING(
                probe, n, reinterpret_cast<uint64_t>(headingRad), reinterpret_cast<uint64_t>(lanes), 1, 3.f, FALSE);
            Vector3 road;
            float face = 0.f;
            if (!spawnCoordsForNode(nodeId, probe, &road, &face)) {
                if (!nodeIdOk(nodeId)) continue;
                alignas(16) float p[4] = {};
                PATHFIND::GET_VEHICLE_NODE_POSITION(nodeId, reinterpret_cast<uint64_t>(p));
                if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || std::hypot(p[0], p[1]) < 1.f) continue;
                road = vec(p[0], p[1], p[2]);
                face = headingRad[0] * 57.2957795f;
            }
            if (acceptRoadSpot(z, road, face, Vehicle{}, pos, heading)) return true;
        }
    }
    for (int n = 0; n < 24; ++n) {
        float ang = float(index) * 1.256637f + float(n) * 0.5235988f;
        float dist = 12.f + float(n % 8) * 7.f;
        Vector3 center = zoneCenter(z);
        Vector3 probe = vec(center.x + std::cos(ang) * dist, center.y + std::sin(ang) * dist, center.z);
        Vector3 road;
        float face = 0.f;
        if (!roadNode(probe, &road, &face)) continue;
        if (acceptRoadSpot(z, road, face, Vehicle{}, pos, heading)) return true;
    }
    return false;
}

static bool randomRoadArea(const Zone& z, Vector3* pos, float* heading) {
    const std::vector<GridPoint>& area = z.carPoly.size() >= 3 ? z.carPoly : z.polygon;
    Vector3 center = zoneCenter(z);
    if (area.size() >= 3) {
        center.x = 0.f;
        center.y = 0.f;
        for (const GridPoint& p : area) {
            center.x += p.x;
            center.y += p.y;
        }
        center.x /= float(area.size());
        center.y /= float(area.size());
    }
    std::uniform_real_distribution<float> ang(0.f, 6.2831853f);
    std::uniform_real_distribution<float> dist(10.f, 48.f);
    for (int i = 0; i < 10; ++i) {
        float a = ang(g_rng);
        float d = dist(g_rng);
        Vector3 probe = vec(center.x + std::cos(a) * d, center.y + std::sin(a) * d, center.z);
        Vector3 road;
        float face = 0.f;
        if (!roadNode(probe, &road, &face)) continue;
        if (acceptRoadSpot(z, road, face, Vehicle{}, pos, heading)) return true;
    }
    return false;
}

static bool localGround(float x, float y, float fromZ, float* ground) {
    float gz = 0.f;
    if (!groundZ(x, y, fromZ + 8.f, &gz) && !groundZ(x, y, fromZ + 40.f, &gz)) return false;
    if (inWater(x, y, gz)) return false;
    *ground = gz;
    return true;
}

static bool carOnGround(Vehicle car) {
    if (!exists(car)) return false;
    Vector3 c = coords(car);
    float gz = 0.f;
    if (!localGround(c.x, c.y, c.z, &gz)) return false;
    float above = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(car, FALSE);
    if (!std::isfinite(above) || above > 2.2f || above < -0.6f) return false;
    if (std::fabs(c.z - gz) > 2.8f) return false;
    return true;
}

static bool carBusy(Vehicle car) {
    if (!exists(car)) return false;
    if (ENTITY::GET_ENTITY_SPEED(car) > 0.8f || playerVehicle(me()) == car) return true;
    Ped driver = VEHICLE::GET_DRIVER_OF_VEHICLE(car);
    return driver.valid() && ENTITY::DOES_ENTITY_EXIST(driver);
}

static bool moveCar(Vehicle car, const Vector3& pos, float heading) {
    if (!exists(car) || carBusy(car)) return false;
    ENTITY::SET_ENTITY_COORDS(car, pos, FALSE, FALSE, FALSE, TRUE, 0.f);
    ENTITY::SET_ENTITY_HEADING(car, heading);
    VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(car, TRUE, 0, FALSE);
    if (carOnGround(car)) rememberSpawn(pos.x, pos.y);
    return carOnGround(car);
}

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Keep the gang ped that was not already near the spawn point. 2027-01-01.
static bool listed(const std::vector<Ped>& list, Ped p) {
    for (Ped q : list)
        if (q == p) return true;
    return false;
}

static void rememberNear(std::vector<Ped>& list, Ped p, Vector3 pos) {
    if (!exists(p) || listed(list, p)) return;
    Vector3 c = coords(p);
    if (dist2(c.x, c.y, pos.x, pos.y) > 10.f * 10.f) return;
    list.push_back(p);
}

// VISE spawnPed polls GET_CLOSEST_PED within 10 m, so record that same radius.
static std::vector<Ped> pedsNear(Vector3 pos) {
    std::vector<Ped> list;
    static int set = 0;
    if (!ITEMSET::IS_ITEMSET_VALID(set)) set = ITEMSET::CREATE_ITEMSET(TRUE);
    if (ITEMSET::IS_ITEMSET_VALID(set)) {
        ITEMSET::_CLEAR_ITEMSET(set);
        ENTITY::_GET_ENTITIES_NEAR_POINT(pos, 10.f, set, 1);
        int n = ITEMSET::GET_ITEMSET_SIZE(set);
        for (int i = 0; i < n; ++i) {
            Ped p = MISC::_GET_ENTITY_FROM_ITEM(ITEMSET::GET_INDEXED_ITEM_IN_ITEMSET(i, set));
            if (p.valid() && !listed(list, p)) list.push_back(p);
        }
        ITEMSET::_CLEAR_ITEMSET(set);
    }
    rememberNear(list, me(), pos);
    for (const Zone& z : g_zones)
        for (const auto& member : z.peds) rememberNear(list, member.ped, pos);
    for (Ped recruit : g_recruits) rememberNear(list, recruit, pos);
    for (const auto& member : g_wave) rememberNear(list, member.ped, pos);
    rememberNear(list, g_houseCrack, pos);
    for (Ped high : g_debugHigh) rememberNear(list, high, pos);
    return list;
}

static bool freshPed(const std::vector<Ped>& before, Vector3 pos, Ped* out) {
    Ped best{};
    float bestD = 10.f * 10.f;
    for (Ped p : pedsNear(pos)) {
        if (!exists(p) || p == me() || listed(before, p)) continue;
        Vector3 c = coords(p);
        float d = dist2(c.x, c.y, pos.x, pos.y);
        if (d > bestD) continue;
        bestD = d;
        best = p;
    }
    if (!best.valid()) return false;
    *out = best;
    return true;
}

static bool spawnFresh(uint64_t model, Vector3 pos, Ped* out) {
    std::vector<Ped> before = pedsNear(pos);
    Ped got{};
    if (spawnPed(model, pos, 0.f, &got) && got.valid() && !listed(before, got)) {
        *out = got;
        return true;
    }
    // spawnPed can hand back an earlier same-model member and leave the new ped hidden.
    if (got.valid() && listed(before, got)) {
        logf("spawn reused a ped already at %.1f, %.1f", pos.x, pos.y);
        return freshPed(before, pos, out);
    }
    return false;
}

bool spawnOne(uint64_t model, uint64_t fallback, Vector3 pos, Ped* out) {
    if (spawnFresh(model, pos, out)) return true;
    if (fallback && fallback != model && spawnFresh(fallback, pos, out)) return true;
// LLM PROMPT [end]
    return false;
}

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Start each gang on a different existing gang car. 2027-01-01.
const char* gangCar(const std::string& owner, int index) {
    static const char* cars[] = {"emperor", "primo", "buccaneer", "chino", "manana"};
    int slot = (gt::gangCarOffset(owner) + index) % 5;
    if (slot < 0) slot += 5;
    return cars[slot];
}
// LLM PROMPT [end]

bool placeCar(Zone& z, int index, const char* model, Vehicle* out, const std::string& owner) {
    Vector3 pos;
    float heading = 0.f;
    bool approved = findCarSpot(z, index, &pos, &heading);
    if (!approved) approved = randomRoadArea(z, &pos, &heading);
    if (!approved) return false;
    STREAMING::REQUEST_COLLISION_AT_COORD(pos);
    if (!ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION(pos)) {
        Vector3 player = coords(me());
        // Collision is already streamed around the player. A far road spot can wait.
        if (dist2(pos.x, pos.y, player.x, player.y) > 80.f * 80.f) {
            logf("%s road collision is not loaded yet", z.id.c_str());
            return false;
        }
    }
    Vehicle car;
    uint64_t key = modelKey(model);
    if (!spawnVehicle(key, pos, heading, &car) || !car.valid()) {
        logf("car spawn failed for %s", z.id.c_str());
        return false;
    }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(car, TRUE, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(car, TRUE);
    VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(car, TRUE, 0, FALSE);
    paintGangCar(car, z, owner);
    registerGangCar(car, owner, std::strcmp(model, "sanchez") == 0);
    *out = car;
    rememberSpawn(pos.x, pos.y);
    if (carOnGround(car)) logf("%s car placed on road node", z.id.c_str());
    else logf("%s car is not on ground yet", z.id.c_str());
    return true;
}

static void spawnZoneCars(Zone& z) {
    int want = zoneCarCount();
    bool waiting = false;
    for (int i = int(z.cars.size()); i < want; ++i) {
        Vehicle car;
        if (!placeCar(z, i, gangCar(z.heldBy, i + z.carDay), &car, z.heldBy)) {
            waiting = true;
            continue;
        }
        z.cars.push_back(car);
        if (!carOnGround(car)) waiting = true;
    }
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Spawn a zone bike only for a street gang. 2027-01-01.
    if (zoneWantsBike(z.heldBy) && !exists(z.bike)) {
    // LLM PROMPT [end]
        Vehicle bike;
        if (placeCar(z, want + 1, "sanchez", &bike, z.heldBy)) {
            z.bike = bike;
            logf("%s spawned a gang bike", z.id.c_str());
            if (!carOnGround(z.bike)) waiting = true;
        } else {
            waiting = true;
        }
    }
    if (waiting) z.carFixAt = nowMs() + 3000;
    logf("%s has %d gang car(s) at respect %.0f", z.id.c_str(), int(z.cars.size()), g_respect);
}

static bool needsRoadFix(Vehicle car) {
    if (!exists(car) || carBusy(car)) return false;
    return !carOnGround(car);
}

static void fixZoneCars(Zone& z) {
    int want = zoneCarCount();
    bool waiting = false;
    for (int i = int(z.cars.size()) - 1; i >= 0; --i) {
        if (!exists(z.cars[i])) {
            retireGangCar(z.cars[i]);
            z.cars.erase(z.cars.begin() + i);
            waiting = true;
        }
    }
    if (int(z.cars.size()) < want) waiting = true;
    for (Vehicle car : z.cars) {
        if (needsRoadFix(car)) waiting = true;
    }
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Keep a zone bike only while that street gang should have one. 2027-01-01.
    if (zoneWantsBike(z.heldBy) && (!exists(z.bike) || needsRoadFix(z.bike))) waiting = true;
    if (!zoneWantsBike(z.heldBy) && exists(z.bike)) {
    // LLM PROMPT [end]
        retireGangCar(z.bike);
        z.bike = Vehicle{};
    }
    if (g_paints.empty()) loadPaints();
    if (!g_paints.empty()) {
        for (Vehicle car : z.cars) paintGangCar(car, z, z.heldBy);
        if (exists(z.bike)) paintGangCar(z.bike, z, z.heldBy);
    }
    if (!waiting) {
        z.carFixAt = 0;
        return;
    }
    if (z.carFixAt && nowMs() < z.carFixAt) return;
    z.carFixAt = nowMs() + 3000;
    for (int i = 0; i < int(z.cars.size()); ++i) {
        if (!needsRoadFix(z.cars[i])) continue;
        Vector3 pos;
        float heading = 0.f;
        if (findCarSpot(z, i, &pos, &heading) || randomRoadArea(z, &pos, &heading)) {
            if (moveCar(z.cars[i], pos, heading)) {
                rememberSpawn(pos.x, pos.y);
                logf("%s moved a gang car onto the road", z.id.c_str());
                continue;
            }
        }
        Vehicle old = z.cars[i];
        if (carBusy(old)) continue;
        retireGangCar(old);
        if (exists(old)) {
            z.cars[i] = old;
            continue;
        }
        Vehicle car;
        if (placeCar(z, i, gangCar(z.heldBy, i + z.carDay), &car, z.heldBy)) z.cars[i] = car;
        else z.cars[i] = Vehicle{};
        logf("%s respawned a gang car to find ground", z.id.c_str());
    }
    z.cars.erase(std::remove_if(z.cars.begin(), z.cars.end(), [](Vehicle car) { return !car.valid(); }), z.cars.end());
    for (int i = int(z.cars.size()); i < want; ++i) {
        Vehicle car;
        if (placeCar(z, i, gangCar(z.heldBy, i + z.carDay), &car, z.heldBy)) z.cars.push_back(car);
    }
    if (zoneWantsBike(z.heldBy) && exists(z.bike) && needsRoadFix(z.bike)) {
        Vector3 pos;
        float heading = 0.f;
        if ((findCarSpot(z, want + 1, &pos, &heading) || randomRoadArea(z, &pos, &heading)) &&
            moveCar(z.bike, pos, heading)) {
            logf("%s moved the gang bike onto the road", z.id.c_str());
        }
    } else if (zoneWantsBike(z.heldBy) && !exists(z.bike)) {
        Vehicle bike;
        if (placeCar(z, want + 1, "sanchez", &bike, z.heldBy)) {
            z.bike = bike;
            logf("%s spawned a gang bike", z.id.c_str());
        }
    }
}

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Treat a rival gang as hostile only while it is provoked or fighting the current war. 2027-01-01.
static bool rivalGangActive(const std::string& owner) {
    if (g_fight >= 0 && owner == g_attacker) return true;
    for (const Zone& zone : g_zones)
        if (zone.provoked && leadingGang(zone) == owner) return true;
    return false;
}

void calmIdleRivals() {
    if (g_fight >= 0) return;
    for (Zone& z : g_zones) {
        std::string owner = leadingGang(z);
        if (owner.empty() || owner == g_cfg.playerGang || rivalGangActive(owner)) continue;
        auto gang = g_gangs.find(owner);
        if (gang == g_gangs.end()) continue;
        for (const auto& member : z.peds) {
            if (!exists(member.ped) || killed(member.ped)) continue;
            holdPeace(member.ped, gang->second.group);
        }
    }
}
// LLM PROMPT [end]

void spawnAmbient(Zone& z, const Vector3& player) {
    if (strengthSum(z) < g_bal.gangAreaMin) return;
    for (auto it = z.peds.begin(); it != z.peds.end();) {
        if (!killed(it->ped)) {
            ++it;
            continue;
        }
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Delete a downed street member who is still alive. 2027-01-01.
        if (exists(it->ped) && !ENTITY::IS_ENTITY_DEAD(it->ped)) deletePed(it->ped);
        // LLM PROMPT [end]
        it = z.peds.erase(it);
        if (!z.refillAt) z.refillAt = nowMs() + 15000;
    }
    std::string owner = leadingGang(z);
    auto it = g_gangs.find(owner);
    if (it == g_gangs.end()) return;
    const Gang& gang = it->second;
    bool hostile = owner != g_cfg.playerGang;
    z.heldBy = owner;
    int tier = respectTier();
    const int lo = hostile ? 3 : 8, hi = hostile ? 6 : 12;
    if (z.memberWant < lo || z.memberWant > hi) {
        z.memberWant = std::uniform_int_distribution<int>(lo, hi)(g_rng);
        planSquads(z, z.memberWant);
    }
    if (z.squadPlan.empty()) planSquads(z, z.memberWant);
    int want = z.memberWant;
    // A rival takeover keeps the members already on the street. Dead members stay gone until it ends.
    if (z.pulse || (g_defense != Defense::None && g_fight >= 0 && &g_zones[g_fight] == &z)) return;
    if (z.spawned && int(z.peds.size()) >= want) {
        walkZone(z);
        return;
    }
    if (z.refillAt && nowMs() < z.refillAt) return;
    z.refillAt = 0;
    for (int i = int(z.peds.size()); i < want; ++i) {
        const int squad = openSquad(z);
        Ped mate = squadLeader(z, squad);
        Vector3 pos;
        if (!(mate.valid() && nearMate(z, player, mate, i, pos)) && !ambientSpot(z, player, i, pos)) {
            z.refillAt = nowMs() + 3000;
            break;
        }
        Ped ped;
        uint64_t model = gang.models[i % gang.models.size()];
        if (!spawnStreetPed(model, gang.fallback, pos, &ped)) {
            z.refillAt = nowMs() + 3000;
            logf("spawn failed for %s", z.id.c_str());
            continue;
        }
        ENTITY::SET_ENTITY_ALPHA(ped, 255, FALSE);
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Arm a street member with the gang weapon mix. 2027-01-01.
        arm(ped, streetWeapon(owner, i), 40 + tier * 8);
        // LLM PROMPT [end]
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Keep a rival gang peaceful unless that gang is provoked or in the current war. 2027-01-01.
        if (hostile && !rivalGangActive(owner)) holdPeace(ped, gang.group);
        else enroll(ped, gang.group, !hostile);
        // LLM PROMPT [end]
        TurfMember member{ped};
        member.squad = squad;
        member.leader = !mate.valid();
        z.peds.push_back(member);
        logf("ambient ready in %s", z.id.c_str());
    }
    z.walkAt = 0;
    walkZone(z);
    if (!hostile && !z.peds.empty()) {
        static int crackLeft = -1;
        if (crackLeft < 0) crackLeft = std::uniform_int_distribution<int>(1, 3)(g_rng);
        bool alreadyHigh = false;
        for (const auto& member : z.peds)
            if (member.high) alreadyHigh = true;
        if (crackLeft > 0 && !alreadyHigh) {
            TurfMember& member = z.peds[size_t(std::uniform_int_distribution<int>(0, int(z.peds.size()) - 1)(g_rng))];
            member.high = true;
            --crackLeft;
            holdHigh(member.ped);
            logf("a %s member is high and cannot be recruited", gangLabel(g_cfg.playerGang).c_str());
        }
    }
    if (!z.spawned) spawnZoneCars(z);
    z.armedTier = tier;
    z.spawned = true;
    if (z.spawned) logf("%s has %d gang ped(s) in %d group(s)", z.id.c_str(), int(z.peds.size()),
                        int(z.squadPlan.size()));
}

void clearPaintCache() { g_painted.clear(); }

void tickPop(const Vector3& pos) {
    int tier = respectTier();
    const int day = CLOCK::GET_CLOCK_YEAR() * 400 + CLOCK::GET_CLOCK_MONTH() * 32 + CLOCK::GET_CLOCK_DAY_OF_MONTH();
    for (Zone& z : g_zones) {
        const Part& anchor = z.parts[0];
        float d2 = dist2(pos.x, pos.y, anchor.x, anchor.y);
        if (z.spawned && z.heldBy != leadingGang(z)) clearZonePeds(z);
        if (z.spawned && z.armedTier != tier) {
            for (size_t i = 0; i < z.peds.size(); ++i)
                // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Rearm street members with the gang weapon mix. 2027-01-01.
                if (!killed(z.peds[i].ped)) arm(z.peds[i].ped, streetWeapon(leadingGang(z), int(i)), 40 + tier * 8);
                // LLM PROMPT [end]
            z.armedTier = tier;
        }
        if (day != z.carDay) {
            z.carDay = day;
            if (z.spawned) {
                clearZoneCars(z);
                spawnZoneCars(z);
            }
        }
        if (d2 <= g_cfg.spawnRange * g_cfg.spawnRange) spawnAmbient(z, pos);
        else if (z.spawned && d2 > g_cfg.despawnRange * g_cfg.despawnRange) clearZonePeds(z);
        if (z.spawned) {
            walkZone(z);
            fixZoneCars(z);
            for (const auto& member : z.peds)
                if (member.high) holdHigh(member.ped);
        }
    }
    for (auto it = g_debugHigh.begin(); it != g_debugHigh.end();) {
        if (killed(*it)) {
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Delete a dropped debug smoker that is still alive. 2027-01-01.
            if (exists(*it) && !ENTITY::IS_ENTITY_DEAD(*it)) deletePed(*it);
            // LLM PROMPT [end]
            g_highTry.erase(pedKey(*it));
            it = g_debugHigh.erase(it);
            continue;
        }
        holdHigh(*it);
        ++it;
    }
}

#ifdef GT_DEV
void spawnCrackNear() {
    Ped player = me();
    if (!player.valid()) return;
    auto gang = g_gangs.find(g_cfg.playerGang);
    if (gang == g_gangs.end() || gang->second.models.empty()) {
        showNotification("No gang model to spawn");
        return;
    }
    Vector3 pos = coords(player);
    float heading = ENTITY::GET_ENTITY_HEADING(player);
    Vector3 spot = vec(pos.x - std::sin(heading) * 3.5f, pos.y + std::cos(heading) * 3.5f, pos.z);
    Ped ped;
    uint64_t model = gang->second.models[0];
    if (!spawnStreetPed(model, gang->second.fallback, spot, &ped)) {
        spot = vec(pos.x + 2.5f, pos.y + 2.5f, pos.z);
        if (!spawnStreetPed(model, gang->second.fallback, spot, &ped)) {
            logf("crack head spawn failed");
            showNotification("Could not spawn a crack head here");
            return;
        }
    }
    ENTITY::SET_ENTITY_ALPHA(ped, 255, FALSE);
    enroll(ped, gang->second.group, true);
    holdHigh(ped);
    g_debugHigh.push_back(ped);
    logf("spawned a crack head near the player");
    showNotification("Crack head spawned nearby");
}
#endif
