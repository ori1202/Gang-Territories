#include "common.hpp"

#include <algorithm>
#include <cmath>

static void endOffense(bool won) {
    releaseWave();
    holdPolice(false);
    if (g_fight >= 0) {
        g_zones[g_fight].pulse = false;
        logColor(g_zones[g_fight]);
    }
    if (won) {
        g_respect += float(g_bal.respectWin);
        g_nextAttackMs = std::min(g_nextAttackMs - 240000.f, 30000.f);
        logf("territory is yours");
        showNotification("Territory is yours");
    } else {
        logf("gang war failed");
        showNotification("Gang war failed");
    }
    g_offense = Offense::None;
    g_fight = -1;
    g_attacker.clear();
    g_leaveMs = 0;
    g_leaveWarned = false;
    g_claimMs = 0;
    g_dirty = true;
    recompute();
}

static void startOffense(int zoneIndex) {
    if (zoneIndex < 0 || !g_zones[zoneIndex].warEligible) {
        g_provocation = 0;
        return;
    }
    if (g_defense != Defense::None) return;
    Zone& z = g_zones[zoneIndex];
    std::string gang1 = dominant(z);
    if (gang1.empty() || gang1 == g_cfg.playerGang) {
        g_provocation = 0;
        return;
    }
    g_ferocity = std::min(strengthSum(z) / 15, 2);
    g_difficulty = g_territoryPct;
    g_fight = zoneIndex;
    g_attacker = gang1;
    g_provocation = 0;
    g_offense = Offense::Pre1;
    g_waveWait = g_bal.waveGapMs;
    g_leaveMs = 0;
    g_leaveWarned = false;
    z.pulse = true;
    logColor(z);
    holdPolice(true);
    logf("gang war started in %s vs %s", z.id.c_str(), gang1.c_str());
    showNotification("Gang war started");
}

static void noteKill(const std::string& gang, int current) {
    if (!g_cfg.gangsActive) return;
    if (gang.empty() || gang == g_cfg.playerGang || !g_gangs.count(gang)) return;
    if (current >= 0 && strengthOf(g_zones[current], gang) == 0) return;
    g_provocation += 1.f;
    logf("provocation %.1f after %s kill", g_provocation, gang.c_str());
    if (g_offense == Offense::None && g_provocation > g_bal.provokeStart) startOffense(current);
}

void scanKills(Ped player, int current) {
    for (Zone& z : g_zones) {
        std::string owner = dominant(z);
        for (Ped p : z.peds) {
            uint64_t key = p.a ^ (p.b << 1);
            if (g_counted[key]) continue;
            if (exists(p) && ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, player, TRUE, TRUE)) g_hurt[key] = owner;
            if (killed(p)) {
                g_counted[key] = true;
                if (g_hurt.count(key)) {
                    std::string gang = g_hurt[key];
                    noteKill(gang, current);
                    if (!gang.empty() && gang != g_cfg.playerGang) {
                        z.strength[gang] = clampByte(strengthOf(z, gang) - g_bal.killStrength);
                        g_dirty = true;
                        recompute();
                        z.shown.clear();
                        showZone(z);
                        logf("%s strength now %d after a kill", gang.c_str(), strengthOf(z, gang));
                    }
                }
            }
        }
    }
}

static int livingWave(Ped player, int* nearOut) {
    int living = 0, nearCount = 0;
    Vector3 pc = coords(player);
    for (int i = int(g_wave.size()) - 1; i >= 0; --i) {
        if (killed(g_wave[i])) {
            g_wave.erase(g_wave.begin() + i);
            continue;
        }
        ++living;
        Vector3 c = coords(g_wave[i]);
        if (dist2(c.x, c.y, pc.x, pc.y) <= g_bal.waveNear * g_bal.waveNear) ++nearCount;
    }
    if (nearOut) *nearOut = nearCount;
    return living;
}

static bool waveOvercome(Ped player) {
    int nearCount = 0;
    int living = livingWave(player, &nearCount);
    return living <= g_bal.waveIgnore && nearCount == 0;
}

