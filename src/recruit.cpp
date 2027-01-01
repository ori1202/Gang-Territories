#include "common.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

int recruitCap() {
    return 3;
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
    if (PED::IS_PED_IN_COMBAT(rider, player)) {
        TASK::CLEAR_PED_TASKS(rider, TRUE, FALSE);
        g_followAt = 0;
        logf("bike rider stopped fighting the player");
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

using TextLabelSet = BOOL (*)(uint32_t, const char*);
using TextLabelClear = void (*)(uint32_t);

// The look-at name uses one of these two Stranger labels. Greet is INTERACT_GREET.
constexpr uint32_t kStrangerA = 0xB849CC12;
constexpr uint32_t kStrangerB = 0x5524A1B5;
constexpr uint32_t kGreetLabel = 0x914B67CF;

static bool g_lookLabels = false;
static bool g_greetWas[3]{};
static Ped g_lookMember{};
static Ped g_released{};
static uint64_t g_releaseUntil = 0;
static uint64_t g_holdRecruitUntil = 0;
static Ped g_latchPed{};
static bool g_latchOffer = false;
static bool g_latchDismiss = false;
static uint64_t g_latchAt = 0;
static uint64_t g_pressAt = 0;

static TextLabelSet labelSet() {
    static TextLabelSet fn = reinterpret_cast<TextLabelSet>(
        GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "textLabelSet"));
    return fn;
}

static TextLabelClear labelClear() {
    static TextLabelClear fn = reinterpret_cast<TextLabelClear>(
        GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "textLabelClear"));
    return fn;
}

void clearGangLook() {
    g_lookMember = Ped{};
    g_latchPed = Ped{};
    g_latchOffer = false;
    g_latchDismiss = false;
    g_pressAt = 0;
    if (!g_lookLabels) return;
    if (TextLabelClear clear = labelClear()) {
        clear(kStrangerA);
        clear(kStrangerB);
        clear(kGreetLabel);
    }
    g_lookLabels = false;
}

static Ped lookTarget() {
    alignas(16) Ped target{};
    int player = PLAYER::GET_PLAYER_INDEX();
    if (PLAYER::GET_PLAYER_INTERACTION_TARGET_ENTITY(player, reinterpret_cast<Any>(&target), FALSE, FALSE) &&
        exists(target))
        return target;
    target = Ped{};
    if (PLAYER::GET_PLAYER_TARGET_ENTITY(player, reinterpret_cast<Any>(&target)) && exists(target)) return target;
    target = Ped{};
    if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(player, reinterpret_cast<Any>(&target)) && exists(target))
        return target;
    return Ped{};
}

