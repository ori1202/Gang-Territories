#include "grid.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>

GridTune g_grid;

namespace {

constexpr float kPi = 3.14159265f;

struct Frame {
    float ox = 0, oy = 0, c = 1, s = 0;
};

struct Cell {
    int ix = 0, iy = 0;
};

struct LocalBox {
    float x = 0, y = 0, sx = 0, sy = 0;
    int level = 1;
};

GridPoint toGrid(const Frame& f, GridPoint p) {
    float dx = p.x - f.ox, dy = p.y - f.oy;
    return {dx * f.c + dy * f.s, dy * f.c - dx * f.s};
}

GridPoint toWorld(const Frame& f, GridPoint p) {
    return {f.ox + p.x * f.c - p.y * f.s, f.oy + p.x * f.s + p.y * f.c};
}

bool pointInPoly(const std::vector<GridPoint>& poly, GridPoint p) {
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

bool pointInRect(GridPoint p, float x0, float y0, float x1, float y1) {
    return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1;
}

bool segmentsCross(GridPoint a, GridPoint b, GridPoint c, GridPoint d) {
    auto side = [](GridPoint p, GridPoint q, GridPoint r) {
        return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
    };
    float d1 = side(a, b, c), d2 = side(a, b, d), d3 = side(c, d, a), d4 = side(c, d, b);
    return d1 * d2 < 0.f && d3 * d4 < 0.f;
}

bool overlapsPoly(const std::vector<GridPoint>& poly, float x, float y, float sx, float sy) {
    float x1 = x + sx, y1 = y + sy;
    if (pointInPoly(poly, {x + sx * 0.5f, y + sy * 0.5f})) return true;
    GridPoint corners[4] = {{x, y}, {x1, y}, {x1, y1}, {x, y1}};
    for (GridPoint p : corners)
        if (pointInPoly(poly, p)) return true;
    for (GridPoint p : poly)
        if (pointInRect(p, x, y, x1, y1)) return true;
    GridPoint edges[4][2] = {{{x, y}, {x1, y}}, {{x1, y}, {x1, y1}}, {{x1, y1}, {x, y1}}, {{x, y1}, {x, y}}};
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        for (auto& edge : edges)
            if (segmentsCross(poly[j], poly[i], edge[0], edge[1])) return true;
    }
    return false;
}

uint32_t hashSeed(const std::string& seed, int x, int y, int level) {
    uint32_t h = 2166136261u;
    for (unsigned char c : seed) h = (h ^ c) * 16777619u;
    h = (h ^ uint32_t(x)) * 16777619u;
    h = (h ^ uint32_t(y)) * 16777619u;
    return (h ^ uint32_t(level)) * 16777619u;
}

bool boxContains(const LocalBox& box, float x, float y) {
    return x >= box.x && x <= box.x + box.sx && y >= box.y && y <= box.y + box.sy;
}

int coveredSamples(const std::vector<GridPoint>& local, const std::vector<LocalBox>& boxes, float minX, float minY,
                   float maxX, float maxY, float step) {
    int covered = 0;
    for (float y = minY + step * 0.5f; y < maxY; y += step) {
        for (float x = minX + step * 0.5f; x < maxX; x += step) {
            if (!pointInPoly(local, {x, y})) continue;
            for (const LocalBox& box : boxes) {
                if (boxContains(box, x, y)) {
                    covered++;
                    break;
                }
            }
        }
    }
    return covered;
}

int overflowSamples(const std::vector<GridPoint>& local, const std::vector<LocalBox>& boxes, float step) {
    int overflow = 0;
    for (const LocalBox& box : boxes) {
        int nx = std::max(2, int(std::lround(box.sx / step)));
        int ny = std::max(2, int(std::lround(box.sy / step)));
        for (int j = 0; j < ny; ++j) {
            for (int i = 0; i < nx; ++i) {
                float x = box.x + (i + 0.5f) * box.sx / nx;
                float y = box.y + (j + 0.5f) * box.sy / ny;
                if (!pointInPoly(local, {x, y})) overflow++;
            }
        }
    }
    return overflow;
}

bool better(int covered, int overflow, int count, int bestCovered, int bestOverflow, int bestCount) {
    if (covered != bestCovered) return covered > bestCovered;
    if (overflow != bestOverflow) return overflow < bestOverflow;
    return count < bestCount;
}

void tile(const std::vector<GridPoint>& local, float minX, float minY, float maxX, float maxY, float ox, float oy,
          float block, std::vector<Cell>& cells) {
    cells.clear();
    float x0 = std::floor((minX - ox) / block) * block + ox;
    float y0 = std::floor((minY - oy) / block) * block + oy;
    int ix = 0;
    for (float x = x0; x < maxX; x += block, ++ix) {
        int iy = 0;
        for (float y = y0; y < maxY; y += block, ++iy) {
            if (overlapsPoly(local, x, y, block, block)) cells.push_back({ix, iy});
        }
    }
}

void pack(const std::vector<Cell>& cells, const std::string& seed, const GridTune& tune, float x0, float y0, float block,
          std::vector<LocalBox>& boxes) {
    boxes.clear();
    std::map<std::pair<int, int>, char> live;
    for (const Cell& cell : cells) live[{cell.ix, cell.iy}] = 1;
    for (const Cell& cell : cells) {
        auto key = std::make_pair(cell.ix, cell.iy);
        if (!live[key]) continue;
        bool right = live[{cell.ix + 1, cell.iy}] != 0;
        bool up = live[{cell.ix, cell.iy + 1}] != 0;
        bool skip = tune.vary && tune.splitEvery > 0 &&
                    (hashSeed(seed, cell.ix, cell.iy, 2) % uint32_t(tune.splitEvery)) == 0;
        bool horizontal = right && (!up || (hashSeed(seed, cell.ix, cell.iy, 1) & 1u) == 0);
        if (!skip && (right || up)) {
            if (horizontal && right) {
                live[key] = 0;
                live[{cell.ix + 1, cell.iy}] = 0;
                boxes.push_back({x0 + cell.ix * block, y0 + cell.iy * block, block * 2.f, block, 2});
                continue;
            }
            if (up) {
                live[key] = 0;
                live[{cell.ix, cell.iy + 1}] = 0;
                boxes.push_back({x0 + cell.ix * block, y0 + cell.iy * block, block, block * 2.f, 2});
                continue;
            }
        }
        live[key] = 0;
        boxes.push_back({x0 + cell.ix * block, y0 + cell.iy * block, block, block, 1});
    }
}

void cover(const std::vector<GridPoint>& local, const std::string& seed, const GridTune& tune, float minX, float minY,
           float maxX, float maxY, float ox, float oy, float block, std::vector<LocalBox>& boxes) {
    float x0 = std::floor((minX - ox) / block) * block + ox;
    float y0 = std::floor((minY - oy) / block) * block + oy;
    std::vector<Cell> cells;
    tile(local, minX, minY, maxX, maxY, ox, oy, block, cells);
    pack(cells, seed, tune, x0, y0, block, boxes);
}

void search(const std::vector<GridPoint>& local, const std::string& seed, const GridTune& tune, float minX, float minY,
            float maxX, float maxY, float block, std::vector<LocalBox>& best) {
    best.clear();
    int bestCovered = -1, bestOverflow = 1 << 30, bestCount = 1 << 30;
    float step = block * 0.25f;
    std::vector<LocalBox> trial;
    auto consider = [&](float ox, float oy) {
        cover(local, seed, tune, minX, minY, maxX, maxY, ox, oy, block, trial);
        if (trial.empty()) return;
        int covered = coveredSamples(local, trial, minX, minY, maxX, maxY, block * 0.25f);
        int overflow = overflowSamples(local, trial, block * 0.25f);
        if (best.empty() || better(covered, overflow, int(trial.size()), bestCovered, bestOverflow, bestCount)) {
            best = trial;
            bestCovered = covered;
            bestOverflow = overflow;
            bestCount = int(trial.size());
        }
    };
    for (float oy = 0.f; oy < block; oy += step) {
        for (float ox = 0.f; ox < block; ox += step) consider(ox, oy);
    }
    consider(minX, minY);
    consider(maxX, minY);
    consider(minX, maxY);
    consider(maxX, maxY);
}

}  // namespace

