// R-ENVIRONMENT-AUTHORING-PROOF-01: bind project-owned skybox settings.
#include "render/environment-runtime.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "gamemode/map-config.h"
#include "network/community-match-client.h"
#include "render/lighting-config.h"
#include "render/skybox.h"

namespace mimita::game::render {

namespace {

constexpr float kTwoPi = 6.283185307179586f;

float smoothstepf(float edge0, float edge1, float value)
{
    if (edge0 == edge1) return value < edge0 ? 0.0f : 1.0f;
    const float t = std::clamp((value - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

EnvironmentRuntime& EnvironmentRuntime::instance()
{
    static EnvironmentRuntime runtime;
    return runtime;
}

void EnvironmentRuntime::update(float dt)
{
    mLocalSeconds += std::max(0.0f, dt);

    MapConfigRegistry& registry = MapConfigRegistry::instance();
    // Reopening a map restarts the local preview at its authored start hour
    // instead of resuming an arbitrary accumulated phase.
    static std::string sLastMapId;
    if (registry.mapId() != sLastMapId) {
        sLastMapId = registry.mapId();
        mLocalSeconds = 0.0f;
    }
    static bool sWasPresent = false;
    const MapEnvironmentConfig& env = registry.environment();
    const LightingConfig& lighting = LightingConfig::instance();

    // Clock: any session that reports an authoritative server tick uses it, so
    // every client resolves the same phase. Local authoring/playtest uses
    // monotonic render time so a frozen editor world still previews the cycle.
    const uint32_t authoritativeTick =
        MimitaNet::CommunityMatchClient::instance().serverTick();
    const bool session = authoritativeTick != 0;
    const uint64_t tick = session
        ? (uint64_t)authoritativeTick
        : (uint64_t)(mLocalSeconds * 60.0f);

    if (!env.present) {
        sWasPresent = false;
        if (mOverrideApplied) {
            gSkybox.clearOverride();
            gSkybox.setAuthoredSettings(false, 0, 0, 1, 1, 0, 0);
            LightingConfig::instance().clearAuthoredOverride();
            mOverrideApplied = false;
            mAppliedHash = 0;
            mResolved = ResolvedEnvironment{};
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "env.runtime.applied", registry.mapId(),
                "authored map environment cleared; shipped values restored", tick,
                nlohmann::json{{"map", registry.mapId()},
                               {"authored", false},
                               {"revision", registry.revision()},
                               {"world_tick", tick}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return;
    }

    // First authored environment on this map starts at the authored start hour.
    if (!sWasPresent) {
        sWasPresent = true;
        mLocalSeconds = 0.0f;
    }

    ResolvedEnvironment resolved;
    resolved.authored = true;
    resolved.sessionClock = session;
    resolved.worldTick = tick;
    resolved.skyboxEnabled = env.skyboxEnabled;
    resolved.skyboxFolder = env.skyboxFolder;
    resolved.skyboxScaleX = env.skyboxScaleX;
    resolved.skyboxScaleY = env.skyboxScaleY;
    resolved.skyboxOffsetX = env.skyboxOffsetX;
    resolved.skyboxOffsetY = env.skyboxOffsetY;
    resolved.fogEnabled = env.fogEnabled;
    resolved.fogColor = env.fogColor;
    resolved.fogDensity = env.fogDensity;
    resolved.rainEnabled = env.rainEnabled;
    resolved.rainIntensity = env.rainIntensity;
    resolved.rainSpeed = env.rainSpeed;
    resolved.rainWindX = env.rainWindX;
    resolved.rainWindY = env.rainWindY;
    resolved.rainStreakLength = env.rainStreakLength;

    // Day/night: one deterministic phase for the shared tick. The sun travels
    // east to west; dayFactor blends night and day ambient intensity.
    float hour = 12.0f;
    float dayFactor = 1.0f;
    glm::vec3 authoredDir = lighting.lightDir();
    float authoredDiffuse = lighting.diffuseStrength();
    if (env.dayNightEnabled) {
        hour = mapEnvironmentTimeOfDay(env, tick);
        const float angle = (hour / 24.0f - 0.25f) * kTwoPi;
        const float elevation = std::sin(angle);
        const float cosElevation =
            std::sqrt(std::max(0.0f, 1.0f - elevation * elevation));
        const glm::vec3 sunPos(std::cos(angle) * cosElevation,
                               std::sin(angle) * cosElevation, elevation);
        authoredDir = glm::normalize(-sunPos);
        dayFactor = smoothstepf(-0.12f, 0.18f, elevation);
        authoredDiffuse *= 0.2f + 0.8f * dayFactor;
    }
    resolved.timeOfDay = hour;
    resolved.dayNightEnabled = env.dayNightEnabled;
    resolved.lightDir = authoredDir;
    resolved.diffuseStrength = authoredDiffuse;

    const float cycleIntensity = env.dayNightEnabled
        ? (env.nightIntensity + (env.dayIntensity - env.nightIntensity) * dayFactor)
        : 1.0f;
    const float ambientIntensity = env.ambientIntensity * cycleIntensity;
    resolved.ambientTint = env.ambientColor;
    resolved.ambientStrength = 0.72f * ambientIntensity;

    // Skybox: authored folder/enable wins; a missing folder falls back to the
    // shipped config and reports once.
    gSkybox.setAuthoredSettings(true, env.skyboxRotationSpeed,
                                 env.skyboxRainbowSpeed, env.skyboxScaleX,
                                 env.skyboxScaleY, env.skyboxOffsetX,
                                 env.skyboxOffsetY);
    bool skyboxOk = true;
    if (!env.skyboxEnabled) {
        gSkybox.setFolderOverride(env.skyboxFolder, false);
    } else if (!env.skyboxFolder.empty()) {
        skyboxOk = gSkybox.setFolderOverride(env.skyboxFolder, true);
    } else {
        gSkybox.clearOverride();
    }

    // Lighting/fog: publish the authored values through the existing config so
    // the world pass and the shadow pass resolve identical light.
    LightingConfigData data = lighting.data();
    data.ambientColor = env.ambientColor;
    data.ambientIntensity = ambientIntensity;
    data.lightDir = authoredDir;
    data.diffuseStrength = authoredDiffuse;
    data.fogEnabled = env.fogEnabled;
    data.fogColor = env.fogColor;
    data.fogDensity = env.fogDensity;
    if (env.fogDensityMode) {
        data.fogStartM = 0.0f;
        data.fogEndM = 0.0f;
    } else {
        data.fogStartM = env.fogStartM;
        data.fogEndM = env.fogEndM;
    }
    LightingConfig::instance().setAuthoredOverride(data);
    mOverrideApplied = true;
    mResolved = resolved;

    const uint64_t hash = mapEnvironmentHash(env);
    if (hash != mAppliedHash) {
        mAppliedHash = hash;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "env.runtime.applied", registry.mapId(),
            "resolved authored map environment", tick,
            nlohmann::json{
                {"map", registry.mapId()},
                {"authored", true},
                {"revision", registry.revision()},
                {"environment_hash", hash},
                {"session_clock", session},
                {"skybox_enabled", env.skyboxEnabled},
                {"skybox_folder", env.skyboxFolder},
                {"skybox_rotation_speed", env.skyboxRotationSpeed},
                {"skybox_rainbow_speed", env.skyboxRainbowSpeed},
                {"skybox_scale", {env.skyboxScaleX, env.skyboxScaleY}},
                {"skybox_offset", {env.skyboxOffsetX, env.skyboxOffsetY}},
                {"skybox_applied", skyboxOk},
                {"fog_enabled", env.fogEnabled},
                {"fog_color", {env.fogColor.r, env.fogColor.g, env.fogColor.b}},
                {"fog_start_m", data.fogStartM},
                {"fog_end_m", data.fogEndM},
                {"fog_density", data.fogDensity},
                {"fog_density_mode", env.fogDensityMode},
                {"rain_enabled", env.rainEnabled},
                {"rain_intensity", env.rainIntensity}, {"rain_speed", env.rainSpeed},
                {"rain_wind", {env.rainWindX, env.rainWindY}},
                {"rain_streak_length", env.rainStreakLength},
                {"ambient_color", {env.ambientColor.r, env.ambientColor.g,
                                   env.ambientColor.b}},
                {"ambient_intensity", ambientIntensity},
                {"ambient_strength", resolved.ambientStrength},
                {"daynight_enabled", env.dayNightEnabled},
                {"start_hour", env.startHour},
                {"cycle_seconds", env.cycleSeconds},
                {"world_tick", tick},
                {"time_of_day", hour},
                {"light_dir", {authoredDir.x, authoredDir.y, authoredDir.z}},
                {"diffuse_strength", authoredDiffuse}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    if (!skyboxOk) {
        static std::string sLastMissingFolder;
        if (sLastMissingFolder != env.skyboxFolder) {
            sLastMissingFolder = env.skyboxFolder;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Errors,
                "env.asset.missing", registry.mapId(),
                "authored skybox folder is unusable; shipped skybox kept", tick,
                nlohmann::json{{"map", registry.mapId()},
                               {"section", "skybox"},
                               {"reference", env.skyboxFolder},
                               {"fallback", "config/skybox.json"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    if (env.dayNightEnabled && tick >= mLastTimeEventTick + 60) {
        mLastTimeEventTick = tick;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "env.time.applied", registry.mapId(),
            "day/night cycle sampled from the shared world tick", tick,
            nlohmann::json{{"map", registry.mapId()},
                           {"revision", registry.revision()},
                           {"environment_hash", hash},
                           {"session_clock", session},
                           {"world_tick", tick},
                           {"time_of_day", hour},
                           {"day_factor", dayFactor},
                           {"ambient_strength", resolved.ambientStrength},
                           {"diffuse_strength", authoredDiffuse}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

} // namespace mimita::game::render
