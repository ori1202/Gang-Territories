#include "common.hpp"

#include <algorithm>
#include <cmath>

// Keep usable slots even when part of the formation hits a wall, car or body.
// Nearby groups can fill the rest; never require a perfectly clear rectangle.
static std::vector<Vector3> groupSpots(const Zone& zone, Vector3 player, int count, bool allowVisible) {
    std::vector<Vector3> spots;
    const float start = std::uniform_real_distribution<float>(0.f, 6.2831853f)(g_rng);
    constexpr float radii[] = {29.f, 19.f, 38.f, 14.f};
    constexpr int ringAttempts = 12 * int(std::size(radii));
    const int attempts = allowVisible ? ringAttempts + int(zone.parts.size()) : 24;
    for (int attempt = 0; attempt < attempts; ++attempt) {
        float angle = start + float(attempt % 12) * 0.5235988f;
        Vector3 center;
        if (attempt < ringAttempts) {
            float radius = radii[attempt / 12];
            center = vec(player.x + radius * std::cos(angle), player.y + radius * std::sin(angle), player.z);
        } else {
            // At the edge of the padded fight area the rings can miss the turf entirely.
            const Part& part = zone.parts[attempt - ringAttempts];
            center = vec(part.x, part.y, part.z);
        }
        bool requested = false;
        for (int i = 0; i < 12; ++i) {
            Vector3 p = vec(center.x + (i % 4 - 1.5f) * 2.8f, center.y + (i / 4 - 1) * 2.8f, center.z);
            if (dist2(p.x, p.y, player.x, player.y) < 100.f) continue;
            if (std::any_of(spots.begin(), spots.end(), [&](Vector3 q) {
                return dist2(p.x, p.y, q.x, q.y) < 4.f;
            })) continue;
            if (!streetSpot(zone, player.z, p, requested)) continue;
            if (!allowVisible && CAM::IS_SPHERE_VISIBLE(p, 1.2f)) continue;
            spots.push_back(p);
            if (int(spots.size()) == count) return spots;
        }
    }
    return spots;
}

static uint64_t retryAt = 0;
static size_t nextModel = 0;
static int spawned = 0;

void releaseWave() {
    for (const auto& member : g_wave) deletePed(member.ped);
    g_wave.clear();
    retryAt = 0;
    nextModel = 0;
    spawned = 0;
}

void spawnWave(bool defend, const Vector3& pos, bool allowVisible) {
    if (!g_pending || nowMs() < retryAt) return;
    retryAt = nowMs() + 500;
    const Gang& gang = g_gangs.at(g_attacker);
    auto spots = groupSpots(g_zones[g_fight], pos, g_pending, allowVisible);
    const int before = spawned;
    for (Vector3 spot : spots) {
        // A model that failed to stream must not pin every later attempt to it.
        uint64_t model = gang.models[nextModel++ % gang.models.size()];
        Ped ped;
        if (!spawnStreetPed(model, gang.fallback, spot, &ped)) continue;
        auto gun = defend ? gt::defendWeapon(spawned) : gt::waveWeapon(g_ferocity, g_waveNumber, spawned);
        arm(ped, gun, defend ? 48 : 26 + 9 * g_ferocity + 8 * g_waveNumber);
        ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
        ENTITY::SET_ENTITY_ALPHA(ped, 255, FALSE);
        enroll(ped, gang.group, false);
        g_wave.push_back({ped, coords(ped), 0, 0, gun, 0});
        logf("wave weapon %08X", gun);
        ++spawned;
        --g_pending;
    }
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the first fighter of a new wave. 2027-01-01.
    if (before == 0 && spawned > 0 && !g_wave.empty()) {
        std::string line = memberLabel(g_attacker, g_wave.front().ped.a ^ (g_wave.front().ped.b << 1));
        line += defend ? " is leading this attack." : " is leading this wave.";
        queueSubtitle(line.c_str());
    }
    // LLM PROMPT [end]
    logf("%s %s %d: %d spots, %d added, %d total, %d pending", g_attacker.c_str(),
         defend ? "invasion" : "wave", g_waveNumber, int(spots.size()), spawned - before, spawned, g_pending);
}

static void checkStranded(WaveMember& member, Ped player, Vector3 pos, float dtMs) {
    member.checkMs += dtMs;
    if (member.checkMs < 1000.f) return;
    float elapsed = member.checkMs;
    member.checkMs = 0;
    Ped p = member.ped;
    Vector3 c = coords(p);
    float distance = std::hypot(c.x - pos.x, c.y - pos.y);
    float moved = dist2(c.x, c.y, member.lastPosition.x, member.lastPosition.y);
    member.lastPosition = c;

    // Being off camera alone says nothing about whether a fighter is stuck.
    // A streamed-in fighter can stay transparent while the gun still shows and shoots.
    if (!ENTITY::IS_ENTITY_VISIBLE(p) || ENTITY::GET_ENTITY_ALPHA(p) < 255) {
        ENTITY::SET_ENTITY_VISIBLE(p, TRUE);
        ENTITY::SET_ENTITY_ALPHA(p, 255, FALSE);
    }
    const bool clear = ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(player, p, FALSE, FALSE);
    if (PED::IS_PED_SHOOTING(p) || (clear && ENTITY::IS_ENTITY_ON_SCREEN(p)) ||
        (distance <= g_bal.waveNear && validPedLevel(p, pos.z) && (clear || moved >= 1.f))) {
        member.strandedMs = 0;
        return;
    }
    member.strandedMs += elapsed;
    if (member.strandedMs < gt::recoverStrandedMs) return;

    // Recover the same ped, keeping health, loadout and wave credit intact.
    const Zone& zone = g_zones[g_fight];
    if (!contains(zone, pos)) return;
    auto spots = groupSpots(zone, pos, 1, member.strandedMs >= gt::recoverStrandedMs + gt::expandSearchMs);
    if (spots.empty()) return;
    Vector3 target = spots.front();
    dropEnemyMark(p);
    ENTITY::SET_ENTITY_COORDS(p, target, FALSE, FALSE, FALSE, FALSE, 0.f);
    ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(p, FALSE);
    attack(p, player, g_gangs.at(g_attacker).group);
    member.lastPosition = coords(p);
    member.strandedMs = 0;
    logf("wave %d regrouped stranded enemy: distance %.1f dz %.1f", g_waveNumber, distance, c.z - pos.z);
}

bool waveDone(Ped player, const Vector3& pos, int allowedStrays, float dtMs) {
    int nearby = 0;
    const auto before = g_wave.size();
    for (auto it = g_wave.begin(); it != g_wave.end();) {
        // Use the exact same test as combat targeting and enemy markers.
        if (killed(it->ped)) {
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Delete a downed wave member who is still alive. 2027-01-01.
            if (exists(it->ped) && !ENTITY::IS_ENTITY_DEAD(it->ped)) deletePed(it->ped);
            else dropEnemyMark(it->ped);
            // LLM PROMPT [end]
            it = g_wave.erase(it);
            continue;
        }
        Vector3 c = coords(it->ped);
        if (dist2(c.x, c.y, pos.x, pos.y) <= g_bal.waveNear * g_bal.waveNear) ++nearby;
        ++it;
    }
    if (before != g_wave.size())
        logf("wave %d: %d active, %d nearby, %d pending", g_waveNumber, int(g_wave.size()), nearby, g_pending);
    if (gt::waveCleared(int(g_wave.size()), nearby, g_pending, allowedStrays)) return true;
    for (auto& member : g_wave) checkStranded(member, player, pos, dtMs);
    return false;
}
