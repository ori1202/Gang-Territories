#include "common.hpp"
#include "vise/game_ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

void removeBlip(int& blip) {
    if (!blip) return;
    alignas(16) uint64_t cell[2] = {uint64_t(uint32_t(blip)), 0};
    HUD::REMOVE_BLIP(reinterpret_cast<uint64_t>(cell));
    blip = 0;
}

// DOES_BLIP_EXIST goes false for a moment while the blip is still on the map.
// A missing blip reports position 0, 0, 0.
bool blipHere(int blip) {
    if (!blip) return false;
    Vector3 at = HUD::GET_BLIP_COORDS(blip);
    return at.x != 0.f || at.y != 0.f || at.z != 0.f;
}

void logColor(const Zone& z) {
    int sum = strengthSum(z);
    int r = 255, g = 0, b = 0, a = 160, mode = 2;
    if (!z.pulse) {
        auto ch = [&](int i) {
            int mixed = 0;
            for (const auto& [id, gang] : g_gangs) mixed += gang.color[i] * strengthOf(z, id);
            return mixed / std::max(1, sum);
        };
        r = ch(0);
        g = ch(1);
        b = ch(2);
        a = std::max(55, std::min(120, sum * 3));
        mode = (sum > 0 && g_cfg.gangsActive && z.warEligible) ? 1 : 0;
    }
    std::string owner = dominant(z);
    logf("%s owner=%s rgba=%d,%d,%d,%d mode=%d", z.id.c_str(), owner.empty() ? "NONE" : owner.c_str(), r, g, b, a, mode);
}

static uint32_t ownerBadgeColour(const std::string& owner, bool pulse) {
    if (pulse) return 0xFF2E3A;
    if (owner == g_cfg.playerGang) return 0x22E5D4;
    auto it = g_gangs.find(owner);
    return it == g_gangs.end() ? 0xA9B0BA : it->second.badge;
}

static vise_gameui_api_v1 g_ui{};
static bool g_uiReady = false;
static std::map<std::string, uint32_t> g_badgeStyle;

