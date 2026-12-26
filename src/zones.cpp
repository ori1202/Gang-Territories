#include "common.hpp"

#include <algorithm>
#include <cmath>

// part.rot is in degrees. The volume native on this build takes radians.
// A +90 degree box maps world +Y back to local +X.
static Vector3 localPoint(const Part& part, float x, float y) {
    float a = part.rot * 0.01745329252f;
    float dx = x - part.x, dy = y - part.y;
    return vec(dx * std::cos(a) + dy * std::sin(a), dy * std::cos(a) - dx * std::sin(a), 0);
}

static bool pointInParts(const Zone& z, float px, float py) {
    for (const Part& part : z.parts) {
        Vector3 p = localPoint(part, px, py);
        if (std::fabs(p.x) <= part.sx * 0.5f && std::fabs(p.y) <= part.sy * 0.5f) return true;
    }
    return false;
}

bool inPolygon(const std::vector<GridPoint>& poly, float x, float y) {
    bool inside = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        const GridPoint& a = poly[i];
        const GridPoint& b = poly[j];
        if ((a.y > y) == (b.y > y)) continue;
        float at = (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x;
        if (x < at) inside = !inside;
    }
    return inside;
}

bool inCarArea(const Zone& z, float x, float y) {
    if (z.carPoly.size() >= 3) return inPolygon(z.carPoly, x, y);
    if (z.polygon.size() >= 3) return inPolygon(z.polygon, x, y);
    return pointInParts(z, x, y);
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

// Check both axes of each oriented box for overlap, and measure corner to
// edge distances for disjoint boxes. Empty gaps in an L-shaped turf aren't turf.
static float cornerGap(const Part& a, const Part& b, bool& separated) {
    Vector3 center = localPoint(b, a.x, a.y);
    float angle = (a.rot - b.rot) * 0.01745329252f;
    float c = std::cos(angle), s = std::sin(angle);
    const float hx = b.sx * 0.5f, hy = b.sy * 0.5f;
    if (std::fabs(center.x) > hx + (std::fabs(c) * a.sx + std::fabs(s) * a.sy) * 0.5f ||
        std::fabs(center.y) > hy + (std::fabs(s) * a.sx + std::fabs(c) * a.sy) * 0.5f) separated = true;
    float gap = 1e9f;
    for (float x : {-0.5f * a.sx, 0.5f * a.sx}) {
        for (float y : {-0.5f * a.sy, 0.5f * a.sy}) {
            float dx = std::max(0.f, std::fabs(center.x + x*c - y*s) - hx);
            float dy = std::max(0.f, std::fabs(center.y + x*s + y*c) - hy);
            gap = std::min(gap, std::hypot(dx, dy));
        }
    }
    return gap;
}

float zoneGap(const Zone& a, const Zone& b) {
    float gap = 1e9f;
    for (const Part& first : a.parts) {
        for (const Part& second : b.parts) {
            bool separated = false;
            gap = std::min(gap, cornerGap(first, second, separated));
            gap = std::min(gap, cornerGap(second, first, separated));
            if (!separated) return 0;
        }
    }
    return gap;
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
