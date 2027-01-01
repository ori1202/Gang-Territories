// Shared types and functions for the gang territories plugin.
#pragma once

#include <windows.h>

#include <cstdint>
#include "grid.hpp"
#include "rules.hpp"
#include <map>
#include <random>
#include <string>
#include <vector>

#include "main.h"
#include "natives.h"

constexpr uint32_t PLAYER_GROUP = 0x6F0783F5;
constexpr int REL_LIKE = 1;
constexpr int REL_IGNORE = 3;
constexpr int REL_HATE = 5;
constexpr int COMBAT_FLAGS = 0;
constexpr int COMBAT_THREAT = 16;
constexpr int STRENGTH_MAX = 255;

struct Balance {
    float hornRange = 22.f;
    float crewFightRange = 55.f;
    float recruitRange = 8.f;
    int gangAreaMin = 1;
    float waveGapMs = 10000.f;
    float leaveWarnMs = 10000.f;
    float leaveFailMs = 30000.f;
    float leavePad = 50.f;
    float waveNear = 45.f;
    int waveIgnore = 1;
    int playerCap = 55;
    int respectWin = 45;
    int respectLoseDefense = 30;
    int recruitDeathRespect = 5;
    int defendSuccess = 10;
    int defenders = 3;
    int recruitNeedRespect = 1;
    int recruitMax = 3;
    int incomeBase = 50;
    float incomeEvery = 20.f;
    float attackMinMs = 1800000.f;
    float attackMaxMs = 3000000.f;
    float spawnRange = 220.f;
    float despawnRange = 280.f;
    float startRespect = 20.f;
};

enum class Offense { None, Waiting, Fighting };
enum class Defense { None, Notified, Fighting };

struct Part {
    float x, y, z, rot, sx, sy, sz;
};

struct Gang {
    std::string id, name, kind, circle, tag;
    uint32_t group = 0;
    uint32_t badge = 0xA9B0BA;
    int color[3] = {255, 255, 255};
    std::vector<uint64_t> models;
    std::vector<std::string> modelNames;
    uint64_t fallback = 0;
    std::string fallbackName;
    std::vector<uint32_t> weapons;
};

struct TurfMember {
    Ped ped;
    bool onFoot = true; // street spawn; updated while alive, before death/ejection
    bool high = false; // high on crack; cannot be recruited
    int squad = -1;
    bool leader = false;
};

struct Zone {
    std::string id, infoId, name;
    bool warEligible = true;
    int defenders = 3;
    int memberWant = 0;
    std::vector<int> squadPlan;
    uint64_t walkAt = 0;
    std::map<std::string, int> strength;
    std::vector<Part> parts; // boxes built from the zone polygon and kept for play
    std::vector<GridPoint> polygon;
    std::vector<GridPoint> carPoly;
    float zoneZ = 0, zoneH = 60;
    float rotOffset = 0, block = 40;
    int seed = 0;
    int volume = 0;
    int blip = 0;
    std::vector<int> layers;
    gt::KillWindow kills;
    uint64_t refillAt = 0;
    int carDay = -1;
    int badge = 0;
    bool active = false;
    bool pulse = false;
    bool provoked = false;
    bool spawned = false;
    std::string shown;
    std::vector<TurfMember> peds;
    std::vector<Vehicle> cars;
    Vehicle bike;
    int armedTier = -1;
    uint64_t carFixAt = 0;
    std::string heldBy;
};

struct Config {
    bool gangsActive = true;
    std::string playerGang = "SAN4SAN";
    std::vector<std::string> playerMembers;
    float zoneCheck = 0.5f;
    float spawnRange = 220.f;
    float despawnRange = 280.f;
    float neighborDist = 90.f;
    float attackMinMs = 1800000.f;
    float attackMaxMs = 3000000.f;
    float incomeEvery = 20.f;
    int incomeBase = 50;
    std::vector<std::pair<float, float>> spawnOffsets;
};

