#include "common.hpp"

#include <algorithm>
#include <cstdio>

static bool incapacitated(Ped player) {
    return ENTITY::IS_ENTITY_DEAD(player) || TASK::IS_PED_CUFFED(player) || TASK::IS_PED_BEING_ARRESTED(player);
}

float rollAttackDelay() {
    return std::uniform_real_distribution<float>(g_cfg.attackMinMs, std::max(g_cfg.attackMinMs, g_cfg.attackMaxMs))(g_rng);
}

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Start rival attacks only after the player engages. 2027-01-01.
void noteEngaged() {
    if (g_engaged) return;
    g_engaged = true;
    if (g_nextAttackMs <= 0) g_nextAttackMs = rollAttackDelay();
    g_dirty = true;
    logf("gang territories engaged");
}
// LLM PROMPT [end]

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
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Return idle rival gangs to peace when a war ends. 2027-01-01.
    calmIdleRivals();
    // LLM PROMPT [end]
}

static void finish(const char* message, bool notify = true) {
    logf("%s: %s", g_zones[g_fight].id.c_str(), message);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Report a finished war with a subtitle. 2027-01-01.
    if (notify) queueSubtitle(message);
    // LLM PROMPT [end]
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
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Queue the wave size for this zone's defense tier. 2027-01-01.
    g_pending = gt::waveSize(g_ferocity, ++g_waveNumber);
    // LLM PROMPT [end]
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
            if (!z.kills.record(owner, timer)) continue;
            g_fight = current;
            g_attacker = owner;
            g_ferocity = zoneDensity(z);
            z.pulse = true;
            holdPolice(true);
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Treat starting a gang war as engaging the territory loop. 2027-01-01.
            noteEngaged();
            // LLM PROMPT [end]
            prepareWave();
            logf("war in %s: %s (%s)", z.id.c_str(), owner.c_str(), gt::densityLabel(g_ferocity));
            char line[160];
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the gang and zone when a war starts. 2027-01-01.
            snprintf(line, sizeof(line), "you have provoked a gang war with %s at %s",
                     gangLabel(owner).c_str(), z.name.empty() ? z.id.c_str() : z.name.c_str());
            queueSubtitle(line);
            // LLM PROMPT [end]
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
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Warn the player with a subtitle to return to the fight. 2027-01-01.
            queueSubtitle("Return to the fight.");
            // LLM PROMPT [end]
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
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the captured zone in the win subtitle. 2027-01-01.
    std::string won = z.name.empty() ? std::string("This turf is yours.") : z.name + " is yours.";
    queueSubtitle(won.c_str());
    // LLM PROMPT [end]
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
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the gang and zone that started the turf attack. 2027-01-01.
    std::string place = g_zones[g_fight].name.empty() ? g_zones[g_fight].id : g_zones[g_fight].name;
    std::string attackLine = gangLabel(g_attacker) + " is attacking our hood at " + place + ".";
    queueSubtitle(attackLine.c_str());
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Say the defense timer when a turf attack starts. 2027-01-01.
    queueSubtitle("You have five minutes.");
    // LLM PROMPT [end]
    // LLM PROMPT [end]
}

void tickDefense(Ped player, const Vector3& pos, float dtMs) {
    if (g_offense != Offense::None) return;
    if (g_defense == Defense::None) {
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Hold rival attacks until the player has engaged. 2027-01-01.
        if (!g_engaged || incapacitated(player)) return;
        // LLM PROMPT [end]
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
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the gang and zone when a defense is lost. 2027-01-01.
        std::string lost = gangLabel(g_attacker) + " took " + (z.name.empty() ? z.id : z.name) + ".";
        queueSubtitle(lost.c_str());
        // LLM PROMPT [end]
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
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the gang driven off a defended zone. 2027-01-01.
    std::string held = gangLabel(g_attacker) + " are off " + (z.name.empty() ? std::string("our turf") : z.name) + ".";
    queueSubtitle(held.c_str());
    // LLM PROMPT [end]
    finish("Turf defended", false);
}
