#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace gt {
constexpr uint32_t killWindowMs = 300000;
constexpr int requiredKills = 3;
constexpr float defenseMs = 300000.f;
constexpr float missionGraceMs = 300000.f;
constexpr int attackCars = 3;
constexpr int minAttackers = 8, maxAttackers = 12;
constexpr int waves = 3;
constexpr float expandSearchMs = 3000.f;
constexpr float spawnStallMs = 20000.f;
constexpr float recoverStrandedMs = 12000.f;
constexpr float maxPedHeightDelta = 2.f; // meters above or below the player
constexpr float patrolMs = 240000.f;
constexpr float largeRadius = 115.f;
constexpr float driveByRange = 35.f;

struct KillWindow {
    std::string gang;
    std::vector<uint32_t> times;
    void expire(uint32_t now);
    bool record(const std::string& owner, uint32_t now);
};

int density(int strength);
const char* densityLabel(int tier);
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Size each war wave from the zone defense tier. 2027-01-01.
int waveSize(int tier, int wave);
// LLM PROMPT [end]
uint32_t waveWeapon(int tier, int wave, int index);
uint32_t defendWeapon(int index);
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Price the Jason's House stash supplies. 2027-01-01.
int stashPrice();
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Price the supplies carried by a gang patrol. 2027-01-01.
int patrolSupply();
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Give each gang a stable start in the existing car list. 2027-01-01.
int gangCarOffset(const std::string& gang);
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Street gangs keep the zone bike and organizations do not. 2027-01-01.
bool gangUsesBike(const std::string& kind);
// LLM PROMPT [end]
// LLM PROMPT [end]
// LLM PROMPT [end]
// LLM PROMPT [end]
bool waveCleared(int living, int nearby, int pending, int allowedStrays);

enum class Recover { None, Redraw, Forget };
// Missing blips or a timer jump are not a save load while our gang is still alive.
Recover recoverWorld(bool timerJump, bool blipsGone, bool populated);
}  // namespace gt
