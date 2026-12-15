#include "render/camera-world-occlusion.h"

#include "utils/json-comments.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

namespace CameraWorldOcclusion
{
namespace
{
constexpr const char* kConfigPath = "config/cameras/camera-world-occlusion.json";

struct Config
{
    bool enabled = true;
    float proximityDistanceMeters = 0.75f;
    float obstructionDistanceMeters = 0.45f;
    float minimumOpacity = 0.0f;
    float maximumOpacity = 1.0f;
    float fadeInSeconds = 0.08f;
    float fadeOutSeconds = 0.20f;
    bool floor = true;
    bool walls = true;
    bool ceiling = true;
    bool other = true;
    bool distanceReductionFallback = false;
    bool valid = false;
};

struct Runtime
{
    Config config;
    std::filesystem::file_time_type lastWrite{};
    bool loaded = false;
    bool active = false;
    glm::vec3 camera{0.0f};
    glm::vec3 targets[2]{};
    int targetCount = 0;
    float strength = 0.0f;
};

Runtime& runtime()
{
    static Runtime state;
    return state;
}

float unit(nlohmann::json const& object, const char* key, float fallback,
           float minimum, float maximum)
{
    if (!object.contains(key) || !object[key].is_number())
        return fallback;
    const float value = object[key].get<float>();
    return std::isfinite(value) ? std::clamp(value, minimum, maximum)
                                : fallback;
}

bool flag(nlohmann::json const& object, const char* key, bool fallback)
{
    return object.contains(key) && object[key].is_boolean()
        ? object[key].get<bool>() : fallback;
}

bool loadConfig(Config& out)
{
    std::ifstream file(kConfigPath);
    if (!file)
        return false;
    try
    {
        const nlohmann::json root = parseJsonConfig(file);
        if (!root.is_object())
            return false;
        Config next;
        next.enabled = flag(root, "enabled", next.enabled);
        next.proximityDistanceMeters = unit(
            root, "proximityFadeDistanceMeters",
            next.proximityDistanceMeters, 0.0f, 20.0f);
        next.obstructionDistanceMeters = unit(
            root, "obstructionFadeDistanceMeters",
            next.obstructionDistanceMeters, 0.0f, 20.0f);
        next.minimumOpacity = unit(
            root, "minimumOpacity", next.minimumOpacity, 0.0f, 1.0f);
        next.maximumOpacity = unit(
            root, "maximumOpacity", next.maximumOpacity, 0.0f, 1.0f);
        if (next.maximumOpacity < next.minimumOpacity)
            std::swap(next.maximumOpacity, next.minimumOpacity);
        next.fadeInSeconds = unit(
            root, "fadeInSeconds", next.fadeInSeconds, 0.0f, 5.0f);
        next.fadeOutSeconds = unit(
            root, "fadeOutSeconds", next.fadeOutSeconds, 0.0f, 5.0f);
        if (root.contains("affectedGeometryCategories") &&
            root["affectedGeometryCategories"].is_object())
        {
            const auto& categories = root["affectedGeometryCategories"];
            next.floor = flag(categories, "floor", next.floor);
            next.walls = flag(categories, "walls", next.walls);
            next.ceiling = flag(categories, "ceiling", next.ceiling);
            next.other = flag(categories, "other", next.other);
        }
        if (root.contains("cameraDistanceReductionFallback") &&
            root["cameraDistanceReductionFallback"].is_object())
        {
            next.distanceReductionFallback = flag(
                root["cameraDistanceReductionFallback"], "enabled",
                next.distanceReductionFallback);
        }
        next.valid = true;
        out = next;
        return true;
    }
    catch (...)
    {
        // Malformed JSON keeps the last known-good presentation configuration.
        return false;
    }
}

int categoryMask(const Config& config)
{
    int mask = 0;
    if (config.floor) mask |= 1;
    if (config.walls) mask |= 2;
    if (config.ceiling) mask |= 4;
    if (config.other) mask |= 8;
    return mask;
}
} // namespace

const char* configPath()
{
    return kConfigPath;
}

void setTargets(const glm::vec3& camera, const glm::vec3& car,
                const glm::vec3& ball, bool hasBall, bool active)
{
    Runtime& state = runtime();
    state.active = active;
    state.camera = camera;
    state.targets[0] = car;
    state.targetCount = active ? 1 : 0;
    if (active && hasBall)
    {
        state.targets[1] = ball;
        state.targetCount = 2;
    }
}

void clearTargets()
{
    Runtime& state = runtime();
    state.active = false;
    state.targetCount = 0;
}

void update(float dt)
{
    Runtime& state = runtime();
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(kConfigPath, ec);
    if (!state.loaded || ec || writeTime != state.lastWrite)
    {
        Config loaded;
        if (loadConfig(loaded))
        {
            state.config = loaded;
            state.loaded = true;
            state.lastWrite = writeTime;
        }
        else if (!state.loaded)
        {
            state.config = Config{};
        }
    }

    const bool shouldFade = state.active && state.config.enabled &&
                            state.targetCount > 0;
    const float step = dt / std::max(0.0001f, shouldFade
        ? state.config.fadeInSeconds : state.config.fadeOutSeconds);
    if (shouldFade)
        state.strength = std::min(1.0f, state.strength + step);
    else
        state.strength = std::max(0.0f, state.strength - step);
}

const FrameState& frame()
{
    Runtime& state = runtime();
    static FrameState out;
    out.enabled = state.config.enabled && state.config.valid &&
                  state.targetCount > 0 && state.strength > 0.001f;
    out.strength = state.strength;
    out.obstructionDistanceMeters = state.config.obstructionDistanceMeters;
    out.proximityDistanceMeters = state.config.proximityDistanceMeters;
    out.minimumOpacity = state.config.minimumOpacity;
    out.maximumOpacity = state.config.maximumOpacity;
    out.categoryMask = categoryMask(state.config);
    out.camera = state.camera;
    out.targetCount = state.targetCount;
    out.targets[0] = state.targets[0];
    out.targets[1] = state.targets[1];
    return out;
}
}