bool boxesFromPolygon(const std::vector<GridPoint>& polygon, float rotOffset, float block,
                      const std::string& seed, std::vector<GridBox>& boxes) {
    return boxesFromPolygon(polygon, rotOffset, block, seed, boxes, g_grid);
}

bool boxesFromPolygon(const std::vector<GridPoint>& polygon, float rotOffset, float block,
                      const std::string& seed, std::vector<GridBox>& boxes, const GridTune& tune) {
    boxes.clear();
    if (polygon.size() < 3 || block <= 1.f) return false;
    Frame frame;
    for (GridPoint p : polygon) {
        frame.ox += p.x;
        frame.oy += p.y;
    }
    frame.ox /= float(polygon.size());
    frame.oy /= float(polygon.size());
    float a = rotOffset * kPi / 180.f;
    frame.c = std::cos(a);
    frame.s = std::sin(a);

    std::vector<GridPoint> local;
    local.reserve(polygon.size());
    float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    for (GridPoint p : polygon) {
        GridPoint g = toGrid(frame, p);
        local.push_back(g);
        minX = std::min(minX, g.x);
        minY = std::min(minY, g.y);
        maxX = std::max(maxX, g.x);
        maxY = std::max(maxY, g.y);
    }

    std::vector<LocalBox> localBoxes;
    search(local, seed, tune, minX, minY, maxX, maxY, block, localBoxes);
    for (const LocalBox& box : localBoxes) {
        GridPoint w = toWorld(frame, {box.x + box.sx * 0.5f, box.y + box.sy * 0.5f});
        boxes.push_back({w.x, w.y, rotOffset, box.sx, box.sy, box.level});
    }
    return !boxes.empty();
}