static std::vector<uint8_t> makeBadge(uint32_t rgb, const char* text) {
    constexpr int side = 128;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = side;
    bi.bmiHeader.biHeight = -side;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    HDC dc = CreateCompatibleDC(nullptr);
    void* bits = nullptr;
    HBITMAP bmp = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    if (!bmp || !bits) {
        if (dc) DeleteDC(dc);
        return {};
    }
    HGDIOBJ was = SelectObject(dc, bmp);
    int r = int(rgb >> 16 & 0xFF), g = int(rgb >> 8 & 0xFF), b = int(rgb & 0xFF);
    HBRUSH brush = CreateSolidBrush(RGB(r, g, b));
    RECT all{0, 0, side, side};
    FillRect(dc, &all, brush);
    DeleteObject(brush);
    HFONT font = CreateFontW(-64, 0, 0, 0, FW_HEAVY, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Arial Black");
    SelectObject(dc, font);
    std::wstring wide(text, text + std::strlen(text));
    SIZE size{};
    GetTextExtentPoint32W(dc, wide.c_str(), int(wide.size()), &size);
    SetBkMode(dc, TRANSPARENT);
    int x = (side - size.cx) / 2, y = (side - size.cy) / 2;
    SetTextColor(dc, RGB(10, 10, 14));
    for (int dx = -2; dx <= 2; dx += 2)
        for (int dy = -2; dy <= 2; dy += 2)
            if (dx || dy) TextOutW(dc, x + dx, y + dy, wide.c_str(), int(wide.size()));
    SetTextColor(dc, RGB(255, 255, 255));
    TextOutW(dc, x, y, wide.c_str(), int(wide.size()));
    GdiFlush();
    std::vector<uint8_t> out(size_t(side) * side * 4);
    const uint8_t* p = static_cast<const uint8_t*>(bits);
    for (size_t i = 0; i < size_t(side) * side; ++i) {
        out[i * 4] = p[i * 4 + 2];
        out[i * 4 + 1] = p[i * 4 + 1];
        out[i * 4 + 2] = p[i * 4];
        out[i * 4 + 3] = 255;
    }
    SelectObject(dc, was);
    DeleteObject(font);
    DeleteObject(bmp);
    DeleteDC(dc);
    return out;
}

static uint32_t addBadgeStyle(const char* name, uint32_t colour, const char* tag) {
    if (!g_uiReady || !g_ui.map_sprite_add || !g_ui.map_style_add) return 0;
    std::vector<uint8_t> px = makeBadge(colour, tag);
    if (px.empty()) return 0;
    vise_gameui_map_sprite_v1 sprite{};
    sprite.size = sizeof(sprite);
    sprite.flags = VISE_GAMEUI_MAP_SPRITE_RIM | VISE_GAMEUI_MAP_SPRITE_RIM_COLOR;
    sprite.name = name;
    sprite.rgba = px.data();
    sprite.width = sprite.height = 128;
    sprite.shape = VISE_GAMEUI_MAP_SPRITE_SHAPE_CIRCLE;
    sprite.fit = VISE_GAMEUI_MAP_SPRITE_FIT_COVER;
    sprite.rim_width = 8;
    sprite.rim_color = 0xFFFFFF;
    uint32_t spriteHash = 0;
    if (g_ui.map_sprite_add(g_ui.ctx, &sprite, &spriteHash) != VISE_OK || !spriteHash) return 0;
    vise_gameui_map_style_v1 style{};
    style.size = sizeof(style);
    style.name = name;
    style.parent_style = 0xFA79D23F;
    style.sprite = spriteHash;
    style.flags = VISE_GAMEUI_MAP_STYLE_SCALE;
    style.scale = 1.5f;
    uint32_t out = 0;
    if (g_ui.map_style_add(g_ui.ctx, &style, &out) != VISE_OK) {
        style.flags = 0;
        style.scale = 0;
        if (g_ui.map_style_add(g_ui.ctx, &style, &out) != VISE_OK) return 0;
    }
    return out;
}

void setupMapLooks() {
    if (g_uiReady) return;
    static uint64_t next = 0;
    static int tries = 0;
    if (nowMs() < next) return;
    next = nowMs() + 2000;
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    if (!core) {
        if (++tries >= 30) logf("map badges off: VISE is not running");
        return;
    }
    auto getApi = reinterpret_cast<int (*)(void*, uint32_t)>(GetProcAddress(core, "vise_core_get_gameui_api"));
    vise_gameui_api_v1 ui{};
    if (!getApi || !getApi(&ui, sizeof(ui)) || !ui.available || !ui.map_style_add || !ui.map_sprite_add) {
        if (++tries >= 30) logf("map badges off: VISE game UI is not ready");
        return;
    }
    g_ui = ui;
    g_uiReady = true;
    for (const auto& [id, gang] : g_gangs) {
        std::string style = "gt_" + id;
        for (char& c : style)
            if (c >= 'A' && c <= 'Z') c = char(c + 32);
        g_badgeStyle[id] = addBadgeStyle(style.c_str(), ownerBadgeColour(id, false), gang.tag.c_str());
    }
    g_badgeStyle["WAR"] = addBadgeStyle("gt_war", ownerBadgeColour("", true), "!");
    logf("map badges ready");
    for (Zone& z : g_zones) {
        z.shown.clear();
        showZone(z);
    }
}

static const char* ownerFill(const std::string& owner, bool pulse) {
    if (pulse) return "BLIP_STYLE_WANTED_RADIUS";
    auto it = g_gangs.find(owner);
    return it == g_gangs.end() || it->second.circle.empty() ? "blip_style_area" : it->second.circle.c_str();
}

static void clearFill(Zone& z) {
    removeBlip(z.blip);
    for (int& layer : z.layers) removeBlip(layer);
    z.layers.clear();
}

static void ensureZoneVolume(Zone& z) {
    if (z.volume) return;
    std::vector<int> boxes;
    for (const Part& part : z.parts) {
        // This build's volume native takes radians. part.rot stays in degrees.
        float rot = part.rot * 0.01745329252f;
        int vol = VOLUME::_CREATE_VOLUME_BY_HASH(
            joaat("volBox"), vec(part.x, part.y, part.z), vec(0, 0, rot), vec(part.sx, part.sy, part.sz));
        if (vol && vol != -1) {
            boxes.push_back(vol);
            g_volumes.push_back(vol);
        }
    }
    if (boxes.empty()) return;
    int drawn = boxes[0];
    if (boxes.size() > 1) {
        int agg = VOLUME::CREATE_VOLUME_AGGREGATE();
        if (agg && agg != -1) {
            g_volumes.push_back(agg);
            for (int vol : boxes) VOLUME::_ADD_BOUNDS_TO_AGGREGATE_VOLUME(agg, vol);
            drawn = agg;
        }
    }
    z.volume = drawn;
}

void showZone(Zone& z) {
    std::string owner = dominant(z);
    const int layers = z.pulse || owner.empty() ? 1 : zoneDensity(z) + 1;
    std::string key = owner + (z.pulse ? ":war" : ":hold") + std::to_string(layers);
    if (z.shown == key && blipHere(z.blip)) return;
    clearFill(z);
    removeBlip(z.badge);
    ensureZoneVolume(z);
    Vector3 center = zoneCenter(z);
    const char* fill = ownerFill(owner, z.pulse);
    // Volume fills use the game's style palette, not arbitrary RGB. Stack
    // the same aggregate and hide every layer's default center sprite.
    for (int i = 0; z.volume && i < layers; ++i) {
        int b = MAP::_BLIP_ADD_FOR_VOLUME(joaat(fill), z.volume, FALSE);
        if (!b || b == -1) break;
        if (i == 0) z.blip = b;
        else if (b != z.blip) z.layers.push_back(b);
        if (std::strcmp(fill, "blip_style_companion") != 0)
            HUD::SET_BLIP_SPRITE(b, joaat("blip_null"), FALSE);
        if (!z.pulse) MAP::BLIP_ADD_MODIFIER(b, joaat("blip_modifier_short_range"));
    }
    // Only Jason's House keeps a map label, the San4San S4 badge.
    uint32_t badge = 0;
    if (z.id == "jason_house") {
        auto it = g_badgeStyle.find(g_cfg.playerGang);
        if (it != g_badgeStyle.end()) badge = it->second;
    }
    if (badge) {
        z.badge = MAP::BLIP_ADD_FOR_COORDS(badge, center);
        if (z.badge) MAP::BLIP_ADD_MODIFIER(z.badge, joaat("blip_modifier_short_range"));
    }
    z.shown = key;
    logf("map %s owner=%s polygon=%s layers=%d vol=%d blip=%d badge=%d", z.id.c_str(),
         owner.empty() ? "NONE" : owner.c_str(), fill, 1 + int(z.layers.size()), z.volume, z.blip, z.badge);
}

void refreshMaps() {
    for (Zone& z : g_zones) showZone(z);
}

struct SubtitleLine {
    std::string text;
    int ms = 5000;
};

static std::vector<SubtitleLine> g_subtitles;
static uint64_t g_subtitleUntil = 0;

void queueSubtitle(const char* text) {
    if (!text || !text[0]) return;
    g_subtitles.push_back({text, 5500});
}

void tickSubtitles() {
    if (nowMs() < g_subtitleUntil || g_subtitles.empty()) return;
    SubtitleLine line = g_subtitles.front();
    g_subtitles.erase(g_subtitles.begin());
    using HudSubtitle = uint32_t (*)(const char*, int);
    static HudSubtitle show = reinterpret_cast<HudSubtitle>(
        GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "hudSubtitle"));
    uint32_t handle = show ? show(line.text.c_str(), line.ms) : 0;
    if (!handle) showNotification(line.text.c_str());
    g_subtitleUntil = nowMs() + uint64_t(line.ms);
}

