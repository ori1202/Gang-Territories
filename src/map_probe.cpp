// Dev-only map probe. 40 labeled zone draws in the northwest of the map.
#include "common.hpp"
#include "vise/game_ui.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct Probe {
    int blip = 0;
    int badge = 0;
    int volume = 0;
    std::vector<int> extra;
};

static std::vector<Probe> g_probes;
static bool g_probeReady = false;
static vise_gameui_api_v1 g_probeUi{};
static bool g_probeUiReady = false;

static constexpr float kOriginX = -6400.f;
static constexpr float kOriginY = 6700.f;
static constexpr float kStep = 220.f;
static constexpr int kCols = 8;

static Vector3 cellPos(int index) {
    int col = index % kCols;
    int row = index / kCols;
    return vec(kOriginX + float(col) * kStep, kOriginY - float(row) * kStep, 20.f);
}

static int makeBox(const Vector3& c, float rot, float sx, float sy) {
    int vol = VOLUME::_CREATE_VOLUME_BY_HASH(joaat("volBox"), c, vec(0, 0, rot), vec(sx, sy, 40.f));
    return (vol && vol != -1) ? vol : 0;
}

static int makeShape(const char* shape, const Vector3& c, float sx, float sy) {
    int vol = VOLUME::_CREATE_VOLUME_BY_HASH(joaat(shape), c, vec(0, 0, 0), vec(sx, sy, 40.f));
    return (vol && vol != -1) ? vol : 0;
}

static void tint(int blip, uint32_t colour) {
    if (!blip) return;
    vh::invoke<BOOL>(0xB8122E322D15FD34ull, blip, TRUE, colour);
}

static uint32_t numberBadge(int n) {
    if (!g_probeUiReady || !g_probeUi.map_sprite_add || !g_probeUi.map_style_add) return 0;
    char name[32];
    snprintf(name, sizeof(name), "gt_probe_%d", n);
    constexpr int side = 64;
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
        return 0;
    }
    HGDIOBJ was = SelectObject(dc, bmp);
    HBRUSH brush = CreateSolidBrush(RGB(18, 18, 22));
    RECT all{0, 0, side, side};
    FillRect(dc, &all, brush);
    DeleteObject(brush);
    char label[8];
    snprintf(label, sizeof(label), "%d", n);
    HFONT font = CreateFontW(-28, 0, 0, 0, FW_HEAVY, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Arial");
    SelectObject(dc, font);
    std::wstring wide(label, label + std::strlen(label));
    SIZE size{};
    GetTextExtentPoint32W(dc, wide.c_str(), int(wide.size()), &size);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    TextOutW(dc, (side - size.cx) / 2, (side - size.cy) / 2, wide.c_str(), int(wide.size()));
    GdiFlush();
    std::vector<uint8_t> px(size_t(side) * side * 4);
    const uint8_t* src = static_cast<const uint8_t*>(bits);
    for (size_t i = 0; i < size_t(side) * side; ++i) {
        px[i * 4] = src[i * 4 + 2];
        px[i * 4 + 1] = src[i * 4 + 1];
        px[i * 4 + 2] = src[i * 4];
        px[i * 4 + 3] = 255;
    }
    SelectObject(dc, was);
    DeleteObject(font);
    DeleteObject(bmp);
    DeleteDC(dc);
    vise_gameui_map_sprite_v1 sprite{};
    sprite.size = sizeof(sprite);
    sprite.name = name;
    sprite.rgba = px.data();
    sprite.width = sprite.height = side;
    sprite.shape = VISE_GAMEUI_MAP_SPRITE_SHAPE_ROUNDED;
    sprite.fit = VISE_GAMEUI_MAP_SPRITE_FIT_COVER;
    uint32_t spriteHash = 0;
    if (g_probeUi.map_sprite_add(g_probeUi.ctx, &sprite, &spriteHash) != VISE_OK || !spriteHash) return 0;
    vise_gameui_map_style_v1 style{};
    style.size = sizeof(style);
    style.name = name;
    style.parent_style = joaat("blip_style_objective");
    style.sprite = spriteHash;
    style.flags = VISE_GAMEUI_MAP_STYLE_SCALE;
    style.scale = 0.8f;
    uint32_t out = 0;
    if (g_probeUi.map_style_add(g_probeUi.ctx, &style, &out) != VISE_OK) return 0;
    return out;
}

