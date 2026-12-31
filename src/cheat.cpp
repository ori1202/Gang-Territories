// Dev-only F11 menu, infinite lives, and noclip. Compile with ./build.sh dev.
#include "common.hpp"

#include <cmath>
#include <cstdio>

static bool g_menu = false;
static bool g_on = false;
static bool g_was[256]{};
static uint64_t g_lastMs = 0;
static Vector3 g_flyPos{};
static bool g_haveFly = false;

bool devMenuOpen() { return g_menu; }

static bool tapped(int vk) {
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool hit = down && !g_was[vk];
    g_was[vk] = down;
    return hit;
}

static Entity ride(Ped player) {
    if (PED::IS_PED_IN_ANY_VEHICLE(player, FALSE, FALSE, FALSE)) {
        Vehicle car = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
        if (car.valid() && ENTITY::DOES_ENTITY_EXIST(car)) return car;
    }
    return player;
}

static void setGhost(Ped player, bool on) {
    Entity body = ride(player);
    ENTITY::SET_ENTITY_INVINCIBLE(player, on ? TRUE : FALSE);
    ENTITY::SET_ENTITY_COLLISION(player, on ? FALSE : TRUE, FALSE, FALSE);
    ENTITY::SET_ENTITY_COMPLETELY_DISABLE_COLLISION(player, on ? TRUE : FALSE, FALSE);
    ENTITY::SET_ENTITY_HAS_GRAVITY(player, on ? FALSE : TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(player, on ? TRUE : FALSE);
    PED::SET_PED_CAN_RAGDOLL(player, on ? FALSE : TRUE);
    if (body != player) {
        ENTITY::SET_ENTITY_INVINCIBLE(body, on ? TRUE : FALSE);
        ENTITY::SET_ENTITY_COLLISION(body, on ? FALSE : TRUE, FALSE, FALSE);
        ENTITY::SET_ENTITY_COMPLETELY_DISABLE_COLLISION(body, on ? TRUE : FALSE, FALSE);
        ENTITY::SET_ENTITY_HAS_GRAVITY(body, on ? FALSE : TRUE);
        ENTITY::FREEZE_ENTITY_POSITION(body, on ? TRUE : FALSE);
    }
    ENTITY::SET_ENTITY_VELOCITY(body, vec(0, 0, 0));
    if (!on) g_haveFly = false;
}

static void keepAlive(Ped player) {
    if (ENTITY::IS_ENTITY_DEAD(player)) {
        PED::RESURRECT_PED(player);
        logf("cheat resurrected the player");
    }
    int maxHp = ENTITY::GET_ENTITY_MAX_HEALTH(player, FALSE);
    if (maxHp < 100) maxHp = 200;
    if (ENTITY::GET_ENTITY_HEALTH(player) < maxHp)
        ENTITY::SET_ENTITY_HEALTH(player, maxHp, player, FALSE, FALSE);
}

static void applyFly(Entity body) {
    ENTITY::SET_ENTITY_VELOCITY(body, vec(0, 0, 0));
    ENTITY::FREEZE_ENTITY_POSITION(body, TRUE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(body, g_flyPos, FALSE, FALSE, FALSE, 0.f);
}

static void fly(Ped player, float dt) {
    Entity body = ride(player);
    if (!g_haveFly) {
        g_flyPos = ENTITY::GET_ENTITY_COORDS(body, FALSE);
        g_haveFly = true;
    }
    // Rendered camera rotation is radians: pitch, roll, heading.
    // Heading 0 looks along +Y, so forward is (-sin h, cos h).
    Vector3 rot = CAM::GET_FINAL_RENDERED_CAM_ROT(2);
    float pitch = rot.x;
    float yaw = rot.z;
    float cp = std::cos(pitch);
    Vector3 look = vec(-std::sin(yaw) * cp, std::cos(yaw) * cp, std::sin(pitch));
    Vector3 right = vec(std::cos(yaw), std::sin(yaw), 0.f);
    float speed = ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 36.f : 12.f) * dt;
    auto axis = [](int neg, int posKey) {
        float v = 0.f;
        if (GetAsyncKeyState(posKey) & 0x8000) v += 1.f;
        if (GetAsyncKeyState(neg) & 0x8000) v -= 1.f;
        return v;
    };
    float f = axis('S', 'W');
    float r = axis('A', 'D');
    float u = axis(VK_CONTROL, VK_SPACE);
    g_flyPos.x += (look.x * f + right.x * r) * speed;
    g_flyPos.y += (look.y * f + right.y * r) * speed;
    g_flyPos.z += (look.z * f + u) * speed;
    applyFly(body);
    if (body != player) applyFly(player);
}

static void toggleCheat() {
    g_on = !g_on;
    Ped player = me();
    if (player.valid()) setGhost(player, g_on);
    logf("cheat %s", g_on ? "on" : "off");
    showNotification(g_on ? "Infinite lives and noclip on" : "Infinite lives and noclip off");
}

static void drawMenu() {
    Ped player = me();
    Vector3 pos = coords(player);
    const float x = 0.02f, y = 0.36f, w = 0.46f, h = 0.42f;
    drawRect(x, y, w, h, 0x0D0A1AE0);
    drawRect(x, y, 0.004f, h, 0x42C6FFFF);
    drawText("DEV MENU", x + 0.012f, y + 0.006f, 0.018f, 0x7AD7FFFF, 0);
    drawText("F11 close", x + 0.012f, y + 0.030f, 0.012f, 0xF5EFFFC0, 0);
    drawText("R  stamp location", x + 0.012f, y + 0.050f, 0.014f, 0xFFFFFFFF, 0);
    drawText("E  undo last stamp", x + 0.012f, y + 0.070f, 0.014f, 0xFFFFFFFF, 0);
    drawText(g_on ? "Q  infinite lives and noclip  ON" : "Q  infinite lives and noclip  OFF",
             x + 0.012f, y + 0.090f, 0.014f, g_on ? 0x7AD7FFFF : 0xFFFFFFFF, 0);
    drawText("F  name and save polygon", x + 0.012f, y + 0.110f, 0.014f, 0xFFFFFFFF, 0);
    drawText(polyPoliceOn() ? "T  police cover view  ON" : "T  police cover view  OFF",
             x + 0.012f, y + 0.130f, 0.014f, polyPoliceOn() ? 0x7AD7FFFF : 0xFFFFFFFF, 0);
    drawText("N  spawn crack head near me", x + 0.012f, y + 0.150f, 0.014f, 0xFFFFFFFF, 0);
    drawText(markProbeOn() ? "P  mark probe  ON" : "P  mark probe  OFF", x + 0.012f, y + 0.170f, 0.014f,
             markProbeOn() ? 0x7AD7FFFF : 0xFFFFFFFF, 0);
    drawText(zoneProbeOn() ? "O  zone probe  ON" : "O  zone probe  OFF", x + 0.012f, y + 0.190f, 0.014f,
             zoneProbeOn() ? 0x7AD7FFFF : 0xFFFFFFFF, 0);
    drawText("1-9 hold   4 leaves it alone", x + 0.012f, y + 0.210f, 0.013f, 0xF5EFFFC0, 0);
    drawText(guardCheckOn() ? "C  security guard  ON" : "C  security guard  OFF", x + 0.012f, y + 0.230f, 0.014f,
             guardCheckOn() ? 0x7AD7FFFF : 0xFFFFFFFF, 0);
    drawText(nearMarksOn() ? "M  mark 10 m square  ON" : "M  mark 10 m square  OFF", x + 0.012f, y + 0.250f, 0.014f,
             nearMarksOn() ? 0x7AD7FFFF : 0xFFFFFFFF, 0);
    char line[128];
    snprintf(line, sizeof(line), "Points %d   here %.1f, %.1f", polyPointCount(), pos.x, pos.y);
    drawText(line, x + 0.012f, y + 0.274f, 0.013f, 0xF5EFFFC0, 0);
    if (g_on) drawText("WASD look  Space up  Ctrl down", x + 0.012f, y + 0.296f, 0.012f, 0xF5EFFFC0, 0);
    drawText(modVersion(), x + 0.012f, y + 0.322f, 0.012f, 0xF5EFFFC0, 0);
}

void tickCheat() {
    if (tapped(VK_F11)) {
        g_menu = !g_menu;
        if (!g_menu) polyCancelName();
        g_was['R'] = (GetAsyncKeyState('R') & 0x8000) != 0;
        g_was['E'] = (GetAsyncKeyState('E') & 0x8000) != 0;
        g_was['Q'] = (GetAsyncKeyState('Q') & 0x8000) != 0;
        g_was['F'] = (GetAsyncKeyState('F') & 0x8000) != 0;
        g_was['T'] = (GetAsyncKeyState('T') & 0x8000) != 0;
        g_was['N'] = (GetAsyncKeyState('N') & 0x8000) != 0;
        g_was['P'] = (GetAsyncKeyState('P') & 0x8000) != 0;
        g_was['O'] = (GetAsyncKeyState('O') & 0x8000) != 0;
        g_was['C'] = (GetAsyncKeyState('C') & 0x8000) != 0;
        g_was['M'] = (GetAsyncKeyState('M') & 0x8000) != 0;
        for (int key = '1'; key <= '9'; ++key) g_was[key] = (GetAsyncKeyState(key) & 0x8000) != 0;
        logf("dev menu %s", g_menu ? "open" : "closed");
    }
    if (g_menu && polyNaming()) {
        tickPolyName();
        g_was['R'] = (GetAsyncKeyState('R') & 0x8000) != 0;
        g_was['E'] = (GetAsyncKeyState('E') & 0x8000) != 0;
        g_was['Q'] = (GetAsyncKeyState('Q') & 0x8000) != 0;
        g_was['F'] = (GetAsyncKeyState('F') & 0x8000) != 0;
        g_was['T'] = (GetAsyncKeyState('T') & 0x8000) != 0;
        g_was['N'] = (GetAsyncKeyState('N') & 0x8000) != 0;
        g_was['P'] = (GetAsyncKeyState('P') & 0x8000) != 0;
        g_was['O'] = (GetAsyncKeyState('O') & 0x8000) != 0;
        g_was['C'] = (GetAsyncKeyState('C') & 0x8000) != 0;
        g_was['M'] = (GetAsyncKeyState('M') & 0x8000) != 0;
        for (int key = '1'; key <= '9'; ++key) g_was[key] = (GetAsyncKeyState(key) & 0x8000) != 0;
    } else if (g_menu) {
        blockGameKey(VK_F11);
        blockGameKey('R');
        blockGameKey('E');
        blockGameKey('Q');
        blockGameKey('F');
        blockGameKey('T');
        blockGameKey('N');
        blockGameKey('P');
        blockGameKey('O');
        blockGameKey('C');
        blockGameKey('M');
        if (tapped('R')) polyStamp();
        if (tapped('E')) polyUndo();
        if (tapped('Q')) toggleCheat();
        if (tapped('F')) polySave();
        if (tapped('T')) polyTogglePolice();
        if (tapped('N')) spawnCrackNear();
        if (tapped('P')) toggleMarkProbe();
        if (tapped('O')) toggleZoneProbe();
        if (tapped('C')) toggleGuardCheck();
        if (tapped('M')) toggleNearMarks();
        drawMenu();
    } else {
        g_was['R'] = (GetAsyncKeyState('R') & 0x8000) != 0;
        g_was['E'] = (GetAsyncKeyState('E') & 0x8000) != 0;
        g_was['Q'] = (GetAsyncKeyState('Q') & 0x8000) != 0;
        g_was['F'] = (GetAsyncKeyState('F') & 0x8000) != 0;
        g_was['T'] = (GetAsyncKeyState('T') & 0x8000) != 0;
        g_was['N'] = (GetAsyncKeyState('N') & 0x8000) != 0;
        g_was['P'] = (GetAsyncKeyState('P') & 0x8000) != 0;
        g_was['O'] = (GetAsyncKeyState('O') & 0x8000) != 0;
        g_was['C'] = (GetAsyncKeyState('C') & 0x8000) != 0;
        g_was['M'] = (GetAsyncKeyState('M') & 0x8000) != 0;
    }
    if ((markProbeOn() || zoneProbeOn()) && !polyNaming()) {
        for (int mode = 1; mode <= 9; ++mode) {
            const int key = '0' + mode;
            if (g_menu) blockGameKey(key);
            if (tapped(key)) {
                if (markProbeOn()) setMarkProbeMode(mode);
                if (zoneProbeOn()) setZoneProbeMode(mode);
            }
        }
    } else {
        for (int key = '1'; key <= '9'; ++key) g_was[key] = (GetAsyncKeyState(key) & 0x8000) != 0;
    }
    if (!g_menu) {
        if (g_on) {
            drawRect(0.02f, 0.40f, 0.28f, 0.07f, 0x0D0A1AE0);
            drawText("CHEAT  Q in F11 menu", 0.032f, 0.408f, 0.014f, 0x7AD7FFFF, 0);
            drawText("WASD look  Space up  Ctrl down", 0.032f, 0.430f, 0.012f, 0xF5EFFFC0, 0);
        }
    }

    if (!g_on) {
        g_lastMs = 0;
        return;
    }

    Ped player = me();
    if (!player.valid()) return;
    keepAlive(player);
    setGhost(player, true);

    uint64_t now = nowMs();
    float dt = g_lastMs && now > g_lastMs ? float(now - g_lastMs) / 1000.f : 0.016f;
    if (dt > 0.1f) dt = 0.1f;
    g_lastMs = now;
    if (!polyNaming()) fly(player, dt);
    else if (g_haveFly) {
        Entity body = ride(player);
        applyFly(body);
        if (body != player) applyFly(player);
    }
}

void holdNoclip() {
    if (!g_on || !g_haveFly) return;
    Ped player = me();
    if (!player.valid()) return;
    setGhost(player, true);
    Entity body = ride(player);
    applyFly(body);
    if (body != player) applyFly(player);
}
