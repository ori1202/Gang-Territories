// Dev-only probe: F11 then O draws a small zone nearby. 1-9 change how the zone blip is held.
// Mode 4 leaves the blip alone, so a buy can show whether the game itself drops it.
#include "common.hpp"

#include <cstdio>
#include <vector>

static bool g_on = false;
static int g_mode = 4;
static int g_volume = 0;
static int g_blip = 0;
static std::vector<int> g_layers;
static int g_seen = -1;
static Vector3 g_at{};

static const char* modeName(int mode) {
    switch (mode) {
        case 1: return "recreate";
        case 2: return "coords";
        case 3: return "replace";
        case 4: return "leave";
        case 5: return "bare leave";
        case 6: return "companion leave";
        case 7: return "new volume";
        case 8: return "layers leave";
        case 9: return "radius leave";
        default: return "?";
    }
}

static void clearBlips() {
    removeBlip(g_blip);
    for (int& layer : g_layers) removeBlip(layer);
    g_layers.clear();
    g_seen = -1;
}

static void clearVolume() {
    if (!g_volume) return;
    VOLUME::DELETE_VOLUME(g_volume);
    g_volume = 0;
}

static void makeVolume() {
    if (g_volume) return;
    g_volume = VOLUME::_CREATE_VOLUME_BY_HASH(joaat("volBox"), g_at, vec(0, 0, 0), vec(12.f, 12.f, 8.f));
    if (g_volume == -1) g_volume = 0;
}

static int addVolumeBlip(const char* style, bool hideSprite, bool shortRange) {
    makeVolume();
    if (!g_volume) return 0;
    int b = MAP::_BLIP_ADD_FOR_VOLUME(joaat(style), g_volume, FALSE);
    if (!b || b == -1) return 0;
    if (hideSprite) HUD::SET_BLIP_SPRITE(b, joaat("blip_null"), FALSE);
    if (shortRange) MAP::BLIP_ADD_MODIFIER(b, joaat("blip_modifier_short_range"));
    return b;
}

static void watchBlip() {
    if (!g_blip) return;
    const int exist = HUD::DOES_BLIP_EXIST(g_blip) ? 1 : 0;
    if (exist == g_seen) return;
    Vector3 at = HUD::GET_BLIP_COORDS(g_blip);
    logf("zone probe mode %d blip %d exist %d at %.1f %.1f %.1f", g_mode, g_blip, exist, at.x, at.y, at.z);
    g_seen = exist;
}

static bool coordsGone() {
    if (!g_blip) return true;
    Vector3 at = HUD::GET_BLIP_COORDS(g_blip);
    return at.x == 0.f && at.y == 0.f && at.z == 0.f;
}

static void holdZone() {
    if (g_mode == 1) {
        if (g_blip && HUD::DOES_BLIP_EXIST(g_blip)) {
            watchBlip();
            return;
        }
        clearBlips();
        g_blip = addVolumeBlip("blip_style_companion", false, true);
    } else if (g_mode == 2) {
        if (coordsGone()) {
            clearBlips();
            g_blip = addVolumeBlip("blip_style_companion", false, true);
        }
    } else if (g_mode == 3) {
        if (!(g_blip && HUD::DOES_BLIP_EXIST(g_blip))) {
            g_blip = addVolumeBlip("blip_style_companion", false, true);
            g_seen = -1;
        }
    } else if (g_mode == 4) {
        if (!g_blip) g_blip = addVolumeBlip("blip_style_companion", false, true);
    } else if (g_mode == 5) {
        if (!g_blip) g_blip = addVolumeBlip("blip_style_friendly", false, false);
    } else if (g_mode == 6) {
        if (!g_blip) g_blip = addVolumeBlip("blip_style_friendly", true, true);
    } else if (g_mode == 7) {
        if (!(g_blip && HUD::DOES_BLIP_EXIST(g_blip))) {
            clearBlips();
            clearVolume();
            g_blip = addVolumeBlip("blip_style_companion", false, true);
        }
    } else if (g_mode == 8) {
        if (!g_blip) {
            g_blip = addVolumeBlip("blip_style_companion", false, true);
            for (int i = 0; i < 2; ++i) {
                int layer = addVolumeBlip("blip_style_companion", false, true);
                if (layer) g_layers.push_back(layer);
            }
        }
    } else if (g_mode == 9) {
        if (!g_blip) {
            g_blip = MAP::BLIP_ADD_FOR_RADIUS(joaat("blip_style_companion"), g_at, 8.f, FALSE);
            if (!g_blip || g_blip == -1) g_blip = 0;
        }
    }
    watchBlip();
}

void clearZoneProbe() {
    clearBlips();
    clearVolume();
    g_on = false;
}

bool zoneProbeOn() { return g_on; }

void setZoneProbeMode(int mode) {
    if (!g_on || mode < 1 || mode > 9 || mode == g_mode) return;
    g_mode = mode;
    clearBlips();
    if (g_mode != 7) makeVolume();
    logf("zone probe mode %d %s", g_mode, modeName(g_mode));
    char note[64];
    snprintf(note, sizeof(note), "Zone probe %d: %s", g_mode, modeName(g_mode));
    showNotification(note);
}

void toggleZoneProbe() {
    if (g_on) {
        clearZoneProbe();
        showNotification("Zone probe off");
        logf("zone probe off");
        return;
    }
    g_at = coords(me());
    g_mode = 4;
    g_on = true;
    makeVolume();
    logf("zone probe on at %.1f %.1f %.1f vol %d", g_at.x, g_at.y, g_at.z, g_volume);
    showNotification(g_volume ? "Zone probe on. 4 leaves the zone alone" : "Zone probe volume failed");
    if (!g_volume) g_on = false;
}

void tickZoneProbe() {
    if (!g_on) return;
    holdZone();
    char line[96];
    snprintf(line, sizeof(line), "ZONE PROBE  %d %s   1-9", g_mode, modeName(g_mode));
    drawText(line, 0.02f, 0.33f, 0.016f, 0x7AD7FFFF, 0);
}
