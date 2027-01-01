#include "common.hpp"

#include <algorithm>
#include <cmath>

namespace {
struct Stock {
    Vehicle car;
    bool rival;
    bool hasLoot;
    uint64_t closeAt = 0;
};
struct Patrol {
    Vehicle car;
    Ped driver, gunner;
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Keep the patrol gang after the war clears the attacker. 2027-01-01.
    std::string gang;
    // LLM PROMPT [end]
    float remaining = gt::patrolMs;
    float shotDelay = 0;
};
std::vector<Stock> stock;
std::vector<Vehicle> invasion;
Patrol patrol;
uint64_t retryAt = 0, lockAt = 0;
bool keyDown = false;

void lockRivalCar(Vehicle car) {
    VEHICLE::SET_VEHICLE_DOORS_LOCKED_FOR_ALL_PLAYERS(car, TRUE);
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(car, 2);
}

void tickPatrol(Ped player, Vector3 pos, float dtMs) {
    if (!patrol.car.valid()) return;
    patrol.remaining -= dtMs;
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Award patrol supplies when the player stops the patrol. 2027-01-01.
    bool carGone = !ENTITY::DOES_ENTITY_EXIST(patrol.car);
    bool crewDead = patrol.driver.valid() && patrol.gunner.valid() && killed(patrol.driver) && killed(patrol.gunner);
    if (carGone || crewDead) {
        int add = gt::patrolSupply();
        g_homeCash += add;
        g_dirty = true;
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the gang whose patrol supplies were taken. 2027-01-01.
        std::string taken = patrol.gang.empty()
            ? std::string("You took the patrol supplies.")
            : "You took the " + gangLabel(patrol.gang) + " patrol supplies.";
        // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Name the supply amount added to the gang balance. 2027-01-01.
        taken += " $" + std::to_string(add) + " went to the gang balance.";
        // LLM PROMPT [end]
        queueSubtitle(taken.c_str());
        // LLM PROMPT [end]
        logf("patrol supplies +%d pile=%d", add, g_homeCash);
        return clearPatrol();
    }
    // LLM PROMPT [end]
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Say when a patrol leaves without being stopped. 2027-01-01.
    if (patrol.remaining <= 0) {
        std::string left = patrol.gang.empty()
            ? std::string("The patrol left.")
            : gangLabel(patrol.gang) + " patrol left.";
        queueSubtitle(left.c_str());
        return clearPatrol();
    }
    // LLM PROMPT [end]
    if (!exists(patrol.car)) return clearPatrol();
    patrol.shotDelay -= dtMs;
    if (patrol.shotDelay > 0 || killed(patrol.gunner) || !inVehicle(patrol.gunner)) return;
    Vector3 c = coords(patrol.car);
    if (dist2(c.x, c.y, pos.x, pos.y) > gt::driveByRange * gt::driveByRange) return;
    TASK::TASK_DRIVE_BY(patrol.gunner, player, Vehicle{}, pos, gt::driveByRange, 50, TRUE, 0);
    patrol.shotDelay = 2500.f;
}
} // namespace

void registerGangCar(Vehicle car, const std::string& gang, bool bike) {
    bool rival = gang != g_cfg.playerGang;
    if (rival) lockRivalCar(car);
    stock.push_back({car, rival, !bike});
}

void unregisterGangCar(Vehicle car) {
    stock.erase(std::remove_if(stock.begin(), stock.end(), [car](const Stock& s) {
        return s.car == car;
    }), stock.end());
}

bool nearEventCar(float x, float y) {
    auto close = [=](Vehicle car) {
        if (!exists(car)) return false;
        Vector3 p = coords(car);
        return dist2(x, y, p.x, p.y) < 36.f;
    };
    return close(patrol.car) || std::any_of(invasion.begin(), invasion.end(), close);
}

void spawnInvasionCars() {
    if (invasion.size() >= gt::attackCars || nowMs() < retryAt) return;
    retryAt = nowMs() + 1000;
    while (invasion.size() < gt::attackCars) {
        int i = int(invasion.size());
        Vehicle car;
        if (!placeCar(g_zones[g_fight], i, gangCar(g_attacker, i), &car, g_attacker)) break;
        invasion.push_back(car);
    }
}

void clearInvasionCars() {
    for (Vehicle car : invasion) retireGangCar(car);
    invasion.clear();
    retryAt = 0;
}

void clearPatrol() {
    deletePed(patrol.driver);
    deletePed(patrol.gunner);
    retireGangCar(patrol.car, true);
    patrol = {};
}

