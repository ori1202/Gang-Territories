#include "common.hpp"

#include <algorithm>

int recruitCap() {
    if (g_respect > 80) return 7;
    if (g_respect > 60) return 6;
    if (g_respect > 40) return 5;
    if (g_respect > 20) return 4;
    if (g_respect > 10) return 3;
    if (g_respect > 1) return 2;
    return 0;
}

void tickRecruit(Ped player, int current) {
    int cap = recruitCap();
    if (current >= 0 && playerControls(g_zones[current]) && int(g_recruits.size()) < cap) {
        Zone& z = g_zones[current];
        Vector3 pc = coords(player);
        for (int i = int(z.peds.size()) - 1; i >= 0 && int(g_recruits.size()) < cap; --i) {
            Ped p = z.peds[i];
            if (killed(p)) continue;
            Vector3 c = coords(p);
            if (dist2(c.x, c.y, pc.x, pc.y) > 64.f) continue;
            g_recruits.push_back(p);
            z.peds.erase(z.peds.begin() + i);
            logf("recruited a %s member", gangLabel(g_cfg.playerGang).c_str());
        }
    }
    for (int i = int(g_recruits.size()) - 1; i >= 0; --i) {
        Ped p = g_recruits[i];
        if (killed(p)) {
            g_recruits.erase(g_recruits.begin() + i);
            g_respect = std::max(0.f, g_respect - 5.f);
            logf("a recruit died, respect now %.0f", g_respect);
            g_dirty = true;
            continue;
        }
        TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(p, player, vec(0, -2, 0), 2.f, -1, 2.f, TRUE, FALSE, FALSE, FALSE, FALSE);
        PED::SET_PED_KEEP_TASK(p, TRUE);
    }
}

void tickIncome(float dt) {
    g_incomeAccum += dt;
    if (g_incomeAccum < g_cfg.incomeEvery) return;
    g_incomeAccum = 0;
    int add = g_cfg.gangsActive ? g_cfg.incomeBase * zonesHeld(g_cfg.playerGang) : 0;
    if (add > 0) {
        g_cash += add;
        g_dirty = true;
        logf("home income +%d cash=%d", add, g_cash);
    }
}
