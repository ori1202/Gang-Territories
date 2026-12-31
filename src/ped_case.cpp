// Dev-only background recorder for the invisible ped bug.
// Watches the whole ped pool and appends every incident to GangTerritories/invisible-ped.log.
#include "common.hpp"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>

namespace {

using Key = std::pair<uint64_t, uint64_t>;
Key keyOf(Entity e) { return {e.a, e.b}; }

struct Origin {
    uint64_t model = 0;
    uint64_t bornAt = 0;
    Vector3 bornPos;
    std::string role;
    std::string order;
    uint32_t given = 0;
    int attacks = 0;
    int deaths = 0;
    bool orphanLogged = false;
    bool leftover = false;
    Key reused{};
};

// spawnPed can return a ped that was already standing near the spawn point.
// The ped created by that call is then left hidden and untracked.
struct PendingSpawn {
    bool active = false;
    uint64_t model = 0;
    Vector3 at{};
    std::vector<Key> before;
};

struct Watch {
    bool fighting = false;
    bool hidden = false;
    bool looted = false;
    bool lootable = false;
    uint64_t shotAt = 0;
    uint64_t seenAt = 0;
    uint64_t fightLogAt = 0;
};

FILE* g_out = nullptr;
std::map<Key, Origin> g_origin;
std::map<Key, Watch> g_watch;
std::vector<Ped> g_near;
int g_case = 0;
uint64_t g_caseAt = 0;
std::vector<Key> g_caseHits;
Entity g_lastHit;
uint64_t g_lastHitAt = 0;
int g_deaths = 0;
int g_found = 0;
PendingSpawn g_spawnWatch;

constexpr float kRange = 100.f;
constexpr float kSpawnNear = 12.f;

Entity fromKey(Key k) {
    Entity e;
    e.a = k.first;
    e.b = k.second;
    return e;
}

void out(const char* fmt, ...) {
    if (!g_out) return;
    char line[1800];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_out, "%02d:%02d:%02d.%03d %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, line);
    fflush(g_out);
}

void openLog() {
    if (g_out) return;
    std::wstring path = g_dir + L"\\GangTerritories\\invisible-ped.log";
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &info) &&
        (info.nFileSizeHigh || info.nFileSizeLow > 50u * 1024 * 1024))
        MoveFileExW(path.c_str(), (path + L".old").c_str(), MOVEFILE_REPLACE_EXISTING);
    g_out = _wfopen(path.c_str(), L"a");
    SYSTEMTIME t;
    GetLocalTime(&t);
    out("==== session %04d-%02d-%02d ====", t.wYear, t.wMonth, t.wDay);
    logf("ped case recorder on: GangTerritories/invisible-ped.log, U writes a case");
}

void addOnce(std::vector<Entity>& list, Entity e) {
    if (e.valid() && std::find(list.begin(), list.end(), e) == list.end()) list.push_back(e);
}

// VISE's worldGetAll is a stub, so ask the game for the peds around the player.
// Every ped the mod spawned is included even when it is out of range.
std::vector<Entity> world(Ped player) {
    std::vector<Entity> list = entitiesNear(coords(player), kRange, 1);
    g_found = int(list.size());
    static bool reported = false;
    if (!reported) {
        reported = true;
        out("ped query found=%d self=%d", g_found, std::find(list.begin(), list.end(), player) != list.end() ? 1 : 0);
    }
    for (const auto& [key, origin] : g_origin) addOnce(list, fromKey(key));
    return list;
}

uint64_t modelOf(Entity e) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e); }

const char* modelLabel(uint64_t model) {
    for (const auto& [id, gang] : g_gangs) {
        for (size_t i = 0; i < gang.models.size() && i < gang.modelNames.size(); ++i)
            if (gang.models[i] == model) return gang.modelNames[i].c_str();
        if (gang.fallback == model && !gang.fallbackName.empty()) return gang.fallbackName.c_str();
    }
    return "-";
}

const char* groupLabel(uint32_t group) {
    for (const auto& [id, gang] : g_gangs)
        if (gang.group && gang.group == group) return id.c_str();
    return "-";
}

uint32_t heldWeapon(Ped p) {
    alignas(16) uint64_t cell[2] = {};
    if (!WEAPON::GET_CURRENT_PED_WEAPON(p, reinterpret_cast<uint64_t>(cell), 0, TRUE)) return 0;
    return uint32_t(cell[0]);
}