static uint32_t areaStyle(const char* name, const char* parent, uint32_t colour) {
    if (!g_probeUiReady || !g_probeUi.map_style_add) return 0;
    vise_gameui_map_style_v1 style{};
    style.size = sizeof(style);
    style.name = name;
    style.parent_style = joaat(parent);
    style.flags = VISE_GAMEUI_MAP_STYLE_FRAME_COLOR | VISE_GAMEUI_MAP_STYLE_SPRITE_COLOR;
    style.frame_color = colour;
    style.sprite_color = colour;
    uint32_t out = 0;
    if (g_probeUi.map_style_add(g_probeUi.ctx, &style, &out) != VISE_OK) return 0;
    return out;
}

static void addVolumeProbe(Probe& p, const Vector3& c, uint32_t style, BOOL flag, const char* shape, float rot) {
    if (shape == std::string("agg")) {
        int a = makeBox(vec(c.x - 18.f, c.y, c.z), 18.f, 70.f, 36.f);
        int b = makeBox(vec(c.x + 22.f, c.y + 10.f, c.z), 18.f, 40.f, 55.f);
        int agg = VOLUME::CREATE_VOLUME_AGGREGATE();
        if (a) VOLUME::_ADD_BOUNDS_TO_AGGREGATE_VOLUME(agg, a);
        if (b) VOLUME::_ADD_BOUNDS_TO_AGGREGATE_VOLUME(agg, b);
        p.volume = agg;
        p.extra.push_back(a);
        p.extra.push_back(b);
    } else if (shape == std::string("volBox")) {
        p.volume = makeBox(c, rot, 90.f, 48.f);
    } else {
        p.volume = makeShape(shape, c, 70.f, 70.f);
    }
    if (p.volume) p.blip = MAP::_BLIP_ADD_FOR_VOLUME(style, p.volume, flag);
}

