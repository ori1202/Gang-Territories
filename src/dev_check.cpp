// Dev-only F11 checks: spawn the security-guard fallback, and mark nearby entities.
#include "common.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

static Ped g_guard;
static bool g_markOn = false;
static std::map<uint64_t, int> g_nearBlips;

static uint64_t entKey(Entity e) { return e.a ^ (e.b << 1); }

static int addNearBlip(Entity e) {
    int b = MAP::BLIP_ADD_FOR_COORDS(joaat("blip_style_objective"), ENTITY::GET_ENTITY_COORDS(e, FALSE));
    if (!b || b == -1) return 0;
    int attached = vh::invoke<int>(0x62918CED7CBC0752ull, b, e, int(0x48C76438u), 0, TRUE);
    if (attached != 0 && attached != -1) b = attached;
    HUD::SET_BLIP_SPRITE(b, joaat("blip_npc"), FALSE);
    HUD::SET_BLIP_SCALE(b, 0.8f);
    return b;
}

void clearGuardCheck() {
    if (g_guard.valid()) deletePed(g_guard);
    g_guard = {};
}

bool guardCheckOn() { return g_guard.valid() && exists(g_guard); }

void toggleGuardCheck() {
    if (guardCheckOn()) {
        clearGuardCheck();
        showNotification("Security guard off");
        logf("security guard off");
        return;
    }
    Ped player = me();
    Vector3 pos = coords(player);
    float heading = ENTITY::GET_ENTITY_HEADING(player);
    Vector3 spot = vec(pos.x - std::sin(heading) * 3.5f, pos.y + std::cos(heading) * 3.5f, pos.z);
    uint64_t model = modelKey("s_m_x_aa_securityguard_00");
    pedCaseBeforeSpawn(model, spot);
    if (!spawnPed(model, spot, 0.f, &g_guard) || !g_guard.valid()) {
        pedCaseSpawnFailed();
        g_guard = {};
        showNotification("Security guard spawn failed");
        logf("security guard spawn failed model=%llx", (unsigned long long)model);
        return;
    }
    pedCaseSpawned(g_guard, model);
    pinPedOutfit(g_guard, model);
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_guard, TRUE, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(g_guard, TRUE);
    ENTITY::SET_ENTITY_ALPHA(g_guard, 255, FALSE);
    ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(g_guard, FALSE);
    TASK::CLEAR_PED_TASKS_IMMEDIATELY(g_guard, TRUE, FALSE);
    TASK::TASK_STAND_STILL(g_guard, -1);
    ENTITY::FREEZE_ENTITY_POSITION(g_guard, TRUE);
    logf("security guard spawned model=%llx ped=%llx", (unsigned long long)model, (unsigned long long)g_guard.a);
    showNotification("Security guard spawned");
}

void clearNearMarks() {
    for (auto& [key, blip] : g_nearBlips) removeBlip(blip);
    g_nearBlips.clear();
    g_markOn = false;
}

bool nearMarksOn() { return g_markOn; }

void toggleNearMarks() {
    if (g_markOn) {
        clearNearMarks();
        showNotification("Nearby marks off");
        logf("nearby marks off");
        return;
    }
    g_markOn = true;
    showNotification("Nearby marks on");
    logf("nearby marks on");
}

void tickDevCheck() {
    if (guardCheckOn()) {
        ENTITY::SET_ENTITY_VISIBLE(g_guard, TRUE);
        ENTITY::SET_ENTITY_ALPHA(g_guard, 255, FALSE);
        Vector3 at = coords(g_guard);
        at.z += 1.15f;
        alignas(16) float sx[4] = {};
        alignas(16) float sy[4] = {};
        if (GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(at, reinterpret_cast<uint64_t>(sx),
                                                        reinterpret_cast<uint64_t>(sy)))
            drawText("s_m_x_aa_securityguard_00", sx[0], sy[0], 0.016f, 0xFFFFFFFF, 1);
    }
    if (!g_markOn) return;
    Ped player = me();
    Vector3 pc = coords(player);
    std::map<uint64_t, bool> live;
    for (int type = 1; type <= 3; ++type) {
        for (Entity e : entitiesNear(pc, 8.f, type)) {
            if (!exists(e) || e == player) continue;
            Vector3 at = coords(e);
            if (std::fabs(at.x - pc.x) > 5.f || std::fabs(at.y - pc.y) > 5.f) continue;
            uint64_t key = entKey(e);
            live[key] = true;
            int& blip = g_nearBlips[key];
            if (blipHere(blip)) continue;
            removeBlip(blip);
            blip = addNearBlip(e);
        }
    }
    for (auto it = g_nearBlips.begin(); it != g_nearBlips.end();) {
        if (live.count(it->first)) {
            ++it;
            continue;
        }
        removeBlip(it->second);
        it = g_nearBlips.erase(it);
    }
    char line[64];
    snprintf(line, sizeof(line), "NEAR MARKS  %d in 10 m square", int(g_nearBlips.size()));
    drawText(line, 0.02f, 0.27f, 0.016f, 0x7AD7FFFF, 0);
}
