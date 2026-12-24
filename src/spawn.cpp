#include "common.hpp"

#include <algorithm>
#include <cmath>

void clearZonePeds(Zone& z) {
    for (Ped p : z.peds) deletePed(p);
    z.peds.clear();
    z.spawned = false;
}

static bool spawnOne(uint64_t model, uint64_t fallback, Vector3 pos, Ped* out) {
    if (spawnPed(model, pos, 0.f, out) && out->valid()) return true;
    if (fallback && fallback != model && spawnPed(fallback, pos, 0.f, out) && out->valid()) return true;
    return false;
}

void spawnAmbient(Zone& z) {
    if (z.spawned || strengthSum(z) < GANG_AREA_MIN) return;
    std::string owner = dominant(z);
    auto it = g_gangs.find(owner);
    if (it == g_gangs.end()) return;
    const Gang& gang = it->second;
    const Part& anchor = z.parts[0];
    bool hostile = owner != g_cfg.playerGang;
    for (int i = 0; i < z.defenders; ++i) {
        auto off = g_cfg.spawnOffsets[i % g_cfg.spawnOffsets.size()];
        Vector3 pos = vec(anchor.x + off.first, anchor.y + off.second, anchor.z);
        Ped ped;
        uint64_t model = gang.models[i % gang.models.size()];
        if (!spawnOne(model, gang.fallback, pos, &ped)) {
            logf("spawn failed for %s", z.id.c_str());
            continue;
        }
        ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
        ENTITY::SET_ENTITY_ALPHA(ped, 255, FALSE);
        ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(ped, FALSE);
        uint32_t gun = gang.weapons.empty() ? 0 : gang.weapons[i % gang.weapons.size()];
        arm(ped, gun, 40);
        enroll(ped, gang.group, !hostile);
        if (!hostile) TASK::TASK_WANDER_IN_AREA(ped, pos, 28.f, 2.f, 4.f, FALSE);
        z.peds.push_back(ped);
        logf("ambient ready in %s", z.id.c_str());
    }
    z.spawned = !z.peds.empty();
    if (z.spawned) logf("%s has %d gang ped(s)", z.id.c_str(), int(z.peds.size()));
}

void spawnWave(bool defend) {
    if (g_fight < 0) return;
    auto it = g_gangs.find(g_attacker);
    if (it == g_gangs.end()) return;
    const Gang& gang = it->second;
    Zone& z = g_zones[g_fight];
    int count = int(std::floor(10.f * (0.4f * g_difficulty + 0.6f) + (defend ? 0.f : 0.5f)));
    count = std::max(1, count);
    int extra = 0;
    if (g_offense == Offense::Wave2) extra = 1;
    if (g_offense == Offense::Wave3) extra = 2;
    const Part& anchor = z.parts[0];
    for (int i = 0; i < count; ++i) {
        float ang = float(i) / float(count) * 6.2831853f;
        Vector3 pos = vec(anchor.x + std::cos(ang) * 18.f, anchor.y + std::sin(ang) * 18.f, anchor.z);
        Ped ped;
        if (!spawnOne(gang.models[i % gang.models.size()], gang.fallback, pos, &ped)) continue;
        ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
        ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(ped, FALSE);
        arm(ped, defend ? defendWeapon(i) : waveWeapon(g_ferocity + extra, i), int(90.f - g_difficulty * 60.f));
        enroll(ped, gang.group, false);
        g_wave.push_back(ped);
    }
    logf("%s wave spawning %d", g_attacker.c_str(), count);
}

void releaseWave() {
    for (Ped p : g_wave) deletePed(p);
    g_wave.clear();
}

void tickPop(const Vector3& pos) {
    for (Zone& z : g_zones) {
        const Part& anchor = z.parts[0];
        float d2 = dist2(pos.x, pos.y, anchor.x, anchor.y);
        if (d2 <= g_cfg.spawnRange * g_cfg.spawnRange) spawnAmbient(z);
        else if (z.spawned && d2 > g_cfg.despawnRange * g_cfg.despawnRange) clearZonePeds(z);
    }
}
