#include "common.hpp"
#include "grid.hpp"
#include "json.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>

static std::map<std::string, int> g_startStrength;

bool loadData() {
    std::wstring path = g_dir + L"\\GangTerritories\\gang_territories.json";
    std::string text = readFile(path);
    if (text.empty()) {
        text = embeddedTerritories();
        logf("using gang territories data built into the plugin");
        if (writeFile(path, text)) logf("wrote GangTerritories/gang_territories.json");
    }
    Json root;
    if (text.empty() || !jsonParse(text, root) || root.type != Json::OBJ) {
        logf("missing GangTerritories/gang_territories.json");
        return false;
    }
    const Json* cfg = root.get("config");
    const Json* gangs = root.get("gangs");
    const Json* zones = root.get("zones");
    if (!cfg || !gangs || !zones) {
        logf("gang_territories.json is missing config, gangs, or zones");
        return false;
    }
    g_cfg.gangsActive = cfg->flag("gangs_active", true);
    g_cfg.playerGang = cfg->str("player_gang", "SAN4SAN");
    g_cfg.playerMembers.clear();
    if (const Json* members = cfg->get("player_members")) {
        for (const Json& m : members->a)
            if (m.type == Json::STR) g_cfg.playerMembers.push_back(m.s);
    }
    g_cfg.zoneCheck = float(cfg->num("zone_check_interval", 0.5));
    g_cfg.spawnRange = float(cfg->num("spawn_range", 220));
    g_cfg.despawnRange = float(cfg->num("despawn_range", 280));
    g_cfg.neighborDist = float(cfg->num("neighbor_dist", 90));
    g_cfg.attackMinMs = float(cfg->num("attack_min_ms", 1800000));
    g_cfg.attackMaxMs = float(cfg->num("attack_max_ms", 3000000));
    g_cfg.incomeEvery = float(cfg->num("income_every_s", 20));
    g_cfg.incomeBase = int(cfg->num("income_base", 50));
    g_bal.spawnRange = g_cfg.spawnRange;
    g_bal.despawnRange = g_cfg.despawnRange;
    g_bal.attackMinMs = g_cfg.attackMinMs;
    g_bal.attackMaxMs = g_cfg.attackMaxMs;
    g_bal.incomeEvery = g_cfg.incomeEvery;
    g_bal.incomeBase = g_cfg.incomeBase;
    if (const Json* offs = cfg->get("spawn_offsets")) {
        for (const Json& o : offs->a)
            g_cfg.spawnOffsets.push_back({float(o.num("dx")), float(o.num("dy"))});
    }
    if (g_cfg.spawnOffsets.empty()) g_cfg.spawnOffsets.push_back({0, 0});

    for (const auto& [id, node] : gangs->o) {
        Gang g;
        g.id = id;
        g.name = node.str("name", id.c_str());
        g.kind = node.str("kind");
        g.circle = node.str("circle", "blip_style_store");
        g.tag = node.str("tag", "??");
        g.group = joaat(node.str("group", id.c_str()).c_str());
        if (const Json* badge = node.get("badge")) g.badge = uint32_t(badge->n);
        if (const Json* color = node.get("color")) {
            for (int i = 0; i < 3 && i < int(color->a.size()); ++i) g.color[i] = int(color->a[i].n);
        }
        if (const Json* models = node.get("models")) {
            for (const Json& m : models->a) {
                g.models.push_back(modelKey(m.s));
                g.modelNames.push_back(m.s);
            }
        }
        g.fallbackName = node.str("fallback");
        g.fallback = modelKey(g.fallbackName);
        if (const Json* weapons = node.get("weapons")) {
            for (const Json& w : weapons->a) {
                uint32_t hash = weaponHash(w.s);
                if (!hash) {
                    logf("unknown weapon %s", w.s.c_str());
                    return false;
                }
                g.weapons.push_back(hash);
            }
        }
        if (g.models.empty() || !g.fallback) {
            logf("gang %s has no models", id.c_str());
            return false;
        }
        g_gangs[id] = std::move(g);
    }
    if (!g_gangs.count(g_cfg.playerGang)) {
        logf("player gang %s is missing", g_cfg.playerGang.c_str());
        return false;
    }
    if (!g_cfg.playerMembers.empty()) {
        std::string names;
        for (size_t i = 0; i < g_cfg.playerMembers.size(); ++i) {
            if (i) names += ", ";
            names += g_cfg.playerMembers[i];
        }
        logf("%s are in %s", names.c_str(), gangLabel(g_cfg.playerGang).c_str());
    }

    for (const Json& node : zones->a) {
        Zone z;
        z.id = node.str("id");
        z.infoId = node.str("info_id", z.id.c_str());
        z.name = node.str("name", z.id.c_str());
        z.warEligible = node.flag("war_eligible", true);
        z.defenders = std::max(1, int(node.num("defenders", 3)));
        g_bal.defenders = z.defenders;
        for (const auto& [id, gang] : g_gangs) z.strength[id] = 0;
        if (const Json* st = node.get("strength")) {
            for (const auto& [id, value] : st->o) {
                if (!g_gangs.count(id) || value.type != Json::NUM) continue;
                z.strength[id] = clampByte(int(value.n));
            }
        }
        g_startStrength[z.infoId] = strengthOf(z, dominant(z));
        if (const Json* polygon = node.get("polygon")) {
            std::vector<GridPoint> points;
            for (const Json& p : polygon->a) points.push_back({float(p.num("x")), float(p.num("y"))});
            float z0 = float(node.num("z"));
            float height = float(node.num("sz", 60));
            z.polygon = std::move(points);
            z.zoneZ = z0;
            z.zoneH = height;
            z.block = float(node.num("block", 40));
            z.rotOffset = float(node.num("rot_offset"));
            z.seed = int(node.num("seed", 0));
            if (!rebuildZoneGrid(z)) {
                logf("zone %s polygon did not make any boxes", z.id.c_str());
                return false;
            }
        } else if (const Json* parts = node.get("parts")) {
            for (const Json& p : parts->a) {
                z.parts.push_back({float(p.num("x")), float(p.num("y")), float(p.num("z")), float(p.num("rot_z")),
                                   float(p.num("sx")), float(p.num("sy")), float(p.num("sz"))});
            }
            if (!z.parts.empty()) {
                z.zoneZ = z.parts[0].z;
                z.zoneH = z.parts[0].sz;
            }
        }
        if (const Json* cars = node.get("car_polygon")) {
            for (const Json& p : cars->a) z.carPoly.push_back({float(p.num("x")), float(p.num("y"))});
        } else if (!z.polygon.empty()) {
            z.carPoly = z.polygon;
        }
        if (z.id.empty() || z.parts.empty()) {
            logf("zone is missing id or polygon");
            return false;
        }
        g_zones.push_back(std::move(z));
    }
    if (g_zones.empty()) return false;
    writeTrackedBoxes();
    return true;
}