std::string roleOf(Ped p) {
    for (const auto& m : g_wave)
        if (m.ped == p) return "wave:" + g_attacker;
    for (Ped r : g_recruits)
        if (r == p) return "recruit";
    for (const Zone& z : g_zones)
        for (const auto& m : z.peds)
            if (m.ped == p) return "zone:" + z.id + ":" + z.heldBy + (z.provoked ? ":provoked" : "");
    if (patrolPed(p)) return "patrol:" + g_attacker;
    if (houseCrackPed(p)) return "house-crack";
    if (debugHighPed(p)) return "dev-crack";
    return {};
}

std::string whereIs(Vector3 at) {
    const Zone* best = nullptr;
    float bestD = 1e12f;
    for (const Zone& z : g_zones) {
        if (inPolygon(z.polygon, at.x, at.y)) return "in:" + z.id;
        if (z.parts.empty()) continue;
        float d = dist2(z.parts[0].x, z.parts[0].y, at.x, at.y);
        if (d < bestD) {
            bestD = d;
            best = &z;
        }
    }
    if (!best) return "-";
    char buf[96];
    snprintf(buf, sizeof(buf), "near:%s:%.0fm", best->id.c_str(), std::sqrt(bestD));
    return buf;
}

// ENTITY::_GET_ENTITY_MOST_RECENT_DAMAGER
Entity recentDamager(Ped player) { return ENTITY::_0xE956E86716429496(player); }

int damagedBy(Ped player, Ped p) {
    if (recentDamager(player) == p) return 4;
    if (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(player, p, TRUE, TRUE)) return 1;
    if (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(player, p, FALSE, FALSE)) return 2;
    Entity gun = WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX(p, 0);
    if (exists(gun) && ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(player, gun, TRUE, TRUE)) return 3;
    return 0;
}

bool fighting(Ped p, Ped player) {
    return PED::IS_PED_IN_COMBAT(p, player) || PED::GET_CURRENT_TARGET_FOR_PED(p) == player ||
           PED::GET_MELEE_TARGET_FOR_PED(p) == player || PED::GET_JACK_TARGET(p) == player;
}

