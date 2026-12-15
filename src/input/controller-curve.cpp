#include "input/controller-curve.h"

#include "audio/audio-map.h"
#include "debug/structured-log.h"
#include "utils/json-comments.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace {

constexpr const char* kChannels[] = {
    "throttle", "brake", "steer", "pitch"};

float clampUnitCurve(std::vector<std::pair<float, float>>& points)
{
    std::vector<std::pair<float, float>> clean;
    for (const auto& point : points) {
        if (!std::isfinite(point.first) || !std::isfinite(point.second))
            continue;
        clean.emplace_back(std::clamp(point.first, 0.0f, 1.0f),
                           std::clamp(point.second, 0.0f, 1.0f));
    }
    if (clean.empty()) {
        points = {{0.0f, 0.0f}, {1.0f, 1.0f}};
        return 0.0f;
    }
    std::sort(clean.begin(), clean.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    // Keep first/last anchors coherent with the [0,1] domain.
    if (clean.front().first > 0.0f)
        clean.insert(clean.begin(), {0.0f, clean.front().second});
    if (clean.back().first < 1.0f)
        clean.push_back({1.0f, clean.back().second});
    points = std::move(clean);
    return 0.0f;
}

void addChannelFields(nlohmann::json& out,
                      const ControllerCurveChannelConfig& config)
{
    out = {
        {"lower_deadzone", config.lowerDeadzone},
        {"upper_saturation", config.upperSaturation},
        {"sensitivity", config.sensitivity},
        {"release_snap", config.releaseSnap},
        {"response_curve", config.responseCurve}};
}

ControllerCurveChannelConfig applyChannelJson(
    const std::string& key, const nlohmann::json& node,
    const ControllerCurveChannelConfig& fallback)
{
    ControllerCurveChannelConfig out = fallback;
    if (!node.is_object())
        return out;
    auto readFloat = [&](const char* name, float current, float minValue,
                         float maxValue) {
        if (!node.contains(name))
            return current;
        const nlohmann::json& value = node[name];
        if (!value.is_number())
            return current;
        const float parsed = value.get<float>();
        if (!std::isfinite(parsed))
            return current;
        return std::clamp(parsed, minValue, maxValue);
    };
    out.lowerDeadzone = readFloat("lowerDeadzone", out.lowerDeadzone, 0.0f, 0.95f);
    out.upperSaturation =
        readFloat("upperSaturation", out.upperSaturation, 0.01f, 1.0f);
    if (out.upperSaturation <= out.lowerDeadzone + 0.01f)
        out.upperSaturation =
            std::min(1.0f, out.lowerDeadzone + 0.01f);
    out.sensitivity = readFloat("sensitivity", out.sensitivity, 0.01f, 4.0f);
    out.releaseSnap = readFloat("releaseSnap", out.releaseSnap, 0.0f, 0.95f);
    if (out.releaseSnap >= out.upperSaturation - out.lowerDeadzone)
        out.releaseSnap = 0.0f;
    const char* curveKey = key == "analogAirRoll" ? "responseCurve"
                                                   : "responseCurve";
    if (node.contains(curveKey) && node[curveKey].is_array()) {
        std::vector<std::pair<float, float>> points;
        for (const auto& item : node[curveKey]) {
            if (!item.is_array() || item.size() < 2)
                continue;
            if (!item[0].is_number() || !item[1].is_number())
                continue;
            const float x = item[0].get<float>();
            const float y = item[1].get<float>();
            if (!std::isfinite(x) || !std::isfinite(y))
                continue;
            points.emplace_back(x, y);
        }
        if (!points.empty()) {
            out.responseCurve = std::move(points);
        }
    }
    // Legacy alias used by some authored configs.
    if (node.contains("curve") && node["curve"].is_array() &&
        !node.contains(curveKey)) {
        std::vector<std::pair<float, float>> points;
        for (const auto& item : node["curve"]) {
            if (!item.is_array() || item.size() < 2)
                continue;
            if (!item[0].is_number() || !item[1].is_number())
                continue;
            const float x = item[0].get<float>();
            const float y = item[1].get<float>();
            if (!std::isfinite(x) || !std::isfinite(y))
                continue;
            points.emplace_back(x, y);
        }
        if (!points.empty())
            out.responseCurve = std::move(points);
    }
    clampUnitCurve(out.responseCurve);
    return out;
}

} // namespace

