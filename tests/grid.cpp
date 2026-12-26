#include "grid.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

static bool pointInPoly(const std::vector<GridPoint>& poly, GridPoint p) {
    bool inside = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        const GridPoint& a = poly[i];
        const GridPoint& b = poly[j];
        if ((a.y > p.y) == (b.y > p.y)) continue;
        float x = (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x;
        if (p.x < x) inside = !inside;
    }
    return inside;
}

static bool boxContains(const GridBox& box, GridPoint p) {
    float a = box.rot * 0.01745329252f;
    float dx = p.x - box.x, dy = p.y - box.y;
    float lx = dx * std::cos(a) + dy * std::sin(a);
    float ly = dy * std::cos(a) - dx * std::sin(a);
    return std::fabs(lx) <= box.sx * 0.5f + 0.05f && std::fabs(ly) <= box.sy * 0.5f + 0.05f;
}

static void checkBoxes(const std::vector<GridBox>& boxes, float rot, float block) {
    assert(!boxes.empty());
    for (const GridBox& box : boxes) {
        assert(box.level == 1 || box.level == 2);
        assert(std::fabs(box.rot - rot) < 0.01f);
        float lo = std::min(box.sx, box.sy);
        float hi = std::max(box.sx, box.sy);
        assert(std::fabs(lo - block) < 0.01f);
        if (box.level == 1) assert(std::fabs(hi - block) < 0.01f);
        else assert(std::fabs(hi - block * 2.f) < 0.01f);
    }
}

static void checkCover(const std::vector<GridPoint>& poly, const std::vector<GridBox>& boxes) {
    float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    for (GridPoint p : poly) {
        minX = std::min(minX, p.x);
        minY = std::min(minY, p.y);
        maxX = std::max(maxX, p.x);
        maxY = std::max(maxY, p.y);
    }
    for (float y = minY; y <= maxY; y += 4.f) {
        for (float x = minX; x <= maxX; x += 4.f) {
            if (!pointInPoly(poly, {x, y})) continue;
            bool hit = false;
            for (const GridBox& box : boxes)
                if (boxContains(box, {x, y})) hit = true;
            assert(hit);
        }
    }
}

static int countLevel(const std::vector<GridBox>& boxes, int level) {
    int n = 0;
    for (const GridBox& box : boxes)
        if (box.level == level) n++;
    return n;
}

int main() {
    std::vector<GridPoint> square = {{0, 0}, {160, 0}, {160, 120}, {0, 120}};
    std::vector<GridBox> boxes;
    assert(boxesFromPolygon(square, 0.f, 80.f, "square", boxes));
    checkBoxes(boxes, 0.f, 80.f);
    checkCover(square, boxes);
    assert(boxes.size() < 8);

    std::vector<GridPoint> bent = {{0, 0}, {120, 0}, {120, 40}, {40, 40}, {40, 120}, {0, 120}};
    std::vector<GridBox> bentBoxes;
    assert(boxesFromPolygon(bent, 18.f, 40.f, "bent", bentBoxes));
    checkBoxes(bentBoxes, 18.f, 40.f);
    checkCover(bent, bentBoxes);
    assert(bentBoxes.size() >= 2 && bentBoxes.size() < 16);

    std::vector<GridBox> again;
    assert(boxesFromPolygon(bent, 18.f, 40.f, "bent", again));
    assert(again.size() == bentBoxes.size());

    struct ZonePoly {
        const char* id;
        float rot;
        float block;
        std::vector<GridPoint> poly;
    };
    std::vector<ZonePoly> zones = {
        {"key_lento_west", 0.f, 40.f,
         {{-2416.2f, -5630.2f}, {-2354.4f, -5610.1f}, {-2371.6f, -5557.2f}, {-2275.2f, -5525.9f},
          {-2296.9f, -5459.3f}, {-2434.8f, -5504.1f}, {-2425.3f, -5533.3f}, {-2445.6f, -5539.9f}}},
        {"key_lento_east", 0.f, 40.f,
         {{-2220.8f, -5544.6f}, {-2074.1f, -5575.8f}, {-2059.2f, -5505.4f}, {-2066.4f, -5503.8f},
          {-2052.4f, -5438.2f}, {-2120.9f, -5423.6f}, {-2134.9f, -5489.3f}, {-2205.9f, -5474.2f}}},
        {"key_lento_south", 0.f, 40.f,
         {{-2332.8f, -5772.5f}, {-2234.4f, -5726.6f}, {-2246.7f, -5760.5f}, {-2162.1f, -5791.2f},
          {-2143.3f, -5739.5f}, {-2210.1f, -5715.2f}, {-2169.7f, -5696.4f}, {-2197.2f, -5637.5f},
          {-2360.3f, -5713.6f}}},
    };
    for (const ZonePoly& zone : zones) {
        std::vector<GridBox> zoneBoxes;
        assert(boxesFromPolygon(zone.poly, zone.rot, zone.block, zone.id, zoneBoxes));
        checkBoxes(zoneBoxes, zone.rot, zone.block);
        checkCover(zone.poly, zoneBoxes);
        std::printf("%s boxes %d 1U %d 2U %d\n", zone.id, int(zoneBoxes.size()), countLevel(zoneBoxes, 1),
                    countLevel(zoneBoxes, 2));
        assert(zoneBoxes.size() < 12);
    }

    std::printf("grid boxes: square %d, bent %d\n", int(boxes.size()), int(bentBoxes.size()));
}