void describe(const char* why, Ped p, Ped player, int hit) {
    Vector3 at = coords(p);
    Vector3 me = coords(player);
    uint64_t model = modelOf(p);
    uint32_t group = PED::GET_PED_RELATIONSHIP_GROUP_HASH(p);
    std::string role = roleOf(p);
    Entity target = PED::GET_CURRENT_TARGET_FOR_PED(p);
    Entity gun = WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX(p, 0);
    auto w = g_watch.find(keyOf(p));
    long long shotAgo = w != g_watch.end() && w->second.shotAt ? (long long)(nowMs() - w->second.shotAt) : -1;
    char origin[360] = "origin=game";
    auto o = g_origin.find(keyOf(p));
    if (o != g_origin.end()) {
        const Origin& r = o->second;
        if (r.leftover)
            snprintf(origin, sizeof(origin),
                     "origin=leftover reused=%llx:%llx spawned=%llx age=%.0fs from=%.0f,%.0f,%.0f",
                     (unsigned long long)r.reused.first, (unsigned long long)r.reused.second,
                     (unsigned long long)r.model, (nowMs() - r.bornAt) / 1000.f, r.bornPos.x, r.bornPos.y, r.bornPos.z);
        else
            snprintf(origin, sizeof(origin),
                     "origin=mod spawned=%llx age=%.0fs was=%s order=%s given=%08X attacks=%d deathsSince=%d from=%.0f,%.0f,%.0f",
                     (unsigned long long)r.model, (nowMs() - r.bornAt) / 1000.f, r.role.empty() ? "-" : r.role.c_str(),
                     r.order.empty() ? "-" : r.order.c_str(), r.given, r.attacks, g_deaths - r.deaths, r.bornPos.x,
                     r.bornPos.y, r.bornPos.z);
    }
    out("%s ped=%llx:%llx dist=%.1f hit=%d role=%s %s model=%016llx %s weapon=%08X best=%08X gunObj=%016llx "
        "hp=%d/%d dead=%d visible=%d scriptVis=%d alpha=%d render=%d drawable=%d look=%08X onScreen=%d "
        "combat=%d target=%s melee=%d jack=%d shooting=%d shotAgoMs=%lld "
        "group=%08X %s rel=%u mission=%d pop=%u script=%08X outfit=%08X human=%d inVeh=%d ragdoll=%d "
        "where=%s at=%.1f,%.1f,%.1f",
        why, (unsigned long long)p.a, (unsigned long long)p.b, std::hypot(at.x - me.x, at.y - me.y), hit,
        role.empty() ? "none" : role.c_str(), origin, (unsigned long long)model, modelLabel(model), heldWeapon(p),
        WEAPON::GET_BEST_PED_WEAPON(p, FALSE, FALSE), (unsigned long long)(exists(gun) ? modelOf(gun) : 0),
        ENTITY::GET_ENTITY_HEALTH(p), ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE), ENTITY::IS_ENTITY_DEAD(p) ? 1 : 0,
        ENTITY::IS_ENTITY_VISIBLE(p) ? 1 : 0, ENTITY::IS_ENTITY_VISIBLE_TO_SCRIPT(p) ? 1 : 0,
        ENTITY::GET_ENTITY_ALPHA(p), PED::IS_PED_READY_TO_RENDER(p) ? 1 : 0,
        ENTITY::DOES_ENTITY_HAVE_DRAWABLE(p) ? 1 : 0, unsigned(ENTITY::_0x191D55E268D66BAE(p)),
        ENTITY::IS_ENTITY_ON_SCREEN(p) ? 1 : 0,
        PED::IS_PED_IN_COMBAT(p, player) ? 1 : 0, target == player ? "player" : target.valid() ? "other" : "-",
        PED::GET_MELEE_TARGET_FOR_PED(p) == player ? 1 : 0, PED::GET_JACK_TARGET(p) == player ? 1 : 0,
        PED::IS_PED_SHOOTING(p) ? 1 : 0, shotAgo, group, groupLabel(group),
        PED::GET_RELATIONSHIP_BETWEEN_PEDS(p, player), ENTITY::IS_ENTITY_A_MISSION_ENTITY(p) ? 1 : 0,
        ENTITY::GET_ENTITY_POPULATION_TYPE(p), ENTITY::GET_ENTITY_SCRIPT(p),
        unsigned(MISC::_0xC876053467457493(p)), PED::IS_PED_HUMAN(p) ? 1 : 0, inVehicle(p) ? 1 : 0,
        PED::IS_PED_RAGDOLL(p) ? 1 : 0, whereIs(at).c_str(), at.x, at.y, at.z);
}

Ped lookedAt(Ped player) {
    int index = PLAYER::GET_PLAYER_INDEX();
    alignas(16) Entity e{};
    if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(index, reinterpret_cast<Any>(&e)) && exists(e) && e != player)
        return e;
    e = {};
    if (PLAYER::GET_PLAYER_TARGET_ENTITY(index, reinterpret_cast<Any>(&e)) && exists(e) && e != player) return e;
    e = {};
    if (PLAYER::GET_PLAYER_INTERACTION_TARGET_ENTITY(index, reinterpret_cast<Any>(&e), FALSE, FALSE) && exists(e) &&
        e != player)
        return e;
    return {};
}

void note(const char* why, Entity e, Ped player) {
    if (!exists(e) || e == player) return;
    if (ENTITY::IS_ENTITY_A_PED(e)) {
        describe(why, e, player, damagedBy(player, e));
        return;
    }
    out("%s entity=%llx:%llx type=%u model=%016llx", why, (unsigned long long)e.a, (unsigned long long)e.b,
        ENTITY::GET_ENTITY_TYPE(e), (unsigned long long)modelOf(e));
    Entity owner = ENTITY::IS_ENTITY_A_VEHICLE(e) ? VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, -1)
                                                  : ENTITY::GET_ENTITY_ATTACHED_TO(e);
    if (exists(owner) && owner != player && ENTITY::IS_ENTITY_A_PED(owner)) describe("    owner", owner, player, 0);
}

// PED::_GET_ENTITY_PED_IS_INTERACTING_WITH
Entity interacting(Ped player) { return vh::invoke<Entity>(0x060CE1CFB5EC3AE0ull, player); }

