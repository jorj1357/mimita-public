// 2026-11-30
// Attack timeline definitions for the in-game editor. See attack-definition.h.

#include "combat/attack-definition.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>

#include <nlohmann/json.hpp>

namespace MimitaAttack {
namespace {

using json = nlohmann::json;

std::string safeSegment(const std::string& value)
{
    std::string out;
    out.reserve(value.size());
    for (char c : value) {
        const unsigned char u = (unsigned char)c;
        if (std::isalnum(u) || c == '_' || c == '-' || c == '.')
            out.push_back(c);
    }
    return out.empty() ? "unknown" : out;
}

int clampTicks(int value)
{
    return std::clamp(value, 0, 999);
}

glm::vec3 readVec3(const json& j, const char* key, const glm::vec3& fallback)
{
    if (!j.contains(key) || !j[key].is_array() || j[key].size() != 3)
        return fallback;
    glm::vec3 out(0.0f);
    for (int i = 0; i < 3; ++i) {
        if (!j[key][i].is_number())
            return fallback;
        out[i] = j[key][i].get<float>();
        if (!std::isfinite(out[i]))
            return fallback;
    }
    return glm::clamp(out, glm::vec3(-16.0f), glm::vec3(16.0f));
}

json vecJson(const glm::vec3& v)
{
    return json::array({v.x, v.y, v.z});
}

}  // namespace

std::string pathFor(const std::string& avatar, const std::string& id)
{
    return "config/attacks/" + safeSegment(avatar) + "/" + safeSegment(id) +
        ".json";
}

bool validate(const Definition& def, std::string* error)
{
    auto fail = [&](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    if (def.avatar.empty()) return fail("avatar is required");
    if (def.id.empty()) return fail("attack id is required");
    if (def.avatar.size() > 64 || def.id.size() > 64)
        return fail("avatar or attack id is too long");
    if (def.phases.windup < 0 || def.phases.active <= 0 ||
        def.phases.recovery < 0 || def.phases.returnTicks < 0)
        return fail("windup/recovery/return may be zero; active must be positive");
    if (def.phases.total() <= 0 || def.phases.total() > 999)
        return fail("total ticks must be 1..999");
    if (def.spheres.size() > 32)
        return fail("at most 32 sphere tracks");
    std::set<std::string> ids;
    for (const SphereTrack& s : def.spheres) {
        if (s.id.empty()) return fail("sphere id is required");
        if (!ids.insert(s.id).second) return fail("duplicate sphere id");
        if (!std::isfinite(s.radius) || s.radius < 0.05f || s.radius > 10.0f)
            return fail("sphere radius must be 0.05..10 m");
        if (s.activeStart < 0 || s.activeStart >= def.phases.active)
            return fail("sphere activeStart outside the active phase");
        if (s.activeEnd >= 0 &&
            (s.activeEnd <= s.activeStart || s.activeEnd > def.phases.active))
            return fail("sphere activeEnd outside the active phase");
    }
    return true;
}

bool save(const Definition& def, std::string* path, std::string* error)
{
    if (!validate(def, error))
        return false;
    const std::string file = pathFor(def.avatar, def.id);
    json root;
    root["version"] = def.version;
    root["avatar"] = def.avatar;
    root["attack"] = def.id;
    root["phases"] = {{"windup", def.phases.windup},
                      {"active", def.phases.active},
                      {"recovery", def.phases.recovery},
                      {"return", def.phases.returnTicks}};
    json spheres = json::array();
    for (const SphereTrack& s : def.spheres) {
        spheres.push_back({{"id", s.id},
                           {"center", vecJson(s.center)},
                           {"radius", s.radius},
                           {"activeStart", s.activeStart},
                           {"activeEnd", s.activeEnd}});
    }
    root["spheres"] = spheres;

    std::error_code ec;
    std::filesystem::create_directories(
        std::filesystem::path(file).parent_path(), ec);
    const std::string tmp = file + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out.is_open()) {
            if (error) *error = "could not open " + tmp;
            return false;
        }
        out << root.dump(2) << "\n";
    }
    std::filesystem::rename(tmp, file, ec);
    if (ec) {
        if (error) *error = "rename failed: " + ec.message();
        return false;
    }
    if (path) *path = file;
    return true;
}

bool load(const std::string& avatar, const std::string& id,
          Definition& out, std::string* error)
{
    const std::string file = pathFor(avatar, id);
    std::ifstream in(file);
    if (!in.is_open()) {
        if (error) *error = "no attack file";
        return false;
    }
    try {
        json root;
        in >> root;
        if (!root.is_object()) {
            if (error) *error = "attack file is not an object";
            return false;
        }
        Definition def;
        def.version = root.value("version", 1);
        def.avatar = root.value("avatar", avatar);
        def.id = root.value("attack", id);
        if (root.contains("phases") && root["phases"].is_object()) {
            const json& p = root["phases"];
            def.phases.windup = clampTicks(p.value("windup", def.phases.windup));
            def.phases.active = clampTicks(p.value("active", def.phases.active));
            def.phases.recovery =
                clampTicks(p.value("recovery", def.phases.recovery));
            def.phases.returnTicks =
                clampTicks(p.value("return", def.phases.returnTicks));
        }
        if (root.contains("spheres") && root["spheres"].is_array()) {
            for (const json& s : root["spheres"]) {
                if (!s.is_object()) continue;
                SphereTrack track;
                track.id = s.value("id", std::string{});
                track.center = readVec3(s, "center", track.center);
                track.radius = s.value("radius", track.radius);
                track.activeStart = s.value("activeStart", 0);
                track.activeEnd = s.value("activeEnd", -1);
                def.spheres.push_back(std::move(track));
            }
        }
        if (!validate(def, error))
            return false;
        out = std::move(def);
        return true;
    } catch (const std::exception& e) {
        if (error) *error = e.what();
        return false;
    }
}

}  // namespace MimitaAttack
