// Run from the repo root with bash tests/run.sh. Mock just the ViceHook boundary.
#include "common.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>

static Ped player{1, 0};
static bool arrested, visible, occupied, policeCapped;
static Vehicle playerCar{};
static Ped driver{};
static std::set<uint64_t> riding;
static std::map<uint64_t, uint64_t> killers;
static bool alternatingObstacles, collisionLoaded = true;
static int checks, collisionRequests;
static float playerZ, groundHeight, probeZ, snapHeight;
static bool indoorSpot, indoorPed, roofAtAnchor;
static int rejected;
static std::map<uint64_t, Vector3> positions;
static uint64_t clockMs = 1000, nextPed = 100, id, args[16];
static int cells, cars;
static std::set<uint64_t> dead;
static std::set<uint64_t> downed, blocked, shooting;
static int regrouped;
static std::vector<Vector3> spawns;
static std::vector<uint32_t> guns;
void nativeInit(uint64_t hash) { id = hash; cells = 0; }
void nativePush64(uint64_t cell) { args[cells++] = cell; }
uint64_t* nativeCall() {
    static uint64_t result[2];
    result[0] = result[1] = 0;
    switch (id) {
        case 0x18AFB44582A4E077: result[0] = dead.count(args[0]); break;
        case 0x436EF97A8B1AA64C: result[0] = arrested; break;
        case 0xBA0129776F5F60C5: break;
        case 0x4C80A64DFE011982: result[0] = !riding.count(args[0]) && !dead.count(args[0]); break;
        case 0x147B8D736C3749B2: result[0] = killers.count(args[0]) ? killers.at(args[0]) : player.a; break;
        case 0x9C8175D8D69C4A3E: result[0] = driver.a; break;
        case 0x05D67639D16BE4A0: result[0] = visible; break;
        case 0x805BFB3500369134: result[0] = 1; break;
        case 0x272487E09EC3EA2A: result[0] = visible; break;
        case 0xD2DC5E5303200848: result[0] = !blocked.count(args[2]); break;
        case 0x32F80E5ECB9E97D7: result[0] = shooting.count(args[0]); break;
        case 0xF9F5FD94F97BC258:
            std::memcpy(&positions[args[0]], args + 2, sizeof(Vector3));
            ++regrouped;
            break;
        case 0xEC63BA54940423B9: result[0] = collisionLoaded; break;
        case 0x9D5FCC36F5C8DF0E: ++collisionRequests; break;
        case 0xA3B96F8F322C9361: result[0] = indoorSpot ? 123 : 0; break;
        case 0xA89B909E4BE89767: result[0] = indoorPed ? 123 : 0; break;
        case 0xA6086093FE83E4CE: result[0] = args[0] == 123; break;
        case 0xBC7CEFEA7DA35C12: result[0] = occupied || (alternatingObstacles && ++checks % 2); break;
        case 0x37B27ED0E86B4B03: break;
        case 0xB050D415E44AFE9D: result[0] = 255; break;
        case 0xE2618458F20896D4: break;
        case 0x6188D2D66A786EC4: positions[args[0]].z += snapHeight; break;
        default: assert(false);
    }
    return result;
}
void showNotification(const char*) {}
void queueSubtitle(const char*) {}
int recruitCap() { return 3; }
void logf(const char*, ...) {}
void dropEnemyMark(Ped) {}
void deletePed(Ped p) { positions.erase(p.a); ++rejected; }
void enroll(Ped, uint32_t, bool) {}
void holdPolice(bool cap) { policeCapped = cap; }
void tryPatrol() {}
void spawnInvasionCars() { cars = gt::attackCars; }
void clearInvasionCars() { cars = 0; }
bool exists(const Ped& p) { return p.valid(); }
bool killed(const Ped& p) { return !exists(p) || dead.count(p.a) || downed.count(p.a); }
void attack(Ped, Ped, uint32_t) {}
bool inVehicle(Ped p) { return riding.count(p.a); }
Vehicle playerVehicle(Ped) { return playerCar; }
Ped me() { return player; }
Vector3 coords(const Ped& p) { return p == player ? Vector3{0,0,playerZ} : positions[p.a]; }
Vector3 vec(float x, float y, float z) { return {x, y, z}; }
float dist2(float x, float y, float a, float b) { return (x-a)*(x-a) + (y-b)*(y-b); }
uint64_t nowMs() { return clockMs; }
bool groundZ(float x, float y, float fromZ, float* z) {
    probeZ = fromZ;
    *z = groundHeight + (roofAtAnchor && std::hypot(x, y) < 8.f ? 5.f : 0.f);
    return true;
}
bool inWater(float, float, float) { return false; }
bool spawnOne(uint64_t model, uint64_t, Vector3 p, Ped* out) {
    if (model == 404) return false;
    spawns.push_back(p);
    *out = {nextPed++, 0};
    positions[out->a] = p;
    return true;
}
void arm(Ped, uint32_t gun, int) { guns.push_back(gun); }
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Stub the idle-rival peace reset for the host war tests. 2027-01-01.
void calmIdleRivals() {}
// LLM PROMPT [end]

