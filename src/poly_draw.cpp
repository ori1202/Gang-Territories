// Dev-only polygon draw tool. Compile with ./build.sh dev.
#include "common.hpp"
#include "json.hpp"

#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

static std::vector<GridPoint> g_points;
static std::vector<Object> g_props;
static std::vector<int> g_marks;
static std::vector<int> g_drawVolumes;
static int g_fill = 0;
static float g_z = 0.f;
static uint64_t g_model = 0;
static uint64_t g_retryAt = 0;
static bool g_naming = false;
static std::string g_label;
static bool g_nameWas[256]{};
static bool g_police = false;
static std::vector<int> g_policeBlips;
static std::vector<int> g_policeVolumes;
static void showPolice();
static void clearDraw();

using KeyToText = int (*)(DWORD, char*, int);

static int fallbackText(DWORD vk, char* out, int cap) {
    bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    char c = 0;
    if (vk >= 'A' && vk <= 'Z') c = shift ? char(vk) : char(vk - 'A' + 'a');
    else if (vk >= '0' && vk <= '9' && !shift) c = char(vk);
    else if (vk == VK_SPACE) c = ' ';
    else if (vk == VK_OEM_MINUS) c = shift ? '_' : '-';
    if (!c || cap < 2) return 0;
    out[0] = c;
    out[1] = 0;
    return 1;
}

static KeyToText keyText() {
    static KeyToText fn = reinterpret_cast<KeyToText>(
        GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "keyToText"));
    return fn ? fn : fallbackText;
}

static bool nameTapped(int vk) {
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool hit = down && !g_nameWas[vk];
    g_nameWas[vk] = down;
    return hit;
}

static void popLabelChar() {
    if (g_label.empty()) return;
    size_t i = g_label.size() - 1;
    while (i > 0 && (static_cast<unsigned char>(g_label[i]) & 0xC0) == 0x80) --i;
    g_label.resize(i);
}

static std::string jsonEscape(const std::string& text) {
    std::string out;
    for (unsigned char c : text) {
        if (c == '"' || c == '\\') out.push_back('\\');
        if (c < 32) continue;
        out.push_back(char(c));
    }
    return out;
}

static void writePolygon(const std::string& name) {
    std::ostringstream ss;
    ss << std::fixed;
    ss.precision(1);
    ss << "{\n  \"name\": \"" << jsonEscape(name) << "\",\n  \"z\": " << g_z
       << ",\n  \"sz\": 60.0,\n  \"rot_offset\": 0.0,\n  \"block\": 40.0,\n  \"polygon\": [\n";
    for (size_t i = 0; i < g_points.size(); ++i) {
        ss << "    { \"x\": " << g_points[i].x << ", \"y\": " << g_points[i].y << " }";
        ss << (i + 1 < g_points.size() ? ",\n" : "\n");
    }
    ss << "  ]\n}\n";
    std::string file = "drawn_polygon.json";
    std::string safe;
    for (unsigned char c : name) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')
            safe.push_back(char(c));
        else if (c == ' ') safe.push_back('_');
    }
    if (!safe.empty()) file = "drawn_" + safe + ".json";
    std::wstring dir = g_dir + L"\\GangTerritories\\";
    bool wrote = writeFile(dir + L"drawn_polygon.json", ss.str());
    if (!safe.empty()) {
        std::wstring named = dir + std::wstring(file.begin(), file.end());
        wrote = writeFile(named, ss.str()) && wrote;
    }
    if (wrote) {
        logf("saved %s '%s' with %d points", file.c_str(), name.c_str(), int(g_points.size()));
        showNotification("Polygon saved");
        clearDraw();
        if (g_police) showPolice();
    } else {
        logf("could not write drawn polygon");
        showNotification("Could not save polygon");
    }
}

static const char* kProps[] = {
    "prop_am_gurney_01a",
    "prop_am_camera_action_01a",
    "prop_roadcone02a",
    "prop_barrel_02a",
};

static void clearPolice() {
    for (int& blip : g_policeBlips) removeBlip(blip);
    g_policeBlips.clear();
    for (int vol : g_policeVolumes) VOLUME::DELETE_VOLUME(vol);
    g_policeVolumes.clear();
}

