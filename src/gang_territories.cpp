// Gang Territories plugin entry. Tick order lives here; the work is in the other src files.
// Data: GangTerritories/gang_territories.json beside this plugin, or the copy built into the ASI.

#include "common.hpp"

#include <algorithm>
#include <cstring>

static bool missionActive() {
    // VISE 1.0.2.1 MISC::SET_MISSION_FLAG (0x37A6A63FE57FA549) writes this
    // byte. The vendored SDK's identically named function sets ped swap instead.
    static const volatile uint8_t* flag = []() -> const volatile uint8_t* {
        const auto* base = static_cast<const uint8_t*>(getGameBase());
        constexpr uint8_t setter[] = {0x88, 0x0D, 0x4A, 0xB0, 0xFA, 0x05, 0xC3};
        if (base && getGameVersion() == 1794606036 &&
            std::memcmp(base + 0x03E95DE8, setter, sizeof(setter)) == 0)
            return base + 0x09E40E38;
        logf("Mission flag unavailable; using mission HUD detection");
        return nullptr;
    }();
    return flag ? *flag != 0 : vh::invoke<bool>(0x2500C6A2BC6DF401ull);
}

static void mainFiber() {
    bool suspended = false;
    while (true) {
        WAIT(0);
        Ped player = me();
        if (!player.valid()) continue;
        Vector3 pos = coords(player);
        if (pos.x == 0 && pos.y == 0 && pos.z == 0) continue;
#ifdef GT_DEV
        tickMarkProbe();
        tickZoneProbe();
#endif
        if (worldBusy()) continue;
#ifdef GT_DEV
        tickCheat();
        tickPolyDraw();
#endif

        static int lastTimer = 0;
        int timer = MISC::GET_GAME_TIMER();
        const int64_t elapsed = int64_t(timer) - lastTimer;
        const bool timerJump = g_ready && elapsed < -1000;
        float dt = elapsed > 0 && elapsed <= 1000 ? float(elapsed) / 1000.f : 0.f;
        lastTimer = timer;
        const bool blipsGone = worldLost();
        switch (gt::recoverWorld(timerJump, blipsGone, worldStillPopulated())) {
            case gt::Recover::Redraw: {
                static uint64_t redrawAt = 0;
                if (nowMs() >= redrawAt) {
                    redrawAt = nowMs() + 1000;
                    logf("territory blips missing, redrawing the map");
                    rebuildMap();
                }
                break;
            }
            case gt::Recover::Forget:
                logf("%s, gang territories will start again", timerJump ? "game timer jumped" : "world blips gone");
                forgetWorld();
                break;
            case gt::Recover::None:
                if (timerJump) logf("game timer jumped, gang still present");
                break;
        }

        if (!g_cfg.gangsActive || missionActive()) {
            if (!suspended) {
                pauseGangs();
                suspended = true;
                logf("Gang activity suspended");
            }
            continue;
        }
        if (suspended) {
            suspended = false;
            g_nextAttackMs = std::max(g_nextAttackMs, gt::missionGraceMs);
            g_dirty = true;
            dt = 0;
            logf("Gang activity resumed; rival attacks blocked for five minutes");
        }
        if (!g_ready) {
            logf("player at (%.1f, %.1f, %.1f)", pos.x, pos.y, pos.z);
            drawZones();
            recompute();
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Start the rival attack timer only after engagement. 2027-01-01.
            if (g_engaged && g_nextAttackMs <= 0) g_nextAttackMs = rollAttackDelay();
            // LLM PROMPT [end]
            logf("territory %.0f%% %s=%d", g_territoryPct * 100.f, g_cfg.playerGang.c_str(), zonesHeld(g_cfg.playerGang));
            g_ready = true;
            continue;
        }

        int current = smallestZone(pos);
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Entering rival turf engages the territory loop. 2027-01-01.
        if (current >= 0) {
            std::string owner = dominant(g_zones[current]);
            if (!owner.empty() && owner != g_cfg.playerGang) noteEngaged();
        }
        // LLM PROMPT [end]
        scanKills(player, current, uint32_t(timer));
        if (g_offense != Offense::None) tickOffense(player, pos, dt * 1000.f);
        else tickDefense(player, pos, dt * 1000.f);
        tickPop(pos);
        tickVehicles(player, pos, dt * 1000.f);
        tickGangLook(player);
        tickRecruit(player, current);
        tickCombat(player, current);
        setupMapLooks();
        refreshMaps();
        tickEnemyMarks();
        tickRecruitMarks();
        tickSubtitles();
#ifdef GT_DEV
        tickDebug();
        tickGridDebug();
        tickPedGrid();
#endif
        tickIncome(dt);
        tickHomeCash(player);
        tickHouseCrack();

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
#ifdef GT_DEV
        holdNoclip();
#endif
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
        logf("dev build: F3 balance, F6 grid, F11 menu");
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
