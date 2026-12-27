// Dev-only probe: F11 then P spawns marked NPCs. 1-9 change how the mark is held.
// Mode 4 leaves the mark alone, so a buy can show whether the game itself drops it.
#include "common.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

struct ProbePed {
    Ped ped;
    int blip = 0;
    int seen = -1;
    Vector3 at;
};

static bool g_on = false;
static int g_mode = 1;
static std::vector<ProbePed> g_probe;

static const char* modeName(int mode) {
    switch (mode) {
        case 1: return "recreate";
        case 2: return "reattach";
        case 3: return "follow";
        case 4: return "leave";
        case 5: return "static";
        case 6: return "coords";
        case 7: return "repair";
        case 8: return "enemy leave";
        case 9: return "bare leave";
        default: return "?";
    }
}

static int attachMark(Ped p, const char* style, bool sprite) {
    int b = MAP::BLIP_ADD_FOR_COORDS(joaat(style), coords(p));
    if (!b || b == -1) return 0;
    int attached = vh::invoke<int>(0x62918CED7CBC0752ull, b, p, int(0x48C76438u), 0, TRUE);
    if (attached != 0 && attached != -1) b = attached;
    if (sprite) {
        HUD::SET_BLIP_SPRITE(b, joaat("blip_npc"), FALSE);
        HUD::SET_BLIP_SCALE(b, 0.8f);
    }
    return b;
}

static void watchMark(ProbePed& slot) {
    if (!slot.blip) return;
    const int exist = HUD::DOES_BLIP_EXIST(slot.blip) ? 1 : 0;
    if (exist == slot.seen) return;
    Vector3 at = HUD::GET_BLIP_COORDS(slot.blip);
    logf("mark probe mode %d blip %d exist %d at %.1f %.1f %.1f", g_mode, slot.blip, exist, at.x, at.y, at.z);
    slot.seen = exist;
}

static void holdMark(ProbePed& slot) {
    if (!slot.ped.valid() || !exists(slot.ped)) return;
    if (g_mode == 1) {
        if (!(slot.blip && HUD::DOES_BLIP_EXIST(slot.blip))) {
            removeBlip(slot.blip);
            slot.blip = attachMark(slot.ped, "blip_style_companion", true);
            slot.seen = -1;
        }
    } else if (g_mode == 2) {
        if (!slot.blip) slot.blip = attachMark(slot.ped, "blip_style_companion", true);
        if (slot.blip) vh::invoke<int>(0x62918CED7CBC0752ull, slot.blip, slot.ped, int(0x48C76438u), 0, TRUE);
    } else if (g_mode == 3) {
        if (!slot.blip) {
            slot.blip = MAP::BLIP_ADD_FOR_COORDS(joaat("blip_style_companion"), coords(slot.ped));
            if (slot.blip && slot.blip != -1) {
                HUD::SET_BLIP_SPRITE(slot.blip, joaat("blip_npc"), FALSE);
                HUD::SET_BLIP_SCALE(slot.blip, 0.8f);
            } else {
                slot.blip = 0;
            }
        }
        if (slot.blip) HUD::SET_BLIP_COORDS(slot.blip, coords(slot.ped));
    } else if (g_mode == 4) {
        if (!slot.blip) slot.blip = attachMark(slot.ped, "blip_style_companion", true);
    } else if (g_mode == 5) {
        if (!slot.blip) {
            slot.blip = MAP::BLIP_ADD_FOR_COORDS(joaat("blip_style_companion"), slot.at);
            if (!slot.blip || slot.blip == -1) slot.blip = 0;
            else {
                HUD::SET_BLIP_SPRITE(slot.blip, joaat("blip_npc"), FALSE);
                HUD::SET_BLIP_SCALE(slot.blip, 0.8f);
            }
        }
    } else if (g_mode == 6) {
        Vector3 at = slot.blip ? HUD::GET_BLIP_COORDS(slot.blip) : Vector3{};
        if (!slot.blip || (at.x == 0.f && at.y == 0.f && at.z == 0.f)) {
            removeBlip(slot.blip);
            slot.blip = attachMark(slot.ped, "blip_style_companion", true);
            slot.seen = -1;
        }
    } else if (g_mode == 7) {
        if (!slot.blip) slot.blip = attachMark(slot.ped, "blip_style_companion", true);
        else if (!HUD::DOES_BLIP_EXIST(slot.blip))
            vh::invoke<int>(0x62918CED7CBC0752ull, slot.blip, slot.ped, int(0x48C76438u), 0, TRUE);
    } else if (g_mode == 8) {
        if (!slot.blip) slot.blip = attachMark(slot.ped, "blip_style_heat_vehicle", true);
    } else if (g_mode == 9) {
        if (!slot.blip) slot.blip = attachMark(slot.ped, "blip_style_companion", false);
    }
    watchMark(slot);
}