static bool boxesTouch(const GridBox& a, const GridBox& b) {
    float ar = a.rot * 0.01745329252f, br = b.rot * 0.01745329252f;
    float ac = std::cos(ar), as = std::sin(ar), bc = std::cos(br), bs = std::sin(br);
    float dx = b.x - a.x, dy = b.y - a.y;
    float lx = dx * ac + dy * as, ly = dy * ac - dx * as;
    float ang = br - ar;
    float c = std::cos(ang), s = std::sin(ang);
    float hx = (std::fabs(c) * b.sx + std::fabs(s) * b.sy) * 0.5f;
    float hy = (std::fabs(s) * b.sx + std::fabs(c) * b.sy) * 0.5f;
    float gapX = std::fabs(lx) - (a.sx * 0.5f + hx);
    float gapY = std::fabs(ly) - (a.sy * 0.5f + hy);
    return gapX <= 0.75f && gapY <= 0.75f;
}

std::vector<std::vector<int>> groupTouchingBoxes(const std::vector<GridBox>& boxes, int groupSize) {
    std::vector<std::vector<int>> groups;
    if (groupSize < 1) groupSize = 1;
    const int n = int(boxes.size());
    std::vector<std::vector<int>> adj(n);
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (boxesTouch(boxes[i], boxes[j])) {
                adj[i].push_back(j);
                adj[j].push_back(i);
            }
    std::vector<char> used(n, 0);
    auto unusedDegree = [&](int i) {
        int degree = 0;
        for (int other : adj[i])
            if (!used[other]) ++degree;
        return degree;
    };
    int left = n;
    while (left > 0) {
        int start = -1;
        for (int i = 0; i < n; ++i) {
            if (used[i]) continue;
            if (start < 0 || unusedDegree(i) < unusedDegree(start) ||
                (unusedDegree(i) == unusedDegree(start) &&
                 (boxes[i].y < boxes[start].y || (boxes[i].y == boxes[start].y && boxes[i].x < boxes[start].x))))
                start = i;
        }
        std::vector<int> group{start};
        used[start] = 1;
        --left;
        while (int(group.size()) < groupSize) {
            int cand = -1;
            for (int member : group) {
                for (int other : adj[member]) {
                    if (used[other]) continue;
                    if (cand < 0 || unusedDegree(other) < unusedDegree(cand) ||
                        (unusedDegree(other) == unusedDegree(cand) &&
                         (boxes[other].y < boxes[cand].y ||
                          (boxes[other].y == boxes[cand].y && boxes[other].x < boxes[cand].x))))
                        cand = other;
                }
            }
            if (cand < 0) break;
            used[cand] = 1;
            --left;
            group.push_back(cand);
        }
        groups.push_back(std::move(group));
    }
    return groups;
}
