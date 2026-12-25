#include "common.hpp"

#include <algorithm>

Ped me() { return PLAYER::PLAYER_PED_ID(); }

bool exists(const Ped& p) { return p.valid() && ENTITY::DOES_ENTITY_EXIST(p); }

bool killed(const Ped& p) {
    if (!exists(p) || ENTITY::IS_ENTITY_DEAD(p)) return true;
    return ENTITY::GET_ENTITY_HEALTH(p) <= 20 && ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE) > 60;
}

Vector3 coords(const Ped& p) { return ENTITY::GET_ENTITY_COORDS(p, FALSE); }

Vector3 vec(float x, float y, float z) {
    Vector3 v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

float dist2(float ax, float ay, float bx, float by) {
    float dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}

void deleteVehicle(Vehicle v) {
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, TRUE);
    alignas(16) Vehicle ref = v;
    VEHICLE::DELETE_VEHICLE(reinterpret_cast<uint64_t>(&ref));
    if (ENTITY::DOES_ENTITY_EXIST(v)) {
        ref = v;
        ENTITY::DELETE_ENTITY(reinterpret_cast<uint64_t>(&ref));
    }
}

void deletePed(Ped p) {
    if (!exists(p) || p == me()) return;
    dropEnemyMark(p);
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    alignas(16) Ped ref = p;
    PED::DELETE_PED(reinterpret_cast<uint64_t>(&ref));
    if (exists(p)) {
        ref = p;
        ENTITY::DELETE_ENTITY(reinterpret_cast<uint64_t>(&ref));
    }
}

static void setRel(uint32_t group, int rel) {
    PED::SET_RELATIONSHIP_BETWEEN_GROUPS(rel, group, PLAYER_GROUP);
    PED::SET_RELATIONSHIP_BETWEEN_GROUPS(rel, PLAYER_GROUP, group);
}

void enroll(Ped p, uint32_t group, bool friendly) {
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    alignas(16) uint64_t out[2] = {};
    PED::ADD_RELATIONSHIP_GROUP(int(group), reinterpret_cast<uint64_t>(out));
    setRel(group, friendly ? REL_LIKE : REL_HATE);
    auto mine = g_gangs.find(g_cfg.playerGang);
    if (!friendly && mine != g_gangs.end() && mine->second.group && mine->second.group != group) {
        PED::SET_RELATIONSHIP_BETWEEN_GROUPS(REL_HATE, group, mine->second.group);
        PED::SET_RELATIONSHIP_BETWEEN_GROUPS(REL_HATE, mine->second.group, group);
    }
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, group);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
}

bool pressingHorn(Ped player) {
    return vh::invoke<BOOL>(0x379EC409C764E2E7ull, player) != FALSE;
}

Vehicle playerVehicle(Ped player) {
    Vehicle veh = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
    if (!veh.valid() || !ENTITY::DOES_ENTITY_EXIST(veh)) return {};
    return veh;
}

namespace {
struct EquipRequest {
    Ped ped;
    uint32_t weapon;
    uint64_t expires;
};
std::vector<EquipRequest> requests;
}

void clearWeaponRequests() { requests.clear(); }

bool grantGun(Ped p, uint32_t weapon, bool equip) {
    if (!weapon) return false;
    if (giveWeapon(p, weapon)) {
        if (equip) WEAPON::SET_CURRENT_PED_WEAPON(p, weapon, TRUE, 0, FALSE, FALSE, 0);
        return true;
    }
    // VISE::_GIVE_ITEM_TO_PED is asynchronous on the compatibility bridge.
    // Only NPCs may replace an occupied inventory slot.
    constexpr uint64_t giveItem = 0x5649534547495631ull;
    if (!nativeExists(giveItem) || vh::invoke<int>(giveItem, p, weapon, 1, equip ? 2 : 0) != 1) return false;
    if (equip) requests.push_back({p, weapon, nowMs() + 5000});
    return true;
}

