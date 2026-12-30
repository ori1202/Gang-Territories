#include "common.hpp"

#include <algorithm>
#include <cstdio>

static bool incapacitated(Ped player) {
    return ENTITY::IS_ENTITY_DEAD(player) || TASK::IS_PED_CUFFED(player) || TASK::IS_PED_BEING_ARRESTED(player);
}

float rollAttackDelay() {
    return std::uniform_real_distribution<float>(g_cfg.attackMinMs, std::max(g_cfg.attackMinMs, g_cfg.attackMaxMs))(g_rng);
}

void resetWar() {
    holdPolice(false);
    if (g_fight >= 0) g_zones[g_fight].pulse = false;
    g_offense = Offense::None;
    g_defense = Defense::None;
    g_fight = -1;
    g_attacker.clear();
    g_waveNumber = g_pending = 0;
    g_waveWait = g_leaveMs = g_fightTimerMs = 0;
    g_leaveWarned = false;
    for (Zone& z : g_zones) z.kills = {};
}

static void finish(const char* message, bool notify = true) {
    logf("%s: %s", g_zones[g_fight].id.c_str(), message);
    if (notify) showNotification(message);
    releaseWave();
    clearInvasionCars();
    resetWar();
    recompute();
    g_dirty = true;
}

// Transfer all control at once, so neither partial victories nor a large
// previous owner's strength can leave the wrong gang in charge.
static void takeTurf(Zone& z, const std::string& owner) {
    int strength = std::max(g_bal.gangAreaMin, clampByte(strengthSum(z)));
    for (auto& [gang, value] : z.strength) value = 0;
    z.strength[owner] = strength;
}

static float stalledMs = 0;

static void prepareWave() {
    releaseWave();
    g_offense = Offense::Waiting;
    g_waveWait = std::max(10000.f, g_bal.waveGapMs);
    stalledMs = 0;
    g_pending = gt::waveSize(++g_waveNumber);
    logf("wave %d queued: %d members", g_waveNumber, g_pending);
}

static bool nearPlayer(Ped player, Ped other) {
    if (!exists(other)) return false;
    Vector3 a = coords(other), b = coords(player);
    float range = g_bal.crewFightRange;
    return dist2(a.x, a.y, b.x, b.y) <= range * range;
}

static bool gangKill(Ped player, Ped victim) {
    Entity source = PED::GET_PED_SOURCE_OF_DEATH(victim);
    if (!source.valid()) return false;
    for (Ped recruit : g_recruits) {
        if (source == recruit && nearPlayer(player, recruit)) return true;
    }
    for (const Zone& z : g_zones) {
        if (dominant(z) != g_cfg.playerGang) continue;
        for (const auto& member : z.peds) {
            if (source == member.ped && nearPlayer(player, member.ped)) return true;
        }
    }
    return false;
}

static bool playerKill(Ped player, Ped victim) {
    Entity source = PED::GET_PED_SOURCE_OF_DEATH(victim);
    if (source == player) return true;
    if (source.valid() && source == playerVehicle(player) && VEHICLE::GET_DRIVER_OF_VEHICLE(source) == player)
        return true;
    return gangKill(player, victim);
}

void scanKills(Ped player, int current, uint32_t timer) {
    const bool eligible = current >= 0 && g_fight < 0 && !incapacitated(player);
    for (Zone& z : g_zones) {
        z.kills.expire(timer);
        const std::string owner = dominant(z);
        if (owner != z.kills.gang) z.kills = {};
        if (owner.empty() || owner == g_cfg.playerGang) continue;
        // Only street members belong to z.peds. Patrol crews never qualify,
        // even if they leave the car. Sample before death changes the ped's state.
        for (auto it = z.peds.begin(); it != z.peds.end();) {
            Ped victim = it->ped;
            bool present = exists(victim);
            if (present && !ENTITY::IS_ENTITY_DEAD(victim)) {
                it->onFoot = PED::IS_PED_ON_FOOT(victim);
                ++it;
                continue;
            }
            const bool onFoot = it->onFoot;
            it = z.peds.erase(it); // only consume each death once, including uncredited deaths
            dropEnemyMark(victim);
            if (!z.refillAt) z.refillAt = nowMs() + 15000;
            if (!eligible || &z != &g_zones[current] || !z.warEligible || !present ||
                !onFoot || inVehicle(victim) || !playerKill(player, victim)) continue;
            if (z.kills.times.empty()) z.kills.wantedAtFirst = PLAYER::GET_PLAYER_WANTED_LEVEL(player);
            const bool cleanProvocation = z.kills.wantedAtFirst <= 0;
            if (!z.kills.record(owner, timer)) {
                // Qualifying rival kill (1st/2nd): don't involve police unless player already had wanted level.
                if (cleanProvocation) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player);
                continue;
            }
            g_fight = current;
            g_attacker = owner;
            g_ferocity = zoneDensity(z);
            z.pulse = true;
            holdPolice(true);
            if (cleanProvocation) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player); // 3rd qualifying kill starts the war.
            prepareWave();
            logf("war in %s: %s (%s)", z.id.c_str(), owner.c_str(), gt::densityLabel(g_ferocity));
            char line[160];
            snprintf(line, sizeof(line), "you have provoked a gang war with %s", gangLabel(owner).c_str());
            queueSubtitle(line);
            return;
        }
    }
}

