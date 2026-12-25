#include "common.hpp"

#include <algorithm>
#include <cmath>
#include <random>

static void clearZoneCars(Zone& z) {
    for (Vehicle car : z.cars) deleteVehicle(car);
    z.cars.clear();
    deleteVehicle(z.bike);
    z.bike = Vehicle{};
    z.carFixAt = 0;
}

void clearZonePeds(Zone& z) {
    for (Ped p : z.peds) deletePed(p);
    z.peds.clear();
    clearZoneCars(z);
    z.spawned = false;
    z.armedTier = -1;
}

static bool groundZ(float x, float y, float fromZ, float* z) {
    alignas(16) float found[4] = {};
    alignas(16) float normal[4] = {};
    if (!MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(vec(x, y, fromZ), reinterpret_cast<uint64_t>(found),
                                                   reinterpret_cast<uint64_t>(normal)))
        return false;
    *z = found[0];
    return std::isfinite(*z);
}

static bool inWater(float x, float y, float ground) {
    alignas(16) float wz[4] = {};
    if (!WATER::GET_WATER_HEIGHT(vec(x, y, ground + 5.f), reinterpret_cast<uint64_t>(wz))) return false;
    return std::isfinite(wz[0]) && wz[0] > ground + 0.3f;
}

static bool roadNode(const Vector3& probe, Vector3* pos, float* heading) {
    alignas(16) float p[8] = {};
    alignas(16) float h[4] = {};
    if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(probe, reinterpret_cast<uint64_t>(p), reinterpret_cast<uint64_t>(h),
                                                        1, 3.f, FALSE))
        return false;
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]) || !std::isfinite(h[0])) return false;
    if (std::hypot(p[0], p[1]) < 1.f) return false;
    *pos = vec(p[0], p[1], p[2]);
    *heading = std::fabs(h[0]) > 6.3f ? h[0] : h[0] * 57.2957795f;
    return true;
}

static bool approvedGround(const Zone& z, float x, float y, float* ground) {
    float street = z.parts[0].z;
    float high = 0.f, low = 0.f;
    bool gotHigh = groundZ(x, y, street + 40.f, &high);
    bool gotLow = groundZ(x, y, street + 2.5f, &low);
    float gz = 0.f;
    if (gotLow && (!gotHigh || high > low + 2.8f)) gz = low;
    else if (gotHigh) gz = high;
    else return false;
    if (inWater(x, y, gz)) return false;
    if (gz > street + 6.f || gz < street - 6.f) return false;
    *ground = gz;
    return true;
}

static bool nearOtherCar(const Zone& z, float x, float y, Vehicle skip) {
    for (Vehicle car : z.cars) {
        if (!exists(car) || car == skip) continue;
        Vector3 c = coords(car);
        if (dist2(c.x, c.y, x, y) < 36.f) return true;
    }
    if (exists(z.bike) && z.bike != skip) {
        Vector3 c = coords(z.bike);
        if (dist2(c.x, c.y, x, y) < 36.f) return true;
    }
    return false;
}

static bool findCarSpot(const Zone& z, int index, Vector3* pos, float* heading) {
    Vector3 center = zoneCenter(z);
    for (int n = 0; n < 16; ++n) {
        alignas(16) float p[8] = {};
        alignas(16) float h[4] = {};
        if (!PATHFIND::GET_NTH_CLOSEST_VEHICLE_NODE_ID_WITH_HEADING(center, n, reinterpret_cast<uint64_t>(p),
                                                                  reinterpret_cast<uint64_t>(h), 1, 3.f, FALSE))
            continue;
        if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || std::hypot(p[0], p[1]) < 1.f) continue;
        if (dist2(p[0], p[1], center.x, center.y) > 90.f * 90.f) continue;
        float gz = 0.f;
        if (!approvedGround(z, p[0], p[1], &gz)) continue;
        if (std::fabs(gz - p[2]) > 3.5f) continue;
        if (nearOtherCar(z, p[0], p[1], Vehicle{})) continue;
        *pos = vec(p[0], p[1], gz + 0.5f);
        *heading = std::fabs(h[0]) > 6.3f ? h[0] : h[0] * 57.2957795f;
        return true;
    }
    for (int n = 0; n < 24; ++n) {
        float ang = float(index) * 1.256637f + float(n) * 0.5235988f;
        float dist = 12.f + float(n % 8) * 7.f;
        Vector3 probe = vec(center.x + std::cos(ang) * dist, center.y + std::sin(ang) * dist, center.z);
        Vector3 road;
        float face = 0.f;
        if (!roadNode(probe, &road, &face)) continue;
        if (dist2(road.x, road.y, center.x, center.y) > 90.f * 90.f) continue;
        float gz = 0.f;
        if (!approvedGround(z, road.x, road.y, &gz)) continue;
        if (nearOtherCar(z, road.x, road.y, Vehicle{})) continue;
        *pos = vec(road.x, road.y, gz + 0.5f);
        *heading = face;
        return true;
    }
    return false;
}