void openCase(const char* why, Ped player, bool force) {
    std::vector<Entity> peds = world(player);
    Entity damager = recentDamager(player);
    if (exists(damager) && ENTITY::IS_ENTITY_A_PED(damager)) addOnce(peds, damager);
    Vector3 me = coords(player);
    bool fresh = force || !g_case || nowMs() - g_caseAt > 3000;
    if (!fresh) {
        for (Ped p : peds) {
            if (!exists(p) || p == player) continue;
            int hit = damagedBy(player, p);
            if (!hit || std::find(g_caseHits.begin(), g_caseHits.end(), keyOf(p)) != g_caseHits.end()) continue;
            g_caseHits.push_back(keyOf(p));
            describe("  attacker", p, player, hit);
        }
        out("  again %s hp=%d", why, ENTITY::GET_ENTITY_HEALTH(player));
        return;
    }
    g_caseAt = nowMs();
    g_caseHits.clear();
    ++g_case;
    Vehicle veh = playerVehicle(player);
    out("---- case %d %s hp=%d/%d dead=%d ragdoll=%d jacked=%d veh=%016llx byPed=%d byVeh=%d byObj=%d "
        "wanted=%d where=%s at=%.1f,%.1f,%.1f fight=%s attacker=%s wave=%d/%d offense=%d defense=%d "
        "recruits=%d respect=%.0f pool=%d ours=%d deaths=%d",
        g_case, why, ENTITY::GET_ENTITY_HEALTH(player), ENTITY::GET_ENTITY_MAX_HEALTH(player, FALSE),
        ENTITY::IS_ENTITY_DEAD(player) ? 1 : 0, PED::IS_PED_RAGDOLL(player) ? 1 : 0,
        PED::IS_PED_BEING_JACKED(player) ? 1 : 0, (unsigned long long)(veh.valid() ? modelOf(veh) : 0),
        ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED(player) ? 1 : 0,
        ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE(player) ? 1 : 0,
        ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_OBJECT(player) ? 1 : 0, PLAYER::GET_PLAYER_WANTED_LEVEL(player),
        whereIs(me).c_str(), me.x, me.y, me.z, g_fight >= 0 ? g_zones[g_fight].id.c_str() : "-",
        g_attacker.empty() ? "-" : g_attacker.c_str(), g_waveNumber, int(g_wave.size()), int(g_offense),
        int(g_defense), int(g_recruits.size()), g_respect, g_found, int(g_origin.size()), g_deaths);
    logf("ped case %d %s", g_case, why);
    for (const auto& [key, origin] : g_origin) {
        if (!origin.leftover) continue;
        Ped left = fromKey(key);
        if (exists(left)) describe("  leftover", left, player, damagedBy(player, left));
    }

    if (exists(damager) && !ENTITY::IS_ENTITY_A_PED(damager)) note("  damager", damager, player);
    // ENTITY::GET_LAST_ENTITY_TO_DAMAGE_ENTITY, a separate record that clearing does not reset.
    Entity lastDamager = ENTITY::_0x8F9A393434BD93EF(player);
    if (lastDamager != damager) note("  last-damager", lastDamager, player);
    if (PED::IS_PED_BEING_JACKED(player)) note("  jacker", PED::GET_PEDS_JACKER(player), player);

    if (std::strcmp(why, "manual") == 0) {
        note("  looked", lookedAt(player), player);
        note("  interacting", interacting(player), player);
        note("  interaction", vh::invoke<Entity>(0x277BE279758C4C86ull, player), player);
        note("  stored-interaction", PLAYER::_0xD17899AA468EB30F(), player);
        note("  standalone-interaction", PLAYER::_0x5C2CB31B3FF34ADB(), player);
        if (exists(g_lastHit)) {
            out("  last hit %.1fs ago", (nowMs() - g_lastHitAt) / 1000.f);
            note("  last-hit", g_lastHit, player);
        }
    }
    if (ENTITY::IS_ENTITY_DEAD(player)) {
        Entity src = PED::GET_PED_SOURCE_OF_DEATH(player);
        out("  death cause=%08X source=%llx:%llx", PED::GET_PED_CAUSE_OF_DEATH(player), (unsigned long long)src.a,
            (unsigned long long)src.b);
        note("  killer", src, player);
    }

    struct Row {
        Ped p;
        float d;
        int hit;
    };
    std::vector<Row> rows;
    for (Ped p : peds) {
        if (!exists(p) || p == player) continue;
        Vector3 at = coords(p);
        float d = std::hypot(at.x - me.x, at.y - me.y);
        int hit = damagedBy(player, p);
        if (hit) g_caseHits.push_back(keyOf(p));
        if (hit || d <= kRange) rows.push_back({p, d, hit});
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (!a.hit != !b.hit) return a.hit != 0;
        return a.d < b.d;
    });
    for (const Row& r : rows) describe(r.hit ? "  attacker" : "  ped", r.p, player, r.hit);

    if (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE(player)) {
        for (Vehicle v : entitiesNear(me, kRange, 2)) {
            if (!exists(v) || !ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(player, v, TRUE, TRUE)) continue;
            Vector3 at = coords(v);
            out("  vehicle=%llx model=%016llx at=%.1f,%.1f,%.1f", (unsigned long long)v.a,
                (unsigned long long)modelOf(v), at.x, at.y, at.z);
            Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1);
            if (exists(driver) && driver != player) describe("  driver", driver, player, 0);
        }
    }
    out("---- end case %d (%d peds, %d attackers)", g_case, int(rows.size()), int(g_caseHits.size()));
}