static void clearPreview() {
    removeBlip(g_fill);
    for (int& mark : g_marks) removeBlip(mark);
    g_marks.clear();
    for (int vol : g_drawVolumes) VOLUME::DELETE_VOLUME(vol);
    g_drawVolumes.clear();
}

static void addPoliceCover(const std::vector<GridPoint>& points, float z, float rot, float block,
                           const std::string& seed) {
    if (points.size() < 3) return;
    std::vector<GridBox> boxes;
    if (!boxesFromPolygon(points, rot, block, seed, boxes)) return;
    for (const std::vector<int>& group : groupTouchingBoxes(boxes, 3)) {
        std::vector<int> parts;
        for (int index : group) {
            const GridBox& box = boxes[index];
            float yaw = box.rot * 0.01745329252f;
            int vol = VOLUME::_CREATE_VOLUME_BY_HASH(joaat("volBox"), vec(box.x, box.y, z), vec(0, 0, yaw),
                                                     vec(box.sx, box.sy, 60.f));
            if (!vol || vol == -1) continue;
            parts.push_back(vol);
            g_policeVolumes.push_back(vol);
        }
        if (parts.empty()) continue;
        int drawn = parts[0];
        if (parts.size() > 1) {
            int agg = VOLUME::CREATE_VOLUME_AGGREGATE();
            if (agg && agg != -1) {
                g_policeVolumes.push_back(agg);
                for (int vol : parts) VOLUME::_ADD_BOUNDS_TO_AGGREGATE_VOLUME(agg, vol);
                drawn = agg;
            }
        }
        int blip = MAP::_BLIP_ADD_FOR_VOLUME(joaat("BLIP_STYLE_WANTED_RADIUS"), drawn, FALSE);
        if (!blip || blip == -1) continue;
        HUD::SET_BLIP_SPRITE(blip, joaat("blip_null"), FALSE);
        g_policeBlips.push_back(blip);
    }
}

static bool loadDrawn(const std::wstring& path, std::vector<GridPoint>& points, float& z, float& rot,
                      float& block, std::string& name) {
    Json root;
    if (!jsonParse(readFile(path), root) || root.type != Json::OBJ) return false;
    const Json* polygon = root.get("polygon");
    if (!polygon || polygon->type != Json::ARR || polygon->a.size() < 3) return false;
    points.clear();
    for (const Json& p : polygon->a) points.push_back({float(p.num("x")), float(p.num("y"))});
    z = float(root.num("z", 10));
    rot = float(root.num("rot_offset"));
    block = float(root.num("block", 40));
    name = root.str("name", "drawn");
    return true;
}

static void showPolice() {
    clearPolice();
    int shown = 0;
    bool named = false;
    WIN32_FIND_DATAW probe{};
    HANDLE namedFind = FindFirstFileW((g_dir + L"\\GangTerritories\\drawn_*.json").c_str(), &probe);
    if (namedFind != INVALID_HANDLE_VALUE) {
        do {
            if (std::wstring(probe.cFileName) != L"drawn_polygon.json") named = true;
        } while (!named && FindNextFileW(namedFind, &probe));
        FindClose(namedFind);
    }
    if (g_points.size() >= 3) {
        addPoliceCover(g_points, g_z, 0.f, 40.f, "drawn");
        shown++;
    }
    WIN32_FIND_DATAW fd{};
    std::wstring pattern = g_dir + L"\\GangTerritories\\drawn_*.json";
    HANDLE find = FindFirstFileW(pattern.c_str(), &fd);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            std::wstring file = fd.cFileName;
            if (file.find(L"roads") != std::wstring::npos) continue;
            if (file == L"drawn_polygon.json" && (named || g_points.size() >= 3)) continue;
            std::vector<GridPoint> points;
            float z = 10.f, rot = 0.f, block = 40.f;
            std::string name;
            if (!loadDrawn(g_dir + L"\\GangTerritories\\" + file, points, z, rot, block, name)) continue;
            if (g_points.size() == points.size()) {
                bool same = true;
                for (size_t i = 0; i < points.size() && same; ++i)
                    same = g_points[i].x == points[i].x && g_points[i].y == points[i].y;
                if (same) continue;
            }
            addPoliceCover(points, z, rot, block, name);
            shown++;
        } while (FindNextFileW(find, &fd));
        FindClose(find);
    }
    logf("police cover view %s, %d polygon(s), %d box(es)", g_police ? "on" : "off", shown,
         int(g_policeBlips.size()));
}