static bool randomRoadArea(const Zone& z, Vector3* pos, float* heading) {
    Vector3 center = zoneCenter(z);
    std::uniform_real_distribution<float> ang(0.f, 6.2831853f);
    std::uniform_real_distribution<float> dist(10.f, 48.f);
    for (int i = 0; i < 10; ++i) {
        float a = ang(g_rng);
        float d = dist(g_rng);
        Vector3 probe = vec(center.x + std::cos(a) * d, center.y + std::sin(a) * d, center.z);
        Vector3 road;
        float face = 0.f;
        if (!roadNode(probe, &road, &face)) continue;
        float gz = 0.f;
        if (!approvedGround(z, road.x, road.y, &gz)) continue;
        if (nearOtherCar(z, road.x, road.y, Vehicle{})) continue;
        *pos = vec(road.x, road.y, gz + 0.5f);
        *heading = face;
        return true;
    }
    return false;
}

static bool carOnGround(const Zone& z, Vehicle car) {
    if (!exists(car)) return false;
    Vector3 c = coords(car);
    float gz = 0.f;
    if (!approvedGround(z, c.x, c.y, &gz)) return false;
    float above = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(car, FALSE);
    if (!std::isfinite(above) || above > 2.2f || above < -0.6f) return false;
    if (std::fabs(c.z - gz) > 2.8f) return false;
    return true;
}

static bool moveCar(const Zone& z, Vehicle car, const Vector3& pos, float heading) {
    if (!exists(car)) return false;
    ENTITY::SET_ENTITY_COORDS(car, pos, FALSE, FALSE, FALSE, TRUE, 0.f);
    ENTITY::SET_ENTITY_HEADING(car, heading);
    VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(car, TRUE, 0, FALSE);
    return carOnGround(z, car);
}

static bool spawnOne(uint64_t model, uint64_t fallback, Vector3 pos, Ped* out) {
    if (spawnPed(model, pos, 0.f, out) && out->valid()) return true;
    if (fallback && fallback != model && spawnPed(fallback, pos, 0.f, out) && out->valid()) return true;
    return false;
}

static const char* gangCar(int index) {
    static const char* cars[] = {"emperor", "primo", "buccaneer", "chino", "manana"};
    return cars[index % 5];
}

