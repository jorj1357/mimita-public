#include "animation-procedural.h"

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

std::uint64_t fileWriteStamp(const std::string& path)
{
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(path, ec);
    if (ec)
        return 0;
    return (std::uint64_t)t.time_since_epoch().count();
}

std::uint64_t nowMs()
{
    return (std::uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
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

} // namespace

AnimationProceduralConfig& AnimationProceduralConfig::instance()
{
    static AnimationProceduralConfig config;
    return config;
}

std::string AnimationProceduralConfig::safeSegment(const std::string& value)
{
    std::string out;
    out.reserve(value.size());
    for (unsigned char c : value) {
        const bool keep = std::isalnum(c) != 0 || c == '_' || c == '-' || c == '.';
        out.push_back(keep ? (char)c : '_');
    }
    return out.empty() ? "unnamed" : out;
}

std::string AnimationProceduralConfig::pathFor(const std::string& avatar)
{
    return (std::filesystem::path(
                resolveAssetPath("config/animations/procedural")) /
            (safeSegment(avatar) + ".json")).string();
}

void AnimationProceduralConfig::load(const std::string& avatar, Entry& entry)
{
    entry.profile = AnimationProceduralProfile{};
    entry.profile.avatar = avatar;
    entry.write = 0;
    entry.loaded = true;

    const std::string path = pathFor(avatar);
    std::ifstream file(path);
    if (!file.is_open())
        return;

    try {
        json root = json::parse(file, nullptr, true, true);
        AnimationProceduralProfile profile;
        profile.version = root.value("version", 1);
        profile.avatar = root.value("avatar", avatar);
        if (root.contains("footIk") && root["footIk"].is_object()) {
            const json& j = root["footIk"];
            profile.footIk.enabled = readBool(j, "enabled", true);
            profile.footIk.footRadiusM =
                readFloat(j, "footRadius", 0.08f, 0.0f, 0.5f);
            profile.footIk.forwardBiasM =
                readFloat(j, "forwardBiasM", 0.06f, 0.0f, 0.5f);
            profile.footIk.maxBehindM =
                readFloat(j, "maxBehindM", 0.0f, 0.0f, 0.5f);
            profile.footIk.groundOffsetM =
                readFloat(j, "groundOffsetM", 0.0f, -0.05f, 0.2f);
            profile.footIk.maxHipAngleDeg =
                readFloat(j, "maxHipAngleDeg", 45.0f, 0.0f, 85.0f);
            profile.footIk.responseSeconds =
                readFloat(j, "responseSeconds", 0.08f, 0.0f, 1.0f);
        }
        if (root.contains("aim") && root["aim"].is_object()) {
            const json& j = root["aim"];
            profile.aim.enabled = readBool(j, "enabled", true);
            profile.aim.absoluteArms = readBool(j, "absoluteArms", true);
            profile.aim.armWeight = readFloat(j, "armWeight", 0.9f, 0.0f, 1.0f);
            profile.aim.headWeight = readFloat(j, "headWeight", 0.9f, 0.0f, 1.0f);
            profile.aim.torsoYawWeight =
                readFloat(j, "torsoYawWeight", 0.5f, 0.0f, 1.0f);
            profile.aim.torsoPitchWeight =
                readFloat(j, "torsoPitchWeight", 0.5f, 0.0f, 1.0f);
            profile.aim.headPitchLimitDeg =
                readFloat(j, "headPitchLimitDeg", 55.0f, 0.0f, 90.0f);
        }
        if (root.contains("gait") && root["gait"].is_object()) {
            const json& j = root["gait"];
            profile.gait.enabled = readBool(j, "enabled", true);
            profile.gait.weight = readFloat(j, "weight", 1.0f, 0.0f, 1.0f);
            profile.gait.strideLengthM =
                readFloat(j, "strideLengthM", 1.1f, 0.2f, 3.0f);
            profile.gait.leadM = readFloat(j, "leadM", 0.05f, 0.0f, 0.6f);
            profile.gait.leadFraction =
                readFloat(j, "leadFraction", 0.20f, 0.0f, 0.6f);
            profile.gait.idleLeadFraction =
                readFloat(j, "idleLeadFraction", 0.20f, 0.0f, 0.6f);
            profile.gait.maxReachFraction =
                readFloat(j, "maxReachFraction", 0.55f, 0.35f, 0.8f);
            profile.gait.swingFraction =
                readFloat(j, "swingFraction", 0.35f, 0.1f, 0.9f);
            profile.gait.liftM = readFloat(j, "liftM", 0.14f, 0.0f, 0.6f);
            profile.gait.minSpeedMps =
                readFloat(j, "minSpeedMps", 0.15f, 0.0f, 2.0f);
        }
        if (root.contains("clearance") && root["clearance"].is_object()) {
            const json& j = root["clearance"];
            profile.clearance.enabled = readBool(j, "enabled", true);
            profile.clearance.minMuzzleClearanceM =
                readFloat(j, "minMuzzleClearanceM", 0.25f, 0.0f, 1.0f);
        }
        entry.profile = std::move(profile);
        entry.write = fileWriteStamp(path);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Important,
            "anim.proc.loaded", avatar,
            "procedural/IK profile loaded", 0,
            {{"avatar", avatar}, {"path", path},
             {"foot_ik", entry.profile.footIk.enabled},
             {"aim", entry.profile.aim.enabled},
             {"clearance", entry.profile.clearance.enabled}});
    } catch (const std::exception& e) {
        entry.profile = AnimationProceduralProfile{};
        entry.profile.avatar = avatar;
        entry.write = fileWriteStamp(path);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Animation, StructuredLevel::Errors,
            "anim.proc.rejected", avatar,
            "procedural/IK profile rejected; defaults used", 0,
            {{"avatar", avatar}, {"path", path}, {"reason", e.what()}});
    }
}

