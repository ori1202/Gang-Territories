#include "common.hpp"

#include <algorithm>
#include <map>

int recruitCap() {
    int cap = 0;
    if (g_respect > 80) cap = 7;
    else if (g_respect > 60) cap = 6;
    else if (g_respect > 40) cap = 5;
    else if (g_respect > 20) cap = 4;
    else if (g_respect > 10) cap = 3;
    else if (g_respect > float(g_bal.recruitNeedRespect)) cap = 2;
    if (cap > g_bal.recruitMax) cap = g_bal.recruitMax;
    return cap;
}

struct Ride {
    int seat = -1;
    uint64_t boardAt = 0;
    bool ordered = false;
};

static bool g_crewRide = false;
static std::map<uint64_t, Ride> g_rides;
static std::map<uint64_t, int> g_baseMax;
static std::map<uint64_t, int> g_baseHp;
static Ped g_bikeRider;
static uint64_t g_followAt = 0;
static uint64_t g_bikeBoardAt = 0;

void resetCrew() {
    g_crewRide = false;
    g_rides.clear();
    g_baseMax.clear();
    g_baseHp.clear();
    g_bikeRider = Ped{};
    g_followAt = 0;
    g_bikeBoardAt = 0;
}

static uint64_t crewKey(Ped p) { return p.a ^ (p.b << 1); }

static bool inThisVehicle(Ped p, Vehicle veh) {
    return exists(p) && veh.valid() && PED::IS_PED_IN_VEHICLE(p, veh, FALSE, FALSE, FALSE);
}

static void boostCrewHp(Ped p, Ped player, bool on) {
    uint64_t key = crewKey(p);
    if (on) {
        if (g_baseMax.count(key)) return;
        int maxHp = ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE);
        int hp = ENTITY::GET_ENTITY_HEALTH(p);
        if (maxHp < 1) maxHp = 200;
        if (hp < 1) hp = maxHp;
        g_baseMax[key] = maxHp;
        g_baseHp[key] = hp;
        ENTITY::SET_ENTITY_MAX_HEALTH(p, maxHp * 5);
        PED::SET_PED_MAX_HEALTH(p, maxHp * 5);
        ENTITY::SET_ENTITY_HEALTH(p, hp * 5, player, FALSE, FALSE);
        logf("crew hp boosted to %d", hp * 5);
        return;
    }
    if (!g_baseMax.count(key)) return;
    int maxHp = g_baseMax[key];
    int hp = ENTITY::GET_ENTITY_HEALTH(p);
    int restored = std::max(1, hp / 5);
    ENTITY::SET_ENTITY_MAX_HEALTH(p, maxHp);
    PED::SET_PED_MAX_HEALTH(p, maxHp);
    ENTITY::SET_ENTITY_HEALTH(p, std::min(maxHp, restored), player, FALSE, FALSE);
    g_baseMax.erase(key);
    g_baseHp.erase(key);
}

static Vehicle nearestBike(Ped player) {
    Vehicle best{};
    float bestD = 1.0e12f;
    Vector3 pc = coords(player);
    for (const Zone& z : g_zones) {
        if (!exists(z.bike)) continue;
        Vector3 c = coords(z.bike);
        float d = dist2(c.x, c.y, pc.x, pc.y);
        if (d < bestD) {
            best = z.bike;
            bestD = d;
        }
    }
    return best;
}

static Ped pickBikeRider(Vehicle car) {
    if (exists(g_bikeRider) && !killed(g_bikeRider)) return g_bikeRider;
    for (Ped p : g_recruits) {
        if (killed(p) || inThisVehicle(p, car)) continue;
        return p;
    }
    return Ped{};
}

