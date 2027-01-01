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

void holdPeace(Ped p, uint32_t group) {
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    alignas(16) uint64_t out[2] = {};
    PED::ADD_RELATIONSHIP_GROUP(int(group), reinterpret_cast<uint64_t>(out));
    setRel(group, REL_IGNORE);
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, group);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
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

static void queueEquip(Ped p, uint32_t weapon) {
    requests.push_back({p, weapon, nowMs() + 8000});
}

bool grantGun(Ped p, uint32_t weapon, bool equip) {
    if (!weapon) return false;
    bool given = giveWeapon(p, weapon) != FALSE;
    if (!given) {
        // VISE::_GIVE_ITEM_TO_PED is asynchronous on the compatibility bridge.
        // Only NPCs may replace an occupied inventory slot.
        constexpr uint64_t giveItem = 0x5649534547495631ull;
        given = nativeExists(giveItem) && vh::invoke<int>(giveItem, p, weapon, 1, equip ? 2 : 0) == 1;
    }
    if (!given) return false;
    if (equip) {
        // giveWeapon can return before a melee weapon is in the inventory.
        // Keep checking until the ped actually has it, then put it in hand.
        if (WEAPON::HAS_PED_GOT_WEAPON(p, weapon, 0, FALSE))
            WEAPON::SET_CURRENT_PED_WEAPON(p, weapon, TRUE, 0, FALSE, FALSE, 0);
        queueEquip(p, weapon);
    }
    return true;
}

static void equipReadyGuns() {
    static uint64_t checkAt = 0;
    if (requests.empty() || nowMs() < checkAt) return;
    checkAt = nowMs() + 200;
    requests.erase(std::remove_if(requests.begin(), requests.end(), [](const EquipRequest& r) {
        if (!exists(r.ped) || ENTITY::IS_ENTITY_DEAD(r.ped)) return true;
        if (!WEAPON::HAS_PED_GOT_WEAPON(r.ped, r.weapon, 0, FALSE)) {
            if (nowMs() < r.expires) return false;
            logf("weapon %08X never reached the ped", r.weapon);
            return true;
        }
        WEAPON::SET_CURRENT_PED_WEAPON(r.ped, r.weapon, TRUE, 0, FALSE, FALSE, 0);
        return true;
    }), requests.end());
}

void holdWeapon(Ped p, uint32_t weapon) {
    if (!weapon || killed(p)) return;
    if (!WEAPON::HAS_PED_GOT_WEAPON(p, weapon, 0, FALSE)) {
        grantGun(p, weapon, true);
        return;
    }
    if (WEAPON::IS_WEAPON_MELEE_WEAPON(weapon))
        WEAPON::SET_CURRENT_PED_WEAPON(p, weapon, TRUE, 0, FALSE, FALSE, 0);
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
    if (killed(p) || killed(target) || playerGangPed(target)) return;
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

static bool hurtByPlayer(Ped p, Ped player) {
    if (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, player, TRUE, TRUE)) return true;
    Vehicle car = playerVehicle(player);
    return car.valid() && ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, car, TRUE, TRUE);
}

static void noteProvocation(Zone& z, Ped player) {
    if (z.provoked) return;
    if (g_fight >= 0 && &g_zones[g_fight] == &z) {
        z.provoked = true;
        return;
    }
    for (const auto& member : z.peds) {
        if (!exists(member.ped)) continue;
        if (!hurtByPlayer(member.ped, player)) continue;
        z.provoked = true;
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Count a player fight with a rival as engaging the mod. 2027-01-01.
        noteEngaged();
        // LLM PROMPT [end]
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the gang and zone when a rival fight starts. 2027-01-01.
        std::string place = z.name.empty() ? z.id : z.name;
        std::string line = gangLabel(dominant(z)) + " is fighting you at " + place + ".";
        queueSubtitle(line.c_str());
        // LLM PROMPT [end]
        ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(member.ped);
        logf("%s provoked by the player", z.id.c_str());
        return;
    }
}

bool playerGangPed(Ped p) {
    if (!p.valid()) return false;
    if (p == me()) return true;
    for (Ped recruit : g_recruits)
        if (recruit == p) return true;
    for (const Zone& z : g_zones) {
        if (dominant(z) != g_cfg.playerGang) continue;
        for (const auto& member : z.peds)
            if (member.ped == p) return true;
    }
    return false;
}

