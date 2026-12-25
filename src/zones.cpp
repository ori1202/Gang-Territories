#include "common.hpp"

#include <algorithm>
#include <cmath>

static bool pointInParts(const Zone& z, float px, float py) {
    for (const Part& part : z.parts) {
        float dx = px - part.x, dy = py - part.y;
        float rad = -part.rot * 3.14159265f / 180.f;
        float lx = dx * std::cos(rad) - dy * std::sin(rad);
        float ly = dx * std::sin(rad) + dy * std::cos(rad);
        if (std::fabs(lx) <= part.sx * 0.5f && std::fabs(ly) <= part.sy * 0.5f) return true;
    }
    return false;
}

bool contains(const Zone& z, const Vector3& p) {
    if (z.volume) return VOLUME::IS_POINT_IN_VOLUME(z.volume, p);
    return pointInParts(z, p.x, p.y);
}

bool inFight(const Zone& z, const Vector3& p) {
    if (contains(z, p)) return true;
    for (const Part& part : z.parts) {
        float reach = std::max(part.sx, part.sy) * 0.5f + g_bal.leavePad;
        if (dist2(p.x, p.y, part.x, part.y) <= reach * reach) return true;
    }
    return false;
}

static float zoneArea(const Zone& z) {
    float total = 0;
    for (const Part& part : z.parts) total += part.sx * part.sy;
    return total;
}

static void zoneAabb(const Zone& z, float& x1, float& y1, float& x2, float& y2) {
    x1 = y1 = 1e9f;
    x2 = y2 = -1e9f;
    for (const Part& part : z.parts) {
        float h = std::max(part.sx, part.sy) * 0.5f;
        x1 = std::min(x1, part.x - h);
        y1 = std::min(y1, part.y - h);
        x2 = std::max(x2, part.x + h);
        y2 = std::max(y2, part.y + h);
    }
}

float zoneGap(const Zone& a, const Zone& b) {
    float ax1, ay1, ax2, ay2, bx1, by1, bx2, by2;
    zoneAabb(a, ax1, ay1, ax2, ay2);
    zoneAabb(b, bx1, by1, bx2, by2);
    float dx = 0, dy = 0;
    if (ax2 < bx1) dx = bx1 - ax2;
    else if (bx2 < ax1) dx = ax1 - bx2;
    if (ay2 < by1) dy = by1 - ay2;
    else if (by2 < ay1) dy = ay1 - by2;
    if (dx == 0 && dy == 0) return 0;
    return std::sqrt(dx * dx + dy * dy);
}

int smallestZone(const Vector3& p) {
    int best = -1;
    float bestArea = 1e12f;
    for (int i = 0; i < int(g_zones.size()); ++i) {
        if (!contains(g_zones[i], p)) continue;
        float area = zoneArea(g_zones[i]);
        if (area < bestArea) {
            best = i;
            bestArea = area;
        }
    }
    return best;
}

Vector3 zoneCenter(const Zone& z) {
    float x = 0, y = 0, zz = 0;
    for (const Part& part : z.parts) {
        x += part.x;
        y += part.y;
        zz += part.z;
    }
    float n = float(std::max<size_t>(1, z.parts.size()));
    return vec(x / n, y / n, zz / n);
}

float zoneRadius(const Zone& z) {
    Vector3 c = zoneCenter(z);
    float radius = 35.f;
    for (const Part& part : z.parts) {
        float reach = std::sqrt(dist2(part.x, part.y, c.x, c.y)) + 0.5f * std::sqrt(part.sx * part.sx + part.sy * part.sy);
        radius = std::max(radius, reach);
    }
    return radius;
}