static bool placeCar(Zone& z, int index, const char* model, Vehicle* out, bool randomFallback) {
    Vector3 pos;
    float heading = 0.f;
    bool approved = findCarSpot(z, index, &pos, &heading);
    if (!approved) approved = randomRoadArea(z, &pos, &heading);
    if (!approved) {
        if (!randomFallback) return false;
        logf("%s no road spot yet", z.id.c_str());
        return false;
    }
    Vehicle car;
    uint64_t key = modelKey(model);
    if (!spawnVehicle(key, pos, heading, &car) || !car.valid()) {
        logf("car spawn failed for %s", z.id.c_str());
        return false;
    }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(car, TRUE, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(car, TRUE);
    VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(car, TRUE, 0, FALSE);
    ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(car, FALSE);
    *out = car;
    if (carOnGround(z, car)) logf("%s car placed on ground", z.id.c_str());
    else logf("%s car is not on ground yet", z.id.c_str());
    return true;
}

static void spawnZoneCars(Zone& z) {
    int want = zoneCarCount();
    bool waiting = false;
    for (int i = int(z.cars.size()); i < want; ++i) {
        Vehicle car;
        if (!placeCar(z, i, gangCar(i), &car, false)) {
            waiting = true;
            continue;
        }
        z.cars.push_back(car);
        if (!carOnGround(z, car)) waiting = true;
    }
    if (zoneBikeCount() > 0 && !exists(z.bike)) {
        Vehicle bike;
        if (placeCar(z, want + 1, "sanchez", &bike, false)) {
            z.bike = bike;
            logf("%s spawned a gang bike", z.id.c_str());
            if (!carOnGround(z, z.bike)) waiting = true;
        } else {
            waiting = true;
        }
    }
    if (waiting) z.carFixAt = nowMs() + 3000;
    logf("%s has %d gang car(s) at respect %.0f", z.id.c_str(), int(z.cars.size()), g_respect);
}

static void fixZoneCars(Zone& z) {
    int want = zoneCarCount();
    bool waiting = false;
    for (int i = int(z.cars.size()) - 1; i >= 0; --i) {
        if (!exists(z.cars[i])) {
            z.cars.erase(z.cars.begin() + i);
            waiting = true;
        }
    }
    if (int(z.cars.size()) < want) waiting = true;
    for (Vehicle car : z.cars) {
        if (!carOnGround(z, car)) waiting = true;
    }
    if (zoneBikeCount() > 0 && (!exists(z.bike) || !carOnGround(z, z.bike))) waiting = true;
    if (zoneBikeCount() == 0 && exists(z.bike)) {
        deleteVehicle(z.bike);
        z.bike = Vehicle{};
    }
    if (!waiting) {
        z.carFixAt = 0;
        return;
    }
    if (z.carFixAt && nowMs() < z.carFixAt) return;
    z.carFixAt = nowMs() + 3000;
    for (int i = 0; i < int(z.cars.size()); ++i) {
        if (carOnGround(z, z.cars[i])) continue;
        Vector3 pos;
        float heading = 0.f;
        if (findCarSpot(z, i, &pos, &heading) || randomRoadArea(z, &pos, &heading)) {
            if (moveCar(z, z.cars[i], pos, heading)) {
                logf("%s moved a gang car onto the road", z.id.c_str());
                continue;
            }
        }
        Vehicle old = z.cars[i];
        deleteVehicle(old);
        if (exists(old)) {
            z.cars[i] = old;
            continue;
        }
        Vehicle car;
        if (placeCar(z, i, gangCar(i), &car, false)) z.cars[i] = car;
        else z.cars[i] = Vehicle{};
        logf("%s respawned a gang car to find ground", z.id.c_str());
    }
    z.cars.erase(std::remove_if(z.cars.begin(), z.cars.end(), [](Vehicle car) { return !car.valid(); }), z.cars.end());
    for (int i = int(z.cars.size()); i < want; ++i) {
        Vehicle car;
        if (placeCar(z, i, gangCar(i), &car, false)) z.cars.push_back(car);
    }
    if (zoneBikeCount() > 0 && exists(z.bike) && !carOnGround(z, z.bike)) {
        Vector3 pos;
        float heading = 0.f;
        if ((findCarSpot(z, want + 1, &pos, &heading) || randomRoadArea(z, &pos, &heading)) &&
            moveCar(z, z.bike, pos, heading)) {
            logf("%s moved the gang bike onto the road", z.id.c_str());
        }
    } else if (zoneBikeCount() > 0 && !exists(z.bike)) {
        Vehicle bike;
        if (placeCar(z, want + 1, "sanchez", &bike, false)) {
            z.bike = bike;
            logf("%s spawned a gang bike", z.id.c_str());
        }
    }
}

void spawnAmbient(Zone& z) {
    if (z.spawned || strengthSum(z) < g_bal.gangAreaMin) return;
    std::string owner = dominant(z);
    auto it = g_gangs.find(owner);
    if (it == g_gangs.end()) return;
    const Gang& gang = it->second;
    const Part& anchor = z.parts[0];
    bool hostile = owner != g_cfg.playerGang;
    int tier = respectTier();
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
        arm(ped, respectWeapon(i), 40 + tier * 8);
        enroll(ped, gang.group, !hostile);
        if (!hostile) TASK::TASK_WANDER_IN_AREA(ped, pos, 28.f, 2.f, 4.f, FALSE);
        z.peds.push_back(ped);
        logf("ambient ready in %s", z.id.c_str());
    }
    spawnZoneCars(z);
    z.armedTier = tier;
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
        uint32_t gun = respectWeapon(i + extra);
        if (!defend) gun = waveWeapon(std::max(g_ferocity + extra, respectTier()), i);
        arm(ped, gun, int(90.f - g_difficulty * 60.f));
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
    int tier = respectTier();
    for (Zone& z : g_zones) {
        const Part& anchor = z.parts[0];
        float d2 = dist2(pos.x, pos.y, anchor.x, anchor.y);
        if (z.spawned && z.armedTier != tier) clearZonePeds(z);
        if (d2 <= g_cfg.spawnRange * g_cfg.spawnRange) spawnAmbient(z);
        else if (z.spawned && d2 > g_cfg.despawnRange * g_cfg.despawnRange) clearZonePeds(z);
        if (z.spawned) fixZoneCars(z);
    }
}
