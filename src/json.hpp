// Small JSON reader/writer for gang territory data and saves.
#pragma once
#include <cctype>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

struct Json {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ } type = NUL;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Json> a;
    std::map<std::string, Json> o;

    const Json* get(const char* key) const {
        auto it = o.find(key);
        return it == o.end() ? nullptr : &it->second;
    }
    std::string str(const char* key, const char* fallback = "") const {
        const Json* v = get(key);
        return v && v->type == STR ? v->s : fallback;
    }
    double num(const char* key, double fallback = 0) const {
        const Json* v = get(key);
        return v && v->type == NUM ? v->n : fallback;
    }
    bool flag(const char* key, bool fallback = false) const {
        const Json* v = get(key);
        return v && v->type == BOOL ? v->b : fallback;
    }
};

inline void jsonSkip(const std::string& t, size_t& i) {
    while (i < t.size() && std::isspace(static_cast<unsigned char>(t[i]))) ++i;
}

inline bool jsonParseValue(const std::string& t, size_t& i, Json& out);

inline bool jsonParseString(const std::string& t, size_t& i, std::string& out) {
    if (i >= t.size() || t[i] != '"') return false;
    ++i;
    out.clear();
    while (i < t.size()) {
        char c = t[i++];
        if (c == '"') return true;
        if (c == '\\' && i < t.size()) {
            char e = t[i++];
            if (e == 'n') out.push_back('\n');
            else if (e == 't') out.push_back('\t');
            else out.push_back(e);
        } else {
            out.push_back(c);
        }
    }
    return false;
}

inline bool jsonParseValue(const std::string& t, size_t& i, Json& out) {
    jsonSkip(t, i);
    if (i >= t.size()) return false;
    char c = t[i];
    if (c == '{') {
        out = Json{};
        out.type = Json::OBJ;
        ++i;
        jsonSkip(t, i);
        if (i < t.size() && t[i] == '}') { ++i; return true; }
        while (i < t.size()) {
            jsonSkip(t, i);
            std::string key;
            if (!jsonParseString(t, i, key)) return false;
            jsonSkip(t, i);
            if (i >= t.size() || t[i] != ':') return false;
            ++i;
            Json val;
            if (!jsonParseValue(t, i, val)) return false;
            out.o[key] = std::move(val);
            jsonSkip(t, i);
            if (i < t.size() && t[i] == ',') { ++i; continue; }
            if (i < t.size() && t[i] == '}') { ++i; return true; }
            return false;
        }
        return false;
    }
    if (c == '[') {
        out = Json{};
        out.type = Json::ARR;
        ++i;
        jsonSkip(t, i);
        if (i < t.size() && t[i] == ']') { ++i; return true; }
        while (i < t.size()) {
            Json val;
            if (!jsonParseValue(t, i, val)) return false;
            out.a.push_back(std::move(val));
            jsonSkip(t, i);
            if (i < t.size() && t[i] == ',') { ++i; continue; }
            if (i < t.size() && t[i] == ']') { ++i; return true; }
            return false;
        }
        return false;
    }
    if (c == '"') {
        out = Json{};
        out.type = Json::STR;
        return jsonParseString(t, i, out.s);
    }
    if (c == 't' || c == 'f') {
        out = Json{};
        out.type = Json::BOOL;
        if (t.compare(i, 4, "true") == 0) { out.b = true; i += 4; return true; }
        if (t.compare(i, 5, "false") == 0) { out.b = false; i += 5; return true; }
        return false;
    }
    if (c == 'n') {
        if (t.compare(i, 4, "null") == 0) { out = Json{}; i += 4; return true; }
        return false;
    }
    char* end = nullptr;
    out = Json{};
    out.type = Json::NUM;
    out.n = std::strtod(t.c_str() + i, &end);
    if (end == t.c_str() + i) return false;
    i = size_t(end - t.c_str());
    return true;
}

inline bool jsonParse(const std::string& text, Json& out) {
    size_t i = 0;
    if (!jsonParseValue(text, i, out)) return false;
    jsonSkip(text, i);
    return true;
}