std::string gridSeed(const Zone& z) {
    if (z.seed == 0) return z.id;
    return z.id + ":" + std::to_string(z.seed);
}

bool rebuildZoneGrid(Zone& z) {
    if (z.polygon.size() < 3) return !z.parts.empty();
    std::vector<GridBox> boxes;
    if (!boxesFromPolygon(z.polygon, z.rotOffset, z.block, gridSeed(z), boxes)) return false;
    z.parts.clear();
    logf("%s polygon made %d boxes seed %d block %.1f rot %.1f", z.id.c_str(), int(boxes.size()), z.seed, z.block,
         z.rotOffset);
    for (const GridBox& box : boxes) {
        z.parts.push_back({box.x, box.y, z.zoneZ, box.rot, box.sx, box.sy, z.zoneH});
        logf("%s box %dU at (%.1f, %.1f) rot %.1f size %.1fx%.1f", z.id.c_str(), box.level, box.x, box.y, box.rot,
             box.sx, box.sy);
    }
    return !z.parts.empty();
}

void writeTrackedBoxes() {
    std::ostringstream tracked;
    tracked << std::fixed << std::setprecision(1);
    tracked << "{\n  \"zones\": [\n";
    for (size_t i = 0; i < g_zones.size(); ++i) {
        const Zone& z = g_zones[i];
        tracked << "    {\"id\": \"" << z.id << "\", \"seed\": " << z.seed << ", \"block\": " << z.block
                << ", \"rot\": " << z.rotOffset << ", \"boxes\": [\n";
        float unit = 0.f;
        for (const Part& part : z.parts) {
            float side = std::min(part.sx, part.sy);
            unit = unit <= 0.f ? side : std::min(unit, side);
        }
        for (size_t b = 0; b < z.parts.size(); ++b) {
            const Part& part = z.parts[b];
            int level = unit > 0.f ? int(std::lround(std::max(part.sx, part.sy) / unit)) : 0;
            if (level != 1 && level != 2) level = 0;
            tracked << "      {\"x\": " << part.x << ", \"y\": " << part.y << ", \"z\": " << part.z
                    << ", \"rot\": " << part.rot << ", \"sx\": " << part.sx << ", \"sy\": " << part.sy
                    << ", \"sz\": " << part.sz << ", \"level\": " << level << "}";
            tracked << (b + 1 < z.parts.size() ? ",\n" : "\n");
        }
        tracked << "    ]}";
        tracked << (i + 1 < g_zones.size() ? ",\n" : "\n");
    }
    tracked << "  ]\n}\n";
    if (!writeFile(g_dir + L"\\GangTerritories\\boxes.json", tracked.str()))
        logf("could not write GangTerritories/boxes.json");
    else
        logf("wrote GangTerritories/boxes.json");
}