void tickOffense(Ped player, const Vector3& pos, float dtMs) {
    if (g_offense == Offense::None) return;
    holdPolice(true);
    if (killed(player)) {
        endOffense(false);
        return;
    }
    if (g_fight >= 0 && !inFight(g_zones[g_fight], pos)) {
        g_leaveMs += dtMs;
        if (!g_leaveWarned && g_leaveMs >= g_bal.leaveWarnMs) {
            g_leaveWarned = true;
            logf("return to the fight or the war fails");
            showNotification("Return to the fight");
        }
        if (g_leaveMs >= g_bal.leaveFailMs) {
            endOffense(false);
            return;
        }
    } else {
        g_leaveMs = 0;
        g_leaveWarned = false;
    }

    if (g_offense == Offense::Pre1 || g_offense == Offense::Pre2 || g_offense == Offense::Pre3) {
        g_waveWait -= dtMs;
        if (g_waveWait <= 0) {
            if (g_offense == Offense::Pre1) g_offense = Offense::Wave1;
            else if (g_offense == Offense::Pre2) g_offense = Offense::Wave2;
            else g_offense = Offense::Wave3;
            spawnWave(false);
        }
        return;
    }
    if (!waveOvercome(player) || g_fight < 0) return;
    Zone& z = g_zones[g_fight];
    if (g_offense == Offense::Wave1 || g_offense == Offense::Wave2) {
        int left = playerGain(z, g_bal.waveTake);
        g_dirty = true;
        logf("wave taken, enemy strength left %d %s %d", left, g_cfg.playerGang.c_str(), playerStrength(z));
        logColor(z);
        z.shown.clear();
        showZone(z);
        if (left == 0) {
            endOffense(true);
            return;
        }
        g_waveWait = g_bal.waveGapMs;
        g_offense = g_offense == Offense::Wave1 ? Offense::Pre2 : Offense::Pre3;
        return;
    }
    if (g_offense == Offense::Wave3) {
        playerGain(z, 1.f);
        g_dirty = true;
        g_offense = Offense::Claim;
        g_claimMs = g_bal.claimHoldMs;
        logf("hold %s for %.0f s to take it", z.id.c_str(), g_claimMs / 1000.f);
        showNotification("Hold the turf");
        return;
    }
    if (g_offense == Offense::Claim) {
        if (g_fight < 0) return;
        if (!inFight(g_zones[g_fight], pos)) return;
        g_claimMs -= dtMs;
        if (g_claimMs <= 0.f) endOffense(true);
    }
}

static void endDefense(bool won) {
    releaseWave();
    holdPolice(false);
    if (g_fight >= 0) {
        g_zones[g_fight].pulse = false;
        if (won) {
            defendSuccess(g_zones[g_fight]);
            logf("defended %s", g_zones[g_fight].id.c_str());
        }
        logColor(g_zones[g_fight]);
    }
    g_defense = Defense::None;
    g_fight = -1;
    g_attacker.clear();
    g_dirty = true;
    recompute();
}

static void startDefense(const Vector3& pos) {
    std::uniform_real_distribution<float> dist(g_cfg.attackMinMs, g_cfg.attackMaxMs);
    g_nextAttackMs = dist(g_rng);
    int enemy = -1, grove = -1;
    for (int i = 0; i < int(g_zones.size()); ++i) {
        if (g_zones[i].warEligible && enemyStrength(g_zones[i]) >= g_bal.enemyAttackMin) {
            enemy = i;
            break;
        }
    }
    if (enemy < 0) return;
    for (int i = 0; i < int(g_zones.size()); ++i) {
        if (g_zones[i].warEligible && playerStrength(g_zones[i]) >= g_bal.playerNeighborMin &&
            zoneGap(g_zones[i], g_zones[enemy]) < g_cfg.neighborDist) {
            grove = i;
            break;
        }
    }
    if (grove < 0) return;
    const Part& anchor = g_zones[grove].parts[0];
    if (dist2(pos.x, pos.y, anchor.x, anchor.y) <= 60.f * 60.f) return;
    g_fight = grove;
    g_attacker = strongestRival(g_zones[enemy]);
    if (g_attacker.empty()) return;
    g_fightTimerMs = std::sqrt(dist2(pos.x, pos.y, anchor.x, anchor.y)) * 200.f + 240000.f;
    g_defense = Defense::Notified;
    g_zones[grove].pulse = true;
    logColor(g_zones[grove]);
    logf("%s attacking %s", g_attacker.c_str(), g_zones[grove].id.c_str());
    showNotification("Your turf is under attack");
}

void tickDefense(Ped player, const Vector3& pos, float dtMs) {
    if (g_offense != Offense::None) return;
    if (g_defense == Defense::None) {
        if (!g_cfg.gangsActive) return;
        g_nextAttackMs -= dtMs;
        if (g_nextAttackMs < 0) startDefense(pos);
        return;
    }
    if (g_fight < 0) {
        g_defense = Defense::None;
        return;
    }
    const Part& anchor = g_zones[g_fight].parts[0];
    if (g_defense == Defense::Notified) {
        if (dist2(pos.x, pos.y, anchor.x, anchor.y) > g_bal.defendArrive * g_bal.defendArrive) {
            g_fightTimerMs -= dtMs;
            if (g_fightTimerMs < 0) {
                enemyGain(g_zones[g_fight], g_attacker, g_bal.defendGain);
                g_respect = std::max(0.f, g_respect - float(g_bal.respectLoseDefense));
                logf("defense failed, turf lost");
                endDefense(false);
            }
        } else {
            spawnWave(true);
            g_fightTimerMs += 30000.f;
            g_defense = Defense::Fighting;
            holdPolice(true);
        }
        return;
    }
    holdPolice(true);
    if (killed(player) || g_fightTimerMs < 0) {
        int living = livingWave(player, nullptr);
        enemyGain(g_zones[g_fight], g_attacker, 3 * living);
        g_respect = std::max(0.f, g_respect - float(g_bal.respectLoseDefense));
        endDefense(false);
        return;
    }
    if (waveOvercome(player)) {
        endDefense(true);
        return;
    }
    g_fightTimerMs -= dtMs;
}
