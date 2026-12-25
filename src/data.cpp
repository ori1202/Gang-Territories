#include "common.hpp"
#include "json.hpp"

#include <algorithm>
#include <sstream>

bool loadData() {
    std::string text = readFile(g_dir + L"\\GangTerritories\\gang_territories.json");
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
    g_cfg.neighborDist = float(cfg->num("neighbor_dist", 80));
    g_cfg.attackMinMs = float(cfg->num("attack_min_ms", 90000));
    g_cfg.attackMaxMs = float(cfg->num("attack_max_ms", 180000));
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
            for (const Json& m : models->a) g.models.push_back(modelKey(m.s));
        }
        g.fallback = modelKey(node.str("fallback"));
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
        if (const Json* parts = node.get("parts")) {
            for (const Json& p : parts->a) {
                z.parts.push_back({float(p.num("x")), float(p.num("y")), float(p.num("z")), float(p.num("rot_z")),
                                   float(p.num("sx")), float(p.num("sy")), float(p.num("sz"))});
            }
        }
        if (z.id.empty() || z.parts.empty()) {
            logf("zone is missing id or parts");
            return false;
        }
        g_zones.push_back(std::move(z));
    }
    return !g_zones.empty();
}

void loadSave() {
    std::string text = readFile(g_dir + L"\\GangTerritories\\save.json");
    Json save;
    if (text.empty() || !jsonParse(text, save)) return;
    g_respect = float(save.num("respect"));
    if (g_respect < g_bal.startRespect) g_respect = g_bal.startRespect;
    g_cash = int(save.num("cash"));
    g_territoryPct = float(save.num("territory_pct"));
    if (save.get("next_attack_ms")) g_nextAttackMs = float(save.num("next_attack_ms"));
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
        }
    }
    logf("loaded save cash=%d respect=%.0f", g_cash, g_respect);
}

void saveNow() {
    std::ostringstream ss;
    ss << "{\n  \"respect\": " << g_respect << ",\n  \"cash\": " << g_cash
       << ",\n  \"territory_pct\": " << g_territoryPct << ",\n  \"next_attack_ms\": " << g_nextAttackMs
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