extern FILE* g_log;
extern std::wstring g_dir;
extern std::mt19937 g_rng;
extern Config g_cfg;
extern Balance g_bal;
extern std::map<std::string, Gang> g_gangs;
extern std::vector<Zone> g_zones;
extern std::vector<int> g_volumes;
struct WaveMember {
    Ped ped;
    Vector3 lastPosition;
    float checkMs = 0;
    float strandedMs = 0;
    uint32_t weapon = 0;
    uint64_t rearmAt = 0;
};
extern std::vector<WaveMember> g_wave;
extern std::vector<Ped> g_recruits;
extern Offense g_offense;
extern Defense g_defense;
extern int g_fight;
extern std::string g_attacker;
extern int g_ferocity;
extern int g_pending;
extern int g_waveNumber;
extern float g_waveWait;
extern float g_leaveMs;
extern bool g_leaveWarned;
extern float g_nextAttackMs;
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Track whether the player has engaged gang territories. 2027-01-01.
extern bool g_engaged;
// LLM PROMPT [end]
extern float g_fightTimerMs;
extern float g_respect;
extern int g_cash;
extern int g_homeCash;
extern uint64_t g_cashWaitUntil;
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Remember the stash supply cooldown. 2027-01-01.
extern uint64_t g_supplyWaitUntil;
// LLM PROMPT [end]
extern float g_territoryPct;
extern std::map<std::string, int> g_zoneCounts;
extern float g_incomeAccum;
extern float g_saveAccum;
extern float g_checkAccum;
extern bool g_dirty;
extern bool g_ready;
extern int g_savedWanted;
extern bool g_combatLogged;

uint64_t nowMs();
void logf(const char* fmt, ...);
uint32_t joaat(const char* s);
uint64_t modelKey(const std::string& name);
std::string readFile(const std::wstring& path);
bool writeFile(const std::wstring& path, const std::string& text);
const char* embeddedTerritories();

int strengthOf(const Zone& z, const std::string& gang);
int strengthSum(const Zone& z);
int playerStrength(const Zone& z);
int enemyStrength(const Zone& z);
bool playerControls(const Zone& z);
std::string dominant(const Zone& z);
std::string leadingGang(const Zone& z);
int zonesHeld(const std::string& gang);
int clampByte(int n);
void defendSuccess(Zone& z);
void recompute();
std::string gangLabel(const std::string& id);

uint32_t weaponHash(const std::string& name);
int respectTier();
int zoneCarCount();
int zoneBikeCount();
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Declare the zone bike check for street gangs. 2027-01-01.
bool zoneWantsBike(const std::string& owner);
// LLM PROMPT [end]
uint32_t respectWeapon(int index);
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Declare gang member names and street weapons. 2027-01-01.
std::string memberLabel(const std::string& gangId, uint64_t key);
uint32_t streetWeapon(const std::string& gangId, int index);
// LLM PROMPT [end]
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Declare the respect cost of a stash purchase. 2027-01-01.
int stashRespectCost();
// LLM PROMPT [end]

Ped me();
bool exists(const Ped& p);
bool killed(const Ped& p);
Vector3 coords(const Ped& p);
Vector3 vec(float x, float y, float z);
float dist2(float ax, float ay, float bx, float by);
void deletePed(Ped p);
void deleteVehicle(Vehicle v);
void enroll(Ped p, uint32_t group, bool friendly);
void holdPeace(Ped p, uint32_t group);
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Declare the return to peace for rival gangs that are not fighting. 2027-01-01.
void calmIdleRivals();
// LLM PROMPT [end]
bool grantGun(Ped p, uint32_t weapon, bool equip);
void clearWeaponRequests();
void arm(Ped p, uint32_t weapon, int accuracy);
void holdWeapon(Ped p, uint32_t weapon);
void attack(Ped p, Ped player, uint32_t group);
void fightGang(Ped p, Ped target);
void holdPolice(bool on);
void tickCombat(Ped player, int current);
Ped playerThreat(Ped player);
bool playerGangPed(Ped p);
bool pressingHorn(Ped player);
Vehicle playerVehicle(Ped player);
bool inVehicle(Ped p);
void resetCrew();
bool worldBusy();
bool worldLost();
bool worldStillPopulated();
void rebuildMap();
void forgetWorld();
void resetBalance();
void applyBalance();
void dropEnemyMark(Ped p);
void clearEnemyMarks();
void tickEnemyMarks();
void tickRecruitMarks();
void clearRecruitMarks();
#ifdef GT_DEV
void tickDebug();
void tickGridDebug();
void tickPolyDraw();
void tickCheat();
void holdNoclip();
void loadBalance();
void saveBalance();
bool devMenuOpen();
void polyStamp();
void polyUndo();
void polySave();
void tickPolyName();
void polyCancelName();
bool polyNaming();
void polyTogglePolice();
bool polyPoliceOn();
int polyPointCount();
#endif
bool rebuildZoneGrid(Zone& z);
void writeTrackedBoxes();
std::string gridSeed(const Zone& z);

