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
    int wantedAtFirst = -1;
    void expire(uint32_t now);
    bool record(const std::string& owner, uint32_t now);
};

int density(int strength);
const char* densityLabel(int tier);
int waveSize(int wave);
uint32_t waveWeapon(int tier, int wave, int index);
uint32_t defendWeapon(int index);
bool waveCleared(int living, int nearby, int pending, int allowedStrays);

enum class Recover { None, Redraw, Forget };
// Missing blips or a timer jump are not a save load while our gang is still alive.
Recover recoverWorld(bool timerJump, bool blipsGone, bool populated);
}  // namespace gt
