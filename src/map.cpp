#include "common.hpp"
#include "vise/game_ui.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

void removeBlip(int& blip) {
    if (!blip) return;
    alignas(16) uint64_t cell[2] = {uint64_t(uint32_t(blip)), 0};
    HUD::REMOVE_BLIP(reinterpret_cast<uint64_t>(cell));
    blip = 0;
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

static const char* ownerCircle(const std::string& owner, bool pulse) {
    if (pulse) return "blip_style_objective";
    if (owner == g_cfg.playerGang) return "blip_style_companion";
    if (!owner.empty() && owner != g_cfg.playerGang) return "blip_style_objective";
    return "blip_style_store";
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
    if (owner == g_cfg.playerGang) return "blip_style_companion";
    if (!owner.empty()) return "blip_style_area";
    return "blip_style_area";
}

static void ensureZoneVolume(Zone& z) {
    if (z.volume) return;
    std::vector<int> boxes;
    for (const Part& part : z.parts) {
        int vol = VOLUME::_CREATE_VOLUME_BY_HASH(
            joaat("volBox"), vec(part.x, part.y, part.z), vec(0, 0, part.rot), vec(part.sx, part.sy, part.sz));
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
    std::string key = owner + (z.pulse ? ":war" : ":hold");
    if (z.shown == key && z.blip && HUD::DOES_BLIP_EXIST(z.blip)) return;
    removeBlip(z.blip);
    removeBlip(z.badge);
    ensureZoneVolume(z);
    Vector3 center = zoneCenter(z);
    const char* fill = ownerFill(owner, z.pulse);
    if (z.volume) z.blip = MAP::_BLIP_ADD_FOR_VOLUME(joaat(fill), z.volume, FALSE);
    // Area and wanted fills carry the default blip_code_level icon at the zone
    // center. Companion does not show that extra mark. Replace the volume icon
    // so the polygon fill stays and the gang badge is the only center mark.
    if (z.blip && std::strcmp(fill, "blip_style_companion") != 0)
        HUD::SET_BLIP_SPRITE(z.blip, joaat("blip_null"), FALSE);
    // Area, companion, wanted, and safehouse styles are range Always, so an
    // off-view zone still draws the guiding arrow that belongs to the blip.
    if (z.blip) MAP::BLIP_ADD_MODIFIER(z.blip, joaat("blip_modifier_short_range"));
    uint32_t badge = 0;
    if (z.pulse) badge = g_badgeStyle["WAR"];
    else if (g_badgeStyle.count(owner)) badge = g_badgeStyle[owner];
    if (badge) {
        z.badge = MAP::BLIP_ADD_FOR_COORDS(badge, center);
        if (z.badge) MAP::BLIP_ADD_MODIFIER(z.badge, joaat("blip_modifier_short_range"));
    }
    z.shown = key;
    logf("map %s owner=%s polygon=%s vol=%d blip=%d badge=%d", z.id.c_str(),
         owner.empty() ? "NONE" : owner.c_str(), fill, z.volume, z.blip, z.badge);
}

void refreshMaps() {
    for (Zone& z : g_zones) showZone(z);
}

static float textWidth(const std::string& s, float size) { return float(s.size()) * size * 0.28f * (16.f / 9.f) / 1.777f; }

static void drawPanel(const char* title, const std::string& l1, const std::string& l2, uint32_t accent) {
    const float x = 0.015f, y = 0.60f;
    const float w = std::max({0.28f, textWidth(l1, 0.021f) + 0.024f, textWidth(l2, 0.018f) + 0.024f});
    drawRect(x, y, w, 0.085f, 0x0D0A1AC8);
    drawRect(x, y, 0.004f, 0.085f, accent);
    drawText(title, x + 0.011f, y + 0.004f, 0.019f, 0x9B8DB8FF, 0);
    drawText(l1.c_str(), x + 0.011f, y + 0.029f, 0.021f, 0xF5EFFFFF, 0);
    drawText(l2.c_str(), x + 0.011f, y + 0.055f, 0.018f, 0xF5EFFFC0, 0);
}

void drawHud(int here) {
    char a[160], b[192];
    if (g_offense != Offense::None && g_fight >= 0) {
        const Zone& z = g_zones[g_fight];
        int wave = g_offense == Offense::Wave1 || g_offense == Offense::Pre1 ? 1
                 : g_offense == Offense::Wave2 || g_offense == Offense::Pre2 ? 2 : 3;
        snprintf(a, sizeof(a), "%s vs %s", z.name.c_str(), gangLabel(g_attacker).c_str());
        if (g_offense == Offense::Claim)
            snprintf(b, sizeof(b), "Stay here %.0f s until it is yours", std::max(0.f, g_claimMs / 1000.f));
        else if (g_leaveMs > 0)
            snprintf(b, sizeof(b), "Back in %.0f s or reputation drops", std::max(0.f, (g_bal.leaveFailMs - g_leaveMs) / 1000.f));
        else snprintf(b, sizeof(b), "Wave %d/3  |  %d left  |  %s %d  enemy %d", wave, int(g_wave.size()),
                      gangLabel(g_cfg.playerGang).c_str(), playerStrength(z), enemyStrength(z));
        drawPanel("GANG WAR", a, b, 0xFF4747FF);
        return;
    }
    if (g_defense != Defense::None && g_fight >= 0) {
        const Zone& z = g_zones[g_fight];
        snprintf(a, sizeof(a), "%s is attacking %s", gangLabel(g_attacker).c_str(), z.name.c_str());
        if (g_defense == Defense::Notified)
            snprintf(b, sizeof(b), "Get there in %.0f s or lose reputation", std::max(0.f, g_fightTimerMs / 1000.f));
        else snprintf(b, sizeof(b), "%d attackers left  |  %.0f s left", int(g_wave.size()), std::max(0.f, g_fightTimerMs / 1000.f));
        drawPanel("UNDER ATTACK", a, b, 0xFF4747FF);
        return;
    }
    if (here < 0) {
        int rivals = 0;
        for (const auto& [id, count] : g_zoneCounts)
            if (id != g_cfg.playerGang) rivals += count;
        snprintf(a, sizeof(a), "%s %d   rivals %d", gangLabel(g_cfg.playerGang).c_str(), zonesHeld(g_cfg.playerGang), rivals);
        snprintf(b, sizeof(b), "%.0f%% held  |  cash %d  |  respect %.0f", g_territoryPct * 100.f, g_cash, g_respect);
        drawPanel("TERRITORY", a, b, 0x22E5D4FF);
        return;
    }
    const Zone& z = g_zones[here];
    std::string owner = dominant(z);
    bool ours = playerControls(z);
    snprintf(a, sizeof(a), "%s: %s", z.name.c_str(), owner.empty() ? "Contested" : gangLabel(owner).c_str());
    if (ours) {
        snprintf(b, sizeof(b), "Yours  |  %s %d  rivals %d", gangLabel(g_cfg.playerGang).c_str(), playerStrength(z), enemyStrength(z));
    } else if (g_provocation > 0.f) {
        snprintf(b, sizeof(b), "Rival  |  %s %d  %s %d  |  war heat %.1f / 3", gangLabel(owner).c_str(), strengthOf(z, owner),
                 gangLabel(g_cfg.playerGang).c_str(), playerStrength(z), g_provocation);
    } else {
        snprintf(b, sizeof(b), "Rival turf  |  %s %d  %s %d", gangLabel(owner).c_str(), strengthOf(z, owner),
                 gangLabel(g_cfg.playerGang).c_str(), playerStrength(z));
    }
    drawPanel("TURF", a, b, ours ? 0x22E5D4FF : 0xFF8C42FF);
}

void drawZones() {
    for (Zone& z : g_zones) {
        removeBlip(z.blip);
        removeBlip(z.badge);
        z.shown.clear();
        z.volume = 0;
        std::vector<int> boxes;
        for (const Part& part : z.parts) {
            int vol = VOLUME::_CREATE_VOLUME_BY_HASH(
                joaat("volBox"), vec(part.x, part.y, part.z), vec(0, 0, part.rot), vec(part.sx, part.sy, part.sz));
            if (vol && vol != -1) {
                boxes.push_back(vol);
                g_volumes.push_back(vol);
            }
        }
        if (boxes.empty()) {
            logf("failed to create volumes for %s", z.id.c_str());
            continue;
        }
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
        z.shown.clear();
        showZone(z);
        logColor(z);
    }
}

void cleanupWorld() {
    clearEnemyMarks();
    for (Ped p : g_wave) deletePed(p);
    g_wave.clear();
    for (Ped p : g_recruits) deletePed(p);
    g_recruits.clear();
    resetCrew();
    for (Zone& z : g_zones) {
        clearZonePeds(z);
        removeBlip(z.blip);
        removeBlip(z.badge);
    }
    for (int vol : g_volumes) VOLUME::DELETE_VOLUME(vol);
    g_volumes.clear();
    holdPolice(false);
}

bool worldBusy() {
    return CAM::IS_SCREEN_FADED_OUT() || DLC::GET_IS_LOADING_SCREEN_ACTIVE();
}

bool worldLost() {
    if (!g_ready || g_zones.empty()) return false;
    for (const Zone& z : g_zones) {
        if (z.blip && HUD::DOES_BLIP_EXIST(z.blip)) return false;
    }
    return g_zones[0].blip != 0;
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
    if (blip && HUD::DOES_BLIP_EXIST(blip)) return;
    blip = addEnemyBlip(p);
}

void tickEnemyMarks() {
    std::map<uint64_t, bool> live;
    auto consider = [&](Ped p) {
        if (killed(p)) return;
        live[pedKey(p)] = true;
        markEnemy(p);
    };
    for (const Zone& z : g_zones) {
        std::string owner = dominant(z);
        if (owner.empty() || owner == g_cfg.playerGang) continue;
        for (Ped p : z.peds) consider(p);
    }
    for (Ped p : g_wave) consider(p);
    for (auto it = g_enemyBlips.begin(); it != g_enemyBlips.end();) {
        if (live.count(it->first)) {
            ++it;
            continue;
        }
        removeBlip(it->second);
        it = g_enemyBlips.erase(it);
    }
}

void forgetWorld() {
#ifdef GT_DEV
    clearMapProbe();
#endif
    clearEnemyMarks();
    g_wave.clear();
    g_recruits.clear();
    resetCrew();
    g_volumes.clear();
    for (Zone& z : g_zones) {
        z.peds.clear();
        z.cars.clear();
        z.bike = Vehicle{};
        z.spawned = false;
        z.armedTier = -1;
        z.carFixAt = 0;
        z.blip = 0;
        z.badge = 0;
        z.volume = 0;
        z.shown.clear();
        z.active = false;
        z.pulse = false;
    }
    g_offense = Offense::None;
    g_defense = Defense::None;
    g_fight = -1;
    g_attacker.clear();
    g_savedWanted = -1;
    g_ready = false;
    logf("save loaded, gang territories will start again");
}