void drawZones() {
    for (Zone& z : g_zones) {
        z.shown.clear();
        showZone(z);
        logColor(z);
    }
}

void pauseGangs() {
    resetWar();
    clearWeaponRequests();
    clearEnemyMarks();
    clearRecruitMarks();
    releaseWave();
    clearInvasionCars();
    clearPatrol();
    for (Ped p : g_recruits) deletePed(p);
    g_recruits.clear();
    resetCrew();
    clearDebugHigh();
#ifdef GT_DEV
    clearPedGrid();
#endif
    clearGangLook();
    clearHomeCash();
    clearHouseCrack();
    for (Zone& z : g_zones) {
        clearZonePeds(z);
        clearFill(z);
        removeBlip(z.badge);
        z.shown.clear();
        z.volume = 0;
        z.active = false;
    }
    for (int vol : g_volumes) VOLUME::DELETE_VOLUME(vol);
    g_volumes.clear();
    forgetVehicles();
    g_ready = false;
}

bool worldBusy() {
    return CAM::IS_SCREEN_FADED_OUT() || DLC::GET_IS_LOADING_SCREEN_ACTIVE();
}

bool worldLost() {
    if (!g_ready || g_zones.empty()) return false;
    for (const Zone& z : g_zones) {
        if (blipHere(z.blip)) return false;
    }
    return g_zones[0].blip != 0;
}

