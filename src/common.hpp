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
constexpr int PLAYER_CAP = 55;
constexpr int ENEMY_ATTACK_MIN = 20;
constexpr int PLAYER_NEIGHBOR_MIN = 16;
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
};

struct Config {
    bool gangsActive = true;
    std::string playerGang = "SAN4SAN";
    std::vector<std::string> playerMembers;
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

extern FILE* g_log;
extern std::wstring g_dir;
extern std::mt19937 g_rng;
extern Config g_cfg;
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

Ped me();
bool exists(const Ped& p);
bool killed(const Ped& p);
Vector3 coords(const Ped& p);
Vector3 vec(float x, float y, float z);
float dist2(float ax, float ay, float bx, float by);
void deletePed(Ped p);
void enroll(Ped p, uint32_t group, bool friendly);
void arm(Ped p, uint32_t weapon, int accuracy);
void attack(Ped p, Ped player, uint32_t group);
void holdPolice(bool on);
void tickCombat(Ped player, int current);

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