static Zone turf(float x, const char* owner, int strength) {
    Zone z;
    z.parts.push_back({x, 0, 0, 0, 100, 100, 60});
    z.strength[owner] = strength;
    return z;
}

static void testPlacement() {
    Zone zone = turf(0, "PTT", 40);
    zone.parts[0].z = 4; // the player is not at the configured anchor height
    playerZ = 10;
    Vector3 spot{};
    bool requested = false;
    groundHeight = 14;
    assert(!streetSpot(zone, playerZ, spot, requested) && probeZ == 50);
    groundHeight = 6;
    assert(!streetSpot(zone, playerZ, spot, requested));
    groundHeight = 9.1f;
    indoorSpot = true;
    assert(!streetSpot(zone, playerZ, spot, requested));
    indoorSpot = false;
    roofAtAnchor = true;
    g_cfg.spawnOffsets = {{0, 0}};
    assert(ambientSpot(zone, {35, 0, playerZ}, 0, spot));
    assert(std::hypot(spot.x, spot.y) >= 8 && std::fabs(spot.z-playerZ) < .01f);
    Ped p;
    snapHeight = 4;
    assert(!spawnStreetPed(1, 0, spot, &p));
    snapHeight = 0;
    indoorPed = true;
    assert(!spawnStreetPed(1, 0, spot, &p));
    assert(rejected == 2 && positions.empty());
    indoorPed = roofAtAnchor = false;
    groundHeight = playerZ = 0;
    spawns.clear();
}