static void buildProbe(int index, Probe& p) {
    Vector3 c = cellPos(index);
    const uint32_t area = joaat("blip_style_area");
    const uint32_t bounds = joaat("BLIP_STYLE_AREA_BOUNDS");
    const uint32_t overlay = joaat("BLIP_STYLE_AREA_BOUNDS_OVERLAY");
    const uint32_t wanted = joaat("BLIP_STYLE_WANTED_RADIUS");
    const uint32_t activity = joaat("blip_style_activity");
    const uint32_t companion = joaat("blip_style_companion");
    const uint32_t friendly = joaat("blip_style_friendly");
    const uint32_t debugGreen = joaat("blip_style_debug_green");
    const uint32_t debugRed = joaat("blip_style_debug_red");
    const uint32_t debugBlue = joaat("blip_style_debug_blue");
    const uint32_t debugYellow = joaat("blip_style_debug_yellow");
    const uint32_t green = 0x30A77F66;
    auto paint = [&](uint32_t style, const char* shape, uint32_t colour) {
        addVolumeProbe(p, c, style, FALSE, shape, 0.f);
        if (colour) tint(p.blip, colour);
    };
    switch (index) {
    case 0: p.blip = MAP::BLIP_ADD_FOR_RADIUS(debugGreen, c, 55.f, FALSE); break;
    case 1: paint(debugGreen, "volBox", 0); break;
    case 2: paint(debugGreen, "volCylinder", 0); break;
    case 3: paint(debugGreen, "volSphere", 0); break;
    case 4: paint(debugGreen, "agg", 0); break;
    case 5: p.blip = MAP::BLIP_ADD_FOR_RADIUS(companion, c, 55.f, FALSE); break;
    case 6: paint(companion, "volBox", 0); break;
    case 7: p.blip = MAP::BLIP_ADD_FOR_RADIUS(friendly, c, 55.f, FALSE); break;
    case 8: paint(area, "volBox", 0); if (p.blip) MAP::_BLIP_ADD_STYLE(p.blip, debugGreen); break;
    case 9: paint(area, "volBox", 0); if (p.blip) MAP::_BLIP_SET_STYLE(p.blip, debugGreen); break;
    case 10: paint(area, "agg", 0); if (p.blip) MAP::_BLIP_ADD_STYLE(p.blip, debugGreen); break;
    case 11: paint(area, "volBox", 0); if (p.blip) MAP::_BLIP_ADD_STYLE(p.blip, companion); break;
    case 12: paint(debugGreen, "volBox", green); break;
    case 13: p.blip = MAP::BLIP_ADD_FOR_RADIUS(debugGreen, c, 55.f, FALSE); tint(p.blip, green); break;
    case 14: p.blip = MAP::BLIP_ADD_FOR_RADIUS(companion, c, 55.f, FALSE); tint(p.blip, green); break;
    case 15: paint(area, "volBox", green); break;
    case 16: paint(area, "agg", green); break;
    case 17: paint(companion, "volBox", green); break;
    case 18: paint(areaStyle("gt_green_debug", "blip_style_debug_green", 0x30A77F66), "volBox", 0); break;
    case 19: paint(areaStyle("gt_green_comp", "blip_style_companion", 0x22E5D4), "volBox", 0); break;
    case 20: paint(areaStyle("gt_green_area", "blip_style_area", 0x30A77F66), "volBox", 0); break;
    case 21: p.blip = MAP::BLIP_ADD_FOR_RADIUS(friendly, c, 55.f, FALSE); break;
    case 22: p.blip = MAP::BLIP_ADD_FOR_RADIUS(debugRed, c, 55.f, FALSE); break;
    case 23: p.blip = MAP::BLIP_ADD_FOR_RADIUS(debugBlue, c, 55.f, FALSE); break;
    case 24: p.blip = MAP::BLIP_ADD_FOR_RADIUS(debugYellow, c, 55.f, FALSE); break;
    case 25: paint(debugGreen, "volCylinder", 0); break;
    case 26: paint(debugGreen, "volSphere", 0); break;
    case 27: paint(debugGreen, "agg", 0); break;
    case 28: paint(area, "volBox", 0); if (p.blip) MAP::_BLIP_SET_STYLE(p.blip, companion); break;
    case 29: paint(wanted, "volBox", 0); if (p.blip) MAP::_BLIP_ADD_STYLE(p.blip, debugGreen); break;
    case 30: paint(debugGreen, "volBox", 0); if (p.blip) MAP::_BLIP_ADD_STYLE(p.blip, area); break;
    case 31: p.blip = MAP::BLIP_ADD_FOR_RADIUS(debugGreen, c, 55.f, FALSE); if (p.blip) MAP::_BLIP_ADD_STYLE(p.blip, companion); break;
    case 32: paint(companion, "agg", 0); break;
    case 33: paint(companion, "volCylinder", 0); break;
    case 34: paint(debugGreen, "volBox", 0x41DD2EAF); break;
    case 35: p.blip = MAP::BLIP_ADD_FOR_RADIUS(companion, c, 55.f, FALSE); tint(p.blip, 0x41DD2EAF); break;
    case 36: paint(area, "volBox", 0); if (p.blip) { MAP::_BLIP_ADD_STYLE(p.blip, debugGreen); tint(p.blip, green); } break;
    case 37: paint(debugGreen, "volBox", 0); if (p.blip) MAP::_BLIP_ADD_STYLE(p.blip, companion); break;
    case 38: p.blip = MAP::BLIP_ADD_FOR_RADIUS(activity, c, 55.f, FALSE); break;
    case 39: paint(area, "volBox", 0); break;
    default: break;
    }
    (void)bounds;
    (void)overlay;
    uint32_t badge = numberBadge(index + 1);
    if (badge) p.badge = MAP::BLIP_ADD_FOR_COORDS(badge, c);
    else p.badge = MAP::BLIP_ADD_FOR_COORDS(joaat("blip_style_objective"), c);
    if (p.blip) MAP::BLIP_ADD_MODIFIER(p.blip, joaat("blip_modifier_short_range"));
    if (p.badge) MAP::BLIP_ADD_MODIFIER(p.badge, joaat("blip_modifier_short_range"));
    logf("map probe %d blip=%d badge=%d vol=%d at (%.0f, %.0f)", index + 1, p.blip, p.badge, p.volume, c.x, c.y);
}