ControllerCurveSystem& ControllerCurveSystem::instance()
{
    static ControllerCurveSystem system;
    return system;
}

bool ControllerCurveSystem::loadFromStream(std::istream& input, bool logEvent)
{
    nlohmann::json root;
    try {
        root = parseJsonConfig(input);
    } catch (const std::exception& e) {
        mLastLoadResult = std::string("invalid_json: ") + e.what();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Errors,
            "input.controller_curve.load_failed", "controller-curve",
            "controller curve config reload failed; keeping last known-good data",
            0,
            {{"path", mPath}, {"reason", mLastLoadResult},
             {"kept_revision", mRevision}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }
    if (!root.is_object()) {
        mLastLoadResult = "root_not_object";
        return false;
    }

    ControllerCurveProfile nextDefault;
    if (root.contains("default") && root["default"].is_object()) {
        const auto& def = root["default"];
        if (def.contains("throttle"))
            nextDefault.throttle = applyChannelJson(
                "throttle", def["throttle"], nextDefault.throttle);
        if (def.contains("brake"))
            nextDefault.brake = applyChannelJson(
                "brake", def["brake"], nextDefault.brake);
        if (def.contains("steer"))
            nextDefault.steer = applyChannelJson(
                "steer", def["steer"], nextDefault.steer);
        if (def.contains("pitch"))
            nextDefault.pitch = applyChannelJson(
                "pitch", def["pitch"], nextDefault.pitch);
        if (def.contains("analogAirRoll") &&
            def["analogAirRoll"].is_object()) {
            const auto& node = def["analogAirRoll"];
            nextDefault.analogAirRoll.enabled =
                node.value("enabled", nextDefault.analogAirRoll.enabled);
            nextDefault.analogAirRoll.sourceAxis =
                node.value("sourceAxis", nextDefault.analogAirRoll.sourceAxis);
            if (nextDefault.analogAirRoll.sourceAxis != "steer" &&
                nextDefault.analogAirRoll.sourceAxis != "pitch")
                nextDefault.analogAirRoll.sourceAxis =
                    nextDefault.analogAirRoll.sourceAxis == "pitch"
                        ? "pitch" : "steer";
            nextDefault.analogAirRoll.shape = applyChannelJson(
                "analogAirRoll", node, nextDefault.analogAirRoll.shape);
        }
    }
    // Backward-compatible flat channel keys at root level.
    for (const char* key : kChannels) {
        if (!root.contains(key) || !root[key].is_object())
            continue;
        if (std::string(key) == "throttle")
            nextDefault.throttle = applyChannelJson(
                key, root[key], nextDefault.throttle);
        else if (std::string(key) == "brake")
            nextDefault.brake = applyChannelJson(
                key, root[key], nextDefault.brake);
        else if (std::string(key) == "steer")
            nextDefault.steer = applyChannelJson(
                key, root[key], nextDefault.steer);
        else if (std::string(key) == "pitch")
            nextDefault.pitch = applyChannelJson(
                key, root[key], nextDefault.pitch);
    }

    std::unordered_map<std::string, PlayerOverride> nextOverrides;
    if (root.contains("players") && root["players"].is_object()) {
        for (auto it = root["players"].begin(); it != root["players"].end();
             ++it) {
            if (!it.value().is_object())
                continue;
            PlayerOverride overrideData;
            const auto& node = it.value();
            if (node.contains("throttle")) {
                overrideData.hasThrottle = true;
                overrideData.throttle = applyChannelJson(
                    "throttle", node["throttle"], nextDefault.throttle);
            }
            if (node.contains("brake")) {
                overrideData.hasBrake = true;
                overrideData.brake = applyChannelJson(
                    "brake", node["brake"], nextDefault.brake);
            }
            if (node.contains("steer")) {
                overrideData.hasSteer = true;
                overrideData.steer = applyChannelJson(
                    "steer", node["steer"], nextDefault.steer);
            }
            if (node.contains("pitch")) {
                overrideData.hasPitch = true;
                overrideData.pitch = applyChannelJson(
                    "pitch", node["pitch"], nextDefault.pitch);
            }
            if (node.contains("analogAirRoll") &&
                node["analogAirRoll"].is_object()) {
                overrideData.hasAnalogAirRoll = true;
                overrideData.analogAirRoll = nextDefault.analogAirRoll;
                const auto& ar = node["analogAirRoll"];
                overrideData.analogAirRoll.enabled =
                    ar.value("enabled", overrideData.analogAirRoll.enabled);
                overrideData.analogAirRoll.sourceAxis =
                    ar.value("sourceAxis",
                             overrideData.analogAirRoll.sourceAxis);
                if (overrideData.analogAirRoll.sourceAxis != "steer" &&
                    overrideData.analogAirRoll.sourceAxis != "pitch")
                    overrideData.analogAirRoll.sourceAxis = "steer";
                overrideData.analogAirRoll.shape = applyChannelJson(
                    "analogAirRoll", ar,
                    overrideData.analogAirRoll.shape);
            }
            nextOverrides[it.key()] = std::move(overrideData);
        }
    }

    mDefault = std::move(nextDefault);
    mOverrides = std::move(nextOverrides);
    mResolved.clear();
    ++mRevision;
    mLoaded = true;
    mLastLoadResult = "ok";
    if (logEvent) {
        nlohmann::json profiles = nlohmann::json::object();
        for (const auto& entry : mOverrides) {
            profiles[entry.first] = {
                {"throttle", entry.second.hasThrottle},
                {"brake", entry.second.hasBrake},
                {"steer", entry.second.hasSteer},
                {"pitch", entry.second.hasPitch},
                {"analogAirRoll", entry.second.hasAnalogAirRoll}};
        }
        nlohmann::json defaultJson = nlohmann::json::object();
        addChannelFields(defaultJson["throttle"], mDefault.throttle);
        addChannelFields(defaultJson["brake"], mDefault.brake);
        addChannelFields(defaultJson["steer"], mDefault.steer);
        addChannelFields(defaultJson["pitch"], mDefault.pitch);
        defaultJson["analogAirRoll"] = {
            {"enabled", mDefault.analogAirRoll.enabled},
            {"sourceAxis", mDefault.analogAirRoll.sourceAxis},
            {"lower_deadzone", mDefault.analogAirRoll.shape.lowerDeadzone},
            {"upper_saturation", mDefault.analogAirRoll.shape.upperSaturation},
            {"sensitivity", mDefault.analogAirRoll.shape.sensitivity},
            {"release_snap", mDefault.analogAirRoll.shape.releaseSnap},
            {"response_curve", mDefault.analogAirRoll.shape.responseCurve}};
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "input.controller_curve.loaded", "controller-curve",
            "controller curve profile loaded",
            0,
            {{"path", mPath}, {"revision", mRevision},
             {"default", defaultJson}, {"player_overrides", profiles}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    return true;
}

bool ControllerCurveSystem::reload()
{
    std::ifstream file(mPath);
    if (!file.is_open()) {
        mLastLoadResult = "missing";
        if (!mLoaded) {
            mLoaded = true;
            ++mRevision;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "input.controller_curve.loaded", "controller-curve",
                "controller curve config missing; using accepted defaults",
                0,
                {{"path", mPath}, {"revision", mRevision},
                 {"source", "built_in_defaults"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return false;
    }
    return loadFromStream(file, true);
}

bool ControllerCurveSystem::pollReload()
{
    std::error_code ec;
    const auto stamp = std::filesystem::last_write_time(mPath, ec);
    if (ec) {
        if (!mLoaded)
            reload();
        return false;
    }
    const long long now = static_cast<long long>(stamp.time_since_epoch().count());
    if (mLoaded && now == mLastWrite)
        return false;
    mLastWrite = now;
    return reload();
}

const ControllerCurveProfile& ControllerCurveSystem::profile(
    uint32_t playerId) const
{
    if (playerId != 0 && !mOverrides.empty()) {
        const std::string key = std::to_string(playerId);
        if (const auto it = mOverrides.find(key); it != mOverrides.end()) {
            if (const auto cached = mResolved.find(key);
                cached != mResolved.end())
                return cached->second;
            ControllerCurveProfile merged = mDefault;
            const PlayerOverride& over = it->second;
            if (over.hasThrottle) merged.throttle = over.throttle;
            if (over.hasBrake) merged.brake = over.brake;
            if (over.hasSteer) merged.steer = over.steer;
            if (over.hasPitch) merged.pitch = over.pitch;
            if (over.hasAnalogAirRoll)
                merged.analogAirRoll = over.analogAirRoll;
            return mResolved.emplace(key, std::move(merged)).first->second;
        }
    }
    return mDefault;
}

float ControllerCurveSystem::shapeTrigger(
    const ControllerCurveChannelConfig& config, float raw) const
{
    if (!std::isfinite(raw))
        return 0.0f;
    raw = std::clamp(raw, 0.0f, 1.0f);
    if (raw <= config.lowerDeadzone)
        return 0.0f;
    const float upper = std::clamp(
        std::max(config.upperSaturation, config.lowerDeadzone + 0.01f),
        config.lowerDeadzone + 0.01f, 1.0f);
    const float span = std::max(upper - config.lowerDeadzone, 0.01f);
    const float unit = std::clamp((raw - config.lowerDeadzone) / span,
                                  0.0f, 1.0f);
    if (unit <= config.releaseSnap)
        return 0.0f;
    // Shared numerical curve evaluator (presentation curve owner).
    float shaped = evaluatePresentationCurve(config.responseCurve, unit);
    shaped *= config.sensitivity;
    return std::isfinite(shaped) ? std::clamp(shaped, 0.0f, 1.0f) : 0.0f;
}

float ControllerCurveSystem::shapeSigned(
    const ControllerCurveChannelConfig& config, float raw) const
{
    if (!std::isfinite(raw))
        return 0.0f;
    raw = std::clamp(raw, -1.0f, 1.0f);
    const float magnitude = std::fabs(raw);
    if (magnitude <= config.lowerDeadzone)
        return 0.0f;
    const float upper = std::clamp(
        std::max(config.upperSaturation, config.lowerDeadzone + 0.01f),
        config.lowerDeadzone + 0.01f, 1.0f);
    const float span = std::max(upper - config.lowerDeadzone, 0.01f);
    const float unit = std::clamp((magnitude - config.lowerDeadzone) / span,
                                  0.0f, 1.0f);
    if (unit <= config.releaseSnap)
        return 0.0f;
    float shaped = evaluatePresentationCurve(config.responseCurve, unit);
    shaped *= config.sensitivity;
    if (!std::isfinite(shaped))
        return 0.0f;
    shaped = std::clamp(shaped, 0.0f, 1.0f);
    return std::copysign(shaped, raw);
}

float ControllerCurveSystem::shapeThrottle(uint32_t playerId, float raw) const
{
    return shapeTrigger(profile(playerId).throttle, raw);
}

float ControllerCurveSystem::shapeBrake(uint32_t playerId, float raw) const
{
    return shapeTrigger(profile(playerId).brake, raw);
}

float ControllerCurveSystem::shapeSteer(uint32_t playerId, float raw) const
{
    return shapeSigned(profile(playerId).steer, raw);
}

float ControllerCurveSystem::shapePitch(uint32_t playerId, float raw) const
{
    return shapeSigned(profile(playerId).pitch, raw);
}

float ControllerCurveSystem::shapeAnalogAirRoll(uint32_t playerId,
                                                float raw) const
{
    const ControllerAnalogAirRollConfig& config =
        profile(playerId).analogAirRoll;
    if (!config.enabled)
        return 0.0f;
    return shapeSigned(config.shape, raw);
}

void ControllerCurveSystem::logApplied(uint32_t playerId, const char* channel,
                                       float raw, float shaped,
                                       uint32_t tick) const
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Verbose,
        "input.controller_curve.applied", "player:" + std::to_string(playerId),
        "controller curve shaped a channel transition", tick,
        {{"player_id", playerId}, {"channel", channel}, {"raw", raw},
         {"shaped", shaped}, {"revision", mRevision},
         {"profile", playerId == 0 ? "default" : std::to_string(playerId)}},
        __FILE__, __LINE__, __FUNCTION__);
}