bool worldStillPopulated() {
    auto live = [](Ped p) { return exists(p); };
    for (const Zone& z : g_zones) {
        for (const auto& member : z.peds)
            if (live(member.ped)) return true;
        for (Vehicle car : z.cars)
            if (exists(car)) return true;
        if (exists(z.bike)) return true;
    }
    for (const auto& member : g_wave)
        if (live(member.ped)) return true;
    for (Ped recruit : g_recruits)
        if (live(recruit)) return true;
    return false;
}

void rebuildMap() {
    for (Zone& z : g_zones) {
        clearFill(z);
        removeBlip(z.badge);
        z.volume = 0;
        z.shown.clear();
    }
    for (int vol : g_volumes) VOLUME::DELETE_VOLUME(vol);
    g_volumes.clear();
    drawZones();
}

static std::map<uint64_t, int> g_enemyBlips;

static uint64_t pedKey(Ped p) { return p.a ^ (p.b << 1); }

static int addEnemyBlip(Ped p) {
    int b = MAP::BLIP_ADD_FOR_COORDS(joaat("blip_style_heat_vehicle"), coords(p));
    if (!b || b == -1) return 0;
    int attached = vh::invoke<int>(0x62918CED7CBC0752ull, b, p, int(0x48C76438u), 0, TRUE);
    if (attached != 0 && attached != -1) b = attached;
    HUD::SET_BLIP_SPRITE(b, joaat("blip_npc"), FALSE);
    HUD::SET_BLIP_SCALE(b, 0.8f);
    return b;
}

void dropEnemyMark(Ped p) {
    uint64_t key = pedKey(p);
    auto it = g_enemyBlips.find(key);
    if (it == g_enemyBlips.end()) return;
    removeBlip(it->second);
    g_enemyBlips.erase(it);
}

void clearEnemyMarks() {
    for (auto& [key, blip] : g_enemyBlips) removeBlip(blip);
    g_enemyBlips.clear();
}

static void markEnemy(Ped p) {
    if (killed(p)) {
        dropEnemyMark(p);
        return;
    }
    uint64_t key = pedKey(p);
    int& blip = g_enemyBlips[key];
    if (blipHere(blip)) return;
    removeBlip(blip);
    blip = addEnemyBlip(p);
}