void loadSave() {
    std::string text = readFile(g_dir + L"\\GangTerritories\\save.json");
    Json save;
    if (text.empty() || !jsonParse(text, save)) return;
    g_respect = std::max(0.f, float(save.num("respect", g_bal.startRespect)));
    g_cash = int(save.num("cash"));
    g_homeCash = std::max(0, int(save.num("home_cash")));
    g_cashWaitUntil = nowMs() + uint64_t(std::max(0.0, save.num("cash_wait_ms")));
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Restore the remaining stash supply wait. 2027-01-01.
    g_supplyWaitUntil = nowMs() + uint64_t(std::max(0.0, save.num("supply_wait_ms")));
    // LLM PROMPT [end]
    g_territoryPct = float(save.num("territory_pct"));
    if (save.get("next_attack_ms")) g_nextAttackMs = float(save.num("next_attack_ms"));
    // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Restore engagement from the save, and keep old saves engaged. 2027-01-01.
    // An older save has no engaged flag. Keep rival attacks for that progress.
    g_engaged = save.get("engaged") ? save.flag("engaged") : true;
    // LLM PROMPT [end]
    if (g_nextAttackMs > 0 && g_nextAttackMs < g_cfg.attackMinMs) g_nextAttackMs = rollAttackDelay();
    const Json* zones = save.get("zones");
    if (!zones) return;
    for (const Json& row : zones->a) {
        std::string id = row.str("info_id");
        const Json* st = row.get("strength");
        if (!st) continue;
        for (Zone& z : g_zones) {
            if (z.infoId != id) continue;
            bool known = false;
            for (const auto& [gangId, value] : st->o) {
                if (g_gangs.count(gangId) && value.type == Json::NUM) known = true;
            }
            if (!known) continue;
            for (const auto& [gangId, gang] : g_gangs) z.strength[gangId] = 0;
            for (const auto& [gangId, value] : st->o) {
                if (!g_gangs.count(gangId) || value.type != Json::NUM) continue;
                z.strength[gangId] = clampByte(int(value.n));
            }
            // Older saves started every rival zone at 35. A zone still on that
            // uniform value takes the new starting density.
            std::string owner = dominant(z);
            auto start = g_startStrength.find(z.infoId);
            if (!owner.empty() && strengthOf(z, owner) == 35 && start != g_startStrength.end() &&
                start->second != 35) {
                for (auto& [gangId, value] : z.strength) value = 0;
                z.strength[owner] = start->second;
            }
        }
    }
    logf("loaded save cash=%d respect=%.0f", g_cash, g_respect);
}

void saveNow() {
    std::ostringstream ss;
    ss << "{\n  \"respect\": " << g_respect << ",\n  \"cash\": " << g_cash
       << ",\n  \"home_cash\": " << g_homeCash
       << ",\n  \"cash_wait_ms\": " << (nowMs() < g_cashWaitUntil ? g_cashWaitUntil - nowMs() : 0)
       // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Save the remaining stash supply wait. 2027-01-01.
       << ",\n  \"supply_wait_ms\": " << (nowMs() < g_supplyWaitUntil ? g_supplyWaitUntil - nowMs() : 0)
       // LLM PROMPT [end]
       << ",\n  \"territory_pct\": " << g_territoryPct << ",\n  \"next_attack_ms\": " << g_nextAttackMs
       // LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Save whether the player has engaged gang territories. 2027-01-01.
       << ",\n  \"engaged\": " << (g_engaged ? "true" : "false")
       // LLM PROMPT [end]
       << ",\n  \"zones\": [\n";
    for (size_t i = 0; i < g_zones.size(); ++i) {
        const Zone& z = g_zones[i];
        ss << "    {\"info_id\": \"" << z.infoId << "\", \"strength\": {";
        bool first = true;
        for (const auto& [id, gang] : g_gangs) {
            if (!first) ss << ", ";
            first = false;
            ss << "\"" << id << "\": " << strengthOf(z, id);
        }
        ss << "}}";
        ss << (i + 1 < g_zones.size() ? ",\n" : "\n");
    }
    ss << "  ]\n}\n";
    if (!writeFile(g_dir + L"\\GangTerritories\\save.json", ss.str())) logf("could not write save.json");
}