static void tickBikeFollow(Ped player, Vehicle car) {
    if (zoneBikeCount() <= 0 || !car.valid()) return;
    Vehicle bike = nearestBike(player);
    if (!bike.valid()) return;
    Ped rider = pickBikeRider(car);
    if (!rider.valid()) return;
    g_bikeRider = rider;
    bool known = false;
    for (Ped p : g_recruits)
        if (p == rider) known = true;
    if (!known) g_recruits.push_back(rider);
    if (!inThisVehicle(rider, bike)) {
        if (!g_bikeBoardAt) {
            g_bikeBoardAt = nowMs();
            if (VEHICLE::IS_VEHICLE_SEAT_FREE(bike, -1)) {
                TASK::TASK_ENTER_VEHICLE(rider, bike, 12000, -1, 2.f, 1);
                PED::SET_PED_KEEP_TASK(rider, TRUE);
            }
            return;
        }
        if (nowMs() - g_bikeBoardAt > 8000 && VEHICLE::IS_VEHICLE_SEAT_FREE(bike, -1)) {
            PED::SET_PED_INTO_VEHICLE(rider, bike, -1);
            logf("a crew member was seated on the bike");
        }
        return;
    }
    if (nowMs() < g_followAt) return;
    g_followAt = nowMs() + 2000;
    TASK::TASK_VEHICLE_FOLLOW(rider, bike, car, 28.f, Hash(786468 | 512), 8, FALSE);
    PED::SET_PED_KEEP_TASK(rider, TRUE);
}

static uint64_t pedKey(Ped p) { return p.a ^ (p.b << 1); }

static bool alreadyRecruited(Ped p) {
    for (Ped recruit : g_recruits)
        if (recruit == p) return true;
    return false;
}

static int freeSeat(Vehicle veh) {
    int seats = VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(veh);
    for (int seat = 0; seat < seats; ++seat) {
        if (!VEHICLE::IS_VEHICLE_SEAT_FREE(veh, seat)) continue;
        bool taken = false;
        for (const auto& [key, ride] : g_rides) {
            if (ride.seat == seat) taken = true;
        }
        if (!taken) return seat;
    }
    return -1;
}

static void board(Ped p, Vehicle veh, int seat) {
    Ride& ride = g_rides[pedKey(p)];
    if (ride.ordered && ride.seat == seat && nowMs() - ride.boardAt < 8000) return;
    ride.seat = seat;
    ride.boardAt = nowMs();
    ride.ordered = true;
    TASK::TASK_ENTER_VEHICLE(p, veh, 15000, seat, 2.f, 1);
    PED::SET_PED_KEEP_TASK(p, TRUE);
}

static void seatNow(Ped p, Vehicle veh) {
    Ride& ride = g_rides[pedKey(p)];
    int seat = ride.seat;
    if (seat < 0 || !VEHICLE::IS_VEHICLE_SEAT_FREE(veh, seat)) seat = freeSeat(veh);
    if (seat < 0) return;
    PED::SET_PED_INTO_VEHICLE(p, veh, seat);
    ride.seat = seat;
    ride.ordered = true;
    ride.boardAt = nowMs();
    logf("a crew member was seated in the car");
}

static Ped nearestRival(Ped from) {
    Ped best{};
    float bestD = g_bal.crewFightRange * g_bal.crewFightRange;
    Vector3 fc = coords(from);
    auto consider = [&](Ped p) {
        if (killed(p)) return;
        Vector3 c = coords(p);
        float d = dist2(fc.x, fc.y, c.x, c.y);
        if (d < bestD) {
            best = p;
            bestD = d;
        }
    };
    for (const Zone& z : g_zones) {
        std::string owner = dominant(z);
        if (owner.empty() || owner == g_cfg.playerGang) continue;
        for (const auto& member : z.peds) consider(member.ped);
    }
    for (const auto& member : g_wave) consider(member.ped);
    return best;
}

static void takeMember(Zone& z, int index, Vehicle veh, int seat) {
    Ped p = z.peds[index].ped;
    g_recruits.push_back(p);
    z.peds.erase(z.peds.begin() + index);
    board(p, veh, seat);
    logf("a %s member got in the car", gangLabel(g_cfg.playerGang).c_str());
}