Ped playerThreat(Ped player) {
    using WorldGetAll = int (*)(int, Entity*, int);
    static WorldGetAll getAll = reinterpret_cast<WorldGetAll>(
        GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "worldGetAll"));
    if (!getAll || !player.valid()) return Ped{};
    Entity list[128]{};
    int n = getAll(0, list, 128);
    Ped best{};
    float bestD = 55.f * 55.f;
    Vector3 pc = coords(player);
    for (int i = 0; i < n; ++i) {
        Ped p = list[i];
        if (!exists(p) || killed(p) || playerGangPed(p)) continue;
        Vector3 c = coords(p);
        float d = dist2(c.x, c.y, pc.x, pc.y);
        if (d > bestD) continue;
        bool fighting = PED::IS_PED_IN_COMBAT(p, player);
        bool hurt = ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(player, p, TRUE, TRUE);
        if (!fighting && !hurt) continue;
        best = p;
        bestD = d;
    }
    return best;
}

void tickCombat(Ped player, int current) {
    equipReadyGuns();
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Calm a provoked rival zone after the player dies or is arrested. 2027-01-01.
    if (ENTITY::IS_ENTITY_DEAD(player) || TASK::IS_PED_CUFFED(player) || TASK::IS_PED_BEING_ARRESTED(player)) {
        if (g_fight < 0) {
            for (Zone& z : g_zones) {
                if (!z.provoked) continue;
                z.provoked = false;
                std::string owner = dominant(z);
                auto gang = g_gangs.find(owner);
                bool hostile = !owner.empty() && owner != g_cfg.playerGang;
                for (const auto& member : z.peds) {
                    if (!exists(member.ped) || killed(member.ped)) continue;
                    TASK::CLEAR_PED_TASKS(member.ped, TRUE, FALSE);
                    ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(member.ped);
                    if (hostile && gang != g_gangs.end()) holdPeace(member.ped, gang->second.group);
                }
                logf("%s calmed after the player went down", z.id.c_str());
            }
        }
        return;
    }
    // LLM PROMPT [end]
    Ped threat = playerThreat(player);
    if (threat.valid()) {
        for (Zone& z : g_zones) {
            if (dominant(z) != g_cfg.playerGang) continue;
            for (const auto& member : z.peds) {
                Ped p = member.ped;
                if (killed(p) || member.high) continue;
                Vector3 c = coords(p);
                Vector3 pc = coords(player);
                if (dist2(c.x, c.y, pc.x, pc.y) > 55.f * 55.f) continue;
                if (PED::IS_PED_IN_COMBAT(p, player)) TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
                fightGang(p, threat);
            }
        }
    } else {
        for (Zone& z : g_zones) {
            if (dominant(z) != g_cfg.playerGang) continue;
            for (const auto& member : z.peds) {
                Ped p = member.ped;
                if (killed(p)) continue;
                if (!PED::IS_PED_IN_COMBAT(p, player)) continue;
                TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
                z.walkAt = 0;
                walkZone(z);
            }
        }
    }
    if (current >= 0) {
        Zone& z = g_zones[current];
        std::string owner = dominant(z);
        if (owner != g_cfg.playerGang) {
            noteProvocation(z, player);
            auto it = g_gangs.find(owner);
            uint32_t group = it == g_gangs.end() ? 0 : it->second.group;
            for (const auto& member : z.peds) {
                Ped p = member.ped;
                if (killed(p)) continue;
                if (!z.provoked) continue;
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
    for (auto& member : g_wave) {
        Ped p = member.ped;
        if (killed(p)) continue;
        if (!ENTITY::IS_ENTITY_VISIBLE(p) || ENTITY::GET_ENTITY_ALPHA(p) < 255) {
            logf("wave ped hidden alpha=%d, forcing it visible", ENTITY::GET_ENTITY_ALPHA(p));
            ENTITY::SET_ENTITY_VISIBLE(p, TRUE);
            ENTITY::SET_ENTITY_ALPHA(p, 255, FALSE);
        }
        if (member.weapon && nowMs() >= member.rearmAt) {
            holdWeapon(p, member.weapon);
            member.rearmAt = nowMs() + 750;
        }
        Ped target = fightTarget(p, player);
        if (!PED::IS_PED_IN_COMBAT(p, target)) attack(p, target, group);
    }
}