void scan(Ped player) {
    uint64_t now = nowMs();
    Vector3 me = coords(player);
    g_near.clear();
    Entity touched = interacting(player);
    for (Ped p : world(player)) {
        if (!exists(p) || p == player) continue;
        Vector3 at = coords(p);
        auto o = g_origin.find(keyOf(p));
        bool ours = o != g_origin.end();
        if (ours) {
            std::string role = roleOf(p);
            if (!role.empty()) {
                o->second.role = role;
                o->second.orphanLogged = false;
            } else if (!o->second.role.empty() && !o->second.orphanLogged) {
                o->second.orphanLogged = true;
                describe("dropped", p, player, 0);
            }
        }
        if (dist2(at.x, at.y, me.x, me.y) > kRange * kRange) continue;
        g_near.push_back(p);
        Watch& w = g_watch[keyOf(p)];
        w.seenAt = now;
        if (ENTITY::IS_ENTITY_DEAD(p)) {
            if (w.looted || dist2(at.x, at.y, me.x, me.y) > 6.f * 6.f) continue;
            bool empty = ENTITY::_IS_ENTITY_FULLY_LOOTED(p);
            if (touched == p || ENTITY::_FIND_ENTITY_LOOTING_PED(p) == player || (w.lootable && empty)) {
                w.looted = true;
                describe("looted", p, player, 0);
            }
            w.lootable = !empty;
            continue;
        }
        bool fight = fighting(p, player);
        if (fight && !w.fighting && now >= w.fightLogAt) {
            w.fightLogAt = now + 10000;
            describe("hostile", p, player, 0);
        }
        w.fighting = fight;
        bool hidden = !ENTITY::IS_ENTITY_VISIBLE(p) || ENTITY::GET_ENTITY_ALPHA(p) < 255;
        bool settled = !ours || now - o->second.bornAt > 2000;
        if (hidden && !w.hidden && settled && (ours || fight)) {
            w.hidden = true;
            describe("hidden", p, player, 0);
        } else if (!hidden && w.hidden) {
            w.hidden = false;
            out("shown ped=%llx:%llx", (unsigned long long)p.a, (unsigned long long)p.b);
        }
    }
    for (auto it = g_watch.begin(); it != g_watch.end();)
        it = now - it->second.seenAt > 30000 ? g_watch.erase(it) : std::next(it);
    for (auto it = g_origin.begin(); it != g_origin.end();)
        it = exists(fromKey(it->first)) ? std::next(it) : g_origin.erase(it);
}

void respawned(Ped player) {
    Vector3 at = coords(player);
    out("---- respawned death=%d ours=%d where=%s at=%.1f,%.1f,%.1f", g_deaths, int(g_origin.size()),
        whereIs(at).c_str(), at.x, at.y, at.z);
    for (const Zone& z : g_zones)
        if (z.spawned)
            out("  zone %s held=%s peds=%d provoked=%d", z.id.c_str(), z.heldBy.c_str(), int(z.peds.size()),
                z.provoked ? 1 : 0);
    for (const auto& [key, origin] : g_origin) {
        Ped p = fromKey(key);
        if (exists(p) && !ENTITY::IS_ENTITY_DEAD(p)) describe("  survivor", p, player, 0);
    }
}

}  // namespace