void tickRecruit(Ped player, int current) {
    Vehicle veh = playerVehicle(player);
    bool horn = veh.valid() && pressingHorn(player);
    if (!veh.valid()) g_crewRide = false;
    if (horn) g_crewRide = true;
    int cap = std::max(recruitCap(), g_crewRide ? VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(veh) : 0);
    if (g_crewRide && zoneBikeCount() > 0) cap += 1;

    if (horn) {
        Vector3 pc = coords(player);
        for (Zone& z : g_zones) {
            if (dominant(z) != g_cfg.playerGang) continue;
            for (int i = int(z.peds.size()) - 1; i >= 0 && int(g_recruits.size()) < cap; --i) {
                Ped p = z.peds[i].ped;
                if (killed(p) || alreadyRecruited(p)) continue;
                Vector3 c = coords(p);
                if (dist2(c.x, c.y, pc.x, pc.y) > g_bal.hornRange * g_bal.hornRange) continue;
                int seat = freeSeat(veh);
                if (seat < 0) {
                    if (zoneBikeCount() > 0 && !g_bikeRider.valid()) {
                        Ped p = z.peds[i].ped;
                        g_recruits.push_back(p);
                        z.peds.erase(z.peds.begin() + i);
                        g_bikeRider = p;
                        logf("a %s member will take the bike", gangLabel(g_cfg.playerGang).c_str());
                    }
                    break;
                }
                takeMember(z, i, veh, seat);
            }
        }
    } else if (current >= 0 && playerControls(g_zones[current]) && int(g_recruits.size()) < recruitCap()) {
        Zone& z = g_zones[current];
        Vector3 pc = coords(player);
        for (int i = int(z.peds.size()) - 1; i >= 0 && int(g_recruits.size()) < recruitCap(); --i) {
            Ped p = z.peds[i].ped;
            if (killed(p)) continue;
            Vector3 c = coords(p);
            if (dist2(c.x, c.y, pc.x, pc.y) > g_bal.recruitRange * g_bal.recruitRange) continue;
            g_recruits.push_back(p);
            z.peds.erase(z.peds.begin() + i);
            logf("recruited a %s member", gangLabel(g_cfg.playerGang).c_str());
        }
    }

    for (int i = int(g_recruits.size()) - 1; i >= 0; --i) {
        Ped p = g_recruits[i];
        if (killed(p)) {
            boostCrewHp(p, player, false);
            g_rides.erase(pedKey(p));
            g_recruits.erase(g_recruits.begin() + i);
            g_respect = std::max(0.f, g_respect - float(g_bal.recruitDeathRespect));
            logf("a recruit died, respect now %.0f", g_respect);
            g_dirty = true;
            continue;
        }

        Ped rival = nearestRival(p);
        bool riding = veh.valid() && g_crewRide;
        bool inCar = riding && inThisVehicle(p, veh);
        boostCrewHp(p, player, inCar);
        if (riding) {
            if (p == g_bikeRider) continue;
            if (inVehicle(p)) {
                g_rides[pedKey(p)].ordered = true;
                if (rival.valid()) fightGang(p, rival);
                continue;
            }
            if (rival.valid()) {
                fightGang(p, rival);
                continue;
            }
            Ride& ride = g_rides[pedKey(p)];
            if (ride.ordered && nowMs() - ride.boardAt > 8000) {
                seatNow(p, veh);
                continue;
            }
            if (!ride.ordered) {
                int seat = freeSeat(veh);
                if (seat >= 0) board(p, veh, seat);
            }
            continue;
        }

        if (rival.valid()) {
            fightGang(p, rival);
            continue;
        }
        TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(p, player, vec(0, -2, 0), 2.f, -1, 2.f, TRUE, FALSE, FALSE, FALSE, FALSE);
        PED::SET_PED_KEEP_TASK(p, TRUE);
    }

    if (veh.valid() && g_crewRide) tickBikeFollow(player, veh);
    else {
        for (Ped p : g_recruits) boostCrewHp(p, player, false);
        g_bikeRider = Ped{};
    }
}

void tickIncome(float dt) {
    g_incomeAccum += dt;
    if (g_incomeAccum < g_cfg.incomeEvery) return;
    g_incomeAccum = 0;
    int add = g_cfg.gangsActive ? g_cfg.incomeBase * zonesHeld(g_cfg.playerGang) : 0;
    if (add > 0) {
        g_cash += add;
        g_dirty = true;
        logf("home income +%d cash=%d", add, g_cash);
    }
}