static bool inSight(Ped p) {
    Ped player = me();
    if (!player.valid()) return false;
    Vector3 a = coords(p), b = coords(player);
    if (dist2(a.x, a.y, b.x, b.y) > 55.f * 55.f) return false;
    return ENTITY::IS_ENTITY_ON_SCREEN(p) || dist2(a.x, a.y, b.x, b.y) <= 28.f * 28.f;
}

void tickEnemyMarks() {
    std::map<uint64_t, bool> live;
    auto consider = [&](Ped p) {
        if (killed(p) || !inSight(p)) {
            dropEnemyMark(p);
            return;
        }
        live[pedKey(p)] = true;
        markEnemy(p);
    };
    for (const Zone& z : g_zones) {
        std::string owner = dominant(z);
        if (owner.empty() || owner == g_cfg.playerGang) continue;
        if (!z.provoked && !(g_fight >= 0 && &g_zones[g_fight] == &z)) continue;
        for (const auto& member : z.peds) consider(member.ped);
    }
    for (const auto& member : g_wave) consider(member.ped);
    for (auto it = g_enemyBlips.begin(); it != g_enemyBlips.end();) {
        if (live.count(it->first)) {
            ++it;
            continue;
        }
        removeBlip(it->second);
        it = g_enemyBlips.erase(it);
    }
}

static std::map<uint64_t, int> g_recruitBlips;

static int addRecruitBlip(Ped p) {
    int b = MAP::BLIP_ADD_FOR_COORDS(joaat("blip_style_companion"), coords(p));
    if (!b || b == -1) return 0;
    int attached = vh::invoke<int>(0x62918CED7CBC0752ull, b, p, int(0x48C76438u), 0, TRUE);
    if (attached != 0 && attached != -1) b = attached;
    HUD::SET_BLIP_SPRITE(b, joaat("blip_npc"), FALSE);
    HUD::SET_BLIP_SCALE(b, 0.8f);
    return b;
}

void clearRecruitMarks() {
    for (auto& [key, blip] : g_recruitBlips) removeBlip(blip);
    g_recruitBlips.clear();
}

void tickRecruitMarks() {
    std::map<uint64_t, bool> live;
    for (Ped p : g_recruits) {
        if (killed(p)) continue;
        uint64_t key = pedKey(p);
        live[key] = true;
        int& blip = g_recruitBlips[key];
        if (blipHere(blip)) continue;
        removeBlip(blip);
        blip = addRecruitBlip(p);
    }
    for (auto it = g_recruitBlips.begin(); it != g_recruitBlips.end();) {
        if (live.count(it->first)) {
            ++it;
            continue;
        }
        removeBlip(it->second);
        it = g_recruitBlips.erase(it);
    }
}

void forgetWorld() {
    resetWar();
    clearWeaponRequests();
    // A false reset used to drop these handles and leave the old gang in the
    // world. Delete anyone still here before the next spawn.
    releaseWave();
    for (Ped recruit : g_recruits) deletePed(recruit);
    clearInvasionCars();
    clearPatrol();
    forgetVehicles();
    clearEnemyMarks();
    clearRecruitMarks();
    g_recruits.clear();
    resetCrew();
    for (int vol : g_volumes) VOLUME::DELETE_VOLUME(vol);
    g_volumes.clear();
    clearDebugHigh();
#ifdef GT_DEV
    clearPedGrid();
#endif
    clearGangLook();
    clearHomeCash();
    clearHouseCrack();
    for (Zone& z : g_zones) {
        clearZonePeds(z);
        clearFill(z);
        removeBlip(z.badge);
        z.bike = Vehicle{};
        z.spawned = false;
        z.armedTier = -1;
        z.carFixAt = 0;
        z.heldBy.clear();
        z.layers.clear();
        z.refillAt = 0;
        z.volume = 0;
        z.shown.clear();
        z.active = false;
        z.pulse = false;
    }
    g_ready = false;
}