static void ensureLog() {
    if (!g_out) openLog();
}

void pedCaseBeforeSpawn(uint64_t model, Vector3 at) {
    ensureLog();
    g_spawnWatch = {};
    g_spawnWatch.active = true;
    g_spawnWatch.model = model;
    g_spawnWatch.at = at;
    for (Ped p : entitiesNear(at, kSpawnNear, 1))
        if (exists(p)) g_spawnWatch.before.push_back(keyOf(p));
}

void pedCaseSpawnFailed() { g_spawnWatch.active = false; }

void pedCaseSpawned(Ped p, uint64_t model) {
    ensureLog();
    Vector3 at = coords(p);
    bool pending = g_spawnWatch.active;
    bool wasThere = false;
    if (pending)
        wasThere = std::find(g_spawnWatch.before.begin(), g_spawnWatch.before.end(), keyOf(p)) != g_spawnWatch.before.end();
    bool tracked = g_origin.find(keyOf(p)) != g_origin.end();
    if (wasThere || tracked) {
        out("reuse ped=%llx:%llx model=%016llx %s visible=%d alpha=%d wasThere=%d tracked=%d want=%.1f,%.1f,%.1f at=%.1f,%.1f,%.1f",
            (unsigned long long)p.a, (unsigned long long)p.b, (unsigned long long)model, modelLabel(model),
            ENTITY::IS_ENTITY_VISIBLE(p) ? 1 : 0, ENTITY::GET_ENTITY_ALPHA(p), wasThere ? 1 : 0, tracked ? 1 : 0,
            pending ? g_spawnWatch.at.x : at.x, pending ? g_spawnWatch.at.y : at.y, pending ? g_spawnWatch.at.z : at.z, at.x, at.y,
            at.z);
        if (!tracked) {
            Origin o;
            o.deaths = g_deaths;
            o.model = model;
            o.bornAt = nowMs();
            o.bornPos = at;
            g_origin[keyOf(p)] = o;
        }
    } else {
        Origin o;
        o.deaths = g_deaths;
        o.model = model;
        o.bornAt = nowMs();
        o.bornPos = at;
        g_origin[keyOf(p)] = o;
        out("spawn ped=%llx:%llx model=%016llx %s visible=%d alpha=%d render=%d playerDead=%d want=%.1f,%.1f,%.1f at=%.1f,%.1f,%.1f",
            (unsigned long long)p.a, (unsigned long long)p.b, (unsigned long long)model, modelLabel(model),
            ENTITY::IS_ENTITY_VISIBLE(p) ? 1 : 0, ENTITY::GET_ENTITY_ALPHA(p), PED::IS_PED_READY_TO_RENDER(p) ? 1 : 0,
            ENTITY::IS_ENTITY_DEAD(me()) ? 1 : 0, pending ? g_spawnWatch.at.x : at.x, pending ? g_spawnWatch.at.y : at.y,
            pending ? g_spawnWatch.at.z : at.z, at.x, at.y, at.z);
    }
    if (pending) {
        Ped player = me();
        int left = 0;
        for (Ped q : entitiesNear(g_spawnWatch.at, kSpawnNear, 1)) {
            if (!exists(q) || q == p || q == player) continue;
            if (std::find(g_spawnWatch.before.begin(), g_spawnWatch.before.end(), keyOf(q)) != g_spawnWatch.before.end()) continue;
            if (modelOf(q) != g_spawnWatch.model) continue;
            Origin o;
            o.deaths = g_deaths;
            o.model = modelOf(q);
            o.bornAt = nowMs();
            o.bornPos = coords(q);
            o.leftover = true;
            o.reused = keyOf(p);
            g_origin[keyOf(q)] = o;
            describe("leftover", q, player, 0);
            ++left;
        }
        if (wasThere || tracked || left)
            out("spawn mixup returned=%llx:%llx leftovers=%d want=%.1f,%.1f,%.1f", (unsigned long long)p.a,
                (unsigned long long)p.b, left, g_spawnWatch.at.x, g_spawnWatch.at.y, g_spawnWatch.at.z);
    }
    g_spawnWatch.active = false;
}

