// 2026-11-29
/* purpose
* Load, hot reload, validate, and atomically save config/weapons/pose/<weapon>.json.
* Does NOT apply the pose (weapon-viewmodel owns that), render, or own damage.
*/
#include "weapon-pose.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "utils/path_utils.h"

namespace {

using nlohmann::json;

// Monotonic milliseconds for the 1 Hz pose-file reload gate.
std::uint64_t reloadNowMs()
{
    return (std::uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::uint64_t fileWriteStamp(const std::string& path)
{
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(path, ec);
    if (ec)
        return 0;
    return (std::uint64_t)t.time_since_epoch().count();
}

float readFloat(const json& object, const char* key, float fallback,
                float minValue, float maxValue)
{
    if (!object.contains(key) || !object[key].is_number())
        return fallback;
    const float value = object[key].get<float>();
    if (!std::isfinite(value))
        return fallback;
    return std::clamp(value, minValue, maxValue);
}

bool readBool(const json& object, const char* key, bool fallback)
{
    if (!object.contains(key) || !object[key].is_boolean())
        return fallback;
    return object[key].get<bool>();
}

glm::vec3 readVec3(const json& object, const char* key,
                   const glm::vec3& fallback, float minValue, float maxValue)
{
    if (!object.contains(key) || !object[key].is_array() ||
        object[key].size() != 3)
        return fallback;
    glm::vec3 value(0.0f);
    for (int i = 0; i < 3; ++i) {
        if (!object[key][i].is_number())
            return fallback;
        value[i] = object[key][i].get<float>();
        if (!std::isfinite(value[i]))
            return fallback;
    }
    return glm::clamp(value, glm::vec3(minValue), glm::vec3(maxValue));
}

WeaponPoseTrack readTrack(const json& root, const char* key)
{
    WeaponPoseTrack track;
    if (!root.contains(key) || !root[key].is_object())
        return track;
    const json& j = root[key];
    track.enabled = readBool(j, "enabled", true);
    track.durationSeconds =
        readFloat(j, "durationSeconds", 0.12f, 0.0f, 4.0f);
    track.offset = readVec3(j, "offset", glm::vec3(0.0f), -2.0f, 2.0f);
    track.rotationDegrees =
        readVec3(j, "rotationDegrees", glm::vec3(0.0f), -180.0f, 180.0f);
    track.scale = readVec3(j, "scale", glm::vec3(1.0f), 0.05f, 8.0f);
    return track;
}

json vecJson(const glm::vec3& value)
{
    return json::array({value.x, value.y, value.z});
}

json trackJson(const WeaponPoseTrack& track)
{
    return json{{"enabled", track.enabled},
                {"durationSeconds", track.durationSeconds},
                {"offset", vecJson(track.offset)},
                {"rotationDegrees", vecJson(track.rotationDegrees)},
                {"scale", vecJson(track.scale)}};
}

} // namespace

WeaponPoseCatalog& WeaponPoseCatalog::instance()
{
    static WeaponPoseCatalog config;
    return config;
}

std::string WeaponPoseCatalog::safeSegment(const std::string& value)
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

std::string WeaponPoseCatalog::pathFor(const std::string& weaponId)
{
    return "config/weapons/pose/" + safeSegment(weaponId) + ".json";
}

void WeaponPoseCatalog::load(const std::string& weaponId, Entry& entry)
{
    const std::string path = pathFor(weaponId);
    entry.pose = WeaponPoseDef{};
    entry.pose.weapon = weaponId;
    entry.loaded = true;
    entry.write = fileWriteStamp(path);

    std::ifstream file(path);
    if (!file.is_open())
        return; // no pose file: the weapon config viewmodel stays authoritative

    try {
        json root;
        file >> root;
        if (!root.is_object())
            return;
        WeaponPoseDef pose;
        pose.present = true;
        pose.version = (int)readFloat(root, "version", 1.0f, 1.0f, 99.0f);
        pose.weapon = root.value("weapon", weaponId);
        pose.socket = root.value("socket", std::string("hand.R"));
        pose.hand = root.value("hand", std::string("rightArm"));
        pose.offset = readVec3(root, "offset", glm::vec3(0.0f), -2.0f, 2.0f);
        pose.rotationDegrees = readVec3(root, "rotationDegrees",
                                        glm::vec3(0.0f), -180.0f, 180.0f);
        pose.scale = readVec3(root, "scale", glm::vec3(1.0f), 0.05f, 8.0f);
        pose.fire = readTrack(root, "fire");
        pose.reload = readTrack(root, "reload");
        pose.ads = readTrack(root, "ads");
        pose.windup = readTrack(root, "windup");
        pose.active = readTrack(root, "active");
        pose.recovery = readTrack(root, "recovery");
        pose.returnPose = readTrack(root, "return");
        if (root.contains("supportHand") && root["supportHand"].is_object()) {
            const json& j = root["supportHand"];
            pose.supportHand.enabled = readBool(j, "enabled", false);
            pose.supportHand.target =
                j.value("target", std::string("foregrip"));
        }
        entry.pose = std::move(pose);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "weapon.pose.loaded", weaponId,
            "held weapon pose loaded", 0,
            {{"weapon", weaponId}, {"path", path},
             {"socket", entry.pose.socket}, {"hand", entry.pose.hand},
             {"fire", entry.pose.fire.enabled},
             {"reload", entry.pose.reload.enabled},
             {"ads", entry.pose.ads.enabled}});
    } catch (const std::exception& e) {
        entry.pose = WeaponPoseDef{};
        entry.pose.weapon = weaponId;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "weapon.pose.load_failed", weaponId,
            "held weapon pose JSON rejected", 0,
            {{"weapon", weaponId}, {"path", path}, {"error", e.what()}});
    }
}