static void holdStill(ProbePed& slot) {
    if (!slot.ped.valid() || !exists(slot.ped)) return;
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(slot.ped, TRUE);
    ENTITY::SET_ENTITY_INVINCIBLE(slot.ped, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(slot.ped, TRUE);
}

void clearMarkProbe() {
    for (ProbePed& slot : g_probe) {
        removeBlip(slot.blip);
        if (slot.ped.valid()) deletePed(slot.ped);
    }
    g_probe.clear();
    g_on = false;
}

bool markProbeOn() { return g_on; }

void setMarkProbeMode(int mode) {
    if (mode < 1 || mode > 9 || mode == g_mode) return;
    g_mode = mode;
    for (ProbePed& slot : g_probe) {
        removeBlip(slot.blip);
        slot.seen = -1;
    }
    logf("mark probe mode %d %s", g_mode, modeName(g_mode));
    char note[64];
    snprintf(note, sizeof(note), "Mark probe %d: %s", g_mode, modeName(g_mode));
    showNotification(note);
}

void toggleMarkProbe() {
    if (g_on) {
        clearMarkProbe();
        showNotification("Mark probe off");
        logf("mark probe off");
        return;
    }
    Ped player = me();
    Vector3 origin = coords(player);
    float heading = ENTITY::GET_ENTITY_HEADING(player);
    const float fx = -std::sin(heading);
    const float fy = std::cos(heading);
    const float rx = std::cos(heading);
    const float ry = std::sin(heading);
    auto gang = g_gangs.find(g_cfg.playerGang);
    uint64_t model = 0;
    uint64_t fallback = 0;
    if (gang != g_gangs.end()) {
        if (!gang->second.models.empty()) model = gang->second.models[0];
        fallback = gang->second.fallback;
    }
    for (int i = 0; i < 3; ++i) {
        ProbePed slot;
        const float side = (float(i) - 1.f) * 1.6f;
        slot.at = vec(origin.x + fx * 4.f + rx * side, origin.y + fy * 4.f + ry * side, origin.z);
        if (!spawnOne(model, fallback, slot.at, &slot.ped) || !slot.ped.valid()) {
            logf("mark probe spawn failed");
            continue;
        }
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(slot.ped, TRUE, TRUE);
        ENTITY::SET_ENTITY_VISIBLE(slot.ped, TRUE);
        ENTITY::SET_ENTITY_ALPHA(slot.ped, 255, FALSE);
        TASK::CLEAR_PED_TASKS_IMMEDIATELY(slot.ped, TRUE, FALSE);
        TASK::TASK_STAND_STILL(slot.ped, -1);
        holdStill(slot);
        g_probe.push_back(slot);
    }
    g_on = !g_probe.empty();
    g_mode = 4;
    logf("mark probe on %d peds", int(g_probe.size()));
    showNotification(g_on ? "Mark probe on. 4 leaves the mark alone" : "Mark probe spawn failed");
}

void tickMarkProbe() {
    if (!g_on) return;
    for (ProbePed& slot : g_probe) {
        holdStill(slot);
        holdMark(slot);
        Vector3 at = slot.at;
        at.z += 1.15f;
        alignas(16) float sx[4] = {};
        alignas(16) float sy[4] = {};
        if (!GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(at, reinterpret_cast<uint64_t>(sx),
                                                        reinterpret_cast<uint64_t>(sy)))
            continue;
        char label[16];
        snprintf(label, sizeof(label), "M%d", g_mode);
        drawText(label, sx[0], sy[0], 0.018f, 0xFFFFFFFF, 1);
    }
    char line[96];
    snprintf(line, sizeof(line), "MARK PROBE  %d %s   1-9", g_mode, modeName(g_mode));
    drawText(line, 0.02f, 0.36f, 0.016f, 0x7AD7FFFF, 0);
}