bool contains(const Zone& z, const Vector3& p);
bool inPolygon(const std::vector<GridPoint>& poly, float x, float y);
bool inCarArea(const Zone& z, float x, float y);
bool inFight(const Zone& z, const Vector3& p);
float zoneGap(const Zone& a, const Zone& b);
int smallestZone(const Vector3& p);
Vector3 zoneCenter(const Zone& z);
float zoneRadius(const Zone& z);

void removeBlip(int& blip);
bool blipHere(int blip);
void logColor(const Zone& z);
void showZone(Zone& z);
void refreshMaps();
void setupMapLooks();
void queueSubtitle(const char* text);
void tickSubtitles();
void drawZones();

bool loadData();
void loadSave();
void saveNow();

bool spawnOne(uint64_t model, uint64_t fallback, Vector3 pos, Ped* out);
bool groundZ(float x, float y, float fromZ, float* z);
bool inWater(float x, float y, float ground);
bool streetSpot(const Zone& zone, float playerZ, Vector3& spot, bool& requested);
bool ambientSpot(const Zone& zone, const Vector3& player, int index, Vector3& spot);
bool validPedLevel(Ped ped, float playerZ);
bool spawnStreetPed(uint64_t model, uint64_t fallback, Vector3 spot, Ped* out);
bool placeCar(Zone& z, int index, const char* model, Vehicle* out, const std::string& owner);
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Pick a gang car from the controlling gang. 2027-01-01.
const char* gangCar(const std::string& owner, int index);
// LLM PROMPT [end]
void unregisterGangCar(Vehicle car);
void registerGangCar(Vehicle car, const std::string& gang, bool bike);
void retireGangCar(Vehicle car, bool despawnMoving = false);
bool nearEventCar(float x, float y);
void clearZonePeds(Zone& z);
void clearDebugHigh();
bool debugHighPed(Ped p);
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Declare the existing Jason's House smoker. 2027-01-01.
Ped houseCrackPed();
// LLM PROMPT [end]
void spawnAmbient(Zone& z, const Vector3& player);
void walkZone(Zone& z);
void tickHouseCrack();
void clearHouseCrack();
#ifdef GT_DEV
void spawnCrackNear();
void togglePedGrid();
void tickPedGrid();
void clearPedGrid();
bool pedGridOn();
void toggleMarkProbe();
void tickMarkProbe();
void clearMarkProbe();
bool markProbeOn();
void setMarkProbeMode(int mode);
void toggleZoneProbe();
void tickZoneProbe();
void clearZoneProbe();
bool zoneProbeOn();
void setZoneProbeMode(int mode);
#endif
void spawnWave(bool defend, const Vector3& pos, bool allowVisible);
bool waveDone(Ped player, const Vector3& pos, int allowedStrays, float dtMs);
void spawnInvasionCars();
void clearInvasionCars();
void tryPatrol();
void tickVehicles(Ped player, const Vector3& pos, float dtMs);
void clearPatrol();
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Declare the patrol crew look check. 2027-01-01.
bool patrolMember(Ped p);
// LLM PROMPT [end]
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Declare the gang that owns the current patrol. 2027-01-01.
std::string patrolGang();
// LLM PROMPT [end]
void forgetVehicles();
void clearPaintCache();
void resetWar();
void pauseGangs();
int zoneDensity(const Zone& z);
void releaseWave();
void tickPop(const Vector3& pos);

void tickOffense(Ped player, const Vector3& pos, float dtMs);
void tickDefense(Ped player, const Vector3& pos, float dtMs);
float rollAttackDelay();
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Mark the territory loop as engaged by the player. 2027-01-01.
void noteEngaged();
// LLM PROMPT [end]
void scanKills(Ped player, int current, uint32_t timer);

int recruitCap();
void tickRecruit(Ped player, int current);
void tickGangLook(Ped player);
void clearGangLook();
void tickIncome(float dt);
void tickHomeCash(Ped player);
void clearHomeCash();