static void showPreview() {
    clearPreview();
    for (const GridPoint& point : g_points) {
        int blip = MAP::BLIP_ADD_FOR_COORDS(joaat("blip_style_objective"), vec(point.x, point.y, g_z));
        if (blip && blip != -1) g_marks.push_back(blip);
    }
    if (g_points.size() < 3) return;

    std::vector<GridBox> boxes;
    if (!boxesFromPolygon(g_points, 0.f, 40.f, "drawn", boxes)) return;
    std::vector<int> parts;
    for (const GridBox& box : boxes) {
        int vol = VOLUME::_CREATE_VOLUME_BY_HASH(joaat("volBox"), vec(box.x, box.y, g_z), vec(0, 0, 0),
                                                 vec(box.sx, box.sy, 60.f));
        if (vol && vol != -1) {
            parts.push_back(vol);
            g_drawVolumes.push_back(vol);
        }
    }
    if (parts.empty()) return;
    int drawn = parts[0];
    if (parts.size() > 1) {
        int agg = VOLUME::CREATE_VOLUME_AGGREGATE();
        if (agg && agg != -1) {
            g_drawVolumes.push_back(agg);
            for (int vol : parts) VOLUME::_ADD_BOUNDS_TO_AGGREGATE_VOLUME(agg, vol);
            drawn = agg;
        }
    }
    g_fill = MAP::_BLIP_ADD_FOR_VOLUME(joaat("blip_style_area"), drawn, FALSE);
    if (g_fill && g_fill != -1) HUD::SET_BLIP_SPRITE(g_fill, joaat("blip_null"), FALSE);
    else g_fill = 0;
}