static void buildOverlap(int label, int source, Probe& p) {
    Vector3 c = cellPos(source);
    c.x += 34.f;
    c.y -= 18.f;
    const uint32_t area = joaat("blip_style_area");
    if (source == 0) addVolumeProbe(p, c, area, FALSE, "volBox", 0.f);
    else if (source == 8) addVolumeProbe(p, c, area, FALSE, "volCylinder", 0.f);
    else if (source == 9) addVolumeProbe(p, c, area, FALSE, "volSphere", 0.f);
    else if (source == 10) addVolumeProbe(p, c, area, FALSE, "agg", 0.f);
    else if (source == 5) addVolumeProbe(p, c, joaat("BLIP_STYLE_WANTED_RADIUS"), FALSE, "volBox", 0.f);
    else if (source == 24) {
        addVolumeProbe(p, c, area, FALSE, "volBox", 0.f);
        tint(p.blip, 0x41DD2EAF);
    }
    uint32_t badge = numberBadge(label);
    if (badge) p.badge = MAP::BLIP_ADD_FOR_COORDS(badge, c);
    else p.badge = MAP::BLIP_ADD_FOR_COORDS(joaat("blip_style_objective"), c);
    if (p.blip) MAP::BLIP_ADD_MODIFIER(p.blip, joaat("blip_modifier_short_range"));
    if (p.badge) MAP::BLIP_ADD_MODIFIER(p.badge, joaat("blip_modifier_short_range"));
    logf("map probe overlap %d from %d blip=%d at (%.0f, %.0f)", label, source + 1, p.blip, c.x, c.y);
}

static void ensureProbeUi() {
    if (g_probeUiReady) return;
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    if (!core) return;
    auto getApi = reinterpret_cast<int (*)(void*, uint32_t)>(GetProcAddress(core, "vise_core_get_gameui_api"));
    vise_gameui_api_v1 ui{};
    if (!getApi || !getApi(&ui, sizeof(ui)) || !ui.available) return;
    g_probeUi = ui;
    g_probeUiReady = true;
}

void clearMapProbe() {
    for (Probe& p : g_probes) {
        removeBlip(p.blip);
        removeBlip(p.badge);
        for (int b : p.extra) {
            int blip = b;
            if (blip && HUD::DOES_BLIP_EXIST(blip)) removeBlip(blip);
            else if (b) VOLUME::DELETE_VOLUME(b);
        }
        if (p.volume) VOLUME::DELETE_VOLUME(p.volume);
    }
    g_probes.clear();
    g_probeReady = false;
}

void tickMapProbe() {
    if (g_probeReady) return;
    ensureProbeUi();
    g_probes.assign(40, Probe{});
    for (int i = 0; i < 40; ++i) buildProbe(i, g_probes[i]);
    g_probeReady = true;
    logf("map probe ready: 40 green cells at northwest, origin (%.0f, %.0f)", kOriginX, kOriginY);
    showNotification("Map probe: open the pause map, top left");
}