int main() {
    testPlacement();
    gt::KillWindow window;
    assert(!window.record("A", 0) && !window.record("A", 100));
    assert(!window.record("A", 300000) && window.record("A", 300099));
    assert(!window.record("B", 300100));
    assert(gt::waveCleared(1, 0, 0, 1) && !gt::waveCleared(1, 1, 0, 1));
    assert(!gt::waveCleared(2, 0, 0, 2) && !gt::waveCleared(0, 0, 1, 1));
    assert(gt::density(29) == 0 && gt::density(30) == 1 && gt::density(50) == 2);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Check stash price and the respect cost that keeps the current tier. 2027-01-01.
    assert(gt::stashPrice() == 250);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Check the patrol supply payout. 2027-01-01.
    assert(gt::patrolSupply() == 150);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Check that gangs start on different existing cars. 2027-01-01.
    assert(gt::gangCarOffset("PTT") != gt::gangCarOffset("SAN4SAN"));
    assert(gt::gangCarOffset("SAN4SAN") == gt::gangCarOffset("SAN4SAN"));
    assert(gt::gangCarOffset("NO_SUCH_GANG") == 0);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Check that organizations do not use the street bike. 2027-01-01.
    assert(gt::gangUsesBike("street"));
    assert(!gt::gangUsesBike("organization"));
    // LLM PROMPT [end]
    // LLM PROMPT [end]
    // LLM PROMPT [end]
    g_respect = 20.f;
    assert(stashRespectCost() == 0);
    g_respect = 25.f;
    assert(stashRespectCost() == 5);
    g_respect = 40.f;
    assert(stashRespectCost() == 0);
    g_respect = 45.f;
    assert(stashRespectCost() == 5);
    g_respect = 20.f;
    // LLM PROMPT [end]
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Check wave sizes for light, moderate, and heavy turf. 2027-01-01.
    assert(gt::waveSize(0, 1) == 8 && gt::waveSize(0, 2) == 8 && gt::waveSize(0, 3) == 8);
    assert(gt::waveSize(1, 1) == 8 && gt::waveSize(1, 2) == 10 && gt::waveSize(1, 3) == 10);
    assert(gt::waveSize(2, 1) == 8 && gt::waveSize(2, 2) == 10 && gt::waveSize(2, 3) == 12);
    // LLM PROMPT [end]
    const uint32_t bat = weaponHash("BAT"), pistol = weaponHash("PISTOL");
    const uint32_t micro = weaponHash("MICRO_SMG"), smg = weaponHash("SMG"), rifle = weaponHash("AK47");
    for (int d = 0; d < 3; ++d) {
        int bats = 0, pistols = 0, micros = 0, smgs = 0, rifles = 0;
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Roll first-wave weapons across the tiered wave size. 2027-01-01.
        for (int i = 0; i < gt::waveSize(d, 1); ++i) {
        // LLM PROMPT [end]
            uint32_t gun = gt::waveWeapon(d, 1, i);
            bats += gun == bat;
            pistols += gun == pistol;
            micros += gun == micro;
            smgs += gun == smg;
        }
        assert(bats && pistols && micros);
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Check later-wave weapons against the tiered wave sizes. 2027-01-01.
        assert(d < 2 ? smgs == 0 : smgs > 0 && smgs < gt::waveSize(d, 1) / 2);
        for (int i = 0; i < gt::waveSize(d, 2); ++i) {
        // LLM PROMPT [end]
            uint32_t gun = gt::waveWeapon(d, 2, i);
            if (d == 0) assert(gun == micro);
            else assert(gun == smg || gun == rifle);
        }
        smgs = rifles = 0;
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Roll last-wave weapons across the tiered wave size. 2027-01-01.
        for (int i = 0; i < gt::waveSize(d, 3); ++i) {
        // LLM PROMPT [end]
            uint32_t gun = gt::waveWeapon(d, 3, i);
            smgs += gun == smg;
            rifles += gun == rifle;
        }
        assert(smgs > 0 && rifles > smgs);
    }

    g_rng.seed(3);
    g_gangs["PTT"].models.push_back(1);
    g_gangs["SAN4SAN"].models.push_back(1);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Check stable gang names and the street weapon mix. 2027-01-01.
    g_gangs["SAN4SAN"].tag = "S4";
    g_gangs["PTT"].tag = "PT";
    g_gangs["SAN4SAN"].weapons = {0xA0F6D6A7, 0x63701876};
    std::string named = memberLabel("SAN4SAN", 3);
    assert(named == memberLabel("SAN4SAN", 3));
    assert(named.find("[S4]") != std::string::npos);
    assert(memberLabel("PTT", 3).find("[PT]") != std::string::npos);
    assert(memberLabel("SAN4SAN", 3) != memberLabel("SAN4SAN", 4));
    g_respect = 20.f;
    assert(streetWeapon("SAN4SAN", 0) == 0xA0F6D6A7);
    assert(streetWeapon("SAN4SAN", 1) == respectWeapon(1));
    // LLM PROMPT [end]
    g_zones = {turf(0, "SAN4SAN", 100), turf(250, "PTT", 10)};
    auto& home = g_zones[0];
    auto& rival = g_zones[1];
    Vector3 outside{250}, inside{};
    tickDefense(player, outside, 1);
    assert(g_fight == -1); // too far
    rival.parts[0].x = 170;
    assert(zoneGap(home, rival) == 70);
    Zone rotated = turf(0, "PTT", 10);
    rotated.parts[0] = {0,0,0,90,100,20,60};
    assert(contains(rotated, {0,40}) && !contains(rotated, {40,0}));
    assert(std::fabs(zoneGap(rotated, rival) - 110) < .01f);
    g_respect = 50;
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Check that rival attacks wait until the player engages. 2027-01-01.
    g_engaged = false;
    g_nextAttackMs = 1;
    tickDefense(player, outside, 1);
    assert(g_fight == -1); // rival attacks wait until the player engages
    g_engaged = true;
    tickDefense(player, outside, 1);
    // LLM PROMPT [end]
    assert(g_fight == 0 && g_wave.empty() && cars == 0 && home.pulse);
    arrested = true;
    tickDefense(player, inside, 1);
    assert(g_fight == -1 && g_respect == 50 && playerControls(home));
    arrested = false;
    g_nextAttackMs = 1;
    tickDefense(player, outside, 1);
    tickDefense(player, outside, 299999);
    assert(g_fight == 0 && cars == 0);
    tickDefense(player, outside, 1);
    assert(dominant(home) == "PTT" && g_respect == 20 && !home.pulse);
    home = turf(0, "SAN4SAN", 50);
    g_nextAttackMs = 1;
    tickDefense(player, outside, 1);
    tickDefense(player, inside, 10000);
    assert(g_fightTimerMs == 290000 && cars == 3 && g_wave.size() >= 8 && g_wave.size() <= 12);
    assert(guns.front() == weaponHash("SHOTGUN"));
    dead.insert(player.a);
    tickDefense(player, inside, 1);
    assert(g_fight == -1 && g_respect == 0 && !playerControls(home) && !policeCapped);
    dead.clear();
    rival = turf(170, "SAN4SAN", 10);
    // Shooting vehicle occupants never counts, even if one is ejected on death.
    home.peds = {{{3}}, {{4}}, {{5}}};
    riding = {3,4,5};
    scanKills(player, 0, 90);
    dead = {3,4,5};
    riding.erase(3);
    scanKills(player, 0, 100);
    assert(home.kills.times.empty());
    // A passenger's shots count, but their driver's kills and other NPC kills don't.
    playerCar = {900};
    driver = {2};
    riding = {player.a};
    home.peds = {{{6}}, {{7}}, {{8}}, {{9}}, {{99}}};
    killers = {{9, playerCar.a}, {99, 2}};
    scanKills(player, 0, 150);
    dead.insert({6,7,9,99});
    scanKills(player, 0, 200);
    assert(home.kills.times.size() == 2 && g_fight == -1);
    // A gang member's kill counts when that member is close to the player.
    g_recruits = {Ped{50, 0}};
    positions[50] = {4, 0, playerZ};
    home.peds.push_back({{10}});
    killers[10] = 50;
    scanKills(player, 0, 210);
    dead.insert(10);
    scanKills(player, 0, 220);
    assert(g_waveNumber == 1 && g_ferocity == 2 && policeCapped && g_fight == 0);
    g_recruits.clear();
    riding.clear();
    playerCar = {};
    spawns.clear();
    guns.clear();
    visible = true;
    tickOffense(player, inside, 4000);
    assert(g_wave.empty() && g_pending == 8);
    clockMs += 600;
    visible = false;
    occupied = true;
    tickOffense(player, inside, 6000);
    assert(g_wave.empty() && !playerControls(home));
    occupied = false;
    auto advance = [&](int ms) {
        clockMs += ms;
        tickOffense(player, inside, float(ms));
    };
    auto defeatGroup = [&]() {
        for (const auto& member : g_wave) dead.insert(member.ped.a);
        advance(10);
    };
    groundHeight = 4;
    advance(500);
    assert(g_wave.empty() && g_pending == 8); // even after the visible-spawn fallback
    groundHeight = 0;
    indoorSpot = true;
    advance(500);
    assert(g_wave.empty() && g_pending == 8);
    indoorSpot = false;
    advance(500);
    assert(g_wave.size() == 8);
    // Five dead and three downed: combat and blips already exclude all eight.
    for (size_t i = 0; i < g_wave.size(); ++i)
        (i < 5 ? dead : downed).insert(g_wave[i].ped.a);
    advance(10);
    assert(g_waveNumber == 2 && !playerControls(home));
    advance(9999);
    assert(g_offense == Offense::Waiting && g_wave.empty());
    // No contiguous formation fits. One model also never streams.
    alternatingObstacles = true;
    g_gangs["PTT"].models = {404, 1};
    advance(1);
    assert(g_offense == Offense::Fighting && g_wave.size() == 5 && g_pending == 5);
    defeatGroup();
    assert(g_waveNumber == 2 && g_wave.empty() && g_pending == 5);
    for (int i = 0; i < 6 && g_pending; ++i) advance(500);
    assert(g_wave.size() == 5 && g_pending == 0 && spawns.size() == 18);
    for (int i = 0; i < 10; ++i) assert(guns[8+i] == gt::waveWeapon(2, 2, i));
    defeatGroup();
    assert(g_waveNumber == 3 && !playerControls(home));
    alternatingObstacles = false;
    g_gangs["PTT"].models = {1};
    collisionLoaded = false;
    advance(10000);
    assert(collisionRequests && g_wave.empty() && g_pending == 12);
    collisionLoaded = true;
    visible = true;
    advance(3000);
    assert(g_wave.size() == 12 && spawns.size() == 30);
    // Three real survivors: only the stationary, obstructed one should move.
    for (size_t i = 3; i < g_wave.size(); ++i) dead.insert(g_wave[i].ped.a);
    visible = false;
    const auto stuck = g_wave[0].ped.a;
    const auto firing = g_wave[1].ped.a;
    blocked = {stuck, firing};
    shooting = {firing};
    for (int i = 0; i < 11; ++i) advance(1000);
    assert(regrouped == 0 && g_wave.size() == 3);
    advance(1000);
    assert(regrouped == 1 && g_wave.size() == 3 && g_wave[0].ped.a == stuck);
    assert(g_wave[0].strandedMs == 0 && contains(home, positions[stuck]));
    assert(spawns.size() == 30 && !playerControls(home));
    defeatGroup();
    assert(playerControls(home) && !policeCapped && g_respect == 45 && g_fight == -1);
    for (auto p : spawns) assert(contains(home,p) && std::hypot(p.x,p.y) < 36);
    tickDefense(player, inside, 500000);
    assert(g_fight == -1); // entire map owned
    // A permanently blocked area must not hang the war or award a free win.
    home = turf(0, "PTT", 20);
    home.peds = {{{3}}, {{4}}, {{5}}};
    driver = player;
    playerCar = {900};
    riding = {player.a};
    killers[3] = playerCar.a;
    scanKills(player, 0, 500000);
    assert(g_waveNumber == 1 && policeCapped);
    occupied = true;
    advance(10000);
    advance(20000);
    assert(g_fight == -1 && !policeCapped && !playerControls(home) && g_respect == 45);
    assert(gt::recoverWorld(false, false, true) == gt::Recover::None);
    assert(gt::recoverWorld(true, false, true) == gt::Recover::None);
    assert(gt::recoverWorld(false, true, true) == gt::Recover::Redraw);
    assert(gt::recoverWorld(true, true, true) == gt::Recover::Redraw);
    assert(gt::recoverWorld(true, false, false) == gt::Recover::Forget);
    assert(gt::recoverWorld(false, true, false) == gt::Recover::Forget);
    puts("Gang Territories: rules and encounter tests passed");
}