const AnimationProceduralProfile& AnimationProceduralConfig::forAvatar(
    const std::string& avatar)
{
    if (mPreview != nullptr && mPreview->avatar == avatar)
        return *mPreview;

    const std::uint64_t now = nowMs();
    const bool poll = mLastPollMs == 0 || now - mLastPollMs >= 100;
    if (poll)
        mLastPollMs = now;

    auto it = mEntries.find(avatar);
    if (it == mEntries.end()) {
        Entry entry;
        load(avatar, entry);
        it = mEntries.emplace(avatar, std::move(entry)).first;
    } else if (poll) {
        const std::uint64_t write = fileWriteStamp(pathFor(avatar));
        if (write != it->second.write)
            load(avatar, it->second);
    }
    return it->second.profile;
}

bool AnimationProceduralConfig::save(const AnimationProceduralProfile& profile,
                                     std::string* error)
{
    if (profile.avatar.empty()) {
        if (error) *error = "avatar is required";
        return false;
    }
    const std::string path = pathFor(profile.avatar);
    std::error_code ec;
    std::filesystem::create_directories(
        std::filesystem::path(path).parent_path(), ec);

    json root;
    root["version"] = 1;
    root["avatar"] = profile.avatar;
    root["footIk"] = {
        {"enabled", profile.footIk.enabled},
        {"footRadius", profile.footIk.footRadiusM},
        {"forwardBiasM", profile.footIk.forwardBiasM},
        {"maxBehindM", profile.footIk.maxBehindM},
        {"groundOffsetM", profile.footIk.groundOffsetM},
        {"maxHipAngleDeg", profile.footIk.maxHipAngleDeg},
        {"responseSeconds", profile.footIk.responseSeconds}};
    root["aim"] = {
        {"enabled", profile.aim.enabled},
        {"absoluteArms", profile.aim.absoluteArms},
        {"armWeight", profile.aim.armWeight},
        {"headWeight", profile.aim.headWeight},
        {"torsoYawWeight", profile.aim.torsoYawWeight},
        {"torsoPitchWeight", profile.aim.torsoPitchWeight},
        {"headPitchLimitDeg", profile.aim.headPitchLimitDeg}};
    root["gait"] = {
        {"enabled", profile.gait.enabled},
        {"weight", profile.gait.weight},
        {"strideLengthM", profile.gait.strideLengthM},
        {"leadM", profile.gait.leadM},
        {"leadFraction", profile.gait.leadFraction},
        {"idleLeadFraction", profile.gait.idleLeadFraction},
        {"maxReachFraction", profile.gait.maxReachFraction},
        {"swingFraction", profile.gait.swingFraction},
        {"liftM", profile.gait.liftM},
        {"minSpeedMps", profile.gait.minSpeedMps}};
    root["clearance"] = {
        {"enabled", profile.clearance.enabled},
        {"minMuzzleClearanceM", profile.clearance.minMuzzleClearanceM}};

    const std::string tmp = path + ".tmp";
    {
        std::ofstream file(tmp, std::ios::trunc);
        if (!file.is_open()) {
            if (error) *error = "cannot open " + tmp;
            return false;
        }
        file << root.dump(2) << '\n';
        file.flush();
        if (!file.good()) {
            if (error) *error = "write failed " + tmp;
            return false;
        }
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(tmp, path, ec);
        if (ec) {
            if (error) *error = "rename failed " + path + ": " + ec.message();
            return false;
        }
    }

    Entry entry;
    entry.profile = profile;
    entry.write = fileWriteStamp(path);
    entry.loaded = true;
    mEntries.insert_or_assign(profile.avatar, std::move(entry));
    return true;
}

void AnimationProceduralConfig::invalidate(const std::string& avatar)
{
    mEntries.erase(avatar);
}
