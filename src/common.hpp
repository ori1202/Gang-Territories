// Shared types and functions for the gang territories plugin.
#pragma once

#include <windows.h>

#include <cstdint>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "main.h"
#include "natives.h"

constexpr uint32_t PLAYER_GROUP = 0x6F0783F5;
constexpr int REL_LIKE = 1;
constexpr int REL_HATE = 5;
constexpr int COMBAT_FLAGS = 0;
constexpr int COMBAT_THREAT = 16;
constexpr int STRENGTH_MAX = 255;

struct Balance {
    float hornRange = 22.f;
    float crewFightRange = 55.f;
    float recruitRange = 8.f;
    int gangAreaMin = 21;
    float provokeStart = 2.1f;
    float provokeDecayMs = 2000.f;
    float waveGapMs = 4000.f;
    float leaveWarnMs = 10000.f;
    float leaveFailMs = 30000.f;
    float leavePad = 50.f;
    float waveNear = 45.f;
    int waveIgnore = 1;
    float waveTake = 0.3f;
    float defendArrive = 70.f;
    int playerCap = 55;
    int enemyAttackMin = 20;
    int playerNeighborMin = 16;
    int respectWin = 45;
    int respectLoseDefense = 30;
    int recruitDeathRespect = 5;
    int strengthSnap = 4;
    int defendGain = 30;
    int defendSuccess = 10;
    int killStrength = 5;
    int defenders = 3;
    int recruitNeedRespect = 1;
    int recruitMax = 7;
    int incomeBase = 50;
    float incomeEvery = 20.f;
    float attackMinMs = 90000.f;
    float attackMaxMs = 180000.f;
    float spawnRange = 220.f;
    float despawnRange = 280.f;
    float startRespect = 20.f;
    float claimHoldMs = 20000.f;
};

enum class Offense { None, Pre1, Wave1, Pre2, Wave2, Pre3, Wave3, Claim };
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
    uint64_t fallback = 0;
    std::vector<uint32_t> weapons;
};

struct Zone {
    std::string id, infoId, name;
    bool warEligible = true;
    int defenders = 3;
    std::map<std::string, int> strength;
    std::vector<Part> parts;
    int volume = 0;
    int blip = 0;
    int badge = 0;
    bool active = false;
    bool pulse = false;
    bool spawned = false;
    std::string shown;
    std::vector<Ped> peds;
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
    float neighborDist = 80.f;
    float attackMinMs = 90000.f;
    float attackMaxMs = 180000.f;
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
extern std::vector<Ped> g_wave;
extern std::vector<Ped> g_recruits;
extern std::map<uint64_t, bool> g_counted;
extern std::map<uint64_t, std::string> g_hurt;
extern Offense g_offense;
extern Defense g_defense;
extern int g_fight;
extern std::string g_attacker;
extern float g_provocation;
extern int g_ferocity;
extern float g_difficulty;
extern float g_waveWait;
extern float g_leaveMs;
extern bool g_leaveWarned;
extern float g_nextAttackMs;
extern float g_fightTimerMs;
extern float g_claimMs;
extern float g_respect;
extern int g_cash;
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

int strengthOf(const Zone& z, const std::string& gang);
int strengthSum(const Zone& z);
int playerStrength(const Zone& z);
int enemyStrength(const Zone& z);
bool playerControls(const Zone& z);
std::string dominant(const Zone& z);
std::string leadingGang(const Zone& z);
std::string strongestRival(const Zone& z);
int zonesHeld(const std::string& gang);
int clampByte(int n);
int playerGain(Zone& z, float removeMult);
void enemyGain(Zone& z, const std::string& gang, int amount);
void defendSuccess(Zone& z);
void recompute();
std::string gangLabel(const std::string& id);

uint32_t weaponHash(const std::string& name);
uint32_t waveWeapon(int ferocity, int index);
uint32_t defendWeapon(int index);
int respectTier();
int zoneCarCount();
int zoneBikeCount();
uint32_t respectWeapon(int index);

Ped me();
bool exists(const Ped& p);
bool killed(const Ped& p);
Vector3 coords(const Ped& p);
Vector3 vec(float x, float y, float z);
float dist2(float ax, float ay, float bx, float by);
void deletePed(Ped p);
void deleteVehicle(Vehicle v);
void enroll(Ped p, uint32_t group, bool friendly);
void arm(Ped p, uint32_t weapon, int accuracy);
void attack(Ped p, Ped player, uint32_t group);
void fightGang(Ped p, Ped target);
void holdPolice(bool on);
void tickCombat(Ped player, int current);
void tickPolice(Ped player, int current);
bool pressingHorn(Ped player);
Vehicle playerVehicle(Ped player);
bool inVehicle(Ped p);
void resetCrew();
bool worldBusy();
bool worldLost();
void forgetWorld();
void resetBalance();
void applyBalance();
void dropEnemyMark(Ped p);
void clearEnemyMarks();
void tickEnemyMarks();
#ifdef GT_DEV
void tickDebug();
void loadBalance();
void saveBalance();
#endif

bool contains(const Zone& z, const Vector3& p);
bool inFight(const Zone& z, const Vector3& p);
float zoneGap(const Zone& a, const Zone& b);
int smallestZone(const Vector3& p);
Vector3 zoneCenter(const Zone& z);
float zoneRadius(const Zone& z);

void removeBlip(int& blip);
void logColor(const Zone& z);
void showZone(Zone& z);
void refreshMaps();
void setupMapLooks();
void drawHud(int here);
void drawZones();
void cleanupWorld();

bool loadData();
void loadSave();
void saveNow();

void clearZonePeds(Zone& z);
void spawnAmbient(Zone& z);
void spawnWave(bool defend);
void releaseWave();
void tickPop(const Vector3& pos);

void tickOffense(Ped player, const Vector3& pos, float dtMs);
void tickDefense(Ped player, const Vector3& pos, float dtMs);
void scanKills(Ped player, int current);

int recruitCap();
void tickRecruit(Ped player, int current);
void tickIncome(float dt);