static void deleteProp(Object& prop) {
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

static void holdProp(Object prop) {
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(prop, TRUE, TRUE);
    ENTITY::SET_ENTITY_VISIBLE(prop, TRUE);
    ENTITY::SET_ENTITY_COLLISION(prop, FALSE, FALSE, FALSE);
    ENTITY::SET_ENTITY_HAS_GRAVITY(prop, FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(prop, TRUE);
}

static Object spawnProp(float x, float y, float z) {
    Vector3 at = vec(x, y, z + 1.8f);
    if (g_model) {
        Object prop;
        if (spawnObject(g_model, at, &prop) && prop.valid() && ENTITY::DOES_ENTITY_EXIST(prop)) {
            holdProp(prop);
            return prop;
        }
    }
    for (const char* name : kProps) {
        uint64_t key = modelKey(name);
        Object prop;
        if (!spawnObject(key, at, &prop) || !prop.valid() || !ENTITY::DOES_ENTITY_EXIST(prop)) continue;
        g_model = key;
        holdProp(prop);
        logf("polygon prop %s", name);
        return prop;
    }
    logf("could not spawn a floating prop at (%.1f, %.1f, %.1f)", at.x, at.y, at.z);
    return {};
}

static void keepProps() {
    bool missing = false;
    for (size_t i = 0; i < g_points.size(); ++i) {
        if (i >= g_props.size()) g_props.push_back({});
        if (g_props[i].valid() && ENTITY::DOES_ENTITY_EXIST(g_props[i])) {
            holdProp(g_props[i]);
            continue;
        }
        missing = true;
        if (nowMs() < g_retryAt) continue;
        g_props[i] = spawnProp(g_points[i].x, g_points[i].y, g_z);
        if (!g_props[i].valid()) g_retryAt = nowMs() + 1000;
    }
    if (!missing) g_retryAt = 0;
}

int polyPointCount() { return int(g_points.size()); }

void polyStamp() {
    Ped player = me();
    Vector3 pos = coords(player);
    g_z = pos.z;
    g_points.push_back({pos.x, pos.y});
    g_props.push_back(spawnProp(pos.x, pos.y, pos.z));
    showPreview();
    logf("polygon point %d at (%.1f, %.1f)", int(g_points.size()), pos.x, pos.y);
    showNotification("Location stamped");
}

static void clearDraw() {
    for (Object& prop : g_props) deleteProp(prop);
    g_props.clear();
    g_points.clear();
    clearPreview();
}

void polyUndo() {
    if (g_points.empty()) {
        showNotification("No points to undo");
        return;
    }
    g_points.pop_back();
    if (!g_props.empty()) {
        deleteProp(g_props.back());
        g_props.pop_back();
    }
    showPreview();
    logf("polygon undo, %d points left", int(g_points.size()));
}

bool polyNaming() { return g_naming; }
bool polyPoliceOn() { return g_police; }

void polyTogglePolice() {
    g_police = !g_police;
    if (!g_police) {
        clearPolice();
        showNotification("Police cover view off");
        logf("police cover view off");
        return;
    }
    showPolice();
    if (g_policeBlips.empty()) {
        g_police = false;
        showNotification("No polygon to show");
        return;
    }
    showNotification("Police cover view on");
}

void polyCancelName() {
    if (!g_naming) return;
    g_naming = false;
    showNotification("Save cancelled");
}

void polySave() {
    if (g_points.size() < 3) {
        showNotification("Need at least 3 points");
        return;
    }
    g_naming = true;
    g_label.clear();
    for (bool& was : g_nameWas) was = true;
    showNotification("Name the label");
}

void tickPolyName() {
    if (!g_naming) return;
    blockGameInput(VH_BLOCK_KEYBOARD);
    if (nameTapped(VK_ESCAPE)) {
        g_naming = false;
        showNotification("Save cancelled");
        return;
    }
    if (nameTapped(VK_BACK)) popLabelChar();
    if (nameTapped(VK_RETURN)) {
        std::string name = g_label;
        while (!name.empty() && name.front() == ' ') name.erase(name.begin());
        while (!name.empty() && name.back() == ' ') name.pop_back();
        if (name.empty()) {
            showNotification("Type a label name");
        } else {
            g_naming = false;
            writePolygon(name);
            return;
        }
    }
    KeyToText toText = keyText();
    for (int vk = 1; vk < 256; ++vk) {
        if (vk == VK_BACK || vk == VK_RETURN || vk == VK_ESCAPE || vk == VK_SHIFT ||
            vk == VK_CONTROL || vk == VK_MENU || vk == VK_F11)
            continue;
        if (!nameTapped(vk) || !toText) continue;
        char typed[8]{};
        int n = toText(DWORD(vk), typed, int(sizeof(typed)));
        if (n <= 0) continue;
        if (g_label.size() + size_t(n) > 48) continue;
        g_label.append(typed, size_t(n));
    }

    const float x = 0.28f, y = 0.38f, w = 0.44f, h = 0.16f;
    drawRect(x, y, w, h, 0x0D0A1AE0);
    drawRect(x, y, 0.004f, h, 0x42C6FFFF);
    drawText("NAME THE LABEL", x + 0.016f, y + 0.012f, 0.018f, 0x7AD7FFFF, 0);
    drawText("Enter save   Esc cancel   Backspace delete", x + 0.016f, y + 0.040f, 0.012f, 0xF5EFFFC0, 0);
    std::string shown = g_label.empty() ? "_" : g_label + "_";
    drawText(shown.c_str(), x + 0.016f, y + 0.078f, 0.020f, 0xFFFFFFFF, 0);
}

void tickPolyDraw() {
    if (g_police && (g_policeBlips.empty() || !HUD::DOES_BLIP_EXIST(g_policeBlips.front()))) showPolice();
    if (g_points.empty()) return;
    keepProps();
    if (g_fill && !HUD::DOES_BLIP_EXIST(g_fill)) showPreview();
    else if (!g_marks.empty() && !HUD::DOES_BLIP_EXIST(g_marks.front())) showPreview();
    else if (g_marks.empty()) showPreview();
}