static void equipReadyGuns() {
    static uint64_t checkAt = 0;
    if (requests.empty() || nowMs() < checkAt) return;
    checkAt = nowMs() + 200;
    requests.erase(std::remove_if(requests.begin(), requests.end(), [](const EquipRequest& r) {
        if (!exists(r.ped) || ENTITY::IS_ENTITY_DEAD(r.ped)) return true;
        if (!WEAPON::HAS_PED_GOT_WEAPON(r.ped, r.weapon, 0, FALSE)) return nowMs() >= r.expires;
        WEAPON::SET_CURRENT_PED_WEAPON(r.ped, r.weapon, TRUE, 0, FALSE, FALSE, 0);
        return true;
    }), requests.end());
}

void arm(Ped p, uint32_t weapon, int accuracy) {
    if (!grantGun(p, weapon, true)) logf("could not give weapon %08X", weapon);
    if (accuracy > 0) PED::SET_PED_ACCURACY(p, accuracy);
}

void attack(Ped p, Ped player, uint32_t group) {
    enroll(p, group, false);
    TASK::TASK_COMBAT_PED(p, player, COMBAT_FLAGS, COMBAT_THREAT, 6000, 0);
    PED::SET_PED_KEEP_TASK(p, TRUE);
}

void fightGang(Ped p, Ped target) {
    if (killed(p) || killed(target)) return;
    uint32_t gun = respectWeapon(int(p.a & 1));
    giveWeapon(p, gun);
    WEAPON::SET_CURRENT_PED_WEAPON(p, gun, TRUE, 0, FALSE, FALSE, 0);
    PED::SET_PED_COMBAT_ATTRIBUTES(p, 7, TRUE);
    if (!PED::IS_PED_IN_COMBAT(p, target)) {
        TASK::TASK_COMBAT_PED(p, target, COMBAT_FLAGS, COMBAT_THREAT, 6000, 0);
        PED::SET_PED_KEEP_TASK(p, TRUE);
    }
}

bool inVehicle(Ped p) {
    return exists(p) && PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE);
}

void holdPolice(bool on) {
    if (on) {
        if (g_savedWanted < 0) g_savedWanted = PLAYER::GET_MAX_WANTED_LEVEL();
        // Cap escalation, not the pursuit itself. Let stars fall naturally.
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        if (stars >= 0 && stars < PLAYER::GET_MAX_WANTED_LEVEL()) PLAYER::SET_MAX_WANTED_LEVEL(stars);
    } else if (g_savedWanted >= 0) {
        PLAYER::SET_MAX_WANTED_LEVEL(g_savedWanted);
        g_savedWanted = -1;
    }
}

static Ped fightTarget(Ped enemy, Ped player) {
    Ped best = player;
    Vector3 ec = coords(enemy);
    float bestD = dist2(ec.x, ec.y, coords(player).x, coords(player).y);
    for (Ped recruit : g_recruits) {
        if (killed(recruit)) continue;
        Vector3 rc = coords(recruit);
        float d = dist2(ec.x, ec.y, rc.x, rc.y);
        if (d < bestD) {
            best = recruit;
            bestD = d;
        }
    }
    return best;
}

void tickCombat(Ped player, int current) {
    equipReadyGuns();
    if (current >= 0) {
        Zone& z = g_zones[current];
        std::string owner = dominant(z);
        if (owner != g_cfg.playerGang) {
            auto it = g_gangs.find(owner);
            uint32_t group = it == g_gangs.end() ? 0 : it->second.group;
            for (const auto& member : z.peds) {
                Ped p = member.ped;
                if (killed(p)) continue;
                Ped target = fightTarget(p, player);
                if (!PED::IS_PED_IN_COMBAT(p, target)) {
                    attack(p, target, group);
                    if (!g_combatLogged) {
                        g_combatLogged = true;
                        logf("a defender is in combat with you in %s", z.id.c_str());
                    }
                }
            }
        }
    }
    auto it = g_gangs.find(g_attacker);
    uint32_t group = it == g_gangs.end() ? 0 : it->second.group;
    for (const auto& member : g_wave) {
        Ped p = member.ped;
        if (killed(p)) continue;
        Ped target = fightTarget(p, player);
        if (!PED::IS_PED_IN_COMBAT(p, target)) attack(p, target, group);
    }
}
