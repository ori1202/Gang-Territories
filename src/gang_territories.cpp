// Gang Territories plugin entry. Tick order lives here; the work is in the other src files.
// Data: GangTerritories/gang_territories.json beside this plugin.

#include "common.hpp"

#include <algorithm>
#include <random>

static void mainFiber() {
    uint64_t last = nowMs();
    while (true) {
        WAIT(0);
        uint64_t now = nowMs();
        float dt = float(now - last) / 1000.f;
        last = now;
        if (dt <= 0.f || dt > 0.25f) dt = 0.016f;

        Ped player = me();
        if (!player.valid()) continue;
        Vector3 pos = coords(player);
        if (pos.x == 0 && pos.y == 0 && pos.z == 0) continue;
        if (worldBusy()) continue;

        static int lastTimer = 0;
        int timer = MISC::GET_GAME_TIMER();
        if (g_ready && lastTimer && timer + 1000 < lastTimer) forgetWorld();
        lastTimer = timer;
        if (worldLost()) forgetWorld();

        if (!g_ready) {
            logf("player at (%.1f, %.1f, %.1f)", pos.x, pos.y, pos.z);
            drawZones();
            recompute();
            if (g_nextAttackMs <= 0) {
                std::uniform_real_distribution<float> dist(g_cfg.attackMinMs, g_cfg.attackMaxMs);
                g_nextAttackMs = dist(g_rng);
            }
            logf("territory %.0f%% %s=%d", g_territoryPct * 100.f, g_cfg.playerGang.c_str(), zonesHeld(g_cfg.playerGang));
            g_ready = true;
            continue;
        }

        int current = smallestZone(pos);
        g_provocation = std::max(0.f, g_provocation - (dt * 1000.f) / g_bal.provokeDecayMs);
        scanKills(player, current);
        if (g_cfg.gangsActive) {
            tickOffense(player, pos, dt * 1000.f);
            tickDefense(player, pos, dt * 1000.f);
        }
        tickPop(pos);
        tickRecruit(player, current);
        tickCombat(player, current);
        tickPolice(player, current);
        setupMapLooks();
        refreshMaps();
        tickEnemyMarks();
        drawHud(current);
#ifdef GT_DEV
        tickDebug();
        tickMapProbe();
#endif
        tickIncome(dt);

        g_checkAccum += dt;
        if (g_checkAccum >= g_cfg.zoneCheck) {
            g_checkAccum = 0;
            for (Zone& z : g_zones) {
                bool inside = contains(z, pos);
                if (inside && !z.active) {
                    z.active = true;
                    std::string owner = dominant(z);
                    logf("entered %s held by %s", z.id.c_str(), owner.empty() ? "NONE" : owner.c_str());
                } else if (!inside && z.active) {
                    z.active = false;
                    logf("left %s", z.id.c_str());
                }
            }
        }

        g_saveAccum += dt;
        if (g_dirty || g_saveAccum >= 15.f) {
            g_saveAccum = 0;
            g_dirty = false;
            saveNow();
        }
    }
}

static HMODULE g_module = nullptr;
static bool g_started = false;

static void startPlugin() {
    if (g_started || !g_module) return;
    g_started = true;
    CreateDirectoryW((g_dir + L"\\GangTerritories").c_str(), nullptr);
    g_log = _wfopen((g_dir + L"\\GangTerritories.log").c_str(), L"w");
    logf("Gang Territories C++ loaded");
    if (loadData()) {
        applyBalance();
        g_respect = g_bal.startRespect;
        loadSave();
#ifdef GT_DEV
        loadBalance();
        applyBalance();
        logf("dev build: F3 opens the balance window");
#endif
        scriptRegister(g_module, mainFiber);
    }
}

extern "C" __declspec(dllexport) void ViceHookOnLoad() {
    startPlugin();
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        g_module = module;
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(module, path, MAX_PATH);
        g_dir = path;
        g_dir.resize(g_dir.find_last_of(L"\\/"));
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_module) scriptUnregister(g_module);
        if (g_log) fclose(g_log);
        g_log = nullptr;
    }
    return TRUE;
}
