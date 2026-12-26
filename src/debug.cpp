// Dev-only balance window. Compile with ./build.sh dev.
#include "common.hpp"
#include "json.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

struct Row {
    std::string name;
    float* f = nullptr;
    int* i = nullptr;
    float step = 1.f;
    float lo = 0.f;
    float hi = 1000.f;
    std::string zoneId;
    std::string gangId;
};

static bool g_open = false;
static bool g_gridOpen = false;
static int g_sel = 0;
static bool g_was[256]{};

static bool tapped(int vk) {
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool hit = down && !g_was[vk];
    g_was[vk] = down;
    return hit;
}

static bool held(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

static void addFloat(std::vector<Row>& rows, const char* name, float* v, float step, float lo, float hi) {
    rows.push_back({name, v, nullptr, step, lo, hi, {}, {}});
}

static void addInt(std::vector<Row>& rows, const char* name, int* v, float step, float lo, float hi) {
    rows.push_back({name, nullptr, v, step, lo, hi, {}, {}});
}

static std::vector<Row> makeRows() {
    std::vector<Row> rows;
    addFloat(rows, "Respect", &g_respect, 1.f, 0.f, 200.f);
    addFloat(rows, "Start respect", &g_bal.startRespect, 1.f, 0.f, 80.f);
    rows.push_back({"Cash", nullptr, &g_cash, 50.f, 0.f, 100000.f, {}, {}});
    for (Zone& z : g_zones) {
        for (const auto& [id, gang] : g_gangs) {
            Row row;
            row.name = z.name + " " + gang.name;
            row.i = &z.strength[id];
            row.step = 5.f;
            row.lo = 0.f;
            row.hi = float(STRENGTH_MAX);
            row.zoneId = z.id;
            row.gangId = id;
            rows.push_back(row);
        }
    }
    addFloat(rows, "Wave gap ms", &g_bal.waveGapMs, 500.f, 10000.f, 30000.f);
    addFloat(rows, "Wave near", &g_bal.waveNear, 1.f, 10.f, 120.f);
    addInt(rows, "Wave ignore", &g_bal.waveIgnore, 1.f, 0.f, 1.f);
    addInt(rows, "Defenders", &g_bal.defenders, 1.f, 1.f, 12.f);
    addInt(rows, "Gang area min", &g_bal.gangAreaMin, 1.f, 1.f, 80.f);
    addInt(rows, "Player cap", &g_bal.playerCap, 1.f, 10.f, 255.f);
    addInt(rows, "Respect win", &g_bal.respectWin, 1.f, 0.f, 100.f);
    addInt(rows, "Respect lose defense", &g_bal.respectLoseDefense, 1.f, 0.f, 100.f);
    addInt(rows, "Recruit death respect", &g_bal.recruitDeathRespect, 1.f, 0.f, 50.f);
    addInt(rows, "Recruit need respect", &g_bal.recruitNeedRespect, 1.f, 0.f, 80.f);
    addInt(rows, "Recruit max", &g_bal.recruitMax, 1.f, 0.f, 12.f);
    addFloat(rows, "Recruit range", &g_bal.recruitRange, 1.f, 2.f, 40.f);
    addFloat(rows, "Horn range", &g_bal.hornRange, 1.f, 4.f, 60.f);
    addFloat(rows, "Crew fight range", &g_bal.crewFightRange, 1.f, 10.f, 120.f);
    addInt(rows, "Income base", &g_bal.incomeBase, 5.f, 0.f, 500.f);
    addFloat(rows, "Income every s", &g_bal.incomeEvery, 5.f, 5.f, 600.f);
    addFloat(rows, "Attack min ms", &g_bal.attackMinMs, 60000.f, 60000.f, 3600000.f);
    addFloat(rows, "Attack max ms", &g_bal.attackMaxMs, 60000.f, 60000.f, 3600000.f);
    addInt(rows, "Defend success", &g_bal.defendSuccess, 1.f, 0.f, 40.f);
    addFloat(rows, "Leave warn ms", &g_bal.leaveWarnMs, 1000.f, 1000.f, 60000.f);
    addFloat(rows, "Leave fail ms", &g_bal.leaveFailMs, 1000.f, 2000.f, 120000.f);
    addFloat(rows, "Leave pad", &g_bal.leavePad, 5.f, 0.f, 150.f);
    addFloat(rows, "Spawn range", &g_bal.spawnRange, 10.f, 40.f, 600.f);
    addFloat(rows, "Despawn range", &g_bal.despawnRange, 10.f, 60.f, 800.f);
    return rows;
}

static float rowValue(const Row& row) {
    if (row.f) return *row.f;
    if (row.i) return float(*row.i);
    return 0.f;
}

static void setRow(Row& row, float value) {
    value = std::max(row.lo, std::min(row.hi, value));
    if (row.f) *row.f = value;
    if (row.i) *row.i = int(value + (value >= 0.f ? 0.5f : -0.5f));
}

static void afterChange(const Row& row, int oldDefenders) {
    applyBalance();
    if (g_bal.defenders != oldDefenders) {
        for (Zone& z : g_zones) clearZonePeds(z);
    }
    if (!row.zoneId.empty()) {
        recompute();
        for (Zone& z : g_zones) {
            if (z.id != row.zoneId) continue;
            z.shown.clear();
            showZone(z);
        }
    }
    g_dirty = true;
}

void loadBalance() {
    std::string text = readFile(g_dir + L"\\GangTerritories\\balance.json");
    Json root;
    if (text.empty() || !jsonParse(text, root) || root.type != Json::OBJ) return;
    auto takeF = [&](const char* key, float& dst) {
        if (root.get(key)) dst = float(root.num(key, dst));
    };
    auto takeI = [&](const char* key, int& dst) {
        if (root.get(key)) dst = int(root.num(key, dst));
    };
    takeF("horn_range", g_bal.hornRange);
    takeF("crew_fight_range", g_bal.crewFightRange);
    takeF("recruit_range", g_bal.recruitRange);
    takeI("gang_area_min", g_bal.gangAreaMin);
    takeF("wave_gap_ms", g_bal.waveGapMs);
    takeF("leave_warn_ms", g_bal.leaveWarnMs);
    takeF("leave_fail_ms", g_bal.leaveFailMs);
    takeF("leave_pad", g_bal.leavePad);
    takeF("wave_near", g_bal.waveNear);
    takeI("wave_ignore", g_bal.waveIgnore);
    g_bal.waveIgnore = std::clamp(g_bal.waveIgnore, 0, 1);
    takeI("player_cap", g_bal.playerCap);
    takeI("respect_win", g_bal.respectWin);
    takeI("respect_lose_defense", g_bal.respectLoseDefense);
    takeI("recruit_death_respect", g_bal.recruitDeathRespect);
    takeI("defend_success", g_bal.defendSuccess);
    takeI("defenders", g_bal.defenders);
    takeI("recruit_need_respect", g_bal.recruitNeedRespect);
    takeI("recruit_max", g_bal.recruitMax);
    takeI("income_base", g_bal.incomeBase);
    takeF("income_every", g_bal.incomeEvery);
    takeF("attack_min_ms", g_bal.attackMinMs);
    takeF("attack_max_ms", g_bal.attackMaxMs);
    takeF("spawn_range", g_bal.spawnRange);
    takeF("despawn_range", g_bal.despawnRange);
    logf("loaded balance.json");
}

void saveBalance() {
    std::ostringstream ss;
    ss << "{\n"
       << "  \"horn_range\": " << g_bal.hornRange << ",\n"
       << "  \"crew_fight_range\": " << g_bal.crewFightRange << ",\n"
       << "  \"recruit_range\": " << g_bal.recruitRange << ",\n"
       << "  \"gang_area_min\": " << g_bal.gangAreaMin << ",\n"
       << "  \"wave_gap_ms\": " << g_bal.waveGapMs << ",\n"
       << "  \"leave_warn_ms\": " << g_bal.leaveWarnMs << ",\n"
       << "  \"leave_fail_ms\": " << g_bal.leaveFailMs << ",\n"
       << "  \"leave_pad\": " << g_bal.leavePad << ",\n"
       << "  \"wave_near\": " << g_bal.waveNear << ",\n"
       << "  \"wave_ignore\": " << g_bal.waveIgnore << ",\n"
       << "  \"player_cap\": " << g_bal.playerCap << ",\n"
       << "  \"respect_win\": " << g_bal.respectWin << ",\n"
       << "  \"respect_lose_defense\": " << g_bal.respectLoseDefense << ",\n"
       << "  \"recruit_death_respect\": " << g_bal.recruitDeathRespect << ",\n"
       << "  \"defend_success\": " << g_bal.defendSuccess << ",\n"
       << "  \"defenders\": " << g_bal.defenders << ",\n"
       << "  \"recruit_need_respect\": " << g_bal.recruitNeedRespect << ",\n"
       << "  \"recruit_max\": " << g_bal.recruitMax << ",\n"
       << "  \"income_base\": " << g_bal.incomeBase << ",\n"
       << "  \"income_every\": " << g_bal.incomeEvery << ",\n"
       << "  \"attack_min_ms\": " << g_bal.attackMinMs << ",\n"
       << "  \"attack_max_ms\": " << g_bal.attackMaxMs << ",\n"
       << "  \"spawn_range\": " << g_bal.spawnRange << ",\n"
       << "  \"despawn_range\": " << g_bal.despawnRange << "\n"
       << "}\n";
    if (writeFile(g_dir + L"\\GangTerritories\\balance.json", ss.str())) {
        logf("saved balance.json");
        showNotification("Balance saved");
    }
}

void tickDebug() {
    if (tapped(VK_F3)) {
        g_open = !g_open;
        if (g_open) g_gridOpen = false;
        logf("debug window %s", g_open ? "open" : "closed");
    }
    if (!g_open) return;

    std::vector<Row> rows = makeRows();
    if (rows.empty()) return;
    if (g_sel >= int(rows.size())) g_sel = int(rows.size()) - 1;
    if (g_sel < 0) g_sel = 0;

    if (tapped(VK_UP)) g_sel = (g_sel + int(rows.size()) - 1) % int(rows.size());
    if (tapped(VK_DOWN)) g_sel = (g_sel + 1) % int(rows.size());

    static uint64_t holdAt = 0;
    bool minus = held(VK_F4);
    bool plus = held(VK_F5);
    bool stepNow = tapped(VK_F4) || tapped(VK_F5);
    if ((minus || plus) && !stepNow && nowMs() >= holdAt) stepNow = true;
    if (stepNow && (minus || plus)) {
        holdAt = nowMs() + 120;
        float step = rows[g_sel].step * (held(VK_SHIFT) ? 5.f : 1.f);
        int oldDefenders = g_bal.defenders;
        setRow(rows[g_sel], rowValue(rows[g_sel]) + (plus ? step : -step));
        afterChange(rows[g_sel], oldDefenders);
        rows = makeRows();
    }

    const float x = 0.62f, y = 0.08f, w = 0.36f;
    const int visible = 16;
    int first = std::max(0, g_sel - visible / 2);
    if (first + visible > int(rows.size())) first = std::max(0, int(rows.size()) - visible);
    float h = 0.055f + float(std::min(visible, int(rows.size()))) * 0.028f;
    drawRect(x, y, w, h, 0x0D0A1AE0);
    drawRect(x, y, 0.004f, h, 0xFF4747FF);
    drawText("BALANCE DEV", x + 0.012f, y + 0.006f, 0.018f, 0xFF8C42FF, 0);
    drawText("F3 close  Up/Down select  F4 lower  F5 raise", x + 0.012f, y + 0.028f, 0.013f, 0xF5EFFFC0, 0);
    for (int i = 0; i < visible && first + i < int(rows.size()); ++i) {
        const Row& row = rows[first + i];
        char line[160];
        if (row.f) snprintf(line, sizeof(line), "%s  %.2f", row.name.c_str(), *row.f);
        else snprintf(line, sizeof(line), "%s  %d", row.name.c_str(), row.i ? *row.i : 0);
        uint32_t colour = (first + i == g_sel) ? 0xFFFFFFFF : 0xF5EFFFC0;
        drawText(line, x + 0.012f, y + 0.052f + float(i) * 0.028f, 0.015f, colour, 0);
    }
}

static int g_gridSel = 0;
static int g_zoneSel = 0;
static int g_scanMax = 64;
static int g_lowSeed = -1, g_highSeed = -1, g_lowCount = 0, g_highCount = 0;
static int g_scanMode = 0, g_scanAt = 0, g_scanBestSeed = 0, g_scanBestCount = 0;
static bool g_gridWas[256]{};

static bool gridTapped(int vk) {
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool hit = down && !g_gridWas[vk];
    g_gridWas[vk] = down;
    return hit;
}

static bool gridHeld(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

static int levelCount(const Zone& z, int level) {
    if (z.parts.empty()) return 0;
    float unit = std::min(z.parts[0].sx, z.parts[0].sy);
    for (const Part& part : z.parts) unit = std::min(unit, std::min(part.sx, part.sy));
    int n = 0;
    for (const Part& part : z.parts)
        if (unit > 0.f && int(std::lround(std::max(part.sx, part.sy) / unit)) == level) n++;
    return n;
}

static void applyGrid() {
    for (Zone& z : g_zones) {
        if (z.polygon.size() < 3) continue;
        if (!rebuildZoneGrid(z)) logf("grid rebuild failed for %s", z.id.c_str());
    }
    writeTrackedBoxes();
    rebuildMap();
}

static int boxesForSeed(Zone& z, int seed) {
    int old = z.seed;
    z.seed = seed;
    std::vector<GridBox> boxes;
    bool ok = boxesFromPolygon(z.polygon, z.rotOffset, z.block, gridSeed(z), boxes);
    z.seed = old;
    return ok ? int(boxes.size()) : 0;
}

static void startSeedScan(bool high) {
    g_scanMode = high ? 2 : 1;
    g_scanAt = 0;
    g_scanBestSeed = 0;
    g_scanBestCount = high ? -1 : 1 << 30;
    logf("grid seed scan %s to %d", high ? "highest" : "lowest", g_scanMax);
}

static void tickSeedScan() {
    if (!g_scanMode || g_zones.empty()) return;
    Zone& z = g_zones[std::clamp(g_zoneSel, 0, int(g_zones.size()) - 1)];
    if (z.polygon.size() < 3) {
        g_scanMode = 0;
        return;
    }
    bool high = g_scanMode == 2;
    uint64_t stop = nowMs() + 12;
    while (g_scanAt <= g_scanMax && nowMs() < stop) {
        int count = boxesForSeed(z, g_scanAt);
        if (count > 0 && (high ? count > g_scanBestCount : count < g_scanBestCount)) {
            g_scanBestCount = count;
            g_scanBestSeed = g_scanAt;
        }
        g_scanAt++;
    }
    if (g_scanAt <= g_scanMax) return;
    if (high) {
        g_highSeed = g_scanBestSeed;
        g_highCount = g_scanBestCount;
    } else {
        g_lowSeed = g_scanBestSeed;
        g_lowCount = g_scanBestCount;
    }
    z.seed = g_scanBestSeed;
    g_scanMode = 0;
    applyGrid();
    logf("%s %s seed %d made %d boxes", z.id.c_str(), high ? "highest" : "lowest", g_scanBestSeed, g_scanBestCount);
    showNotification(high ? "Highest seed applied" : "Lowest seed applied");
}

void tickGridDebug() {
    if (gridTapped(VK_F6)) {
        g_gridOpen = !g_gridOpen;
        if (g_gridOpen) g_open = false;
        logf("grid window %s", g_gridOpen ? "open" : "closed");
    }
    if (!g_gridOpen || g_zones.empty()) return;

    struct GridRow {
        const char* name;
        float* f = nullptr;
        int* i = nullptr;
        float step = 1.f;
        float lo = 0.f;
        float hi = 1.f;
    };
    Zone& zone = g_zones[std::clamp(g_zoneSel, 0, int(g_zones.size()) - 1)];
    float vary = g_grid.vary ? 1.f : 0.f;
    std::vector<GridRow> rows = {
        {"Zone", nullptr, &g_zoneSel, 1.f, 0.f, float(std::max(0, int(g_zones.size()) - 1))},
        {"Seed", nullptr, &zone.seed, 1.f, 0.f, 999.f},
        {"Scan to", nullptr, &g_scanMax, 1.f, 1.f, 256.f},
        {"Block", &zone.block, nullptr, 1.f, 20.f, 120.f},
        {"Rot offset", &zone.rotOffset, nullptr, 1.f, -180.f, 180.f},
        {"Skip merge", nullptr, &g_grid.splitEvery, 1.f, 0.f, 16.f},
        {"Variation", &vary, nullptr, 1.f, 0.f, 1.f},
    };
    if (g_gridSel >= int(rows.size())) g_gridSel = int(rows.size()) - 1;
    if (g_gridSel < 0) g_gridSel = 0;
    if (gridTapped(VK_UP)) g_gridSel = (g_gridSel + int(rows.size()) - 1) % int(rows.size());
    if (gridTapped(VK_DOWN)) g_gridSel = (g_gridSel + 1) % int(rows.size());

    static uint64_t holdAt = 0;
    bool minus = gridHeld(VK_F4);
    bool plus = gridHeld(VK_F5);
    bool stepNow = gridTapped(VK_F4) || gridTapped(VK_F5);
    if ((minus || plus) && !stepNow && nowMs() >= holdAt) stepNow = true;
    bool changed = false;
    if (stepNow && (minus || plus)) {
        holdAt = nowMs() + 120;
        GridRow& row = rows[g_gridSel];
        float step = row.step * (gridHeld(VK_SHIFT) ? 5.f : 1.f);
        float value = row.f ? *row.f : float(row.i ? *row.i : 0);
        value = std::max(row.lo, std::min(row.hi, value + (plus ? step : -step)));
        if (row.f) *row.f = value;
        if (row.i) *row.i = int(value + 0.5f);
        g_grid.vary = vary >= 0.5f;
        changed = g_gridSel != 0 && g_gridSel != 2;
        if (g_gridSel == 0) {
            g_lowSeed = g_highSeed = -1;
        }
    }
    if (gridTapped(VK_F7)) changed = true;
    if (gridTapped(VK_F8)) startSeedScan(false);
    if (gridTapped(VK_F9)) startSeedScan(true);
    if (changed) applyGrid();
    tickSeedScan();

    const Zone& shown = g_zones[std::clamp(g_zoneSel, 0, int(g_zones.size()) - 1)];
    const float x = 0.02f, y = 0.08f, w = 0.40f;
    float h = 0.34f;
    drawRect(x, y, w, h, 0x0D0A1AE0);
    drawRect(x, y, 0.004f, h, 0x42C6FFFF);
    drawText("GRID DEV", x + 0.012f, y + 0.006f, 0.018f, 0x7AD7FFFF, 0);
    drawText("F6 close  Up/Down  F4/F5 change  F7 rebuild", x + 0.012f, y + 0.028f, 0.012f, 0xF5EFFFC0, 0);
    drawText("F8 lowest seed  F9 highest seed", x + 0.012f, y + 0.044f, 0.012f, 0xF5EFFFC0, 0);
    for (int i = 0; i < int(rows.size()); ++i) {
        const GridRow& row = rows[i];
        char line[160];
        if (i == 0)
            snprintf(line, sizeof(line), "Zone  %s", shown.name.c_str());
        else if (i == 1)
            snprintf(line, sizeof(line), "Seed  %d", shown.seed);
        else if (i == 3)
            snprintf(line, sizeof(line), "Block  %.2f", shown.block);
        else if (i == 4)
            snprintf(line, sizeof(line), "Rot offset  %.2f", shown.rotOffset);
        else if (row.f)
            snprintf(line, sizeof(line), "%s  %.2f", row.name, *row.f);
        else
            snprintf(line, sizeof(line), "%s  %d", row.name, row.i ? *row.i : 0);
        uint32_t colour = i == g_gridSel ? 0xFFFFFFFF : 0xF5EFFFC0;
        drawText(line, x + 0.012f, y + 0.066f + float(i) * 0.022f, 0.014f, colour, 0);
    }
    char summary[160];
    snprintf(summary, sizeof(summary), "Boxes %d   U1 %d  U2 %d", int(shown.parts.size()), levelCount(shown, 1),
             levelCount(shown, 2));
    drawText(summary, x + 0.012f, y + 0.270f, 0.014f, 0xFFFFFFFF, 0);
    char seeds[160];
    if (g_lowSeed >= 0 && g_highSeed >= 0)
        snprintf(seeds, sizeof(seeds), "Lowest seed %d (%d)   Highest seed %d (%d)", g_lowSeed, g_lowCount, g_highSeed,
                 g_highCount);
    else if (g_lowSeed >= 0)
        snprintf(seeds, sizeof(seeds), "Lowest seed %d (%d boxes)", g_lowSeed, g_lowCount);
    else if (g_highSeed >= 0)
        snprintf(seeds, sizeof(seeds), "Highest seed %d (%d boxes)", g_highSeed, g_highCount);
    else if (g_scanMode)
        snprintf(seeds, sizeof(seeds), "Scanning seed %d / %d", std::min(g_scanAt, g_scanMax), g_scanMax);
    else
        snprintf(seeds, sizeof(seeds), "F8/F9 scan seeds 0 to %d", g_scanMax);
    drawText(seeds, x + 0.012f, y + 0.294f, 0.013f, 0xF5EFFFC0, 0);
}