static bool greetPressed() {
    // This keyboard layout binds the prompt action the player wants to Space.
    bool down = (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0;
    bool hit = down && !g_greetWas[2];
    g_greetWas[2] = down;
    g_greetWas[0] = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    g_greetWas[1] = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
    return hit;
}

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Find the rival gang that owns a looked-at street member. 2027-01-01.
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Find a looked-at wave fighter. 2027-01-01.
static bool findWaveMember(Ped p) {
    for (const auto& member : g_wave)
        if (member.ped == p) return true;
    return false;
}
// LLM PROMPT [end]

static bool findRivalMember(Ped p, std::string& gang) {
    for (const Zone& z : g_zones) {
        std::string owner = dominant(z);
        if (owner.empty() || owner == g_cfg.playerGang) continue;
        for (const auto& member : z.peds) {
            if (member.ped != p) continue;
            gang = owner;
            return true;
        }
    }
    return false;
}
// LLM PROMPT [end]

static bool findSanMember(Ped p, Zone** zone, int* index, bool* high) {
    for (Zone& z : g_zones) {
        if (dominant(z) != g_cfg.playerGang) continue;
        for (int i = 0; i < int(z.peds.size()); ++i) {
            if (z.peds[i].ped != p) continue;
            *zone = &z;
            *index = i;
            *high = z.peds[i].high;
            return true;
        }
    }
    return false;
}

static bool recruitedPed(Ped p) {
    for (Ped recruit : g_recruits)
        if (recruit == p) return true;
    return false;
}

static void disengage(Ped p, Ped player);

void tickGangLook(Ped player) {
    g_lookMember = Ped{};
    Ped target = lookTarget();
    Zone* zone = nullptr;
    int index = -1;
    bool high = false;
    bool member = target.valid() && findSanMember(target, &zone, &index, &high);
    bool crew = target.valid() && recruitedPed(target);
    bool spawnedHigh = target.valid() && debugHighPed(target);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Treat the Jason's House smoker as a named look target. 2027-01-01.
    bool houseHigh = target.valid() && target == houseCrackPed();
    // LLM PROMPT [end]
    bool pressed = greetPressed();
    if (pressed) g_pressAt = nowMs();
    // The look target can drop for a frame when the greet button is pressed.
    // Keep the last San4San prompt long enough to use that press.
    bool live = member || crew || spawnedHigh || houseHigh;
    if (live) {
        g_latchPed = target;
        g_latchOffer = member && !high;
        g_latchDismiss = crew && !g_latchOffer;
        g_latchAt = nowMs();
    } else if (g_latchPed.valid() &&
               (nowMs() - g_latchAt <= 700 ||
                (GetAsyncKeyState(VK_RBUTTON) & 0x8000) ||
                PAD::IS_CONTROL_PRESSED(0, joaat("INPUT_AIM"))) &&
               (recruitedPed(g_latchPed) || findSanMember(g_latchPed, &zone, &index, &high) ||
                g_latchPed == houseCrackPed())) {
        target = g_latchPed;
        member = findSanMember(target, &zone, &index, &high);
        crew = recruitedPed(target);
        spawnedHigh = debugHighPed(target);
        houseHigh = target.valid() && target == houseCrackPed();
        live = member || crew || spawnedHigh || houseHigh;
    }
    if (!live) {
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Show a rival member name without offering recruit. 2027-01-01.
        std::string rivalGang;
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name a looked-at wave fighter with the attacking gang. 2027-01-01.
        bool waveMember = target.valid() && findWaveMember(target);
        // LLM PROMPT [end]
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name a looked-at patrol member with the attacking gang. 2027-01-01.
        bool patrolCrew = target.valid() && patrolMember(target);
        // LLM PROMPT [end]
        if (target.valid() && (waveMember || patrolCrew || findRivalMember(target, rivalGang))) {
            TextLabelSet set = labelSet();
            if (!set) return;
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name a patrol member from the patrol gang, even after the war ends. 2027-01-01.
            std::string namedGang = waveMember ? g_attacker : patrolCrew ? patrolGang() : rivalGang;
            std::string label = memberLabel(namedGang, target.a ^ (target.b << 1));
            // LLM PROMPT [end]
            set(kStrangerA, label.c_str());
            set(kStrangerB, label.c_str());
            if (TextLabelClear clear = labelClear()) clear(kGreetLabel);
            g_lookLabels = true;
            g_lookMember = Ped{};
            return;
        }
        // LLM PROMPT [end]
        if (g_pressAt && g_latchAt && nowMs() - g_latchAt <= 1500)
            logf("look press missed, no San4San target");
        g_pressAt = 0;
        clearGangLook();
        return;
    }
    TextLabelSet set = labelSet();
    if (!set) return;
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the looked-at San4San member on the existing prompt. 2027-01-01.
    std::string label = memberLabel(g_cfg.playerGang, target.a ^ (target.b << 1));
    set(kStrangerA, label.c_str());
    set(kStrangerB, label.c_str());
    // LLM PROMPT [end]
    // Look prompt is the on-foot recruit path.
    bool offer = member && !high;
    bool dismiss = crew && !offer;
    if (offer || dismiss) g_lookMember = target;
    if (offer) set(kGreetLabel, "RECRUITE");
    else if (dismiss) set(kGreetLabel, "DISENGAGE");
    else if (TextLabelClear clear = labelClear()) clear(kGreetLabel);
    g_lookLabels = true;
    bool usePress = g_pressAt && nowMs() - g_pressAt <= 700;
    if (offer && usePress) {
        g_pressAt = 0;
        if (int(g_recruits.size()) >= recruitCap()) {
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Tell the player with a subtitle when the crew is full. 2027-01-01.
            queueSubtitle("Crew is full.");
            // LLM PROMPT [end]
            logf("look recruit blocked, crew is full");
            return;
        }
        if (!findSanMember(target, &zone, &index, &high) || high) {
            logf("look recruit missed the member");
            return;
        }
        Ped p = zone->peds[index].ped;
        g_recruits.push_back(p);
        zone->peds.erase(zone->peds.begin() + index);
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Count recruiting a member as engaging the mod. 2027-01-01.
        noteEngaged();
        // LLM PROMPT [end]
        g_lookMember = Ped{};
        g_latchPed = Ped{};
        logf("recruited a %s member from the look prompt", gangLabel(g_cfg.playerGang).c_str());
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the recruited member in the subtitle. 2027-01-01.
        std::string joined = memberLabel(g_cfg.playerGang, p.a ^ (p.b << 1));
        joined += " joined the crew.";
        queueSubtitle(joined.c_str());
        // LLM PROMPT [end]
        return;
    }
    if (dismiss && usePress) {
        g_pressAt = 0;
        if (!recruitedPed(target)) {
            logf("look disengage missed the recruit");
            return;
        }
        disengage(target, player);
        g_latchPed = Ped{};
    }
}

static void returnToZone(Ped p, Ped player) {
    Vector3 pc = coords(player);
    int best = -1;
    float bestD = 1.0e12f;
    int here = smallestZone(pc);
    if (here >= 0 && dominant(g_zones[here]) == g_cfg.playerGang) best = here;
    else {
        for (int i = 0; i < int(g_zones.size()); ++i) {
            if (dominant(g_zones[i]) != g_cfg.playerGang) continue;
            Vector3 c = zoneCenter(g_zones[i]);
            float d = dist2(pc.x, pc.y, c.x, c.y);
            if (d < bestD) {
                bestD = d;
                best = i;
            }
        }
    }
    if (best < 0) return;
    Zone& z = g_zones[best];
    for (const auto& member : z.peds)
        if (member.ped == p) return;
    z.peds.push_back({p});
}

static void disengage(Ped p, Ped player) {
    boostCrewHp(p, player, false);
    g_rides.erase(pedKey(p));
    if (g_bikeRider == p) g_bikeRider = Ped{};
    for (int i = int(g_recruits.size()) - 1; i >= 0; --i)
        if (g_recruits[i] == p) g_recruits.erase(g_recruits.begin() + i);
    TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
    if (PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) TASK::TASK_LEAVE_ANY_VEHICLE(p, 0, 0);
    else TASK::TASK_WANDER_STANDARD(p, 10.f, 10);
    returnToZone(p, player);
    g_released = p;
    g_releaseUntil = nowMs() + 8000;
    g_holdRecruitUntil = nowMs() + 3000;
    g_lookMember = Ped{};
    g_latchPed = Ped{};
    g_latchDismiss = false;
    logf("a %s member disengaged", gangLabel(g_cfg.playerGang).c_str());
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the member who left the crew. 2027-01-01.
    std::string left = memberLabel(g_cfg.playerGang, p.a ^ (p.b << 1));
    left += " left the crew.";
    queueSubtitle(left.c_str());
    // LLM PROMPT [end]
}

void tickRecruit(Ped player, int current) {
    Vehicle veh = playerVehicle(player);
    bool horn = veh.valid() && pressingHorn(player);
    if (!veh.valid()) g_crewRide = false;
    if (horn) g_crewRide = true;
    int cap = recruitCap();

    if (horn) {
        int crewBefore = int(g_recruits.size());
        bool bikeBefore = g_bikeRider.valid();
        Vector3 pc = coords(player);
        for (Zone& z : g_zones) {
            if (dominant(z) != g_cfg.playerGang) continue;
            for (int i = int(z.peds.size()) - 1; i >= 0 && int(g_recruits.size()) < cap; --i) {
                Ped p = z.peds[i].ped;
                if (killed(p) || alreadyRecruited(p) || z.peds[i].high) continue;
                if (p == g_released && nowMs() < g_releaseUntil) continue;
                Vector3 c = coords(p);
                if (dist2(c.x, c.y, pc.x, pc.y) > g_bal.hornRange * g_bal.hornRange) continue;
                // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Count horning for crew as engaging the mod. 2027-01-01.
                noteEngaged();
                // LLM PROMPT [end]
                int seat = freeSeat(veh);
                if (seat < 0) {
                    if (zoneBikeCount() > 0 && !g_bikeRider.valid()) {
                        Ped p = z.peds[i].ped;
                        if (z.peds[i].high) continue;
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
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Announce horn crew and the bike follower with subtitles. 2027-01-01.
        if (int(g_recruits.size()) > crewBefore)
            queueSubtitle("San4San crew got in the car.");
        if (!bikeBefore && g_bikeRider.valid())
            queueSubtitle("A San4San member will follow on the bike.");
        // LLM PROMPT [end]
    }
    // Walking up no longer recruits. Look at a member and use RECRUITE.

    for (int i = int(g_recruits.size()) - 1; i >= 0; --i) {
        Ped p = g_recruits[i];
        if (killed(p)) {
            boostCrewHp(p, player, false);
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Delete a downed recruit who is still alive. 2027-01-01.
            if (exists(p) && !ENTITY::IS_ENTITY_DEAD(p)) deletePed(p);
            // LLM PROMPT [end]
            g_rides.erase(pedKey(p));
            g_recruits.erase(g_recruits.begin() + i);
            g_respect = std::max(0.f, g_respect - float(g_bal.recruitDeathRespect));
            // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name a dead recruit and say respect dropped. 2027-01-01.
            std::string died = memberLabel(g_cfg.playerGang, p.a ^ (p.b << 1));
            died += " died. Respect dropped.";
            queueSubtitle(died.c_str());
            // LLM PROMPT [end]
            logf("a recruit died, respect now %.0f", g_respect);
            g_dirty = true;
            continue;
        }

        Ped rival = nearestRival(p);
        Ped threat = playerThreat(player);
        bool streetFight = threat.valid() && g_offense == Offense::None && g_defense == Defense::None;
        if (streetFight) rival = threat;
        bool riding = veh.valid() && g_crewRide;
        bool inCar = riding && inThisVehicle(p, veh);
        bool waveStarted = g_offense == Offense::Fighting || g_defense == Defense::Fighting;
        bool mayShoot = inVehicle(p) || waveStarted || streetFight;
        boostCrewHp(p, player, inCar);
        if (riding) {
            if (p == g_bikeRider) {
                // The rider is left out of the car fight, so a shot at the player has to be cleared here.
                if (PED::IS_PED_IN_COMBAT(p, player)) {
                    TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
                    g_followAt = 0;
                    logf("bike rider stopped fighting the player");
                }
                continue;
            }
            if (inVehicle(p)) {
                g_rides[pedKey(p)].ordered = true;
                if (rival.valid()) fightGang(p, rival);
                continue;
            }
            if (rival.valid() && mayShoot) {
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

        if (rival.valid() && mayShoot) {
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
        g_homeCash += add;
        g_dirty = true;
        logf("home stash +%d pile=%d", add, g_homeCash);
    }
}

// prop_am_com_cash_binbag_01a is 0.29 m wide, 0.26 m tall, and 0.42 m deep.
static constexpr int kHomePileCount = 7;
static constexpr float kBagWidth = 0.29f;
static constexpr float kBagHeight = 0.26f;
static constexpr float kBagDepth = 0.42f;
static Object g_homeProps[kHomePileCount]{};
static uint64_t g_homePropRetry = 0;

static void deleteHomeProp(Object& prop) {
    if (!prop.valid() || !ENTITY::DOES_ENTITY_EXIST(prop)) {
        prop = {};
        return;
    }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(prop, TRUE, TRUE);
    alignas(16) Object ref = prop;
    OBJECT::DELETE_OBJECT(reinterpret_cast<uint64_t>(&ref));
    if (ENTITY::DOES_ENTITY_EXIST(prop)) {
        ref = prop;
        ENTITY::DELETE_ENTITY(reinterpret_cast<uint64_t>(&ref));
    }
    prop = {};
}

static void deleteHomePile() {
    for (Object& prop : g_homeProps) deleteHomeProp(prop);
}

void clearHomeCash() { deleteHomePile(); }

static bool homeCashSpot(Vector3& spot) {
    // Stamped at Jason's House. Height matches the earlier cash pile.
    spot = vec(-2347.8f, -5521.8f, 1.9f);
    return true;
}

static bool atHomePile(const Vector3& player, const Vector3& spot) {
    const float dx = player.x - spot.x;
    const float dy = player.y - spot.y;
    // Stand at the bags. The same spot on another floor does not count.
    if (dx * dx + dy * dy > 1.4f * 1.4f) return false;
    return std::fabs(player.z - spot.z) <= 2.f;
}

static bool homePropReady(const Object& prop) {
    return prop.valid() && ENTITY::DOES_ENTITY_EXIST(prop);
}

static bool homePileReady() {
    for (const Object& prop : g_homeProps)
        if (!homePropReady(prop)) return false;
    return true;
}

static Vector3 homePileAt(const Vector3& spot, int index) {
    // Four bags sit edge to edge on the bottom, two sit on the next layer,
    // and one sits on top. Every bag stays upright.
    const float x[kHomePileCount] = {
        -0.5f * kBagWidth, 0.5f * kBagWidth, -0.5f * kBagWidth, 0.5f * kBagWidth,
        -0.5f * kBagWidth, 0.5f * kBagWidth, 0.f,
    };
    const float y[kHomePileCount] = {
        -0.5f * kBagDepth, -0.5f * kBagDepth, 0.5f * kBagDepth, 0.5f * kBagDepth,
        0.f, 0.f, 0.f,
    };
    const float z[kHomePileCount] = {
        0.f, 0.f, 0.f, 0.f, kBagHeight, kBagHeight, 2.f * kBagHeight,
    };
    return vec(spot.x + x[index], spot.y + y[index], spot.z + z[index]);
}

static void standHomeProp(Object prop, const Vector3& at) {
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(prop, TRUE, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(prop, TRUE);
    ENTITY::SET_ENTITY_HAS_GRAVITY(prop, FALSE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(prop, at, FALSE, FALSE, FALSE, 0.f);
    // Pitch and roll stay 0 so the bag is never upside down.
    ENTITY::SET_ENTITY_ROTATION(prop, vec(0.f, 0.f, 0.f), 2, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(prop, TRUE);
}

static void ensureHomeProp(const Vector3& spot) {
    if (homePileReady()) return;
    if (nowMs() < g_homePropRetry) return;
    g_homePropRetry = nowMs() + 500;
    const uint64_t model = modelKey("prop_am_com_cash_binbag_01a");
    int placed = 0;
    for (int i = 0; i < kHomePileCount; ++i) {
        if (homePropReady(g_homeProps[i])) {
            ++placed;
            continue;
        }
        Vector3 at = homePileAt(spot, i);
        Vector3 spawnAt = at;
        spawnAt.z += 0.05f;
        Object prop;
        if (!spawnObject(model, spawnAt, &prop) || !prop.valid() || !ENTITY::DOES_ENTITY_EXIST(prop)) continue;
        standHomeProp(prop, at);
        g_homeProps[i] = prop;
        ++placed;
    }
    if (placed == kHomePileCount)
        logf("home cash pile ready at (%.1f, %.1f, %.1f) with %d upright bags", spot.x, spot.y, spot.z,
             kHomePileCount);
    else
        logf("home cash pile has %d of %d bags", placed, kHomePileCount);
}

static constexpr int kCashLimit = 20000;
static constexpr uint64_t kCashWaitMs = 10 * 60 * 1000;
static constexpr uint32_t kWalletPathset = 0x96F2DE61;
// VISE::_ADD_CASH, registered by vise_core as this id. Delta 0 reads the wallet.
static constexpr uint64_t kAddCash = 0x5649534543415331ull;

static bool walletCash(int64_t& cash) {
    if (!nativeExists(kAddCash)) return false;
    int64_t value = vh::invoke<int64_t>(kAddCash, kWalletPathset, int64_t(0));
    if (value < 0) return false;
    cash = value;
    return true;
}

static bool addWalletCash(int amount, int64_t before, int64_t& after) {
    if (amount <= 0) {
        after = before;
        return true;
    }
    if (!nativeExists(kAddCash)) return false;
    vh::invoke<int64_t>(kAddCash, kWalletPathset, int64_t(amount));
    if (!walletCash(after)) return false;
    return after >= before + amount;
}

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Spend wallet cash through the proven VISE cash native. 2027-01-01.
static constexpr uint64_t kSupplyWaitMs = 2 * 60 * 1000;

static bool spendWalletCash(int amount, int64_t before, int64_t& after) {
    if (amount <= 0) {
        after = before;
        return true;
    }
    if (!nativeExists(kAddCash)) return false;
    // VISE::_ADD_CASH takes a negative delta to remove wallet cash.
    vh::invoke<int64_t>(kAddCash, kWalletPathset, -int64_t(amount));
    if (!walletCash(after)) return false;
    int64_t taken = before - after;
    if (taken < amount) {
        if (taken > 0) addWalletCash(int(taken), after, after);
        return false;
    }
    return true;
}

static bool g_supplyKey = false;

static bool tickHomeSupplies(Ped player) {
    const bool down = (GetAsyncKeyState('E') & 0x8000) != 0;
    const bool pressed = down && !g_supplyKey;
    g_supplyKey = down;
    if (!PED::IS_PED_ON_FOOT(player) || killed(player)) return false;
#ifdef GT_DEV
    if (devMenuOpen()) return false;
#endif
    int price = gt::stashPrice();
    char prompt[48];
    snprintf(prompt, sizeof(prompt), "E  Buy supplies $%d", price);
    drawText(prompt, 0.42f, 0.82f, 0.02f, 0xFFFFFFFF, 0);
    if (!pressed) return false;
    static uint64_t noteAt = 0;
    if (nowMs() < g_supplyWaitUntil) {
        if (nowMs() >= noteAt) {
            noteAt = nowMs() + 4000;
            int left = int((g_supplyWaitUntil - nowMs() + 59999) / 60000);
            char note[72];
            snprintf(note, sizeof(note), "Come back in %d min for supplies", left);
            queueSubtitle(note);
        }
        return true;
    }
    int64_t wallet = 0;
    if (!walletCash(wallet)) {
        queueSubtitle("Could not read cash.");
        return true;
    }
    if (wallet < price) {
        char note[48];
        snprintf(note, sizeof(note), "Need $%d for supplies", price);
        queueSubtitle(note);
        return true;
    }
    int64_t after = wallet;
    if (!spendWalletCash(price, wallet, after)) {
        logf("could not spend cash %d wallet=%d", price, int(after));
        queueSubtitle("Could not spend cash.");
        return true;
    }
    g_cash = int(after);
    for (int part = 0; part < 6; ++part)
        vh::invoke<void>(0xD4074D363491668Full, player, 100.f, part, FALSE);
    uint32_t gun = respectWeapon(0);
    bool armed = grantGun(player, gun, false);
    int respectCost = g_recruits.empty() ? 0 : stashRespectCost();
    if (respectCost > 0) {
        g_respect = std::max(0.f, g_respect - float(respectCost));
        for (size_t i = 0; i < g_recruits.size(); ++i)
            grantGun(g_recruits[i], respectWeapon(int(i)), false);
    }
    g_supplyWaitUntil = nowMs() + kSupplyWaitMs;
    g_dirty = true;
    noteEngaged();
    if (respectCost > 0)
        queueSubtitle(armed ? "Bought armor and a gun. The crew is armed." : "Bought armor. The crew is armed.");
    else
        queueSubtitle(armed ? "Bought armor and a gun." : "Bought armor.");
    logf("bought home supplies price=%d wallet=%d respect=%.0f armed=%d", price, g_cash, g_respect, armed ? 1 : 0);
    return true;
}
// LLM PROMPT [end]

void tickHomeCash(Ped player) {
    int64_t wallet = 0;
    if (walletCash(wallet)) g_cash = int(wallet);
    Vector3 spot;
    if (!homeCashSpot(spot)) return;
    Vector3 pc = coords(player);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Keep the stash usable when the cash pile is empty. 2027-01-01.
    if (dist2(pc.x, pc.y, spot.x, spot.y) > 80.f * 80.f) {
        g_supplyKey = (GetAsyncKeyState('E') & 0x8000) != 0;
        return;
    }
    if (g_homeCash > 0) ensureHomeProp(spot);
    else deleteHomePile();
    if (!atHomePile(pc, spot)) {
        g_supplyKey = (GetAsyncKeyState('E') & 0x8000) != 0;
        return;
    }
    if (tickHomeSupplies(player)) return;
    if (g_homeCash <= 0) return;
    // LLM PROMPT [end]
    static uint64_t noteAt = 0;
    if (nowMs() < g_cashWaitUntil) {
        if (nowMs() >= noteAt) {
            noteAt = nowMs() + 4000;
            int left = int((g_cashWaitUntil - nowMs() + 59999) / 60000);
            char note[72];
            snprintf(note, sizeof(note), "Come back in %d min to take more", left);
            queueSubtitle(note);
        }
        return;
    }
    if (!walletCash(wallet)) {
        logf("could not read cash");
        return;
    }
    int room = kCashLimit - int(wallet);
    if (room <= 0) {
        if (nowMs() >= noteAt) {
            noteAt = nowMs() + 4000;
            queueSubtitle("Cash is full.");
        }
        return;
    }
    int take = std::min(g_homeCash, room);
    int64_t after = wallet;
    logf("wallet before pickup %d pile=%d take=%d", int(wallet), g_homeCash, take);
    if (!addWalletCash(take, wallet, after)) {
        logf("could not add cash %d wallet=%d", take, int(after));
        queueSubtitle("Could not add cash.");
        return;
    }
    g_homeCash -= take;
    g_cash = int(after);
    g_cashWaitUntil = nowMs() + kCashWaitMs;
    g_dirty = true;
    if (g_homeCash <= 0) deleteHomePile();
    char note[80];
    if (g_homeCash > 0)
        snprintf(note, sizeof(note), "Collected $%d. $%d left in the gang balance", take, g_homeCash);
    else
        snprintf(note, sizeof(note), "Collected $%d", take);
    queueSubtitle(note);
    logf("collected home cash %d wallet=%d pile=%d", take, g_cash, g_homeCash);
}
