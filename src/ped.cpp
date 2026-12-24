#include "common.hpp"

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

void deletePed(Ped p) {
    if (!exists(p) || p == me()) return;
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
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, group);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
}

void arm(Ped p, uint32_t weapon, int accuracy) {
    if (weapon) giveWeapon(p, weapon);
    if (accuracy > 0) PED::SET_PED_ACCURACY(p, accuracy);
}

void attack(Ped p, Ped player, uint32_t group) {
    enroll(p, group, false);
    TASK::TASK_COMBAT_PED(p, player, COMBAT_FLAGS, COMBAT_THREAT, 0, 0);
    PED::SET_PED_KEEP_TASK(p, TRUE);
}

void holdPolice(bool on) {
    if (on) {
        if (g_savedWanted < 0) g_savedWanted = PLAYER::GET_MAX_WANTED_LEVEL();
        PLAYER::SET_MAX_WANTED_LEVEL(0);
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me());
    } else if (g_savedWanted >= 0) {
        PLAYER::SET_MAX_WANTED_LEVEL(g_savedWanted);
        g_savedWanted = -1;
    }
}

void tickCombat(Ped player, int current) {
    if (current >= 0) {
        Zone& z = g_zones[current];
        std::string owner = dominant(z);
        if (owner != g_cfg.playerGang) {
            auto it = g_gangs.find(owner);
            uint32_t group = it == g_gangs.end() ? 0 : it->second.group;
            for (Ped p : z.peds) {
                if (!killed(p) && !PED::IS_PED_IN_COMBAT(p, player)) {
                    attack(p, player, group);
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
    for (Ped p : g_wave) {
        if (!killed(p) && !PED::IS_PED_IN_COMBAT(p, player)) attack(p, player, group);
    }
}
