#include "common.hpp"

#include <cmath>

static bool sameLevel(float z, float playerZ) {
    return std::fabs(z - playerZ) <= gt::maxPedHeightDelta;
}

bool streetSpot(const Zone& zone, float playerZ, Vector3& spot, bool& requested) {
    spot.z = playerZ;
    if (!contains(zone, spot)) return false;
    if (!ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION(spot)) {
        if (!requested) STREAMING::REQUEST_COLLISION_AT_COORD(spot);
        requested = true;
        return false;
    }

    // Probe from above the buildings. A low second probe could find a floor
    // under a roof and put the ped inside an inaccessible building.
    float surface = 0;
    if (!groundZ(spot.x, spot.y, playerZ + 40.f, &surface)) return false;
    spot.z = surface + 0.9f; // compare ped origins, not the floor to the player's torso
    if (!sameLevel(spot.z, playerZ) || inWater(spot.x, spot.y, surface)) return false;
    if (INTERIOR::IS_VALID_INTERIOR(INTERIOR::GET_INTERIOR_AT_COORDS(spot))) return false;
    return !MISC::IS_POSITION_OCCUPIED(spot, 0.65f, FALSE, TRUE, TRUE, TRUE, FALSE, Entity{}, FALSE);
}

bool ambientSpot(const Zone& zone, const Vector3& player, int index, Vector3& spot) {
    const auto off = g_cfg.spawnOffsets[index % g_cfg.spawnOffsets.size()];
    for (const auto& part : zone.parts) {
        bool requested = false;
        // Keep the configured location if possible. If the anchor is on a
        // house, sample two rings around it before trying the next box.
        for (int i = 0; i <= 24; ++i) {
            float angle = (i + index * 5) * 0.5235988f;
            float radius = i <= 12 ? 12.f : 25.f;
            spot = vec(part.x + (i ? radius * std::cos(angle) : off.first),
                       part.y + (i ? radius * std::sin(angle) : off.second), player.z);
            if (dist2(spot.x, spot.y, player.x, player.y) < 9.f) continue;
            if (streetSpot(zone, player.z, spot, requested)) return true;
        }
    }
    return false;
}

bool validPedLevel(Ped ped, float playerZ) {
    return exists(ped) && sameLevel(coords(ped).z, playerZ) &&
           !INTERIOR::IS_VALID_INTERIOR(INTERIOR::GET_INTERIOR_FROM_ENTITY(ped));
}

bool spawnStreetPed(uint64_t model, uint64_t fallback, Vector3 spot, Ped* out) {
    Ped ped;
    if (!spawnOne(model, fallback, spot, &ped)) return false;
    ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(ped, FALSE);
    // Streaming can yield frames and ground snapping can select another floor.
    // An invalid landing must not consume a defender or reinforcement slot.
    if (!validPedLevel(ped, coords(me()).z)) {
        deletePed(ped);
        return false;
    }
    ENTITY::SET_ENTITY_VISIBLE(ped, TRUE);
    ENTITY::SET_ENTITY_ALPHA(ped, 255, FALSE);
    *out = ped;
    return true;
}