void tickOffense(Ped player, const Vector3& pos, float dtMs) {
    if (g_offense == Offense::None) return;
    Zone& z = g_zones[g_fight];
    if (incapacitated(player)) return finish("Gang war failed");
    holdPolice(true);
    if (!inFight(z, pos)) {
        g_leaveMs += dtMs;
        if (!g_leaveWarned && g_leaveMs >= g_bal.leaveWarnMs) {
            g_leaveWarned = true;
            showNotification("Return to the fight");
        }
        if (g_leaveMs >= g_bal.leaveFailMs) finish("Gang war failed");
        return;
    }
    g_leaveMs = 0;
    g_leaveWarned = false;
    if (g_offense == Offense::Waiting) {
        g_waveWait = std::max(0.f, g_waveWait - dtMs);
        if (g_waveWait > 0) return;
        g_offense = Offense::Fighting;
    } else if (g_pending) {
        stalledMs += dtMs;
    }
    if (g_pending) {
        int before = g_pending;
        spawnWave(false, pos, stalledMs >= gt::expandSearchMs);
        if (g_pending < before) stalledMs = 0;
        if (stalledMs >= gt::spawnStallMs) {
            logf("wave %d stalled with %d pending", g_waveNumber, g_pending);
            return finish("Could not spawn reinforcements - war cancelled");
        }
        if (!g_pending && g_waveNumber == 1) tryPatrol();
    }
    if (!waveDone(player, pos, g_bal.waveIgnore, dtMs)) return;
    if (g_waveNumber < gt::waves) {
        queueSubtitle(g_waveNumber == 1 ? "You survived the first wave!" : "You survived the second wave!");
        return prepareWave();
    }
    takeTurf(z, g_cfg.playerGang);
    const int crewBefore = recruitCap();
    const int bikesBefore = zoneBikeCount();
    g_respect += float(g_bal.respectWin);
    queueSubtitle("This turf is your!");
    // Respect can rise without a new unlock. Announce only a status the prompt names.
    if (recruitCap() > crewBefore) {
        char line[96];
        snprintf(line, sizeof(line), "Respect - Upgraded. You can now run a %d man gang!", recruitCap());
        queueSubtitle(line);
    }
    if (bikesBefore == 0 && zoneBikeCount() > 0)
        queueSubtitle("Respect - Upgraded. Your gang now have a bike!");
    finish("Territory is yours", false);
}

static void startDefense() {
    g_nextAttackMs = rollAttackDelay();
    struct Pair { int target; std::string rival; };
    std::vector<Pair> choices;
    for (int i = 0; i < int(g_zones.size()); ++i) {
        const Zone& target = g_zones[i];
        if (!target.warEligible || !playerControls(target)) continue;
        for (const Zone& source : g_zones) {
            const auto rival = dominant(source);
            if (!source.warEligible || rival.empty() || rival == g_cfg.playerGang) continue;
            if (zoneGap(target, source) <= g_cfg.neighborDist) choices.push_back({i, rival});
        }
    }
    if (choices.empty()) return; // includes complete San4San control
    auto choice = choices[std::uniform_int_distribution<int>(0, int(choices.size()) - 1)(g_rng)];
    g_fight = choice.target;
    g_attacker = choice.rival;
    g_defense = Defense::Notified;
    g_fightTimerMs = gt::defenseMs;
    g_pending = std::uniform_int_distribution<int>(gt::minAttackers, gt::maxAttackers)(g_rng);
    g_zones[g_fight].pulse = true;
    logf("%s attacking %s", g_attacker.c_str(), g_zones[g_fight].id.c_str());
    queueSubtitle("Our 'hood is under attack!");
}

void tickDefense(Ped player, const Vector3& pos, float dtMs) {
    if (g_offense != Offense::None) return;
    if (g_defense == Defense::None) {
        if (incapacitated(player)) return;
        g_nextAttackMs -= dtMs;
        if (g_nextAttackMs <= 0) startDefense();
        return;
    }
    Zone& z = g_zones[g_fight];
    const bool down = incapacitated(player);
    if (!playerControls(z) || (down && g_defense == Defense::Notified)) return finish("Invasion cancelled");
    g_fightTimerMs -= dtMs;
    if (down || g_fightTimerMs <= 0) {
        takeTurf(z, g_attacker);
        g_respect = std::max(0.f, g_respect - g_bal.respectLoseDefense);
        return finish("Turf lost - respect dropped");
    }
    if (g_defense == Defense::Notified && !contains(z, pos)) return;
    spawnInvasionCars();
    if (g_pending) {
        spawnWave(true, pos, true);
        if (!g_wave.empty()) g_defense = Defense::Fighting;
    }
    if (g_defense != Defense::Fighting) return;
    holdPolice(true);
    if (!waveDone(player, pos, 0, dtMs)) return;
    defendSuccess(z);
    queueSubtitle("That showed them, The area remains yours!");
    finish("Turf defended", false);
}