const WeaponPoseDef* WeaponPoseCatalog::forWeapon(const std::string& weaponId)
{
    if (weaponId.empty())
        return nullptr;
    if (mPreview != nullptr && mPreview->present && mPreview->weapon == weaponId)
        return mPreview;
    auto& entry = mEntries[weaponId];
    if (!entry.loaded) {
        load(weaponId, entry);
        entry.checkedMs = reloadNowMs();
    } else {
        // The write-stamp check is a filesystem stat, and this runs once per
        // rendered actor per frame. Gate it to the shared 1 Hz config-reload
        // cadence; explicit reloads still go through invalidate()/save().
        const std::uint64_t nowM = reloadNowMs();
        if (nowM - entry.checkedMs >= 1000u || nowM < entry.checkedMs) {
            entry.checkedMs = nowM;
            const std::uint64_t stamp = fileWriteStamp(pathFor(weaponId));
            if (stamp != entry.write) {
                load(weaponId, entry);
            }
        }
    }
    return entry.pose.present ? &entry.pose : nullptr;
}

void WeaponPoseCatalog::invalidate(const std::string& weaponId)
{
    mEntries.erase(weaponId);
}

bool WeaponPoseCatalog::save(const WeaponPoseDef& pose, std::string* error)
{
    const std::string path = pathFor(pose.weapon);
    json root;
    root["version"] = pose.version;
    root["weapon"] = pose.weapon;
    root["socket"] = pose.socket;
    root["hand"] = pose.hand;
    root["offset"] = vecJson(pose.offset);
    root["rotationDegrees"] = vecJson(pose.rotationDegrees);
    root["scale"] = vecJson(pose.scale);
    root["fire"] = trackJson(pose.fire);
    root["reload"] = trackJson(pose.reload);
    root["ads"] = trackJson(pose.ads);
    root["windup"] = trackJson(pose.windup);
    root["active"] = trackJson(pose.active);
    root["recovery"] = trackJson(pose.recovery);
    root["return"] = trackJson(pose.returnPose);
    root["supportHand"] = {{"enabled", pose.supportHand.enabled},
                           {"target", pose.supportHand.target}};

    std::error_code ec;
    std::filesystem::create_directories(
        std::filesystem::path(path).parent_path(), ec);
    const std::string tmp = path + ".tmp";
    {
        std::ofstream file(tmp, std::ios::trunc);
        if (!file.is_open()) {
            if (error != nullptr)
                *error = "could not open " + tmp;
            return false;
        }
        file << root.dump(2) << "\n";
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        if (error != nullptr)
            *error = "rename failed: " + ec.message();
        return false;
    }
    Entry entry;
    entry.pose = pose;
    entry.pose.present = true;
    entry.loaded = true;
    entry.write = fileWriteStamp(path);
    entry.checkedMs = reloadNowMs();
    mEntries[pose.weapon] = entry;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "weapon.pose.saved", pose.weapon, "held weapon pose saved", 0,
        {{"weapon", pose.weapon}, {"path", path},
         {"offset", vecJson(pose.offset)},
         {"rotationDegrees", vecJson(pose.rotationDegrees)},
         {"scale", vecJson(pose.scale)}});
    return true;
}