void pedCaseOrder(Ped p, const char* order) {
    auto it = g_origin.find(keyOf(p));
    if (it == g_origin.end()) return;
    if (std::strcmp(order, "attack") == 0) {
        if (it->second.attacks++ == 0) describe("ordered-attack", p, me(), 0);
        return;
    }
    it->second.order = order;
}

void pedCaseWeapon(Ped p, uint32_t weapon) {
    auto it = g_origin.find(keyOf(p));
    if (it != g_origin.end()) it->second.given = weapon;
}

void pedCaseDeleted(Ped p) {
    g_origin.erase(keyOf(p));
    g_watch.erase(keyOf(p));
}

void tickPedCase(Ped player) {
    static bool opened = false;
    if (!opened) {
        opened = true;
        openLog();
    }
    static Ped last;
    static int lastHp = 0;
    static bool wasDead = false, wasRagdoll = false, wasJacked = false, wasRiding = false, wasU = false;
    static uint64_t scanAt = 0, leftAt = 0, hurtAt = 0;

    uint64_t now = nowMs();
    int hp = ENTITY::GET_ENTITY_HEALTH(player);
    bool dead = ENTITY::IS_ENTITY_DEAD(player);
    bool ragdoll = PED::IS_PED_RAGDOLL(player);
    bool jacked = PED::IS_PED_BEING_JACKED(player);
    bool riding = inVehicle(player);
    if (player != last) {
        if (last.valid() && wasDead && !dead) respawned(player);
        last = player;
        lastHp = hp;
        wasDead = dead;
        wasRagdoll = ragdoll;
        wasJacked = jacked;
        wasRiding = riding;
    }

    if (now >= scanAt) {
        scanAt = now + 250;
        scan(player);
    }
    for (Ped p : g_near) {
        if (!exists(p) || !PED::IS_PED_SHOOTING(p)) continue;
        Watch& w = g_watch[keyOf(p)];
        if (!w.shotAt || now - w.shotAt > 10000) describe("shooting", p, player, 0);
        w.shotAt = now;
    }

    static bool stuck = false;
    bool byPed = ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED(player);
    bool byVeh = ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE(player);
    bool flagged = byPed || byVeh;
    if (stuck && hp >= lastHp) byPed = byVeh = false;
    if (wasRiding && !riding) {
        leftAt = now;
        out("left-vehicle hp=%d ragdoll=%d jacked=%d", hp, ragdoll ? 1 : 0, jacked ? 1 : 0);
    }
    if (!dead && wasDead) respawned(player);
    if (dead && !wasDead) ++g_deaths;
    static bool damagerStuck = false;
    Entity damager = recentDamager(player);
    if (damagerStuck && hp >= lastHp) damager = {};
    if (exists(damager) && damager != player) {
        g_lastHit = damager;
        g_lastHitAt = now;
    }
    const char* why = nullptr;
    if (dead && !wasDead) why = "player-died";
    else if (jacked && !wasJacked) why = "player-jacked";
    else if (ragdoll && !wasRagdoll) why = leftAt && now - leftAt < 2000 ? "knocked-off-vehicle" : "player-ragdoll";
    else if (byPed) why = "hit-by-ped";
    else if (byVeh) why = "hit-by-vehicle";
    else if (hp < lastHp) why = "hp-drop";
    else if (exists(damager) && damager != player) why = "damaged";
    if (why) {
        if (byPed || byVeh || hp < lastHp) hurtAt = now;
        openCase(why, player, dead && !wasDead);
    } else if (wasRiding && !riding && hurtAt && now - hurtAt < 2000) {
        openCase("left-vehicle-after-hit", player, false);
    }
    if (flagged || damager.valid()) ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(player);
    damagerStuck = recentDamager(player).valid();
    stuck = flagged && (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED(player) ||
                        ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE(player));

    bool u = (GetAsyncKeyState('U') & 0x8000) != 0;
    if (u && !wasU && !polyNaming()) {
        openCase("manual", player, true);
        char msg[48];
        snprintf(msg, sizeof(msg), "Ped case %d saved", g_case);
        showNotification(msg);
    }
    wasU = u;
    lastHp = hp;
    wasDead = dead;
    wasRagdoll = ragdoll;
    wasJacked = jacked;
    wasRiding = riding;
}
