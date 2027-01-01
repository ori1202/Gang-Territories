// Dev-only grid of the gang ped models used in the territories.
#include "common.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

struct GridPed {
    Ped ped;
    Vector3 at;
    std::string label;
    uint64_t model = 0;
    bool failed = false;
};

static bool g_on = false;
static std::vector<GridPed> g_pedGrid;
static size_t g_next = 0;
static Vector3 g_origin{};
static float g_heading = 0.f;

static constexpr int kColumns = 6;
static constexpr float kSpacing = 1.7f;
static constexpr float kAhead = 4.5f;

static void holdStill(GridPed& slot) {
    if (!slot.ped.valid() || !exists(slot.ped)) return;
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(slot.ped, TRUE);
    ENTITY::SET_ENTITY_INVINCIBLE(slot.ped, TRUE);
    ENTITY::SET_ENTITY_HAS_GRAVITY(slot.ped, FALSE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(slot.ped, slot.at, FALSE, FALSE, FALSE, 0.f);
    ENTITY::FREEZE_ENTITY_POSITION(slot.ped, TRUE);
}

void clearPedGrid() {
    for (GridPed& slot : g_pedGrid) {
        if (slot.ped.valid()) deletePed(slot.ped);
    }
    g_pedGrid.clear();
    g_next = 0;
    g_on = false;
}

bool pedGridOn() { return g_on; }

static void planGrid() {
    g_pedGrid.clear();
    g_next = 0;
    Ped player = me();
    g_origin = coords(player);
    g_heading = ENTITY::GET_ENTITY_HEADING(player);
    const float fx = -std::sin(g_heading);
    const float fy = std::cos(g_heading);
    const float rx = std::cos(g_heading);
    const float ry = std::sin(g_heading);

    std::vector<GridPed> planned;
    auto add = [&](uint64_t model, const std::string& label) {
        GridPed slot;
        slot.model = model;
        slot.label = label;
        planned.push_back(slot);
    };
    for (const auto& [id, gang] : g_gangs) {
        for (size_t i = 0; i < gang.models.size(); ++i) {
            const std::string& name = i < gang.modelNames.size() ? gang.modelNames[i] : id;
            add(gang.models[i], gang.tag + " " + name);
        }
    }
    uint64_t fallback = 0;
    std::string fallbackName;
    for (const auto& [id, gang] : g_gangs) {
        if (!gang.fallback) continue;
        fallback = gang.fallback;
        fallbackName = gang.fallbackName.empty() ? "fallback" : gang.fallbackName;
        break;
    }
    if (fallback) add(fallback, "fallback " + fallbackName);

    for (size_t i = 0; i < planned.size(); ++i) {
        const int col = int(i % kColumns);
        const int row = int(i / kColumns);
        const float side = (float(col) - float(kColumns - 1) * 0.5f) * kSpacing;
        const float forward = kAhead + float(row) * kSpacing;
        planned[i].at = vec(g_origin.x + fx * forward + rx * side, g_origin.y + fy * forward + ry * side, g_origin.z);
    }
    g_pedGrid = std::move(planned);
    logf("ped grid planned %d models", int(g_pedGrid.size()));
}

static void spawnNext() {
    if (g_next >= g_pedGrid.size()) return;
    GridPed& slot = g_pedGrid[g_next++];
    Ped ped;
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Spawn grid peds through the reuse-safe spawn path. 2027-01-01.
    if (!spawnOne(slot.model, 0, slot.at, &ped) || !ped.valid()) {
    // LLM PROMPT [end]
        slot.failed = true;
        logf("ped grid spawn failed for %s", slot.label.c_str());
        return;
    }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped, TRUE, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
    ENTITY::SET_ENTITY_ALPHA(ped, 255, FALSE);
    slot.ped = ped;
    float face = std::atan2(slot.at.x - g_origin.x, g_origin.y - slot.at.y);
    ENTITY::SET_ENTITY_HEADING(ped, face);
    TASK::CLEAR_PED_TASKS_IMMEDIATELY(ped, TRUE, FALSE);
    TASK::TASK_STAND_STILL(ped, -1);
    holdStill(slot);
    logf("ped grid spawned %s", slot.label.c_str());
}

static void drawLabels() {
    for (const GridPed& slot : g_pedGrid) {
        Vector3 at = slot.at;
        at.z += 1.15f;
        alignas(16) float sx[4] = {};
        alignas(16) float sy[4] = {};
        if (!GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(at, reinterpret_cast<uint64_t>(sx),
                                                        reinterpret_cast<uint64_t>(sy)))
            continue;
        const char* text = slot.failed ? "spawn failed" : slot.label.c_str();
        drawText(text, sx[0], sy[0], 0.018f, slot.failed ? 0xFF6B6BFF : 0xFFFFFFFF, 1);
    }
}

void togglePedGrid() {
    if (g_on) {
        clearPedGrid();
        showNotification("Ped model grid off");
        logf("ped grid off");
        return;
    }
    planGrid();
    g_on = true;
    showNotification("Ped model grid on");
    logf("ped grid on");
}

void tickPedGrid() {
    if (!g_on) return;
    if (g_next < g_pedGrid.size()) spawnNext();
    for (GridPed& slot : g_pedGrid) holdStill(slot);
    drawLabels();
    char line[80];
    snprintf(line, sizeof(line), "PED GRID  %d/%d   F11 then P closes", int(g_next), int(g_pedGrid.size()));
    drawText(line, 0.02f, 0.36f, 0.016f, 0x7AD7FFFF, 0);
}
