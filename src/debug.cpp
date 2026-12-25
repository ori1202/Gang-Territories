// Dev-only balance window. Compile with ./build.sh dev.
#include "common.hpp"
#include "json.hpp"

#include <algorithm>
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
    addFloat(rows, "Claim hold ms", &g_bal.claimHoldMs, 1000.f, 3000.f, 120000.f);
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
    addInt(rows, "Kill strength", &g_bal.killStrength, 1.f, 0.f, 50.f);
    addFloat(rows, "War heat start", &g_bal.provokeStart, 0.1f, 0.5f, 10.f);
    addFloat(rows, "War heat decay ms", &g_bal.provokeDecayMs, 100.f, 200.f, 10000.f);
    addFloat(rows, "Wave gap ms", &g_bal.waveGapMs, 500.f, 1000.f, 30000.f);
    addFloat(rows, "Wave take", &g_bal.waveTake, 0.05f, 0.05f, 1.f);
    addFloat(rows, "Wave near", &g_bal.waveNear, 1.f, 10.f, 120.f);
    addInt(rows, "Wave ignore", &g_bal.waveIgnore, 1.f, 0.f, 5.f);
    addInt(rows, "Defenders", &g_bal.defenders, 1.f, 1.f, 12.f);
    addInt(rows, "Gang area min", &g_bal.gangAreaMin, 1.f, 1.f, 80.f);
    addInt(rows, "Player cap", &g_bal.playerCap, 1.f, 10.f, 255.f);
    addInt(rows, "Strength snap", &g_bal.strengthSnap, 1.f, 0.f, 20.f);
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
    addFloat(rows, "Attack min ms", &g_bal.attackMinMs, 10000.f, 10000.f, 3600000.f);
    addFloat(rows, "Attack max ms", &g_bal.attackMaxMs, 10000.f, 10000.f, 3600000.f);
    addInt(rows, "Enemy attack min", &g_bal.enemyAttackMin, 1.f, 1.f, 80.f);
    addInt(rows, "Player neighbor min", &g_bal.playerNeighborMin, 1.f, 1.f, 80.f);
    addFloat(rows, "Defend arrive", &g_bal.defendArrive, 5.f, 10.f, 200.f);
    addInt(rows, "Defend gain", &g_bal.defendGain, 1.f, 0.f, 80.f);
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
    takeF("provoke_start", g_bal.provokeStart);
    takeF("provoke_decay_ms", g_bal.provokeDecayMs);
    takeF("wave_gap_ms", g_bal.waveGapMs);
    takeF("leave_warn_ms", g_bal.leaveWarnMs);
    takeF("leave_fail_ms", g_bal.leaveFailMs);
    takeF("leave_pad", g_bal.leavePad);
    takeF("wave_near", g_bal.waveNear);
    takeI("wave_ignore", g_bal.waveIgnore);
    takeF("wave_take", g_bal.waveTake);
    takeF("defend_arrive", g_bal.defendArrive);
    takeI("player_cap", g_bal.playerCap);
    takeI("enemy_attack_min", g_bal.enemyAttackMin);
    takeI("player_neighbor_min", g_bal.playerNeighborMin);
    takeI("respect_win", g_bal.respectWin);
    takeI("respect_lose_defense", g_bal.respectLoseDefense);
    takeI("recruit_death_respect", g_bal.recruitDeathRespect);
    takeI("strength_snap", g_bal.strengthSnap);
    takeI("defend_gain", g_bal.defendGain);
    takeI("defend_success", g_bal.defendSuccess);
    takeI("kill_strength", g_bal.killStrength);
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
       << "  \"provoke_start\": " << g_bal.provokeStart << ",\n"
       << "  \"provoke_decay_ms\": " << g_bal.provokeDecayMs << ",\n"
       << "  \"wave_gap_ms\": " << g_bal.waveGapMs << ",\n"
       << "  \"leave_warn_ms\": " << g_bal.leaveWarnMs << ",\n"
       << "  \"leave_fail_ms\": " << g_bal.leaveFailMs << ",\n"
       << "  \"leave_pad\": " << g_bal.leavePad << ",\n"
       << "  \"wave_near\": " << g_bal.waveNear << ",\n"
       << "  \"wave_ignore\": " << g_bal.waveIgnore << ",\n"
       << "  \"wave_take\": " << g_bal.waveTake << ",\n"
       << "  \"defend_arrive\": " << g_bal.defendArrive << ",\n"
       << "  \"player_cap\": " << g_bal.playerCap << ",\n"
       << "  \"enemy_attack_min\": " << g_bal.enemyAttackMin << ",\n"
       << "  \"player_neighbor_min\": " << g_bal.playerNeighborMin << ",\n"
       << "  \"respect_win\": " << g_bal.respectWin << ",\n"
       << "  \"respect_lose_defense\": " << g_bal.respectLoseDefense << ",\n"
       << "  \"recruit_death_respect\": " << g_bal.recruitDeathRespect << ",\n"
       << "  \"strength_snap\": " << g_bal.strengthSnap << ",\n"
       << "  \"defend_gain\": " << g_bal.defendGain << ",\n"
       << "  \"defend_success\": " << g_bal.defendSuccess << ",\n"
       << "  \"kill_strength\": " << g_bal.killStrength << ",\n"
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