void tryPatrol() {
    Zone& zone = g_zones[g_fight];
    if (patrol.car.valid() || g_ferocity != 2 || zoneRadius(zone) < gt::largeRadius ||
        !std::bernoulli_distribution(0.5)(g_rng)) return;
    if (!placeCar(zone, 0, gangCar(g_attacker, 0), &patrol.car, g_attacker)) return;
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Remember which gang owns this patrol. 2027-01-01.
    patrol.gang = g_attacker;
    // LLM PROMPT [end]
    const Gang& gang = g_gangs.at(g_attacker);
    auto seat = [&](int slot, Ped& ped) {
        Vector3 spot = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(patrol.car, vec(slot < 0 ? -2.f : 2.f, 0, 0));
        if (!spawnOne(gang.models[(slot + 1) % gang.models.size()], gang.fallback, spot, &ped)) return false;
        enroll(ped, gang.group, false);
        ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
        ENTITY::SET_ENTITY_ALPHA(ped, 255, FALSE);
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, TRUE);
        PED::SET_PED_INTO_VEHICLE(ped, patrol.car, slot);
        PED::SET_PED_KEEP_TASK(ped, TRUE);
        return VEHICLE::GET_PED_IN_VEHICLE_SEAT(patrol.car, slot) == ped && validPedLevel(ped, coords(me()).z);
    };
    if (!seat(-1, patrol.driver) || !seat(0, patrol.gunner)) return clearPatrol();
    arm(patrol.gunner, weaponHash("SMG"), 50);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Arm the patrol driver with that gang's street weapon mix. 2027-01-01.
    arm(patrol.driver, streetWeapon(patrol.gang, 1), 40);
    // LLM PROMPT [end]
    TASK::TASK_VEHICLE_DRIVE_WANDER(patrol.driver, patrol.car, 12.f, 786468, TRUE);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Announce a patrol after its crew is seated. 2027-01-01.
    std::string line = gangLabel(g_attacker) + " patrol is moving through " +
                       (zone.name.empty() ? zone.id : zone.name) + ".";
    queueSubtitle(line.c_str());
    logf("%s patrol is moving", g_attacker.c_str());
    // LLM PROMPT [end]
}

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Identify a looked-at patrol driver or gunner. 2027-01-01.
bool patrolMember(Ped p) {
    return p.valid() && (p == patrol.driver || p == patrol.gunner);
}
// LLM PROMPT [end]

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Return the gang that owns the current patrol. 2027-01-01.
std::string patrolGang() {
    return patrol.gang;
}
// LLM PROMPT [end]

void tickVehicles(Ped player, const Vector3& pos, float dtMs) {
    tickPatrol(player, pos, dtMs);
    const uint64_t now = nowMs();
    const bool down = (GetAsyncKeyState('E') & 0x8000) != 0;
    const bool pressed = down && !keyDown;
    keyDown = down;
    bool onFoot = PED::IS_PED_ON_FOOT(player) && !killed(player);
    Stock* closest = nullptr;
    float best = 1.7f * 1.7f;
    for (auto& s : stock) {
        if (!exists(s.car)) continue;
        if (s.rival && now >= lockAt) lockRivalCar(s.car);
        if (s.closeAt && now >= s.closeAt) {
            VEHICLE::SET_VEHICLE_DOOR_SHUT(s.car, 5, FALSE);
            s.closeAt = 0;
        }
        if (!onFoot || !s.hasLoot || !VEHICLE::IS_VEHICLE_STOPPED(s.car)) continue;
        // GTA is Z-up. With the car facing +Y the trunk is 2.5 m toward -Y.
        Vector3 rear = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(s.car, vec(0, -2.5f, 0));
        float d = dist2(pos.x, pos.y, rear.x, rear.y);
        if (d < best && std::fabs(pos.z - rear.z) < 2.f) {
            best = d;
            closest = &s;
        }
    }
    if (now >= lockAt) lockAt = now + 500;
    if (!closest) return;
#ifdef GT_DEV
    if (devMenuOpen()) return;
#endif
    drawText("E  Search gang trunk", 0.42f, 0.82f, 0.02f, 0xFFFFFFFF, 0);
    if (!pressed) return;
    VEHICLE::SET_VEHICLE_DOOR_OPEN(closest->car, 5, FALSE, FALSE);
    closest->closeAt = now + 3000;
    closest->hasLoot = false;
    // VISE's six body-part armor zones; SET_PED_ARMOUR is a timer on this build.
    for (int part = 0; part < 6; ++part)
        vh::invoke<void>(0xD4074D363491668Full, player, 100.f, part, FALSE);
    bool armed = grantGun(player, gt::defendWeapon(std::uniform_int_distribution<int>(0, 3)(g_rng)), false);
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Announce a trunk search with a subtitle. 2027-01-01.
    queueSubtitle(armed ? "Found armor and a gun." : "Found armor.");
    // LLM PROMPT [end]
}

void forgetVehicles() {
    stock.clear();
    invasion.clear();
    patrol = {};
    retryAt = lockAt = 0;
    clearPaintCache();
}
