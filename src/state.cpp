#include "common.hpp"

#include <algorithm>

FILE* g_log = nullptr;
std::wstring g_dir;
std::mt19937 g_rng{std::random_device{}()};
Config g_cfg;
Balance g_bal;

void resetBalance() { g_bal = Balance{}; }

void applyBalance() {
    if (g_bal.waveGapMs < 10000.f) g_bal.waveGapMs = 10000.f;
    g_cfg.incomeBase = g_bal.incomeBase;
    g_cfg.incomeEvery = g_bal.incomeEvery;
    g_cfg.attackMinMs = g_bal.attackMinMs;
    g_cfg.attackMaxMs = g_bal.attackMaxMs;
    g_cfg.spawnRange = g_bal.spawnRange;
    g_cfg.despawnRange = g_bal.despawnRange;
    for (Zone& z : g_zones) z.defenders = std::max(1, g_bal.defenders);
}
std::map<std::string, Gang> g_gangs;
std::vector<Zone> g_zones;
std::vector<int> g_volumes;
std::vector<WaveMember> g_wave;
std::vector<Ped> g_recruits;

Offense g_offense = Offense::None;
Defense g_defense = Defense::None;
int g_fight = -1;
std::string g_attacker;
int g_ferocity = 0;
int g_pending = 0;
int g_waveNumber = 0;
float g_waveWait = 0;
float g_leaveMs = 0;
bool g_leaveWarned = false;
float g_nextAttackMs = 0;
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Leave gang territories unengaged until the player joins in. 2027-01-01.
bool g_engaged = false;
// LLM PROMPT [end]
float g_fightTimerMs = 0;
float g_respect = 20.f;
int g_cash = 0;
int g_homeCash = 0;
uint64_t g_cashWaitUntil = 0;
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Start the stash supply cooldown empty. 2027-01-01.
uint64_t g_supplyWaitUntil = 0;
// LLM PROMPT [end]
float g_territoryPct = 0;
std::map<std::string, int> g_zoneCounts;
float g_incomeAccum = 0;
float g_saveAccum = 0;
float g_checkAccum = 0;
bool g_dirty = false;
bool g_ready = false;
int g_savedWanted = -1;
bool g_combatLogged = false;
