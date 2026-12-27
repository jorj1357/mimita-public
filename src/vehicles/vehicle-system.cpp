// 2026-10-27

#include "physics/collision-primitives.h"
#include "physics/config.h"
#include "vehicles/vehicle-system.h"
#include "vehicles/rocketsim-backend.h"
#include "vehicles/rl-physics-owner.h"
#include "vehicles/rl-constants.h"
#include "rl_physics/rl_rocketgpu_simulation.h"
#include "perf/vehicle-ai-tick-profiler.h"

#include <nlohmann/json.hpp>
#include <RocketSim.h>
#include <rocketsim-build-identity.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <random>
#include <unordered_map>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>

#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "audio/audio.h"
#include "audio/audio-map.h"
#include "effects/effect-part.h"
#include "entities/player.h"
#include "game/resident-state-module.h"
#include "gamemode/arena-ball.h"
#include "gamemode/map-config.h"
#include "impact/destructible-world-config.h"
#include "input/gamepad-input.h"
#include "input/input-commands.h"
#include "input/input-router.h"
#include "interaction/interaction-system.h"
#include "network/multiplayer-context.h"
#include "camera.h"
#include "config/camera-config.h"
#include "perf/perf-spike.h"
#include "physics/movement/physics-collision.h"
#include "physics/physical-entity.h"
#include "physics/ray-utils.h"
#include "terminal/terminal-state.h"
#include "utils/json-comments.h"
#include "vehicles/vehicle-boost-pads.h"
#include "vehicles/vehicle-config.h"
#include "vehicles/vehicle-profile.h"
#include "vehicles/vehicle-audio.h"
#include "vehicles/vehicle-input-trace.h"
#include "vehicles/vehicle-test-driver.h"
#include "void-death/void-death.h"
#include "world/world.h"

#include "world/world-collision.h"
static bool vehiclePhysicsTraceEnabled() {
    return StructuredLogger::instance().shouldLog(
        StructuredCategory::Physics, StructuredLevel::Trace);
}

static bool isRocketLeaguePhysicsProfileId(const std::string& profileId) {
    return profileId == "rl_soccar_freeplay" || profileId == "rl_soccar";
}

namespace {
std::unordered_map<uint32_t, VehicleInputTraceTracker> gSolverInputTrace;

VehicleInput traceInputFromState(const VehicleState& state)
{
    VehicleInput input;
    input.throttle = state.throttle;
    input.brake = state.brake;
    input.steer = state.steer;
    input.clutch = state.clutch;
    input.handbrake = state.handbrake;
    input.boost = state.boostInput;
    input.jumpHeld = state.jumpHeld;
    input.powerslide = state.powerslide;
    input.pitch = state.pitchInput;
    input.yaw = state.yawInput;
    input.roll = state.rollInput;
    return input;
}

VehicleNativeControlSnapshot traceNativeControls(
    const rl_physics::CarState& state)
{
    VehicleNativeControlSnapshot out;
    out.throttle = state.lastControls.throttle;
    out.steer = state.lastControls.steer;
    out.pitch = state.lastControls.pitch;
    out.yaw = state.lastControls.yaw;
    out.roll = state.lastControls.roll;
    out.jump = state.lastControls.jump;
    out.boost = state.lastControls.boost;
    out.handbrake = state.lastControls.handbrake;
    return out;
}
} // namespace

namespace {

struct PresentationEffectRecipe {
    bool enabled = false;
    std::string gameplaySupport = "unconfigured";
    std::string kind = "one_shot";
    glm::vec3 color{1.0f, 1.0f, 1.0f};
    float scale = 0.34f;
    float lifetime = 0.24f;
    float opacity = 0.95f;
};

struct VehiclePresentationFxConfig {
    uint64_t revision = 0;
    std::unordered_map<std::string, PresentationEffectRecipe> effects;
    std::string flipShape = "sphere";
    glm::vec3 flipNormalColor{0.05f, 0.45f, 0.08f};
    glm::vec3 flipBallColor{0.0f, 1.0f, 0.0f};
    float flipRadius = 0.22f;
    float flipBallRadius = 0.30f;
    float flipOpacity = 0.90f;
    glm::vec3 flipPositionOffset{0.0f, 0.0f, 0.18f};
    PresentationCurve flipDecay{
        std::vector<std::pair<float, float>>{{0.0f, 0.35f}, {1.0f, 1.0f}}};
    float flipDecayReferenceSeconds = 1.25f;
    int flipAnimationDurationTicks = 90;
    float flipFadeDurationSeconds = 0.10f;
    int flipRefreshIntervalTicks = 4;
    std::string flipExpirationEffect = "flip.expired";
    std::string flipConsumptionEffect = "flip.consumed";
    std::string flipBallResetEffect = "flip.restored.ball";
    std::string flipAvailableSound = "flip.available";
    std::string flipExpiredSound = "flip.expired";
    std::string flipConsumedSound = "dodge";
    std::string flipBallResetSound = "flip.restored.ball";
};

glm::vec3 parsePresentationVec3(const nlohmann::json& node,
                               const glm::vec3& fallback)
{
    if (!node.is_array() || node.size() < 3)
        return fallback;
    return glm::vec3(node[0].get<float>(), node[1].get<float>(),
                     node[2].get<float>());
}

glm::vec3 parsePresentationColor(const nlohmann::json& node,
                                 const glm::vec3& fallback)
{
    if (!node.is_array() || node.size() < 3)
        return fallback;
    return glm::vec3(
        std::clamp(node[0].get<float>(), 0.0f, 1.0f),
        std::clamp(node[1].get<float>(), 0.0f, 1.0f),
        std::clamp(node[2].get<float>(), 0.0f, 1.0f));
}

PresentationCurve parsePresentationCurveNode(
    const nlohmann::json& node, const PresentationCurve& fallback)
{
    if (!node.is_object() || !node.contains("curve") ||
        !node["curve"].is_array())
        return fallback;
    std::vector<std::pair<float, float>> points;
    for (const auto& item : node["curve"]) {
        if (!item.is_array() || item.size() < 2)
            continue;
        points.emplace_back(item[0].get<float>(), item[1].get<float>());
    }
    if (points.empty())
        return fallback;
    std::sort(points.begin(), points.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    PresentationCurve curve;
    curve.points = std::move(points);
    return curve;
}

const VehiclePresentationFxConfig& vehiclePresentationFxConfig()
{
    static VehiclePresentationFxConfig config;
    static std::filesystem::file_time_type lastWrite{};
    static bool loaded = false;
    constexpr const char* kPath =
        "config/presentation/rocket-league-presentation.json";
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(kPath, ec);
    if (loaded && (ec || writeTime == lastWrite))
        return config;
    loaded = true;
    lastWrite = writeTime;
    std::ifstream file(kPath);
    if (!file.is_open())
        return config;
    try {
        const nlohmann::json root = parseJsonConfig(file);
        if (!root.is_object())
            return config;
        VehiclePresentationFxConfig next = config;
        if (root.contains("effects") && root["effects"].is_object()) {
            next.effects.clear();
            for (auto it = root["effects"].begin();
                 it != root["effects"].end(); ++it) {
                if (!it.value().is_object())
                    continue;
                const auto& node = it.value();
                PresentationEffectRecipe recipe;
                recipe.enabled = node.value("enabled", false);
                recipe.gameplaySupport =
                    node.value("gameplaySupport", std::string("unconfigured"));
                recipe.kind = node.value("kind", std::string("one_shot"));
                recipe.color = parsePresentationColor(
                    node.value("color", nlohmann::json::array()),
                    recipe.color);
                recipe.scale = std::clamp(
                    node.value("scale", recipe.scale), 0.01f, 5.0f);
                recipe.lifetime = std::clamp(
                    node.value("lifetime", recipe.lifetime), 0.02f, 10.0f);
                recipe.opacity = std::clamp(
                    node.value("opacity", recipe.opacity), 0.0f, 1.0f);
                next.effects[it.key()] = std::move(recipe);
            }
        }
        if (root.contains("flipIndicator") &&
            root["flipIndicator"].is_object()) {
            const auto& node = root["flipIndicator"];
            next.flipShape = node.value("shape", next.flipShape);
            next.flipNormalColor = parsePresentationColor(
                node.value("normalColor", nlohmann::json::array()),
                next.flipNormalColor);
            next.flipBallColor = parsePresentationColor(
                node.value("ballColor", nlohmann::json::array()),
                next.flipBallColor);
            next.flipRadius = std::clamp(
                node.value("radiusM", next.flipRadius), 0.01f, 2.0f);
            next.flipBallRadius = std::clamp(
                node.value("ballRadiusM", next.flipBallRadius), 0.01f, 2.0f);
            next.flipOpacity = std::clamp(
                node.value("opacity", next.flipOpacity), 0.0f, 1.0f);
            next.flipPositionOffset = parsePresentationVec3(
                node.value("positionOffsetM", nlohmann::json::array()),
                next.flipPositionOffset);
            if (node.contains("decayCurve"))
                next.flipDecay = parsePresentationCurveNode(
                    node["decayCurve"], next.flipDecay);
            next.flipDecayReferenceSeconds = std::clamp(
                node.value("visualDecayReferenceSeconds",
                           next.flipDecayReferenceSeconds),
                0.01f, 60.0f);
            next.flipAnimationDurationTicks = std::clamp(
                node.value("visualAnimationDurationTicks",
                           next.flipAnimationDurationTicks),
                1, 1200);
            next.flipFadeDurationSeconds = std::clamp(
                node.value("fadeDurationSeconds",
                           next.flipFadeDurationSeconds),
                0.01f, 5.0f);
            next.flipRefreshIntervalTicks = std::clamp(
                node.value("refreshIntervalTicks",
                           next.flipRefreshIntervalTicks),
                1, 120);
            next.flipExpirationEffect = node.value(
                "expirationEffect", next.flipExpirationEffect);
            next.flipConsumptionEffect = node.value(
                "consumptionEffect", next.flipConsumptionEffect);
            next.flipBallResetEffect = node.value(
                "ballResetEffect", next.flipBallResetEffect);
            if (node.contains("sounds") && node["sounds"].is_object()) {
                const auto& sounds = node["sounds"];
                next.flipAvailableSound = sounds.value(
                    "available", next.flipAvailableSound);
                next.flipExpiredSound = sounds.value(
                    "expired", next.flipExpiredSound);
                next.flipConsumedSound = sounds.value(
                    "consumed", next.flipConsumedSound);
                next.flipBallResetSound = sounds.value(
                    "ballReset", next.flipBallResetSound);
            }
        }
        ++next.revision;
        config = std::move(next);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "vehicle.presentation.fx_config", "rocket-league",
            "presentation effect and flip indicator recipe reloaded", 0,
            {{"revision", config.revision},
             {"effect_count", config.effects.size()},
             {"flip_shape", config.flipShape},
             {"flip_normal_color",
              {config.flipNormalColor.x, config.flipNormalColor.y,
               config.flipNormalColor.z}},
             {"flip_ball_color",
              {config.flipBallColor.x, config.flipBallColor.y,
               config.flipBallColor.z}},
             {"flip_radius_m", config.flipRadius},
             {"flip_ball_radius_m", config.flipBallRadius},
             {"flip_opacity", config.flipOpacity},
             {"flip_animation_duration_ticks",
              config.flipAnimationDurationTicks}},
            __FILE__, __LINE__, __func__);
    } catch (...) {
        // Preserve last known-good recipes.
    }
    return config;
}

} // namespace

// Presentation-only reducer over authoritative RocketGPU state. It never
// writes solver fields; it emits typed cues from state transitions so flip
// availability/restoration and boost edges are not reconstructed from timers.
static void spawnPresentationBurst(
    const glm::vec3& position, const glm::vec3& color, float scale,
    float lifetime, const char* label, float opacity = 0.95f)
{
    EffectPart* fx = EffectPartSystem::instance().spawnCustom(
        position, color, lifetime, label);
    if (!fx) return;
    fx->billboardText = false;
    fx->scale = scale;
    fx->endScale = scale * 1.5f;
    fx->halfSize = glm::vec3(std::max(scale * 0.5f, 0.05f));
    fx->alpha = opacity;
    fx->endAlpha = 0.0f;
    fx->useEndAlpha = true;
    fx->affectedByGravity = false;
}

static void emitRocketLeaguePresentationCue(
    VehicleState& state, const glm::vec3& position, const char* cue,
    float metric, uint64_t tick, const std::string* audioCue = nullptr)
{
    const std::string cueName(cue ? cue : "");
    const VehiclePresentationFxConfig& fxConfig =
        vehiclePresentationFxConfig();
    const auto found = fxConfig.effects.find(cueName);
    const bool configured = found != fxConfig.effects.end();
    const PresentationEffectRecipe* recipe =
        configured ? &found->second : nullptr;
    const bool enabled = !configured || recipe->enabled;
    if (!enabled ||
        (recipe && recipe->gameplaySupport == "unsupported_mechanic")) {
        return;
    }
    bool spawnFx = recipe != nullptr;
    glm::vec3 fxColor = recipe ? recipe->color : glm::vec3(1.0f);
    float fxScale = recipe ? recipe->scale : 0.34f;
    float fxLife = recipe ? recipe->lifetime : 0.24f;
    float fxOpacity = recipe ? recipe->opacity : 0.95f;
    if (!recipe && (cueName == "ball.contact"))
        fxColor = glm::vec3(1.0f, 0.65f, 0.2f);
    // Audio cooldown must not suppress visuals. Each recipe owns its cadence;
    // continuous cues refresh at a bounded rate and one-shots cannot spawn
    // twice in the same 10-tick window.
    const std::string soundCue =
        audioCue && !audioCue->empty() ? *audioCue : cueName;
    const bool acoustic =
        AudioCueMap::instance().play(soundCue.c_str(), position, metric);
    bool spawned = false;
    if (spawnFx) {
        static std::unordered_map<uint64_t, uint64_t> sLastEffectTick;
        const uint64_t key =
            (static_cast<uint64_t>(state.id) << 32) ^
            static_cast<uint64_t>(std::hash<std::string>{}(cueName));
        uint64_t& last = sLastEffectTick[key];
        const uint64_t replaceTicks =
            recipe->kind == "continuous" ? 15u : 10u;
        if (tick < last || tick - last >= replaceTicks) {
            last = tick;
            spawnPresentationBurst(position, fxColor, fxScale, fxLife,
                                   ("presentation_" + cueName).c_str(),
                                   fxOpacity);
            spawned = true;
        }
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Verbose,
        "vehicle.presentation.cue", std::to_string(state.id),
        std::string("authoritative presentation cue ") + cue, tick,
        {{"cue", cue}, {"metric", metric}, {"position",
          {position.x, position.y, position.z}},
         {"dodge_available", state.dodgeAvailable},
         {"supersonic", state.isSupersonic},
         {"grounded", state.wheelMask != 0},
         {"audio_played", acoustic},
         {"effect_spawned", spawned},
         {"recipe_configured", configured},
         {"recipe_revision", fxConfig.revision},
         {"gameplay_support", recipe ? recipe->gameplaySupport : "unconfigured"}},
        __FILE__, __LINE__, __func__);
}

static void spawnRocketLeagueFlipIndicator(
    VehicleState& state, const glm::vec3& position, uint64_t tick,
    bool grounded, bool available)
{
    const VehiclePresentationFxConfig& cfg = vehiclePresentationFxConfig();
    if (cfg.flipShape != "sphere")
        return;
    if (!available) return;
    const int refresh = std::max(1, cfg.flipRefreshIntervalTicks);
    if (static_cast<int>(tick % static_cast<uint64_t>(refresh)) != 0)
        return;
    const bool ballRestored = state.ballFlipRestored;
    const glm::vec3 color =
        ballRestored ? cfg.flipBallColor : cfg.flipNormalColor;
    const float baseRadius =
        ballRestored ? cfg.flipBallRadius : cfg.flipRadius;
    // Only an airborne authoritative remaining time drives decay. Grounded
    // availability is untimed and permanently full-strength; no visual timer
    // changes eligibility.
    const bool timed = !grounded && state.flipAvailableSeconds >= 0.0f;
    const float remaining = timed ? state.flipAvailableSeconds : 1.0f;
    const float decayT = timed
        ? std::clamp(remaining /
                         std::max(0.01f, cfg.flipDecayReferenceSeconds),
                     0.0f, 1.0f)
        : 1.0f;
    const float decay = timed
        ? evaluatePresentationCurve(cfg.flipDecay.points, decayT) : 1.0f;
    const float cycleTicks = static_cast<float>(
        std::max(1, cfg.flipAnimationDurationTicks));
    const float phase = 6.2831853f *
        std::fmod(static_cast<float>(tick), cycleTicks) / cycleTicks;
    const float pulse = 0.88f + 0.12f * std::sin(phase);
    const float radius = std::max(0.01f, baseRadius * decay * pulse);
    const float opacity = std::clamp(
        cfg.flipOpacity * (0.82f + 0.18f * pulse) *
            (timed ? std::max(0.25f, decay) : 1.0f),
        0.0f, 1.0f);
    spawnPresentationBurst(position + cfg.flipPositionOffset, color, radius,
                           cfg.flipFadeDurationSeconds,
                           ballRestored ? "presentation_flip_indicator_ball"
                                        : "presentation_flip_indicator",
                           opacity);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Verbose,
        "vehicle.flip.indicator.presentation", std::to_string(state.id),
        "flip indicator visual state from authoritative availability", tick,
        {{"vehicle_id", state.id},
         {"source", state.flipAvailabilitySource},
         {"ball_restored", ballRestored},
         {"timed", timed},
         {"remaining_seconds", timed
              ? nlohmann::json(state.flipAvailableSeconds)
              : nlohmann::json(nullptr)},
         {"decay", decay},
         {"radius_m", radius},
         {"opacity", opacity},
         {"color", {color.x, color.y, color.z}},
         {"animation_duration_ticks", cfg.flipAnimationDurationTicks},
         {"fade_duration_seconds", cfg.flipFadeDurationSeconds},
         {"recipe_revision", cfg.revision},
         {"authoritative_eligibility_changed", false}},
        __FILE__, __LINE__, __func__);
}

// Expose the authoritative flip window to presentation. The 1.25 s ceiling is
// the same solver condition that computes dodgeAvailable; no presentation
// timer can extend or shorten eligibility. Grounded availability is untimed
// (-1 seconds). Leaving a surface without jumping is distinct from jump-derived
// availability, and a rising airborne availability is ball restoration.
static void publishRocketLeagueFlipAvailability(
    VehicleState& state, uint64_t tick, bool grounded, bool available,
    bool hasJumped, float airTimeSinceJump)
{
    int source = 0;
    float remaining = -1.0f;
    if (available)
    {
        if (grounded)
        {
            source = 1; // ground
        }
        else
        {
            source = state.ballFlipRestored ? 4
                : (hasJumped ? 3 : 2); // ball / jump / leaving_surface
            remaining = std::max(0.0f, 1.25f - airTimeSinceJump);
        }
    }
    const int previousSource = state.flipAvailabilitySource;
    const float previousRemaining = state.flipAvailableSeconds;
    const bool changed = source != previousSource ||
        (source != 0 && source != 1 &&
         std::fabs(remaining - previousRemaining) >= 0.10f);
    state.flipAvailabilitySource = source;
    state.flipAvailableSeconds = remaining;
    if (!changed && state.flipAvailabilityEventTick != 0)
        return;
    state.flipAvailabilityEventTick = 1;
    static const char* kSources[] = {
        "none", "ground", "leaving_surface", "jump", "ball"};
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.flip.availability", std::to_string(state.id),
        "solver-owned flip availability exposed to presentation",
        static_cast<uint32_t>(tick),
        {{"vehicle_id", state.id},
         {"available", available},
         {"source", kSources[std::clamp(source, 0, 4)]},
         {"remaining_seconds", remaining >= 0.0f
              ? nlohmann::json(remaining) : nlohmann::json(nullptr)},
         {"air_time_since_jump", airTimeSinceJump},
         {"grounded", grounded},
         {"authoritative", true}},
        __FILE__, __LINE__, __FUNCTION__);
}

// Authoritative server-mirror clients receive replicated VehicleState fields
// instead of a local CarState. This reducer consumes those replicated booleans
// so connected clients still get jump/dodge/flip/boost/land cues.
static void reduceRocketLeaguePresentationEventsMirror(
    VehicleState& state, const glm::vec3& position, uint64_t tick)
{
    if (!state.presentationEnabled || !state.localDriver) return;
    const bool grounded = state.wheelMask != 0;
    const float speed = glm::length(state.originVelocity);
    if (!state.presentationInitialised) {
        state.presentationInitialised = true;
        state.prevJumped = state.hasJumped;
        state.prevDoubleJumped = state.jumpCount >= 2;
        state.prevIsFlipping = state.isFlipping;
        state.prevDodgeAvailable = grounded ||
            (!state.hasFlipped && state.jumpCount < 2 &&
             state.airTimeSinceJump < 1.25f);
        state.prevBoosting = state.boostActive;
        state.prevGrounded = grounded;
        state.prevVelocityZ = state.originVelocity.z;
        return;
    }
    if (state.hasJumped && !state.prevJumped)
        emitRocketLeaguePresentationCue(state, position, "jump", speed, tick);
    if (state.jumpCount >= 2 && !state.prevDoubleJumped)
        emitRocketLeaguePresentationCue(
            state, position, "double_jump", speed, tick);
    if (state.isFlipping && !state.prevIsFlipping)
        emitRocketLeaguePresentationCue(state, position, "dodge", speed, tick);
    const bool dodgeAvailable = grounded ||
        (!state.hasFlipped && state.jumpCount < 2 &&
         state.airTimeSinceJump < 1.25f);
    publishRocketLeagueFlipAvailability(
        state, tick, grounded, dodgeAvailable, state.hasJumped,
        state.airTimeSinceJump);
    const VehiclePresentationFxConfig& flipCfg =
        vehiclePresentationFxConfig();
    if (dodgeAvailable && !state.prevDodgeAvailable) {
        if (!grounded) state.ballFlipRestored = true;
        emitRocketLeaguePresentationCue(
            state, position, grounded ? "flip.restored.ground"
                                      : "flip.restored.ball", speed, tick,
            grounded ? nullptr : &flipCfg.flipBallResetSound);
        emitRocketLeaguePresentationCue(
            state, position, "flip.available", speed, tick,
            &flipCfg.flipAvailableSound);
    } else if (state.prevDodgeAvailable && !dodgeAvailable &&
               !grounded && !state.isFlipping && !state.hasFlipped &&
               state.jumpCount < 2) {
        emitRocketLeaguePresentationCue(
            state, position, flipCfg.flipExpirationEffect.c_str(), speed,
            tick, &flipCfg.flipExpiredSound);
    }
    if (state.boostActive && !state.prevBoosting)
        emitRocketLeaguePresentationCue(
            state, position, "boost.start", state.boostCharge, tick);
    if (!state.boostActive && state.prevBoosting) {
        emitRocketLeaguePresentationCue(
            state, position,
            state.boostCharge <= 0.001f ? "boost.empty" : "boost.stop",
            state.boostCharge, tick);
    }
    if (state.boostActive)
        emitRocketLeaguePresentationCue(
            state, position, "boost.loop", state.boostCharge, tick);
    if (grounded && !state.prevGrounded)
        emitRocketLeaguePresentationCue(
            state, position, "landing",
            std::max(0.0f, -state.prevVelocityZ), tick);
    if (state.powerslide && grounded)
        emitRocketLeaguePresentationCue(
            state, position, "powerslide.loop", 1.0f, tick);
    const bool supersonic = speed >= 22.0f;
    if (supersonic && !state.isSupersonic)
        emitRocketLeaguePresentationCue(
            state, position, "supersonic.start", speed, tick);
    state.isSupersonic = supersonic;
    if (!dodgeAvailable) state.ballFlipRestored = false;
    spawnRocketLeagueFlipIndicator(state, position, tick, grounded,
                                   dodgeAvailable);
    state.prevJumped = state.hasJumped;
    state.prevDoubleJumped = state.jumpCount >= 2;
    state.prevIsFlipping = state.isFlipping;
    state.prevDodgeAvailable = dodgeAvailable;
    state.prevBoosting = state.boostActive;
    state.prevGrounded = grounded;
    state.prevVelocityZ = state.originVelocity.z;
}

static void reduceRocketLeaguePresentationEvents(
    VehicleState& state, const rl_physics::CarState& rs,
    const glm::vec3& position, uint64_t tick)
{
    if (!state.presentationEnabled || !state.localDriver) return;
    if (!state.presentationInitialised) {
        state.presentationInitialised = true;
        state.prevDodgeAvailable = rs.dodgeAvailable;
        state.prevIsFlipping = rs.isFlipping;
        state.prevBoosting = rs.isBoosting;
        state.prevGrounded = rs.isOnGround;
        state.prevJumped = rs.hasJumped;
        state.prevDoubleJumped = rs.hasDoubleJumped;
        state.prevVelocityZ = rs.body.velocity.z;
        state.prevChassisWorldContact = rs.worldContact;
        state.prevWheelContactMask = 0;
        for (int w = 0; w < 4; ++w)
            if (rs.wheelsWithContact[w])
                state.prevWheelContactMask |= static_cast<uint8_t>(1u << w);
        return;
    }
    const float speed = glm::length(state.originVelocity);
    const bool grounded = rs.isOnGround || state.wheelMask != 0;
    uint8_t wheelContactMask = 0;
    for (int w = 0; w < 4; ++w)
        if (rs.wheelsWithContact[w])
            wheelContactMask |= static_cast<uint8_t>(1u << w);
    publishRocketLeagueFlipAvailability(
        state, tick, grounded, rs.dodgeAvailable, rs.hasJumped,
        rs.airTimeSinceJump);
    if (rs.hasJumped && !state.prevJumped)
        emitRocketLeaguePresentationCue(state, position, "jump", speed, tick);
    if (rs.hasDoubleJumped && !state.prevDoubleJumped)
        emitRocketLeaguePresentationCue(
            state, position, "double_jump", speed, tick);
    if (rs.isFlipping && !state.prevIsFlipping)
        emitRocketLeaguePresentationCue(state, position, "dodge", speed, tick);

    const VehiclePresentationFxConfig& flipCfg =
        vehiclePresentationFxConfig();
    if (rs.dodgeAvailable && !state.prevDodgeAvailable) {
        if (!rs.isOnGround) {
            // Rising availability while airborne is the authoritative
            // ball-derived flip restoration (ordinary leaving ground keeps
            // availability true and is not a refresh).
            state.ballFlipRestored = true;
            emitRocketLeaguePresentationCue(
                state, position, flipCfg.flipBallResetEffect.c_str(), speed,
                tick, &flipCfg.flipBallResetSound);
        } else {
            emitRocketLeaguePresentationCue(
                state, position, "flip.restored.ground", speed, tick);
        }
        emitRocketLeaguePresentationCue(
            state, position, "flip.available", speed, tick,
            &flipCfg.flipAvailableSound);
    } else if (state.prevDodgeAvailable && !rs.dodgeAvailable) {
        const bool consumedByFlip = rs.isFlipping || rs.hasFlipped ||
            rs.hasDoubleJumped || rs.isJumping;
        if (consumedByFlip) {
            emitRocketLeaguePresentationCue(
                state, position, flipCfg.flipConsumptionEffect.c_str(),
                speed, tick, &flipCfg.flipConsumedSound);
        } else if (!rs.isOnGround) {
            emitRocketLeaguePresentationCue(
                state, position, flipCfg.flipExpirationEffect.c_str(), speed,
                tick, &flipCfg.flipExpiredSound);
        }
    }
    if ((wheelContactMask & ~state.prevWheelContactMask) != 0)
        emitRocketLeaguePresentationCue(
            state, position, "wheel.world.contact", speed, tick);
    if (rs.worldContact && !state.prevChassisWorldContact)
        emitRocketLeaguePresentationCue(
            state, position, "chassis.world.contact", speed, tick);

    if (rs.isBoosting && !state.prevBoosting)
        emitRocketLeaguePresentationCue(
            state, position, "boost.start", rs.boost, tick);
    if (!rs.isBoosting && state.prevBoosting) {
        emitRocketLeaguePresentationCue(
            state, position,
            rs.boost <= 0.001f ? "boost.empty" : "boost.stop",
            rs.boost, tick);
    }
    if (rs.isBoosting)
        emitRocketLeaguePresentationCue(
            state, position, "boost.loop", rs.boost, tick);
    if (rs.isSupersonic && !state.isSupersonic)
        emitRocketLeaguePresentationCue(
            state, position, "supersonic.start", speed, tick);
    if (rs.isOnGround && !state.prevGrounded) {
        const float impact = std::max(0.0f, -state.prevVelocityZ);
        emitRocketLeaguePresentationCue(
            state, position, "landing", impact, tick);
    }
    if (rs.handbrakeVal > 0.5f && grounded) {
        emitRocketLeaguePresentationCue(
            state, position, "powerslide.loop", rs.handbrakeVal, tick);
        emitRocketLeaguePresentationCue(
            state, position, "tire.skid", speed, tick);
    }
    if (rs.ballContact)
        emitRocketLeaguePresentationCue(
            state, position, "ball.contact", std::max(4.0f, speed), tick);
    if (rs.carContact)
        emitRocketLeaguePresentationCue(
            state, position, "car.contact", speed, tick);

    if (!rs.dodgeAvailable) state.ballFlipRestored = false;
    spawnRocketLeagueFlipIndicator(state, position, tick, grounded,
                                   rs.dodgeAvailable);
    state.prevDodgeAvailable = rs.dodgeAvailable;
    state.prevIsFlipping = rs.isFlipping;
    state.prevBoosting = rs.isBoosting;
    state.prevGrounded = rs.isOnGround;
    state.prevJumped = rs.hasJumped;
    state.prevDoubleJumped = rs.hasDoubleJumped;
    state.prevVelocityZ = rs.body.velocity.z;
    state.prevWheelContactMask = wheelContactMask;
    state.prevChassisWorldContact = rs.worldContact;
}

// Client-only: send one bounded car-ball contact request so the server applies
// the same hit. At most one request every two 120 Hz ticks; the server also
// dedupes against its own contact.
static void sendCarBallContactRequest(
    uint64_t tick, const glm::vec3& ballPosition,
    const glm::vec3& ballVelocityBefore, const glm::vec3& ballVelocityAfter,
    const glm::vec3& carPosition, const glm::vec3& carVelocity,
    const glm::vec3& contactPoint, const glm::vec3& normal)
{
    auto* mp = ::mimita::game::mpContextPtr();
    if (!mp || !mp->active)
        return;
    // R-RL-BALL-CORRECTION-01: the old two-tick gate dropped every second
    // contact impulse during a sustained push. Keep the 60 Hz request bound,
    // but accumulate the skipped deltas so no contact impulse is lost.
    static uint64_t sLastSentTick = 0;
    static glm::vec3 sPendingBefore(0.0f);
    static glm::vec3 sPendingDelta(0.0f);
    const glm::vec3 contactDelta = ballVelocityAfter - ballVelocityBefore;
    if (tick <= sLastSentTick + 1)
    {
        if (glm::length(sPendingDelta) <= 1e-6f)
            sPendingBefore = ballVelocityBefore;
        sPendingDelta += contactDelta;
        return;
    }
    glm::vec3 sendBefore = ballVelocityBefore;
    glm::vec3 sendAfter = ballVelocityAfter;
    if (glm::length(sPendingDelta) > 1e-6f)
    {
        sendBefore = sPendingBefore;
        sendAfter = sPendingBefore + sPendingDelta + contactDelta;
    }
    sPendingBefore = glm::vec3(0.0f);
    sPendingDelta = glm::vec3(0.0f);
    sLastSentTick = tick;
    char command[512];
    std::snprintf(
        command, sizeof(command),
        "va_ball_contact %llu %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f "
        "%.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f",
        static_cast<unsigned long long>(tick), ballPosition.x,
        ballPosition.y, ballPosition.z, sendBefore.x,
        sendBefore.y, sendBefore.z, sendAfter.x,
        sendAfter.y, sendAfter.z, carPosition.x, carPosition.y,
        carPosition.z, carVelocity.x, carVelocity.y, carVelocity.z,
        contactPoint.x, contactPoint.y, contactPoint.z, normal.x, normal.y,
        normal.z);
    MimitaNet::mpSendServerCommand(*mp, command);
}

// Live playtest overrides. Negative/zero clears the override and falls back to
// the hot-reloaded profile value. Commands live in vehicle-commands.cpp.
static float gVehicleStickyScaleOverride = -1.0f;
static float gVehicleDodgeMaxOverride = -1.0f;
static float gVehicleDodgePitchAccelOverride = -1.0f;
static float gVehicleDodgeRollAccelOverride = -1.0f;
static float gVehicleCancelDampingOverride = -1.0f;
static int gVehicleEdgeAssistOverride = -1;
static float gVehicleStickyWallOverride = -1.0f;

constexpr float kDefaultCancelDamping = 20.0f;

struct VehicleBoostFxConfig
{
    glm::vec3 color{1.0f, 1.0f, 1.0f};
    float alpha = 0.9f;
    float endAlpha = 0.0f;
    float scale = 0.45f;
    float halfSize = 0.22f;
    int spawnIntervalTicks = 2;
    float soundVolume = 0.9f;
};
VehicleBoostFxConfig gVehicleBoostFx;
std::filesystem::file_time_type gVehicleBoostFxWriteTime{};

void loadVehicleBoostFxConfig()
{
    constexpr const char* kPath = "config/effects/vehicle-boost.json";
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(kPath, ec);
    if (!ec && gVehicleBoostFxWriteTime == writeTime)
        return;
    std::ifstream file(kPath);
    if (!file.is_open())
        return;
    nlohmann::json root;
    try
    {
        file >> root;
    }
    catch (...)
    {
        return;
    }
    auto read = [&](const char* key, float fallback) {
        return root.contains(key) && root[key].is_number()
                   ? static_cast<float>(root[key].get<double>())
                   : fallback;
    };
    if (root.contains("color") && root["color"].is_array() &&
        root["color"].size() >= 3)
        gVehicleBoostFx.color = glm::vec3(
            static_cast<float>(root["color"][0].get<double>()),
            static_cast<float>(root["color"][1].get<double>()),
            static_cast<float>(root["color"][2].get<double>()));
    gVehicleBoostFx.alpha = read("alpha", gVehicleBoostFx.alpha);
    gVehicleBoostFx.endAlpha = read("endAlpha", gVehicleBoostFx.endAlpha);
    gVehicleBoostFx.scale = read("scale", gVehicleBoostFx.scale);
    gVehicleBoostFx.halfSize = read("halfSize", gVehicleBoostFx.halfSize);
    gVehicleBoostFx.soundVolume =
        read("soundVolume", gVehicleBoostFx.soundVolume);
    if (root.contains("spawnIntervalTicks") &&
        root["spawnIntervalTicks"].is_number_integer())
        gVehicleBoostFx.spawnIntervalTicks = std::max(
            1, root["spawnIntervalTicks"].get<int>());
    gVehicleBoostFxWriteTime = writeTime;
}

void setVehicleStickyScaleOverride(float scale)
{
    gVehicleStickyScaleOverride = scale;
}

float vehicleStickyScaleOverride()
{
    return gVehicleStickyScaleOverride;
}

void setVehicleDodgeMaxOverride(float radps)
{
    gVehicleDodgeMaxOverride = radps;
}

float vehicleDodgeMaxOverride()
{
    return gVehicleDodgeMaxOverride;
}

void setVehicleDodgeAccelOverride(float pitchAccel, float rollAccel)
{
    gVehicleDodgePitchAccelOverride = pitchAccel;
    gVehicleDodgeRollAccelOverride = rollAccel;
}

float vehicleDodgePitchAccelOverride()
{
    return gVehicleDodgePitchAccelOverride;
}

float vehicleDodgeRollAccelOverride()
{
    return gVehicleDodgeRollAccelOverride;
}

void setVehicleCancelDamping(float perSecond)
{
    gVehicleCancelDampingOverride = perSecond;
}

float vehicleCancelDamping()
{
    return gVehicleCancelDampingOverride >= 0.0f ? gVehicleCancelDampingOverride
                                                : kDefaultCancelDamping;
}

void setVehicleEdgeAssistOverride(int enabled)
{
    gVehicleEdgeAssistOverride = enabled;
}

int vehicleEdgeAssistOverride()
{
    return gVehicleEdgeAssistOverride;
}

void setVehicleStickyWallOverride(float scale)
{
    gVehicleStickyWallOverride = scale;
}

float vehicleStickyWallOverride()
{
    return gVehicleStickyWallOverride;
}

namespace {
void vehicleFeedbackSound(const char* name, const glm::vec3& position,
                          float volume);
EffectPart* vehicleFeedbackBurst(const glm::vec3& position,
                                 const glm::vec3& color, float scale,
                                 float lifetime, bool gravity,
                                 const char* label);
} // namespace

namespace {

constexpr float kPi = 3.14159265358979323846f;

// One owner for "is this logical vehicle action held?". The vehicle profile
// maps a logical action to an input-command action or a raw key/mouse name,
// and the pad publishes its own device mapping (config/input/gamepad.json).
// Nothing in the vehicle input path reads a global key directly, so a rebind
// in profile or pad config can never be shadowed by a hardcoded fallback.
bool profileBindingHeld(const VehicleProfile* profile, const char* logical)
{
    if (!profile)
        return false;
    const auto it = profile->bindings.find(logical);
    if (it == profile->bindings.end())
        return false;
    const std::string& binding = it->second;
    InputCommandSystem& commands = InputCommandSystem::instance();
    if (binding == "mouse_left")
        return InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT);
    if (binding == "mouse_right")
        return InputRouter::mouseDown(GLFW_MOUSE_BUTTON_RIGHT);
    if (binding == "key_left_shift")
        return commands.isKeyHeld(GLFW_KEY_LEFT_SHIFT);
    if (binding == "key_q")
        return commands.isKeyHeld(GLFW_KEY_Q);
    if (binding == "key_e")
        return commands.isKeyHeld(GLFW_KEY_E);
    if (binding == "key_space")
        return commands.isKeyHeld(GLFW_KEY_SPACE);
    if (binding == "key_left_control")
        return commands.isKeyHeld(GLFW_KEY_LEFT_CONTROL);
    return commands.getState(binding).held;
}

float groundedWheelZSpread(const VehicleState& state)
{
    float minZ = 1.0e9f;
    float maxZ = -1.0e9f;
    int count = 0;
    for (const VehicleWheelState& wheel : state.wheels)
    {
        if (!wheel.grounded)
            continue;
        minZ = std::min(minZ, wheel.contactPoint.z);
        maxZ = std::max(maxZ, wheel.contactPoint.z);
        ++count;
    }
    return count >= 2 ? maxZ - minZ : 0.0f;
}

nlohmann::json wheelContactRecords(const VehicleState& state)
{
    nlohmann::json wheels = nlohmann::json::array();
    for (size_t i = 0; i < state.wheels.size(); ++i)
    {
        const VehicleWheelState& wheel = state.wheels[i];
        nlohmann::json rays = nlohmann::json::array();
        for (int ray = 0; ray < VehicleWheelState::kContactRayCount; ++ray)
        {
            rays.push_back({
                {"index", ray},
                {"hit", wheel.raySampleHit[ray]},
                {"kind", VehicleWheelState::contactKindName(
                             wheel.raySampleKind[ray])},
                {"origin", {wheel.raySampleOrigin[ray].x,
                            wheel.raySampleOrigin[ray].y,
                            wheel.raySampleOrigin[ray].z}},
                {"direction", {wheel.rayDirection.x,
                               wheel.rayDirection.y,
                               wheel.rayDirection.z}},
                {"distance_m", wheel.raySampleDistance[ray]},
                {"max_distance_m", wheel.raySampleMaxDistance[ray]},
                {"hit_point", {wheel.raySampleHitPoint[ray].x,
                               wheel.raySampleHitPoint[ray].y,
                               wheel.raySampleHitPoint[ray].z}},
                {"normal", {wheel.raySampleNormal[ray].x,
                            wheel.raySampleNormal[ray].y,
                            wheel.raySampleNormal[ray].z}},
                {"triangle", wheel.raySampleTriangle[ray]},
                {"solid_id", wheel.raySampleSolidId[ray]},
            });
        }
        wheels.push_back({
            {"index", i},
            {"grounded", wheel.grounded},
            {"contact_kind", VehicleWheelState::contactKindName(wheel.rayKind)},
            {"ray_hit", wheel.rayHit},
            {"ray_origin", {wheel.rayOrigin.x, wheel.rayOrigin.y,
                            wheel.rayOrigin.z}},
            {"ray_direction", {wheel.rayDirection.x, wheel.rayDirection.y,
                               wheel.rayDirection.z}},
            {"ray_distance_m", wheel.rayDistance},
            {"ray_max_distance_m", wheel.rayMaxDistance},
            {"rays", rays},
            {"contact_point", {wheel.contactPoint.x, wheel.contactPoint.y,
                               wheel.contactPoint.z}},
            {"contact_normal", {wheel.contactNormal.x,
                                wheel.contactNormal.y,
                                wheel.contactNormal.z}},
            {"normal_world_z", wheel.contactNormal.z},
            {"compression_m", wheel.compression},
            {"suspension_length_m", wheel.suspensionLength},
            {"suspension_force_n", wheel.load},
            {"triangle_id", wheel.contactTriangleId},
            {"world_center", {wheel.worldCenter.x, wheel.worldCenter.y,
                              wheel.worldCenter.z}},
        });
    }
    return wheels;
}

bool groundedWheelSupportPlaneOk(const VehicleState& state)
{
    const int wheelCount = static_cast<int>(state.wheels.size());
    if (wheelCount <= 0)
        return false;
    glm::vec3 normalSum(0.0f);
    int grounded = 0;
    for (const VehicleWheelState& wheel : state.wheels)
    {
        if (!wheel.grounded)
            continue;
        normalSum += wheel.contactNormal;
        ++grounded;
    }
    if (grounded != wheelCount)
        return false;
    const float length = glm::length(normalSum);
    if (length < 1.0e-5f)
        return false;
    const glm::vec3 average = normalSum / length;
    for (const VehicleWheelState& wheel : state.wheels)
        if (glm::dot(wheel.contactNormal, average) < 0.985f)
            return false;
    return true;
}

// RocketSim treats three wheel contacts as on-ground. A wall landing often has
// only 2-3 wheels on the surface; requiring all four and a shared plane turned
// every wall contact into an "edge" and triggered the recovery flip.
bool groundedWheelWallSupport(const VehicleState& state, int minimumWheels = 2)
{
    const int wheelCount = static_cast<int>(state.wheels.size());
    if (wheelCount <= 0)
        return false;
    glm::vec3 normalSum(0.0f);
    int grounded = 0;
    for (const VehicleWheelState& wheel : state.wheels)
    {
        if (!wheel.grounded)
            continue;
        normalSum += wheel.contactNormal;
        ++grounded;
    }
    if (grounded < std::min(minimumWheels, wheelCount))
        return false;
    const float length = glm::length(normalSum);
    if (length < 1.0e-5f)
        return false;
    const glm::vec3 average = normalSum / length;
    if (average.z >= 0.70f)
        return false; // floor-like support already handled by the plane check
    for (const VehicleWheelState& wheel : state.wheels)
    {
        if (!wheel.grounded)
            continue;
        if (glm::dot(wheel.contactNormal, average) < 0.90f)
            return false;
    }
    return true;
}

const char* contactPartsLabel(int grounded, int wheelCount)
{
    if (grounded <= 0)
        return "chassis";
    return grounded == wheelCount ? "wheels" : "partial_wheels";
}

float wheelInertia(const VehicleWheelSpec& wheel);
float sampleTorque(const VehicleSpec& spec, float rpm);
float gearRatio(const VehicleSpec& spec, int gear);
int maxForwardGear(const VehicleSpec& spec);

void logVehicleWheelSpec(const VehicleState& state, const VehicleSpec& spec)
{
    nlohmann::json wheels = nlohmann::json::array();
    for (size_t i = 0; i < spec.wheels.size(); ++i)
    {
        const VehicleWheelSpec& wheel = spec.wheels[i];
        wheels.push_back({
            {"index", i},
            {"hub", {wheel.hub.x, wheel.hub.y, wheel.hub.z}},
            {"radius", wheel.radius},
            {"width", wheel.width},
            {"restLength", wheel.restLength},
            {"travel", wheel.travel},
            {"springRate", wheel.springRate},
            {"damperRate", wheel.damperRate},
            {"steer", wheel.steer},
            {"drive", wheel.drive},
            {"brake", wheel.brake},
        });
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.wheel.spec", std::to_string(state.id),
        "wheel geometry loaded from the vehicle template", 0,
        {{"vehicle_id", state.id},
         {"template", state.templateId},
         {"edit_file", "config/vehicles/" + state.templateId + ".json"},
         {"wheelSegments", spec.wheelSegments},
         {"wheels", wheels}},
        __FILE__, __LINE__, __func__);
}

void logVehicleTuning(const VehicleState& state, const VehicleSpec& spec)
{
    const float gravity = std::fabs(
        MimitaImpact::DestructibleWorldConfig::instance().objectGravity());
    const int wheelCount =
        std::max(1, static_cast<int>(spec.wheels.size()));
    const float staticLoad = spec.massKg * gravity /
                             static_cast<float>(wheelCount);
    float minSpring = 1.0e9f;
    float minTravel = 1.0e9f;
    float maxSpinInertia = 0.0f;
    float maxSpinVelocity = 0.0f;
    nlohmann::json wheels = nlohmann::json::array();
    for (size_t i = 0; i < spec.wheels.size(); ++i)
    {
        const VehicleWheelSpec& wheel = spec.wheels[i];
        minSpring = std::min(minSpring, wheel.springRate);
        minTravel = std::min(minTravel, wheel.travel);
        maxSpinInertia = std::max(maxSpinInertia,
                                  wheelInertia(wheel));
        maxSpinVelocity = std::max(maxSpinVelocity,
                                   wheel.maxSpinVelocity);
        wheels.push_back({
            {"index", i},
            {"unsprungMass", wheel.unsprungMass},
            {"spinInertia", wheelInertia(wheel)},
            {"maxSpinVelocity", wheel.maxSpinVelocity},
            {"camberDeg", wheel.camberDeg},
            {"toeDeg", wheel.toeDeg},
            {"casterDeg", wheel.casterDeg},
            {"springRate", wheel.springRate},
            {"damperRate", wheel.damperRate},
            {"travel", wheel.travel},
            {"antiRoll", wheel.antiRoll},
            {"antiRollDamping", wheel.antiRollDamping},
        });
    }
    const float staticCompression =
        minSpring > 0.0f ? staticLoad / minSpring : 1.0e9f;
    const float effectiveMu =
        spec.tire.mu *
        (1.0f - spec.tire.loadSensitivity *
                    (staticLoad - spec.tire.nominalLoad));

    float avgRadius = 0.0f;
    for (const VehicleWheelSpec& wheel : spec.wheels)
        avgRadius += wheel.radius;
    if (!spec.wheels.empty())
        avgRadius /= static_cast<float>(spec.wheels.size());
    const int topGear = maxForwardGear(spec);
    const float topTotalRatio =
        gearRatio(spec, topGear) * spec.gearbox.finalDrive;
    const float topWheelAngular =
        spec.engine.redlineRpm * 2.0f * kPi / 60.0f /
        std::max(std::fabs(topTotalRatio), 0.01f);
    const float estimatedTopKmh =
        topWheelAngular * avgRadius * 3.6f;
    const float firstTotalRatio =
        gearRatio(spec, 1) * spec.gearbox.finalDrive;
    const float launchRpm = std::max(spec.engine.idleRpm + 1000.0f, 2000.0f);
    const float launchTorque = sampleTorque(spec, launchRpm);
    const float launchForce =
        launchTorque * firstTotalRatio * 0.9f /
        std::max(avgRadius, 0.01f);
    const float estimated0to60 =
        16.667f / std::max(launchForce / spec.massKg, 0.01f);

    nlohmann::json warnings = nlohmann::json::array();
    if (staticCompression > minTravel * 0.75f)
        warnings.push_back("static compression exceeds 75% of travel");
    if (staticCompression >= minTravel)
        warnings.push_back("spring bottoms out at rest");
    if (effectiveMu < 0.4f)
        warnings.push_back("effective tire mu below 0.4 at static load");
    if (spec.maxSuspensionForce < staticLoad * 1.2f)
        warnings.push_back("maxSuspensionForce below 1.2x static load");
    if (spec.tire.nominalLoad <= 0.0f ||
        std::fabs(spec.tire.nominalLoad - staticLoad) > staticLoad * 0.35f)
        warnings.push_back("tire nominalLoad is far from static corner load");
    if (spec.targetZeroTo60Seconds > 0.0f &&
        std::fabs(estimated0to60 - spec.targetZeroTo60Seconds) >
            spec.targetZeroTo60Seconds * 0.15f)
        warnings.push_back("estimated 0-60 km/h misses speedTargets");
    if (spec.targetTopSpeedKmh > 0.0f &&
        std::fabs(estimatedTopKmh - spec.targetTopSpeedKmh) >
            spec.targetTopSpeedKmh * 0.10f)
        warnings.push_back("estimated top speed misses speedTargets");

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.tuning", std::to_string(state.id),
        "effective vehicle tuning loaded from the template", 0,
        {{"vehicle_id", state.id},
         {"template", state.templateId},
         {"edit_file", "config/vehicles/" + state.templateId + ".json"},
         {"massKg", spec.massKg},
         {"centerOfMass", {spec.centerOfMass.x, spec.centerOfMass.y,
                           spec.centerOfMass.z}},
         {"bodyFriction", spec.bodyFriction},
         {"bodyWallFriction", spec.bodyWallFriction},
         {"bodyRestitution", spec.bodyRestitution},
         {"reboundScale", spec.reboundScale},
         {"differential", {{"type", spec.differential.type},
                            {"preloadTorque", spec.differential.preloadTorque},
                            {"powerLock", spec.differential.powerLock},
                            {"coastLock", spec.differential.coastLock},
                            {"lockStrength", spec.differential.lockStrength},
                            {"biasRatio", spec.differential.biasRatio}}},
         {"steering", {{"maxAngleDeg", spec.steering.maxAngleDeg},
                        {"speedFalloff", spec.steering.speedFalloff},
                        {"directionSign", spec.steering.directionSign},
                        {"ackermann", spec.steering.ackermann}}},
         {"brakes", {{"maxTorque", spec.brakes.maxTorque},
                      {"handbrakeTorque", spec.brakes.handbrakeTorque},
                      {"handbrakeGripScale",
                       spec.brakes.handbrakeGripScale}}},
         {"coastDeceleration", spec.coastDeceleration},
         {"coastSpinDamping", spec.coastSpinDamping},
         {"linearDamping", spec.linearDamping},
         {"angularDamping", spec.angularDamping},
         {"maxAngularSpeed", spec.maxAngularSpeed},
         {"maxSuspensionForce", spec.maxSuspensionForce},
         {"bumpStopStiffness", spec.bumpStopStiffness},
         {"bumpStopDamping", spec.bumpStopDamping},
         {"antiRollForceScale", spec.antiRollForceScale},
         {"stabilityVerticalDamping", spec.stabilityVerticalDamping},
         {"stabilityAngularDamping", spec.stabilityAngularDamping},
         {"idleSettleSpeed", spec.idleSettleSpeed},
         {"speedTargets", {{"zeroTo60KmhSeconds",
                            spec.targetZeroTo60Seconds},
                           {"topSpeedKmh", spec.targetTopSpeedKmh}}},
         {"estimated", {{"zeroTo60KmhSeconds", estimated0to60},
                        {"topSpeedKmh", estimatedTopKmh},
                        {"firstTotalRatio", firstTotalRatio},
                        {"topTotalRatio", topTotalRatio},
                        {"launchTorqueNm", launchTorque},
                        {"launchForceN", launchForce}}},
         {"tire", {{"mu", spec.tire.mu},
                   {"loadSensitivity", spec.tire.loadSensitivity},
                   {"nominalLoad", spec.tire.nominalLoad},
                   {"peakSlipRatio", spec.tire.peakSlipRatio},
                   {"peakSlipAngle", spec.tire.peakSlipAngle},
                   {"lowSpeed", spec.tire.lowSpeed},
                   {"lowSpeedGrip", spec.tire.lowSpeedGrip},
                   {"rollingResistance", spec.tire.rollingResistance},
                   {"maxLoadScale", spec.tire.maxLoadScale}}},
         {"engine", {{"inertia", spec.engine.inertia},
                     {"idleRpm", spec.engine.idleRpm},
                     {"redlineRpm", spec.engine.redlineRpm},
                     {"frictionTorque", spec.engine.frictionTorque},
                     {"turboMaxBoost", spec.engine.turboMaxBoost}}},
         {"wheels", wheels}},
        __FILE__, __LINE__, __func__);

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics,
        warnings.empty() ? StructuredLevel::Important
                         : StructuredLevel::Errors,
        "vehicle.config.validation", std::to_string(state.id),
        warnings.empty() ? "vehicle tuning is coherent"
                         : "vehicle tuning has static-load warnings", 0,
        {{"vehicle_id", state.id},
         {"template", state.templateId},
         {"gravity", gravity},
         {"wheelCount", wheelCount},
         {"staticLoadPerWheel", staticLoad},
         {"staticCompression", staticCompression},
         {"travel", minTravel},
         {"staticCompressionRatio",
          minTravel > 0.0f ? staticCompression / minTravel : 0.0f},
         {"effectiveMu", effectiveMu},
         {"estimatedZeroTo60KmhSeconds", estimated0to60},
         {"estimatedTopSpeedKmh", estimatedTopKmh},
         {"targetZeroTo60KmhSeconds", spec.targetZeroTo60Seconds},
         {"targetTopSpeedKmh", spec.targetTopSpeedKmh},
         {"maxSpinInertia", maxSpinInertia},
         {"maxSpinVelocity", maxSpinVelocity},
         {"warnings", warnings}},
        __FILE__, __LINE__, __func__);
}

void vehicleFixedTick(float dt, const World& world)
{
    VehicleSystem::instance().update(dt, world);
}

// Cached broadphase ray query. The DDA path only sees chunked triangles, while
// large ground/floor triangles live in the world tree; a wheel must hit both.
bool raycastWorldCached(const World& world, const glm::vec3& origin,
                        const glm::vec3& direction, float maxDistance,
                        float& hitDistance, glm::vec3& hitNormal)
{
    static thread_local std::vector<int> candidates;
    candidates.clear();
    const glm::vec3 end = origin + direction * maxDistance;
    AABB box;
    box.min = glm::min(origin, end) - glm::vec3(0.05f);
    box.max = glm::max(origin, end) + glm::vec3(0.05f);
    appendChunkTrianglesForAABB(world, box, 0.0f, candidates, "vehicleWheel",
                                true);

    float nearest = maxDistance;
    bool found = false;
    for (int index : candidates)
    {
        if (index < 0 ||
            index >= static_cast<int>(world.collision().collisionMesh.triangles.size()))
            continue;
        const CollisionTriangle& triangle =
            world.collision().collisionMesh.triangles[index];
        float distance = 0.0f;
        if (!rayTriangle(origin, direction, triangle, distance))
            continue;
        if (distance < nearest)
        {
            nearest = distance;
            hitNormal = triangle.normal;
            found = true;
        }
    }
    if (found)
        hitDistance = nearest;
    return found;
}

bool raycastCandidates(const World& world, const glm::vec3& origin,
                       const glm::vec3& direction, float maxDistance,
                       const std::vector<int>& candidates,
                       float& hitDistance, glm::vec3& hitNormal,
                       int* hitTriangleId = nullptr)
{
    float nearest = maxDistance;
    bool found = false;
    int nearestId = -1;
    for (int index : candidates)
    {
        if (index < 0 ||
            index >= static_cast<int>(world.collision().collisionMesh.triangles.size()))
            continue;
        const CollisionTriangle& triangle =
            world.collision().collisionMesh.triangles[index];
        float distance = 0.0f;
        if (!rayTriangle(origin, direction, triangle, distance))
            continue;
        if (distance < nearest)
        {
            nearest = distance;
            hitNormal = triangle.normal;
            nearestId = index;
            found = true;
        }
    }
    if (found)
    {
        hitDistance = nearest;
        if (hitTriangleId)
            *hitTriangleId = nearestId;
    }
    return found;
}

float sampleTorque(const VehicleSpec& spec, float rpm)
{
    const auto& curve = spec.engine.torqueCurve;
    if (curve.empty())
        return 200.0f;
    if (rpm <= curve.front().x)
        return curve.front().y;
    if (rpm >= curve.back().x)
        return curve.back().y;
    for (size_t i = 1; i < curve.size(); ++i)
    {
        if (rpm > curve[i].x)
            continue;
        const float span = std::max(curve[i].x - curve[i - 1].x, 0.001f);
        const float t = (rpm - curve[i - 1].x) / span;
        return curve[i - 1].y + (curve[i].y - curve[i - 1].y) * t;
    }
    return curve.back().y;
}

int maxForwardGear(const VehicleSpec& spec)
{
    return spec.gearbox.ratios.size() >= 3
               ? static_cast<int>(spec.gearbox.ratios.size()) - 2
               : 6;
}

float gearRatio(const VehicleSpec& spec, int gear)
{
    if (spec.gearbox.ratios.empty())
        return 1.0f;
    if (gear < 0)
        return spec.gearbox.ratios.front();
    if (gear == 0)
        return 0.0f;
    const size_t index = std::min<size_t>(
        static_cast<size_t>(gear) + 1, spec.gearbox.ratios.size() - 1);
    return spec.gearbox.ratios[index];
}

int drivenWheelCount(const VehicleSpec& spec)
{
    int count = 0;
    for (const VehicleWheelSpec& wheel : spec.wheels)
        if (wheel.drive)
            ++count;
    if (count > 0)
        return count;
    for (const VehicleWheelSpec& wheel : spec.wheels)
        if (wheel.hub.x < 0.0f)
            ++count;
    return std::max(count, 1);
}

bool wheelIsDriven(const VehicleSpec& spec, const VehicleWheelSpec& wheel)
{
    bool anyExplicit = false;
    for (const VehicleWheelSpec& other : spec.wheels)
        if (other.drive)
        {
            anyExplicit = true;
            break;
        }
    return anyExplicit ? wheel.drive : wheel.hub.x < 0.0f;
}

float wheelInertia(const VehicleWheelSpec& wheel)
{
    if (wheel.spinInertia > 0.0f)
        return std::max(wheel.spinInertia, 0.01f);
    return std::max(0.5f * wheel.unsprungMass * wheel.radius * wheel.radius,
                    0.01f);
}

int bestSeatForCamera(const VehicleSpec& spec, const PhysicalEntity& entity,
                      const Camera& camera)
{
    if (spec.seats.empty())
        return -1;

    const glm::vec3 origin = camera.pos;
    glm::vec3 direction = camera.front;
    if (glm::dot(direction, direction) < 1e-6f)
        return 0;
    direction = glm::normalize(direction);

    float bestDistance = 6.0f;
    int bestSeat = -1;
    for (size_t i = 0; i < spec.seats.size(); ++i)
    {
        const glm::vec3 center = glm::vec3(
            entity.transform * glm::vec4(spec.seats[i].anchor, 1.0f));
        const float along = glm::dot(center - origin, direction);
        if (along < 0.0f || along > bestDistance)
            continue;
        const glm::vec3 closest = origin + direction * along;
        if (glm::length(center - closest) > 0.9f)
            continue;
        bestDistance = along;
        bestSeat = static_cast<int>(i);
    }
    return bestSeat >= 0 ? bestSeat : 0;
}

} // namespace

namespace {
void reapplyVehicleRenderShells();
}

bool vehicleRaycastWorld(const World& world, const glm::vec3& origin,
                         const glm::vec3& direction, float maxDistance,
                         float& hitDistance, glm::vec3& hitNormal)
{
    return raycastWorldCached(world, origin, direction, maxDistance,
                              hitDistance, hitNormal);
}

VehicleSystem& VehicleSystem::instance()
{
    static VehicleSystem system;
    return system;
}

bool VehicleSystem::loadConfig(const std::string& directory)
{
    loadVehicleBoostFxConfig();
    VehicleProfileRegistry::instance().loadDirectory("config/vehicle-profiles");
    const bool loaded = VehicleConfigRegistry::instance().loadDirectory(directory);
    if (loaded)
        reapplyVehicleRenderShells();
    return loaded;
}

bool VehicleSystem::pollReload()
{
    loadVehicleBoostFxConfig();
    const bool profilesChanged =
        VehicleProfileRegistry::instance().pollReload();
    const bool templatesChanged =
        VehicleConfigRegistry::instance().pollReload();
    if (templatesChanged)
        reapplyVehicleRenderShells();
    return profilesChanged || templatesChanged;
}

void VehicleSystem::setActiveProfile(const std::string& profileId)
{
    if (mActiveProfileId == profileId)
        return;
    // An empty id from a mode that did not name a profile must not wipe the
    // active one: doing so removed every vehicle's profile and silently
    // disabled all key bindings (client run 20261127_042504: local vehicle
    // profile "", walkforward held true, throttle 0).
    if (profileId.empty() && !mActiveProfileId.empty())
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "vehicle.profile.empty_ignored", mActiveProfileId,
            "empty profile id ignored; keeping the active profile", 0,
            {{"active_profile", mActiveProfileId}});
        return;
    }
    mActiveProfileId = profileId;
    for (VehicleState& state : mVehicles)
        state.profileId = profileId;
    // The profile owns the default for the enter/exit prompt and the manual
    // seat-enter policy; the console vehicle_exit_prompt command still
    // overrides the prompt for the session.
    if (VehicleProfileRegistry::ProfilePtr profile =
            VehicleProfileRegistry::instance().find(profileId)) {
        mExitPrompt = profile->exitPrompt;
        mManualSeatEnter = profile->manualSeatEnter;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "vehicle.seat.policy", mActiveProfileId,
        "effective local seat policy after profile apply", 0,
        {{"profile", mActiveProfileId},
         {"manual_seat_enter", mManualSeatEnter ? 1 : 0},
         {"exit_prompt", mExitPrompt ? 1 : 0},
         {"manual_exit_allowed", 1},
         {"blocked", 0}});
}

VehicleProfileRegistry::ProfilePtr VehicleSystem::profileFor(
    const VehicleState& state) const
{
    if (!state.profileId.empty())
    {
        if (VehicleProfileRegistry::ProfilePtr found =
                VehicleProfileRegistry::instance().find(state.profileId))
            return found;
    }
    if (!mActiveProfileId.empty())
    {
        if (VehicleProfileRegistry::ProfilePtr found =
                VehicleProfileRegistry::instance().find(mActiveProfileId))
            return found;
    }
    // Last resort so a client that never learned the gamemode profile still has
    // bindings. Physics stays server-authoritative; this only restores input.
    return VehicleProfileRegistry::instance().defaultProfile();
}

namespace {
// Per-vehicle low-passed support normal. Kept outside VehicleState so adding
// it does not change the cross-module VehicleState layout.
struct VehicleSurfaceFilter
{
    glm::vec3 smoothed{0.0f, 0.0f, 1.0f};
    glm::vec3 lastRaw{0.0f, 0.0f, 1.0f};
};
std::unordered_map<uint32_t, VehicleSurfaceFilter> gVehicleSurfaceFilters;
// Consecutive near-still ticks for the settled-on-wheels rest latch.
std::unordered_map<uint32_t, uint32_t> gVehicleRestTicks;
// Wall-drive feed-forward. The contact/friction solve runs after the vehicle
// tick and removes part of the tangent velocity added here; remembering the
// last requested speed lets the next tick add exactly that loss back so the
// car holds the requested wall speed instead of settling a couple m/s short.
struct VehicleWallDrive
{
    bool active{false};
    float setSpeed{0.0f};
};
std::unordered_map<uint32_t, VehicleWallDrive> gVehicleWallDrive;

} // namespace

namespace {
// One owner for the chassis physics properties. The server spawn, the client
// mirror (replicated entity), and the local prediction switch all call this.
// Before this helper the mirror only copied density/friction and left the
// default 1 kg mass, which made the predicted car float and bounce.
void applyVehicleEntitySpec(PhysicalEntity& entity, const VehicleSpec& spec)
{
    entity.shape = PhysicalEntityShape::Box;
    entity.halfExtents = spec.halfExtents;

    // A replicated vehicle mirror can be created by the generic physical
    // entity path first, with a centered box. Rebuild the authored chassis
    // here so server spawn, client mirror, and local prediction all use the
    // same collision center. Without this the client rests on a box centered
    // at the origin while the server uses the RocketSim hitbox offset.
    const glm::vec3 collisionHalf =
        glm::dot(spec.collisionHalfExtents, spec.collisionHalfExtents) > 1e-6f
            ? spec.collisionHalfExtents
            : spec.halfExtents;
    std::vector<CollisionTriangle> collisionTriangles;
    buildBoxCollisionTriangles(collisionTriangles, spec.collisionCenter,
                               collisionHalf);
    for (const VehicleWheelSpec& wheel : spec.wheels)
        if (wheel.collisionRadius > 0.0f)
            buildSphereCollisionTriangles(collisionTriangles, wheel.hub,
                                          wheel.collisionRadius, 6, 10);
    entity.localTriangles = std::move(collisionTriangles);
    entity.mass = spec.massKg;
    entity.density = spec.density;
    entity.friction = spec.bodyFriction;
    entity.wallFriction = spec.bodyWallFriction;
    // World contacts must not bounce the chassis. Car-ball contact still takes
    // max(car, ball) restitution (ball 0.6) plus the RL hit curve.
    entity.restitution = spec.bodyRestitution;
    entity.linearDamping = spec.linearDamping;
    entity.angularDamping = spec.angularDamping;
    // The shared object angular damping (1.5/s) bleeds a dodge before 360 deg.
    entity.angularDampingOverride = 0.2f;
    entity.rollingResistance = spec.tire.rollingResistance;
    entity.maxAngularSpeed = spec.maxAngularSpeed;
    entity.sleepLinearThreshold = spec.sleepLinearThreshold;
    entity.sleepAngularThreshold = spec.sleepAngularThreshold;
    entity.sleepRequiredTicks = spec.sleepRequiredTicks;
    entity.vehicleChassis = true;
    // Keep the authored low COM; refreshMassProperties preserves it for a
    // vehicle chassis.
    entity.centerOfMass = spec.centerOfMass;
    refreshEntityMassProperties(entity);
}

// Render-only shell. R-RL-COLLISION-VISUAL-01: the Skyline GLB is presentation;
// the collision box, wheel rays, mass and inertia stay exactly as configured.
void applyVehicleRenderShell(PhysicalEntity& entity, const VehicleSpec& spec)
{
    // R-RL-COLLISION-VISUAL-01: presentation-only shell fields; leave the
    // simulation transform and authoritative collision geometry untouched.
    entity.modelRenderOffset = spec.renderOffset;
    entity.modelRenderRotationEuler = spec.renderRotationEuler;
    entity.modelRenderScale = spec.renderScale;
    if (!spec.renderShell.empty())
    {
        entity.modelPath = spec.renderShell;
        entity.renderModel = true;
    }
    else
    {
        entity.modelPath = "generated:vehicle-box";
        entity.renderModel = false;
    }
}

void reapplyVehicleRenderShells()
{
    auto& registry = VehicleConfigRegistry::instance();
    for (const VehicleState& state : VehicleSystem::instance().vehicles())
    {
        const VehicleSpec* spec = registry.find(state.templateId);
        PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(state.entityId);
        if (!spec || !entity)
            continue;

        applyVehicleRenderShell(*entity, *spec);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.render_config.applied", std::to_string(state.id),
            "reloaded render-shell transform applied to existing vehicle", 0,
            {{"vehicle_id", state.id},
             {"entity_id", state.entityId},
             {"template_id", state.templateId},
             {"revision", registry.revision()},
             {"render_offset", {spec->renderOffset.x, spec->renderOffset.y,
                                 spec->renderOffset.z}},
             {"render_rotation_euler_deg",
              {spec->renderRotationEuler.x, spec->renderRotationEuler.y,
               spec->renderRotationEuler.z}},
             {"render_scale", {spec->renderScale.x, spec->renderScale.y,
                               spec->renderScale.z}},
             {"physics_unchanged", true}},
            __FILE__, __LINE__, __func__);
    }
}
} // namespace

void VehicleSystem::registerFixedTick()
{
    PhysicalEntitySystem::instance().addFixedTickCallback(&vehicleFixedTick);
    setCarBallContactRequestFn(&sendCarBallContactRequest);
}

uint32_t VehicleSystem::spawn(const std::string& templateId,
                              const glm::mat4& transform,
                              uint32_t driverActorId)
{
    return spawnInternal(templateId, transform, driverActorId, 0, false);
}

uint32_t VehicleSystem::spawnAuthoritative(const std::string& templateId,
                                           const glm::mat4& transform,
                                           uint32_t chassisNetworkId,
                                           uint32_t driverActorId)
{
    return spawnInternal(templateId, transform, driverActorId,
                         chassisNetworkId, true);
}

uint32_t VehicleSystem::spawnInternal(const std::string& templateId,
                                      const glm::mat4& transform,
                                      uint32_t driverActorId,
                                      uint32_t chassisNetworkId,
                                      bool authoritative)
{
    const VehicleSpec* spec =
        VehicleConfigRegistry::instance().find(templateId);
    if (!spec)
    {
        Debug::warn(Debug::Category::Physics,
                    "[VEHICLE] spawn rejected: unknown template %s\n",
                    templateId.c_str());
        return 0;
    }

    // The collision box is the car's whole envelope. Its bottom face is the
    // wheel contact plane (see collisionCenter), so the wheels can never sit
    // below the surface at rest.
    const glm::vec3 collisionHalf =
        glm::dot(spec->collisionHalfExtents, spec->collisionHalfExtents) > 1e-6f
            ? spec->collisionHalfExtents
            : spec->halfExtents;
    std::vector<CollisionTriangle> triangles;
    buildBoxCollisionTriangles(triangles, spec->collisionCenter, collisionHalf);
    for (const VehicleWheelSpec& wheel : spec->wheels)
        if (wheel.collisionRadius > 0.0f)
            buildSphereCollisionTriangles(triangles, wheel.hub,
                                          wheel.collisionRadius, 6, 10);

    PhysicalEntitySystem& entities = PhysicalEntitySystem::instance();
    const uint32_t entityId = entities.add(
        triangles, transform, PhysicalEntityMotion::Dynamic, 0);
    PhysicalEntity* entity = entities.find(entityId);
    if (!entity)
        return 0;

    applyVehicleEntitySpec(*entity, *spec);
    entity->persistenceId = "vehicle-" + std::to_string(entityId);
    entity->networkId = chassisNetworkId;
    entity->replicate = chassisNetworkId != 0;
    entity->serverSimulated = authoritative;
    applyVehicleRenderShell(*entity, *spec);
    entity->texturePath = spec->bodyTexture.empty()
                              ? "assets/textureshq/240sx.png"
                              : spec->bodyTexture;
    entity->sleeping = false;
    entity->sleepTicks = 0;
    // Spawn at rest: a chassis that starts with angular velocity spins during the
    // drop and lands crooked, which looked like "rotates for no reason".
    entity->velocity = glm::vec3(0.0f);
    entity->angularVelocity = glm::vec3(0.0f);

    VehicleState state;
    state.id = mNextId++;
    state.templateId = templateId;
    state.profileId = mActiveProfileId;
    state.entityId = entityId;
    state.chassisNetworkId = chassisNetworkId;
    state.serverAuthoritative = authoritative;
    state.serverMirror = false;
    state.presentationEnabled = !authoritative;
    state.driverActorId = driverActorId;
    state.mode = VehicleControlMode::Manual;
    state.gear = 1;
    state.clutch = 0.0f;
    if (auto profile = profileFor(state))
    {
        if (profile->automatic)
            state.mode = VehicleControlMode::Automatic;
        state.engineOn = profile->engineAutoStart;
        state.boostCharge = profile->boost.max;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.profile.applied", std::to_string(state.id),
            "vehicle arcade profile applied to a spawned vehicle", 0,
            {{"vehicle_id", state.id},
             {"template", templateId},
             {"profile", profile->id},
             {"automatic", profile->automatic},
             {"engine_on", state.engineOn},
             {"boost_max", profile->boost.max},
             {"jump_delta_vel_mps", profile->jump.immediateDeltaVelMps},
             {"gravity_mps2", profile->gravityMps2},
             {"profile_source", profile->source},
             {"steering_max_deg", profile->steering.maxAngleDeg}},
            __FILE__, __LINE__, __func__);
    }
    state.spawnOrigin = glm::vec3(transform[3]);
    state.massKg = spec->massKg;
    state.wheels.resize(spec->wheels.size());
    state.seatOccupants.assign(spec->seats.size(), 0);
    if (driverActorId != 0 && !state.seatOccupants.empty())
    {
        state.seatOccupants[0] = static_cast<int>(driverActorId);
        state.driverSeat = 0;
    }
    mVehicles.push_back(std::move(state));

    VehicleState& created = mVehicles.back();
    mControlArbiter.registerVehicle(created.id);
    if (!authoritative)
    {
        InteractionTarget target;
        target.owner = "vehicle:" + std::to_string(created.id);
        target.label = "enter driver seat";
        target.promptOrigin = glm::vec3(transform[3]) +
                              glm::vec3(0.0f, 0.0f, spec->halfExtents.z + 1.0f);
        target.interactOrigin = glm::vec3(transform[3]);
        target.radius = std::max(1.0f, spec->interactionRadius);
        target.priority = 10;
        const uint32_t vehicleId = created.id;
        target.activate = [vehicleId](const InteractionContext& context) {
            return VehicleSystem::instance().activateVehicleInteraction(
                vehicleId, context.camera);
        };
        created.interactionTargetId = InteractionSystem::instance().add(target);
    }

    Debug::log(Debug::Category::Physics,
               "[VEHICLE] spawned id=%u template=%s entity=%u network=%u "
               "authoritative=%d\n",
               mVehicles.back().id, templateId.c_str(), entityId,
               chassisNetworkId, authoritative ? 1 : 0);
    logVehicleWheelSpec(mVehicles.back(), *spec);
    logVehicleTuning(mVehicles.back(), *spec);

    return mVehicles.back().id;
}

bool VehicleSystem::spawnMirror(uint32_t vehicleId,
                                const std::string& templateId,
                                uint32_t chassisNetworkId,
                                const glm::mat4& transform,
                                const std::vector<int>& occupants)
{
    if (vehicleId == 0 || chassisNetworkId == 0)
        return false;
    const VehicleSpec* spec =
        VehicleConfigRegistry::instance().find(templateId);
    if (!spec)
    {
        Debug::warn(Debug::Category::Physics,
                    "[VEHICLE NET] mirror rejected: unknown template %s\n",
                    templateId.c_str());
        return false;
    }
    if (VehicleState* existing = find(vehicleId))
    {
        existing->templateId = templateId;
        existing->profileId = mActiveProfileId;
        existing->chassisNetworkId = chassisNetworkId;
        existing->seatOccupants = occupants;
        if (PhysicalEntity* entity =
                PhysicalEntitySystem::instance().find(existing->entityId))
        {
            entity->transform = transform;
            entity->previousTransform = transform;
            entity->orientation =
                glm::normalize(glm::quat_cast(glm::mat3(transform)));
            applyVehicleEntitySpec(*entity, *spec);
            if (entity->texturePath.empty())
                entity->texturePath = spec->bodyTexture;
            applyVehicleRenderShell(*entity, *spec);
        }
        return true;
    }

    PhysicalEntitySystem& entities = PhysicalEntitySystem::instance();
    PhysicalEntity* entity = entities.findByNetworkId(chassisNetworkId);
    uint32_t entityId = 0;
    if (entity)
    {
        entityId = entity->id;
        entity->transform = transform;
        entity->previousTransform = transform;
        entity->orientation =
            glm::normalize(glm::quat_cast(glm::mat3(transform)));
        applyVehicleEntitySpec(*entity, *spec);
        if (entity->texturePath.empty())
            entity->texturePath = spec->bodyTexture;
        applyVehicleRenderShell(*entity, *spec);
    }
    else
    {
        const glm::vec3 collisionHalf =
            glm::dot(spec->collisionHalfExtents,
                     spec->collisionHalfExtents) > 1e-6f
                ? spec->collisionHalfExtents
                : spec->halfExtents;
        std::vector<CollisionTriangle> triangles;
        buildBoxCollisionTriangles(triangles, spec->collisionCenter,
                                   collisionHalf);
        for (const VehicleWheelSpec& wheel : spec->wheels)
            if (wheel.collisionRadius > 0.0f)
                buildSphereCollisionTriangles(triangles, wheel.hub,
                                              wheel.collisionRadius, 6, 10);
        entityId = entities.addReplicated(chassisNetworkId, triangles,
                                          transform,
                                          PhysicalEntityMotion::Dynamic, 0);
        if (entityId == 0)
            return false;
        entity = entities.find(entityId);
        if (!entity)
            return false;
        applyVehicleEntitySpec(*entity, *spec);
        entity->texturePath = spec->bodyTexture;
        applyVehicleRenderShell(*entity, *spec);
    }

    VehicleState state;
    state.id = vehicleId;
    state.templateId = templateId;
    state.profileId = mActiveProfileId;
    state.entityId = entityId;
    state.chassisNetworkId = chassisNetworkId;
    state.serverAuthoritative = true;
    state.serverMirror = true;
    state.presentationEnabled = true;
    state.mode = VehicleControlMode::Manual;
    state.gear = 1;
    state.clutch = 0.0f;
    state.spawnOrigin = glm::vec3(transform[3]);
    state.origin = state.spawnOrigin;
    state.orientation =
        glm::normalize(glm::quat_cast(glm::mat3(transform)));
    state.massKg = spec->massKg;
    state.wheels.resize(spec->wheels.size());
    state.seatOccupants = occupants;
    state.seatOccupants.resize(spec->seats.size(), 0);
    mVehicles.push_back(std::move(state));
    if (mNextId <= vehicleId)
        mNextId = vehicleId + 1;

    VehicleState& created = mVehicles.back();
    InteractionTarget target;
    target.owner = "vehicle:" + std::to_string(created.id);
    target.label = "enter driver seat";
    target.promptOrigin = glm::vec3(transform[3]) +
                          glm::vec3(0.0f, 0.0f, spec->halfExtents.z + 1.0f);
    target.interactOrigin = glm::vec3(transform[3]);
    target.radius = std::max(1.0f, spec->interactionRadius);
    target.priority = 10;
    const uint32_t mirrorVehicleId = created.id;
    target.activate = [mirrorVehicleId](const InteractionContext& context) {
        return VehicleSystem::instance().activateVehicleInteraction(
            mirrorVehicleId, context.camera);
    };
    created.interactionTargetId = InteractionSystem::instance().add(target);

    Debug::log(Debug::Category::Physics,
               "[VEHICLE NET] mirror spawned id=%u template=%s network=%u "
               "entity=%u\n",
               vehicleId, templateId.c_str(), chassisNetworkId, entityId);
    logVehicleWheelSpec(created, *spec);
    return true;
}

bool VehicleSystem::despawnByChassisNetworkId(uint32_t chassisNetworkId)
{
    uint32_t vehicleId = 0;
    for (const VehicleState& state : mVehicles)
        if (state.chassisNetworkId == chassisNetworkId)
        {
            vehicleId = state.id;
            break;
        }
    return vehicleId != 0 ? despawn(vehicleId) : false;
}

bool VehicleSystem::despawn(uint32_t vehicleId)
{
    for (auto it = mVehicles.begin(); it != mVehicles.end(); ++it)
    {
        if (it->id != vehicleId)
            continue;
        InteractionSystem::instance().clearOwner(
            "vehicle:" + std::to_string(vehicleId));
        stopVehicleEngineAudio(vehicleId);
        PhysicalEntitySystem::instance().remove(it->entityId);
        if (mLocalVehicleId == vehicleId)
        {
            mLocalVehicleId = 0;
            CamConfig::instance().clearProximityFadeOverride();
        }
        InteractionSystem::instance().setStickyTarget(0);
        mControlArbiter.unregisterVehicle(vehicleId);
        mVehicles.erase(it);
        return true;
    }
    return false;
}

void VehicleSystem::clear()
{
    RocketSimBackend::instance().reset();
    if (PhysicalEntity* ball = ArenaBall::find())
        ball->externalPhysicsOwned = false;
    for (VehicleState& state : mVehicles)
    {
        if (PhysicalEntity* entity =
                PhysicalEntitySystem::instance().find(state.entityId))
            entity->externalPhysicsOwned = false;
        InteractionSystem::instance().clearOwner(
            "vehicle:" + std::to_string(state.id));
        stopVehicleEngineAudio(state.id);
        PhysicalEntitySystem::instance().remove(state.entityId);
    }
    mVehicles.clear();
    mLocalVehicleId = 0;
    InteractionSystem::instance().setStickyTarget(0);
    mNextId = 1;
}

VehicleState* VehicleSystem::find(uint32_t vehicleId)
{
    for (VehicleState& state : mVehicles)
        if (state.id == vehicleId)
            return &state;
    return nullptr;
}

const VehicleState* VehicleSystem::find(uint32_t vehicleId) const
{
    for (const VehicleState& state : mVehicles)
        if (state.id == vehicleId)
            return &state;
    return nullptr;
}

VehicleState* VehicleSystem::findByChassisNetworkId(uint32_t chassisNetworkId)
{
    if (chassisNetworkId == 0)
        return nullptr;
    for (VehicleState& state : mVehicles)
        if (state.chassisNetworkId == chassisNetworkId)
            return &state;
    return nullptr;
}

void VehicleSystem::applyInput(uint32_t vehicleId, const VehicleInput& input)
{
    if (VehicleState* state = find(vehicleId))
    {
        state->pendingInput = input;
        state->inputOverride = true;
        // ~2 s of life. An injection is a poke, not a takeover.
        state->inputOverrideTicks = 120;
    }
}

void VehicleSystem::setInput(uint32_t vehicleId, const VehicleInput& input)
{
    if (!find(vehicleId))
        return;
    // A bot-owned vehicle accepts input only from the owner-checked bot path.
    const VehicleControlOwner owner =
        mControlArbiter.owner(controlTicket(vehicleId));
    if (owner.kind == VehicleOwnerKind::Bot)
        return;
    applyInput(vehicleId, input);
}

VehicleControlTicket VehicleSystem::controlTicket(uint32_t vehicleId) const
{
    if (!find(vehicleId))
        return {};
    VehicleControlArbiter& arbiter = const_cast<VehicleControlArbiter&>(mControlArbiter);
    VehicleControlTicket existing = arbiter.ticket(vehicleId);
    return existing.generation ? existing : arbiter.registerVehicle(vehicleId);
}

bool VehicleSystem::claimVehicleController(uint32_t vehicleId,
                                           VehicleControlOwner owner)
{
    if (!find(vehicleId))
        return false;
    return mControlArbiter.claim(controlTicket(vehicleId), owner);
}

bool VehicleSystem::releaseVehicleController(uint32_t vehicleId,
                                             VehicleControlOwner owner)
{
    if (!find(vehicleId))
        return false;
    return mControlArbiter.release(controlTicket(vehicleId), owner);
}

bool VehicleSystem::submitVehicleControllerInput(uint32_t vehicleId,
                                                  VehicleControlOwner owner,
                                                  const VehicleInput& input)
{
    if (!find(vehicleId))
        return false;
    const VehicleControlTicket ticket = controlTicket(vehicleId);
    if (!mControlArbiter.submit(ticket, owner))
        return false;
    applyInput(vehicleId, input);
    return true;
}

bool VehicleSystem::setVehicleInputGate(uint32_t vehicleId, bool frozen)
{
    VehicleState* state = find(vehicleId);
    if (!state)
        return false;
    const bool ok = mControlArbiter.setGate(controlTicket(vehicleId), frozen);
    if (ok && frozen)
    {
        // Closing the gate discards the held action and edge latches so a
        // release can never replay a pre-freeze press.
        state->pendingInput = VehicleInput{};
        state->inputOverride = false;
        state->inputOverrideTicks = 0;
    }
    return ok;
}

VehicleControlOwner VehicleSystem::controlOwnerForScript(uint32_t vehicleId) const
{
    if (!find(vehicleId))
        return VehicleControlOwner{};
    return mControlArbiter.owner(controlTicket(vehicleId));
}

bool VehicleSystem::releaseVehicleInputGateAll(
    const std::vector<uint32_t>& vehicleIds)
{
    if (vehicleIds.empty())
        return true;
    std::vector<VehicleControlTicket> tickets;
    tickets.reserve(vehicleIds.size());
    for (uint32_t id : vehicleIds) {
        if (!find(id))
            return false;
        tickets.push_back(controlTicket(id));
    }
    return mControlArbiter.releaseAll(tickets.data(),
                                      static_cast<uint32_t>(tickets.size())) > 0;
}

bool VehicleSystem::vehicleInputFrozen(uint32_t vehicleId) const
{
    if (!find(vehicleId))
        return true;
    return mControlArbiter.frozen(controlTicket(vehicleId));
}

bool VehicleSystem::enterLocalDriver(uint32_t vehicleId, int seat,
                                     uint32_t actorId)
{
    VehicleState* state = find(vehicleId);
    if (!state)
        return false;
    const VehicleControlOwner existing =
        mControlArbiter.owner(controlTicket(vehicleId));
    const VehicleControlOwner human{VehicleOwnerKind::Human, actorId};
    if (existing.kind == VehicleOwnerKind::Bot)
        return false;
    if (!(existing == human) &&
        !mControlArbiter.claim(controlTicket(vehicleId), human))
        return false;
    state->localDriver = true;
    state->driverSeat = seat;
    state->driverActorId = static_cast<int>(actorId);
    state->inputOverride = false;
    state->inputOverrideTicks = 0;
    // R-RL-NET-01: RocketGPU is server authoritative. A connected RocketGPU
    // client renders the authoritative server snapshots and never creates a
    // second local solver. Its local car stays a server mirror; input still
    // flows through sampleLocalInput()/mpSendVehicleInput(). rocketGpuBackendRequested
    // handles RL profiles (including the pre-profile RL-arena window).
    if (rocketGpuBackendRequested() && !isServerProcess() &&
        MP_CONTEXT.active)
    {
        PhysicalEntity* chassis =
            PhysicalEntitySystem::instance().find(state->entityId);
        if (chassis)
        {
            chassis->serverDriven = true;
            chassis->clientPredicted = false;
            chassis->renderPoseTimed = true;
        }
        state->serverMirror = true;
        state->clientPredicted = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "vehicle.prediction.disabled", std::to_string(vehicleId),
            "rocketgpu client mirrors the authoritative server solver", 0,
            {{"vehicle_id", vehicleId},
             {"entity_id", state->entityId},
             {"chassis_network_id", state->chassisNetworkId},
             {"mp_active", MP_CONTEXT.active},
             {"reason", "rocketgpu_server_authoritative"}},
            __FILE__, __LINE__, __func__);
    }
    // Client-side prediction: when this client owns the car, it simulates the
    // chassis locally so throttle/steer/jump respond on the input tick instead
    // of after a server round trip. The local car is the authority for its own
    // pose; the server adopts it and snapshots never rubber-band it.
    else if (!isServerProcess() && !state->clientPredicted)
    {
        PhysicalEntity* chassis =
            PhysicalEntitySystem::instance().find(state->entityId);
        if (chassis)
        {
            const bool wasServerDriven = chassis->serverDriven;
            chassis->serverDriven = false;
            chassis->clientPredicted = true;
            chassis->renderPoseTimed = false;
            chassis->sleeping = false;
            state->serverMirror = false;
            state->clientPredicted = true;
            // The replicated mirror may have existed before this seat event with
            // the PhysicalEntity default 1 kg mass. Re-apply the template so the
            // predicted car is stable on its wheels.
            if (const VehicleSpec* predictedSpec =
                    VehicleConfigRegistry::instance().find(state->templateId))
                applyVehicleEntitySpec(*chassis, *predictedSpec);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "vehicle.prediction.enabled", std::to_string(vehicleId),
                "local client now predicts and owns its chassis", 0,
                {{"vehicle_id", vehicleId},
                 {"chassis_entity", chassis->id},
                 {"chassis_network_id", chassis->networkId},
                 {"was_server_driven", wasServerDriven},
                 {"server_authoritative", state->serverAuthoritative},
                 {"mp_active", MP_CONTEXT.active}},
                __FILE__, __LINE__, __func__);
        }
        else
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "vehicle.prediction.blocked", std::to_string(vehicleId),
                "local seat has no chassis entity to predict", 0,
                {{"vehicle_id", vehicleId},
                 {"entity_id", state->entityId},
                 {"mp_active", MP_CONTEXT.active}},
                __FILE__, __LINE__, __func__);
        }
    }
    if (seat >= 0 && seat < static_cast<int>(state->seatOccupants.size()))
        state->seatOccupants[seat] = static_cast<int>(actorId);
    mLocalVehicleId = vehicleId;
    // Vehicle arena presentation: the chase camera sits ~2.2 m from the car,
    // so world proximity fade makes the wall/floor in front of it translucent.
    // Force it off while seated; the mode JSON keeps the same default for the
    // gamemode policy path.
    CamConfig::instance().setProximityFadeOverride(false);
    InteractionSystem::instance().setStickyTarget(
        state->interactionTargetId);
    if (PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(state->entityId))
    {
        entity->sleeping = false;
        entity->sleepTicks = 0;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.entered", std::to_string(vehicleId),
        "local actor entered vehicle seat", 0,
        {{"vehicleId", vehicleId}, {"seat", seat}}, __FILE__, __LINE__,
        __func__);
    return true;
}

void VehicleSystem::exitLocalDriver()
{
    const uint32_t vehicleId = mLocalVehicleId;
    if (VehicleState* state = find(mLocalVehicleId))
    {
        const uint32_t actorId =
            static_cast<uint32_t>(std::max(0, state->driverActorId));
        if (actorId != 0)
            mControlArbiter.release(controlTicket(vehicleId),
                VehicleControlOwner{VehicleOwnerKind::Human, actorId});
        state->localDriver = false;
        state->driverSeat = -1;
        state->driverActorId = 0;
        state->inputOverride = false;
    }
    mLocalVehicleId = 0;
    CamConfig::instance().clearProximityFadeOverride();
    InteractionSystem::instance().setStickyTarget(0);
    if (vehicleId != 0)
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.exited", std::to_string(vehicleId),
            "local actor left vehicle seat", 0,
            {{"vehicleId", vehicleId}}, __FILE__, __LINE__, __func__);
}

bool VehicleSystem::seatOccupied(uint32_t vehicleId, int seat,
                                 uint32_t* actorId) const
{
    const VehicleState* state = find(vehicleId);
    if (!state || seat < 0 ||
        seat >= static_cast<int>(state->seatOccupants.size()))
        return false;
    const int occupant = state->seatOccupants[seat];
    if (actorId) *actorId = occupant > 0 ? static_cast<uint32_t>(occupant) : 0;
    return occupant > 0;
}

bool VehicleSystem::seatWorld(uint32_t vehicleId, int seat,
                              glm::vec3& outPosition,
                              glm::vec3& outForward) const
{
    const VehicleState* state = find(vehicleId);
    if (!state)
        return false;
    const VehicleSpec* spec =
        VehicleConfigRegistry::instance().find(state->templateId);
    const PhysicalEntity* entity =
        PhysicalEntitySystem::instance().find(state->entityId);
    if (!spec || !entity || spec->seats.empty())
        return false;
    if (seat < 0 || seat >= static_cast<int>(spec->seats.size()))
        seat = 0;
    const VehicleSeatSpec& seatSpec = spec->seats[seat];
    const glm::vec3 riderAnchor =
        seatSpec.anchor + seatSpec.riderOffset;
    outPosition = glm::vec3(
        entity->transform * glm::vec4(riderAnchor, 1.0f));
    outForward = glm::normalize(entity->orientation *
                                glm::vec3(1.0f, 0.0f, 0.0f));
    return true;
}

bool VehicleSystem::enterSeat(uint32_t vehicleId, int seat, uint32_t actorId)
{
    VehicleState* state = find(vehicleId);
    if (!state || actorId == 0)
        return false;
    const VehicleSpec* spec =
        VehicleConfigRegistry::instance().find(state->templateId);
    if (!spec || seat < 0 || seat >= static_cast<int>(spec->seats.size()))
        return false;
    if (state->seatOccupants.size() < spec->seats.size())
        state->seatOccupants.resize(spec->seats.size(), 0);
    if (seat >= 0 && state->seatOccupants[seat] != 0 &&
        state->seatOccupants[seat] != static_cast<int>(actorId))
        return false;
    if (seat == 0) {
        // Human/server input ownership: a bot-owned vehicle cannot be taken by
        // a human until the bot releases it.
        const VehicleControlOwner existing =
            mControlArbiter.owner(controlTicket(vehicleId));
        const VehicleControlOwner human{VehicleOwnerKind::Human, actorId};
        if (existing.kind == VehicleOwnerKind::Bot)
            return false;
        if (!(existing == human) &&
            !mControlArbiter.claim(controlTicket(vehicleId), human))
            return false;
    }

    // One vehicle per actor. A driver cannot occupy two cars.
    exitSeatByActor(actorId);

    state->seatOccupants[seat] = static_cast<int>(actorId);
    if (seat == 0)
    {
        state->driverActorId = static_cast<int>(actorId);
        state->driverSeat = 0;
    }
    if (state->serverAuthoritative)
    {
        if (PhysicalEntity* entity =
                PhysicalEntitySystem::instance().find(state->entityId))
        {
            entity->sleeping = false;
            entity->sleepTicks = 0;
        }
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.seat.entered", std::to_string(vehicleId),
        "actor entered vehicle seat", 0,
        {{"vehicleId", vehicleId},
         {"seat", seat},
         {"actorId", actorId},
         {"driver", seat == 0}},
        __FILE__, __LINE__, __func__);
    return true;
}

bool VehicleSystem::exitSeat(uint32_t vehicleId, int seat, uint32_t actorId)
{
    VehicleState* state = find(vehicleId);
    if (!state || seat < 0 ||
        seat >= static_cast<int>(state->seatOccupants.size()))
        return false;
    if (state->seatOccupants[seat] != static_cast<int>(actorId))
        return false;
    state->seatOccupants[seat] = 0;
    if (seat == 0)
    {
        mControlArbiter.release(controlTicket(vehicleId),
                                VehicleControlOwner{VehicleOwnerKind::Human, actorId});
        state->driverActorId = 0;
        state->driverSeat = -1;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.seat.exited", std::to_string(vehicleId),
        "actor left vehicle seat", 0,
        {{"vehicleId", vehicleId}, {"seat", seat}, {"actorId", actorId}},
        __FILE__, __LINE__, __func__);
    return true;
}

uint32_t VehicleSystem::exitSeatByActor(uint32_t actorId)
{
    if (actorId == 0)
        return 0;
    for (VehicleState& state : mVehicles)
    {
        for (size_t seat = 0; seat < state.seatOccupants.size(); ++seat)
        {
            if (state.seatOccupants[seat] != static_cast<int>(actorId))
                continue;
            state.seatOccupants[seat] = 0;
            if (seat == 0)
            {
                mControlArbiter.release(
                    controlTicket(state.id),
                    VehicleControlOwner{VehicleOwnerKind::Human, actorId});
                state.driverActorId = 0;
                state.driverSeat = -1;
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.seat.exited", std::to_string(state.id),
                "actor left vehicle seat", 0,
                {{"vehicleId", state.id},
                 {"seat", static_cast<int>(seat)},
                 {"actorId", actorId}},
                __FILE__, __LINE__, __func__);
            return state.id;
        }
    }
    return 0;
}

bool VehicleSystem::isDriver(uint32_t vehicleId, uint32_t actorId) const
{
    const VehicleState* state = find(vehicleId);
    return state && state->driverActorId != 0 &&
           static_cast<uint32_t>(state->driverActorId) == actorId &&
           state->driverSeat == 0;
}

VehicleInput VehicleSystem::sampleLocalInput()
{
    VehicleState* state = find(mLocalVehicleId);
    if (!state || !state->localDriver)
        return VehicleInput{};
    if (state->inputOverride)
    {
        VehicleInput input = state->pendingInput;
        state->pendingInput.engineToggle = false;
        state->pendingInput.modeToggle = false;
        state->pendingInput.shiftUp = false;
        state->pendingInput.shiftDown = false;
        return input;
    }
    // A local driver on a server mirror still owns its input. The mirror never
    // applies forces locally, but the sampled input must reach the packet so
    // the authoritative server can drive the car.
    return readLocalInput(*state);
}

void VehicleSystem::requestSeat(uint32_t vehicleId, int seat, bool exit)
{
    ++mSeatRequestSerial;
    if (mSeatRequestSerial == 0)
        mSeatRequestSerial = 1;
    mSeatRequestPending = true;
    mSeatRequestVehicleId = vehicleId;
    mSeatRequestSeat = seat;
    mSeatRequestExit = exit;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "vehicle.seat.request.queued", std::to_string(vehicleId),
        exit ? "queued a vehicle seat exit request"
             : "queued a vehicle seat enter request",
        0,
        {{"vehicle_id", vehicleId},
         {"seat", seat},
         {"exit", exit},
         {"serial", mSeatRequestSerial},
         {"networked", MP_CONTEXT.active}});
}

void VehicleSystem::clearSeatRequest()
{
    if (mSeatRequestPending)
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "vehicle.seat.request.clear", std::to_string(mSeatRequestVehicleId),
            "seat request resolved or cleared", 0,
            {{"vehicle_id", mSeatRequestVehicleId},
             {"seat", mSeatRequestSeat},
             {"exit", mSeatRequestExit},
             {"serial", mSeatRequestSerial}});
    mSeatRequestPending = false;
    mSeatRequestVehicleId = 0;
    mSeatRequestSeat = -1;
    mSeatRequestExit = false;
}

uint32_t VehicleSystem::localVehicleEntityId() const
{
    const VehicleState* state = find(mLocalVehicleId);
    return state ? state->entityId : 0;
}

bool VehicleSystem::activateVehicleInteraction(uint32_t vehicleId,
                                               const Camera* camera)
{
    (void)camera;
    VehicleState* state = find(vehicleId);
    if (!state)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "vehicle.interaction.enter", std::to_string(vehicleId),
            "vehicle interaction failed: vehicle not found", 0,
            {{"vehicle_id", vehicleId}, {"result", "no_vehicle"}});
        return false;
    }

    // F should put the local actor in the car. Prefer the driver seat; only
    // fall through to another seat when the driver seat is occupied by another
    // actor (remote passenger support remains data-driven).
    const auto chooseSeat = [&]() {
        const uint32_t localActor =
            MP_CONTEXT.active ? MP_CONTEXT.localPlayerId : 1u;
        uint32_t occupant = 0;
        if (!seatOccupied(vehicleId, 0, &occupant) ||
            occupant == localActor || occupant == 0)
            return 0;
        for (size_t i = 1; i < state->seatOccupants.size(); ++i)
        {
            uint32_t other = 0;
            if (!seatOccupied(vehicleId, static_cast<int>(i), &other) ||
                other == 0 || other == localActor)
                return static_cast<int>(i);
        }
        return 0;
    };

    // Only server-mirrored vehicles go through the authoritative seat request.
    // A vehicle created by the local `vehicle_spawn` test command has no server
    // record, so requesting that id is always rejected; it must use the local
    // seat path instead.
    if (MP_CONTEXT.active && (state->serverMirror || state->clientPredicted))
    {
        if (state->localDriver)
        {
            requestSeat(vehicleId, state->driverSeat, true);
            return true;
        }
        const VehicleSpec* spec =
            VehicleConfigRegistry::instance().find(state->templateId);
        const PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(state->entityId);
        if (!spec || !entity)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "vehicle.interaction.enter", std::to_string(vehicleId),
                "vehicle interaction failed: missing spec or entity", 0,
                {{"vehicle_id", vehicleId},
                 {"result", "no_spec_or_entity"},
                 {"template", state->templateId}});
            return false;
        }
        const int chosenSeat = chooseSeat();
        const glm::vec3 playerPos(THE_PLAYER.pos);
        const glm::vec3 vehiclePos(entity->transform[3]);
        requestSeat(vehicleId, chosenSeat, false);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "vehicle.interaction.enter", std::to_string(vehicleId),
            "vehicle enter requested through the authoritative seat bridge", 0,
            {{"vehicle_id", vehicleId},
             {"result", "seat_request"},
             {"path", "network"},
             {"seat", chosenSeat},
             {"distance_m", glm::length(playerPos - vehiclePos)},
             {"interaction_radius_m", spec->interactionRadius},
             {"local_player", MP_CONTEXT.localPlayerId}});
        return true;
    }

    if (state->localDriver)
    {
        glm::vec3 seatPosition(0.0f);
        glm::vec3 seatForward(0.0f, 1.0f, 0.0f);
        if (localSeatWorld(seatPosition, seatForward))
        {
            const glm::vec3 right =
                glm::normalize(glm::cross(seatForward,
                                          glm::vec3(0.0f, 0.0f, 1.0f)));
            THE_PLAYER.pos = seatPosition + right * 1.4f;
            THE_PLAYER.vel = glm::vec3(0.0f);
            THE_PLAYER.externalImpulse = glm::vec3(0.0f);
        }
        exitLocalDriver();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "vehicle.interaction.enter", std::to_string(vehicleId),
            "local driver exited through the interaction", 0,
            {{"vehicle_id", vehicleId},
             {"result", "exit_local"},
             {"path", "local"}});
        return true;
    }

    const VehicleSpec* spec =
        VehicleConfigRegistry::instance().find(state->templateId);
    const PhysicalEntity* entity =
        PhysicalEntitySystem::instance().find(state->entityId);
    if (!spec || !entity)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "vehicle.interaction.enter", std::to_string(vehicleId),
            "local vehicle interaction failed: missing spec or entity", 0,
            {{"vehicle_id", vehicleId},
             {"result", "no_spec_or_entity"},
             {"template", state->templateId}});
        return false;
    }

    const int chosenSeat = chooseSeat();
    const bool entered = enterLocalDriver(vehicleId, chosenSeat);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "vehicle.interaction.enter", std::to_string(vehicleId),
        entered ? "local driver entered the vehicle"
                : "local driver enter failed", 0,
        {{"vehicle_id", vehicleId},
         {"result", entered ? "entered_local" : "enter_failed"},
         {"path", "local"},
         {"seat", chosenSeat},
         {"distance_m", glm::length(glm::vec3(THE_PLAYER.pos) -
                                    glm::vec3(entity->transform[3]))},
         {"interaction_radius_m", spec->interactionRadius}});
    return entered;
}

void VehicleSystem::checkVoidDeath(Player& player, float killZ)
{
    std::vector<uint32_t> doomed;
    for (const VehicleState& state : mVehicles)
    {
        const PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(state.entityId);
        if (!entity)
            continue;
        if (entity->transform[3].z >= killZ)
            continue;
        doomed.push_back(state.id);
        if (state.localDriver)
        {
            glm::vec3 seatPosition(0.0f);
            glm::vec3 seatForward(0.0f, 1.0f, 0.0f);
            localSeatWorld(seatPosition, seatForward);
            exitLocalDriver();
            player.pos = seatPosition;
            player.vel = glm::vec3(0.0f);
            player.externalImpulse = glm::vec3(0.0f);
            player.inputWishMove = glm::vec2(0.0f);
            if (!player.dead)
                ::checkVoidDeath(player, player.username, "player");
        }

        nlohmann::json fields;
        fields["vehicleId"] = state.id;
        fields["entityId"] = state.entityId;
        fields["z"] = entity->transform[3].z;
        fields["killZ"] = killZ;
        fields["driver"] = state.localDriver;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.void", std::to_string(state.id),
            "vehicle fell below the void kill plane and was destroyed", 0,
            fields, __FILE__, __LINE__, __func__);
    }

    for (uint32_t id : doomed)
        despawn(id);
}

bool VehicleSystem::localSeatWorld(glm::vec3& outPosition,
                                   glm::vec3& outForward) const
{
    const VehicleState* state = find(mLocalVehicleId);
    if (!state)
        return false;
    // One seat-anchor owner: local, server, camera, and exit all use the same
    // anchor plus rider offset.
    return seatWorld(mLocalVehicleId, state->driverSeat, outPosition,
                     outForward);
}

glm::vec3 VehicleSystem::localVehiclePosition() const
{
    const VehicleState* state = find(mLocalVehicleId);
    if (!state)
        return glm::vec3(0.0f);
    const PhysicalEntity* entity =
        PhysicalEntitySystem::instance().find(state->entityId);
    // Presentation pose: fixed-tick alpha for the local predicted chassis so the
    // camera never follows the raw 120 Hz step.
    return entity ? physicalEntityRenderPosition(*entity) : glm::vec3(0.0f);
}

bool VehicleSystem::resetToPose(uint32_t vehicleId, const glm::vec3& position,
                                float yawDegrees)
{
    VehicleState* state = find(vehicleId);
    if (!state)
        return false;
    PhysicalEntity* entity =
        PhysicalEntitySystem::instance().find(state->entityId);
    if (!entity)
        return false;
    const glm::quat attitude = glm::angleAxis(
        glm::radians(yawDegrees), glm::vec3(0.0f, 0.0f, 1.0f));
    entity->transform = glm::translate(glm::mat4(1.0f), position) *
                        glm::mat4_cast(attitude);
    entity->previousTransform = entity->transform;
    entity->orientation = glm::normalize(attitude);
    entity->velocity = glm::vec3(0.0f);
    entity->angularVelocity = glm::vec3(0.0f);
    entity->sleeping = false;
    entity->sleepTicks = 0;
    entity->renderPoseTimed = false;
    state->origin = position;
    state->originVelocity = glm::vec3(0.0f);
    state->originAngularVelocity = glm::vec3(0.0f);
    state->orientation = entity->orientation;
    gVehicleSurfaceFilters[vehicleId] = VehicleSurfaceFilter{};
    state->jumpCount = 0;
    state->jumpHeld = false;
    state->jumpHeldPrev = false;
    state->jumpPressed = false;
    state->hasFlipped = false;
    state->isFlipping = false;
    state->isJumping = false;
    state->hasJumped = false;
    state->flipTimer = 0.0f;
    state->jumpTimer = 0.0f;
    state->airTimeSinceJump = 0.0f;
    state->sideRestTicks = 0;
    state->sideRecoveryLogged = false;
    state->isAutoFlipping = false;
    state->autoFlipTimer = 0.0f;
    if (auto profile = profileFor(*state))
        state->boostCharge = profile->boost.max;
    RocketSimBackend::instance().resetCarState(*state, *entity);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.reset", std::to_string(vehicleId),
        "vehicle reset to spawn pose", 0,
        {{"vehicle_id", vehicleId},
         {"position", {position.x, position.y, position.z}},
         {"yaw_deg", yawDegrees}},
        __FILE__, __LINE__, __func__);
    return true;
}

void VehicleSystem::resetRestState(uint32_t vehicleId)
{
    gVehicleRestTicks[vehicleId] = 0;
    if (VehicleState* state = find(vehicleId))
        state->wasSleeping = false;
}

VehicleInput VehicleSystem::readLocalInput(const VehicleState& state)
{
    VehicleInput input;
    InputCommandSystem& commands = InputCommandSystem::instance();
    const GamepadInput& pad = GamepadInput::instance();
    auto profile = profileFor(state);

    // A local car with no resolved profile still drives from the pad, but every
    // key binding silently returns false because bindings live in the profile.
    // Log it once so "keys do nothing, pad works" is attributable.
    if (!profile && state.localDriver)
    {
        static bool sLogged = false;
        if (!sLogged)
        {
            sLogged = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "vehicle.input.no_profile", std::to_string(state.id),
                "local vehicle has no resolved profile; key bindings inactive", 0,
                {{"vehicle_id", state.id},
                 {"profile_id", state.profileId},
                 {"active_profile", mActiveProfileId}});
        }
    }

    const auto boundHeld = [&](const char* logical) {
        return profileBindingHeld(profile.get(), logical);
    };

    // Merge keyboard and pad by source. A disconnected, muted, or
    // uninitialized pad must not contribute a stale value that fights the
    // keyboard. Keep one value per positive channel; the physics step still
    // owns the signed drive (throttle - brake).
    const bool padValid =
        pad.virtualActive() || (pad.connected() && !pad.muted());
    const auto padAxis = [&](float value) { return padValid ? value : 0.0f; };
    const auto padButton = [&](bool heldValue) {
        return padValid && heldValue;
    };
    // R-RL-INPUT-CURVE-01: per-player curve profile keyed by local player id.
    uint32_t localPlayerId = 0;
    if (const auto* mp = ::mimita::game::mpContextPtr(); mp && mp->active)
        localPlayerId = mp->localPlayerId;

    const float keyThrottle = boundHeld("throttle") ? 1.0f : 0.0f;
    const float keyBrake = boundHeld("brake") ? 1.0f : 0.0f;
    input.throttle =
        std::max(keyThrottle, padAxis(pad.throttle(localPlayerId)));
    input.brake = std::max(keyBrake, padAxis(pad.brake(localPlayerId)));

    float padSteer = padAxis(pad.steer(localPlayerId));
    float padPitch = padAxis(pad.pitch(localPlayerId));
    // Cardinal stick gate: a mostly-left/right hold must not leak into
    // pitch, and a mostly-up/down hold must not leak into steer. Radial
    // deadzone prevents the same leak at rest.
    const float stickLength =
        std::sqrt(padSteer * padSteer + padPitch * padPitch);
    if (stickLength < 0.15f)
    {
        padSteer = 0.0f;
        padPitch = 0.0f;
    }
    else if (std::fabs(padSteer) > std::fabs(padPitch) * 1.6f)
        padPitch = 0.0f;
    else if (std::fabs(padPitch) > std::fabs(padSteer) * 1.6f)
        padSteer = 0.0f;

    float steer = padSteer;
    if (boundHeld("steerLeft"))
        steer = -1.0f;
    if (boundHeld("steerRight"))
        steer = 1.0f;
    input.steer = std::clamp(steer, -1.0f, 1.0f);

    const bool clutchKey = commands.isKeyHeld(GLFW_KEY_LEFT_SHIFT);
    input.clutch = state.mode == VehicleControlMode::Manual
                       ? (clutchKey ? 1.0f : 0.0f)
                       : 0.0f;

    input.boost = std::max(padButton(pad.boost()) ? 1.0f : 0.0f,
                           boundHeld("boost") ? 1.0f : 0.0f);

    input.jumpHeld = padButton(pad.jump()) || boundHeld("jump");
    input.powerslide = padButton(pad.powerslide()) ||
                       boundHeld("powerslideAirRoll");
    input.handbrake = input.powerslide ? 1.0f : 0.0f;

    // ── Rotational intent (air) ─────────────────────────────────────────
    // R1 is the free-air-roll modifier: airborne it remaps the horizontal
    // stick from yaw to roll. Square/Circle are directional air roll and stay
    // additive, so holding one against the stick makes yaw + roll == 0, which
    // is the Rocket League stall input. Pitch stays on the vertical stick, and
    // the throttle/brake keys double as pitch for keyboard-only players
    // exactly like Rocket League does.
    const float stickX = std::clamp(input.steer, -1.0f, 1.0f);
    input.pitch = std::clamp(
        padPitch + keyThrottle - keyBrake, -1.0f, 1.0f);
    float directionalRoll = 0.0f;
    if (padButton(pad.airRollLeft()) || boundHeld("airRollLeft"))
        directionalRoll -= 1.0f;
    if (padButton(pad.airRollRight()) || boundHeld("airRollRight"))
        directionalRoll += 1.0f;
    input.airRollModifier = input.powerslide;
    if (input.airRollModifier)
    {
        // R-RL-INPUT-CURVE-01: analog air roll uses its own configured curve
        // and source axis; Square/Circle directional roll stays binary +-1.
        float analogRoll = 0.0f;
        if (boundHeld("steerLeft"))
            analogRoll = -1.0f;
        else if (boundHeld("steerRight"))
            analogRoll = 1.0f;
        else if (pad.analogAirRollEnabled(localPlayerId))
        {
            const bool sourcePitch =
                std::string(pad.analogAirRollSourceAxis(localPlayerId)) ==
                "pitch";
            const bool gateOpen = sourcePitch
                ? std::fabs(padPitch) > 1e-5f
                : std::fabs(padSteer) > 1e-5f;
            if (gateOpen)
                analogRoll = pad.analogAirRoll(localPlayerId);
        }
        input.roll =
            std::clamp(analogRoll + directionalRoll, -1.0f, 1.0f);
        input.yaw = 0.0f;
    }
    else
    {
        input.roll = std::clamp(directionalRoll, -1.0f, 1.0f);
        input.yaw = stickX;
    }

    const bool engineKey = commands.isKeyHeld(GLFW_KEY_V);
    const bool modeKey = commands.isKeyHeld(GLFW_KEY_B);
    const bool shiftUpKey = commands.isKeyHeld(GLFW_KEY_X);
    const bool shiftDownKey = commands.isKeyHeld(GLFW_KEY_Z);

    input.engineToggle = engineKey && !mPrevEngineKey;
    input.modeToggle = modeKey && !mPrevModeKey;
    input.shiftUp = shiftUpKey && !mPrevShiftUpKey;
    input.shiftDown = shiftDownKey && !mPrevShiftDownKey;

    mPrevEngineKey = engineKey;
    mPrevModeKey = modeKey;
    mPrevShiftUpKey = shiftUpKey;
    mPrevShiftDownKey = shiftDownKey;
    return input;
}

uint32_t VehicleSystem::nearestVehicleToLocalPlayer(float maxDistance) const
{
    uint32_t best = 0;
    float bestDistance = maxDistance;
    for (const VehicleState& state : mVehicles)
    {
        const PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(state.entityId);
        if (!entity)
            continue;
        const float distance = glm::distance(
            glm::vec3(THE_PLAYER.pos), glm::vec3(entity->transform[3]));
        if (distance <= bestDistance)
        {
            bestDistance = distance;
            best = state.id;
        }
    }
    return best;
}

void VehicleSystem::pollLocalVehicleKey(uint32_t tick)
{
    if (mServerProcess)
        return;
    const bool held =
        InputCommandSystem::instance().isKeyHeld(GLFW_KEY_F);
    const bool pressed = held && !mPrevVehicleKey;
    mPrevVehicleKey = held;
    if (!pressed)
        return;

    if (mLocalVehicleId != 0)
    {
        VehicleState* mutableState = find(mLocalVehicleId);
        if (!mutableState)
            return;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.seat.key", std::to_string(mLocalVehicleId),
            "local pilot pressed F to exit the car", tick,
            {{"vehicle_id", mLocalVehicleId},
             {"action", "exit"},
             {"networked", mutableState->serverMirror},
             {"prompt_enabled", mExitPrompt}},
            __FILE__, __LINE__, __func__);
        if (mutableState->serverMirror)
            requestSeat(mutableState->id, -1, true);
        else
            exitLocalDriver();
        return;
    }

    // On foot: F enters the nearest car inside that car's configured
    // interaction radius, unless the active profile disables manual entry.
    enterNearestLocalVehicle(tick);
}

bool VehicleSystem::attemptManualSeatEntry(uint32_t tick)
{
    if (mLocalVehicleId != 0)
        return false;
    const bool allowed = mManualSeatEnter;
    enterNearestLocalVehicle(tick);
    return allowed;
}

void VehicleSystem::enterNearestLocalVehicle(uint32_t tick)
{
    if (!mManualSeatEnter)
    {
        static uint32_t sBlockedEnterLogTick = 0;
        if (sBlockedEnterLogTick == 0 || tick - sBlockedEnterLogTick >= 60u)
        {
            sBlockedEnterLogTick = tick;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "vehicle.seat.policy", mActiveProfileId,
                "F entry blocked by the active profile policy", tick,
                {{"action", "blocked_enter"},
                 {"profile", mActiveProfileId},
                 {"manual_seat_enter", 0},
                 {"manual_exit_allowed", 1},
                 {"blocked", 1}});
        }
        return;
    }
    const glm::vec3 playerPos(THE_PLAYER.pos);
    uint32_t bestId = 0;
    uint32_t nearestId = 0;
    float bestDistance = std::numeric_limits<float>::max();
    float bestRadius = 0.0f;
    float nearestDistance = std::numeric_limits<float>::max();
    float nearestRadius = 0.0f;
    for (const VehicleState& state : mVehicles)
    {
        const VehicleSpec* spec =
            VehicleConfigRegistry::instance().find(state.templateId);
        const PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(state.entityId);
        if (!spec || !entity)
            continue;
        const float distance = glm::distance(
            playerPos, glm::vec3(entity->transform[3]));
        const float radius = std::max(1.0f, spec->interactionRadius);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearestId = state.id;
            nearestRadius = radius;
        }
        if (distance <= radius && distance < bestDistance)
        {
            bestDistance = distance;
            bestRadius = radius;
            bestId = state.id;
        }
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.seat.key", std::to_string(bestId),
        "local pilot pressed F with no car; resolving the nearest vehicle",
        tick,
        {{"action", "enter_begin"},
         {"vehicle_id", bestId},
         {"nearest_vehicle_id", nearestId},
         {"nearest_distance_m", nearestDistance},
         {"nearest_radius_m", nearestRadius},
         {"player_pos", {playerPos.x, playerPos.y, playerPos.z}},
         {"prompt_enabled", mExitPrompt},
         {"networked", MP_CONTEXT.active}},
        __FILE__, __LINE__, __func__);
    if (bestId == 0)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.seat.key", std::to_string(nearestId),
            nearestId == 0
                ? "F enter rejected: no vehicle exists"
                : "F enter rejected: nearest vehicle is out of range",
            tick,
            {{"action", "enter_rejected"},
             {"reason", nearestId == 0 ? "no_vehicle" : "out_of_range"},
             {"nearest_vehicle_id", nearestId},
             {"nearest_distance_m", nearestDistance},
             {"nearest_radius_m", nearestRadius},
             {"player_pos", {playerPos.x, playerPos.y, playerPos.z}}},
            __FILE__, __LINE__, __func__);
        return;
    }
    const bool activated = activateVehicleInteraction(bestId, nullptr);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.seat.key", std::to_string(bestId),
        activated ? "local pilot requested entry into the nearest car"
                  : "local pilot F enter failed",
        tick,
        {{"action", activated ? "enter_requested" : "enter_failed"},
         {"vehicle_id", bestId},
         {"distance_m", bestDistance},
         {"interaction_radius_m", bestRadius},
         {"player_pos", {playerPos.x, playerPos.y, playerPos.z}},
         {"prompt_enabled", mExitPrompt},
         {"pending_seat_request", hasPendingSeatRequest()}},
        __FILE__, __LINE__, __func__);
}

bool VehicleSystem::pollLocalBallCam(const VehicleState& state, uint32_t tick)
{
    if (!state.localDriver || state.inputOverride)
        return false;
    const bool held = GamepadInput::instance().ballCam() ||
                      profileBindingHeld(profileFor(state).get(),
                                         "ballCam");
    const bool toggled = held && !mPrevBallCamHeld;
    mPrevBallCamHeld = held;
    if (!toggled)
        return false;
    VehicleState* mutableState = find(state.id);
    if (!mutableState)
        return false;
    mutableState->ballCam = !mutableState->ballCam;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.ballcam", std::to_string(state.id),
        "local driver toggled ball cam", tick,
        {{"vehicle_id", state.id},
         {"on", mutableState->ballCam},
         {"source", GamepadInput::instance().ballCam() ? "pad"
                                                       : "profile"}},
        __FILE__, __LINE__, __func__);
    return true;
}

bool VehicleSystem::requestArenaBallPass(uint32_t vehicleId,
                                         const char* source, uint32_t tick)
{
    VehicleState* state = find(vehicleId);
    PhysicalEntity* car =
        state ? PhysicalEntitySystem::instance().find(state->entityId) : nullptr;
    const glm::vec3 carPosition =
        car ? glm::vec3(car->transform[3]) : glm::vec3(0.0f);
    const glm::vec3 carVelocity = car ? car->velocity : glm::vec3(0.0f);
    // Send the request-time pose and velocity, not just a bare command. The
    // server plans from this state so a later packet arrival cannot change the
    // pass target. The client plans the same pass locally for immediate feel;
    // the server remains authoritative.
    char command[256];
    std::snprintf(command, sizeof(command),
                  "va_ball_pass %u %.6f %.6f %.6f %.6f %.6f %.6f",
                  static_cast<unsigned>(tick), carPosition.x, carPosition.y,
                  carPosition.z, carVelocity.x, carVelocity.y,
                  carVelocity.z);
    bool sent = false;
    if (::mimita::game::mpContextPtr() &&
        ::mimita::game::mpContextPtr()->active)
    {
        MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                       command);
        sent = true;
    }

    glm::vec3 predictedBefore(0.0f);
    glm::vec3 predictedAfter(0.0f);
    if (PhysicalEntity* ball = ArenaBall::find())
    {
        predictedBefore = ball->velocity;
        const ArenaBall::BallPassPlan plan = ArenaBall::planPass(
            glm::vec3(ball->transform[3]), carPosition, carVelocity);
        ball->velocity = plan.velocity;
        ball->angularVelocity = plan.spin;
        ball->sleeping = false;
        ball->sleepTicks = 0;
        ball->sleepAnchorValid = false;
        RocketSimBackend::instance().resetBallState(*ball);
        predictedAfter = ball->velocity;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.pass.predict", std::to_string(ball->networkId),
            "client predicted the request-time pass locally", tick,
            {{"vehicle_id", vehicleId},
             {"request_tick", tick},
             {"request_car_position",
              {carPosition.x, carPosition.y, carPosition.z}},
             {"request_car_velocity",
              {carVelocity.x, carVelocity.y, carVelocity.z}},
             {"velocity_before",
              {predictedBefore.x, predictedBefore.y, predictedBefore.z}},
             {"velocity_after",
              {predictedAfter.x, predictedAfter.y, predictedAfter.z}},
             {"speed_mps", plan.speed},
             {"target", {plan.target.x, plan.target.y, plan.target.z}}},
            __FILE__, __LINE__, __func__);
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.ballpass.request", std::to_string(vehicleId),
        sent ? "client requested a server ball pass with request-time pose"
             : "ball pass requested without an active server",
        tick,
        {{"vehicle_id", vehicleId},
         {"source", source ? source : ""},
         {"server_active", sent},
         {"request_tick", tick},
         {"request_car_position",
          {carPosition.x, carPosition.y, carPosition.z}},
         {"request_car_velocity",
          {carVelocity.x, carVelocity.y, carVelocity.z}},
         {"local_prediction", predictedAfter != glm::vec3(0.0f)}},
        __FILE__, __LINE__, __func__);
    return sent;
}

void VehicleSystem::pollLocalPass(const VehicleState& state, uint32_t tick)
{
    // D-pad left is the freeplay predictive pass. It is an edge, not a hold:
    // one request per press, same server path as va_ball_pass. Guard the local
    // driver before latching so a non-local vehicle cannot eat the edge.
    if (!state.localDriver || state.inputOverride)
        return;
    const bool held = GamepadInput::instance().passBall();
    const bool pressed = held && !mPrevPassHeld;
    mPrevPassHeld = held;
    if (!pressed)
        return;
    requestArenaBallPass(state.id, "pad", tick);
}

void VehicleSystem::pollLocalAirDribble(const VehicleState& state, uint32_t tick)
{
    // D-pad down is the deterministic wall air-dribble reset. It is an edge, so
    // one request per press, and the setup constants live on the server so the
    // same press produces the same ball/car state every time.
    if (!state.localDriver || state.inputOverride)
        return;
    const bool held = GamepadInput::instance().airDribble();
    const bool pressed = held && !mPrevAirDribbleHeld;
    mPrevAirDribbleHeld = held;
    if (!pressed)
        return;
    const bool sent = requestArenaAirDribble(tick);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "arena.air_dribble.request", std::to_string(state.id),
        "D-pad down requested the deterministic wall air-dribble setup", tick,
        {{"vehicle_id", state.id}, {"request_tick", tick},
         {"server_sent", sent}});
}

void VehicleSystem::pollLocalTrainingAction(const VehicleState& state,
                                            uint32_t tick, bool held,
                                            bool& previous,
                                            const char* command)
{
    if (!state.localDriver || state.inputOverride) return;
    const bool pressed = held && !previous;
    previous = held;
    if (!pressed) return;
    if (::mimita::game::mpContextPtr() &&
        ::mimita::game::mpContextPtr()->active) {
        MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                       command);
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "arena.training.request", std::to_string(state.id),
        "D-pad requested a host-approved authoritative training action", tick,
        {{"vehicle_id", state.id}, {"request_tick", tick},
         {"command", command}});
}

bool VehicleSystem::requestArenaAirDribble(uint32_t tick)
{
    char command[96];
    std::snprintf(command, sizeof(command), "va_air_dribble %u",
                  static_cast<unsigned>(tick));
    if (::mimita::game::mpContextPtr() &&
        ::mimita::game::mpContextPtr()->active)
    {
        MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(),
                                       command);
        return true;
    }
    return false;
}

void VehicleSystem::updateDrivetrain(VehicleState& state,
                                     const VehicleSpec& spec, float dt)
{
    state.shiftTimer = std::max(0.0f, state.shiftTimer - dt);
    state.clutchKickTimer = std::max(0.0f, state.clutchKickTimer - dt);
    state.autoShiftLockTimer =
        std::max(0.0f, state.autoShiftLockTimer - dt);

    state.throttle = std::clamp(state.throttle, 0.0f, 1.0f);
    state.brake = std::clamp(state.brake, 0.0f, 1.0f);
    state.steer = std::clamp(state.steer, -1.0f, 1.0f);
    state.handbrake = std::clamp(state.handbrake, 0.0f, 1.0f);

    const float clutchInput = std::clamp(state.clutch, 0.0f, 1.0f);
    state.clutch = state.mode == VehicleControlMode::Automatic
                       ? (state.shiftTimer > 0.0f ? 1.0f : 0.0f)
                       : clutchInput;

    const int maxGear = maxForwardGear(spec);

    if (state.mode == VehicleControlMode::Manual)
    {
        if ((state.flagsShiftUp || state.flagsShiftDown) &&
            state.clutch > 0.5f && state.shiftTimer <= 0.0f)
        {
            const int next = std::clamp(
                state.gear + (state.flagsShiftUp ? 1 : -1), -1, maxGear);
            if (next != state.gear)
            {
                state.gear = next;
                state.shiftTimer = spec.gearbox.shiftTime;
                state.autoShiftLockTimer = 1.5f;
            }
        }
    }
    else
    {
        // Sequential shift keys work in automatic mode too; they override the
        // automatic selector for the next gear and then the selector resumes.
        if ((state.flagsShiftUp || state.flagsShiftDown) &&
            state.shiftTimer <= 0.0f)
        {
            const int next = std::clamp(
                state.gear + (state.flagsShiftUp ? 1 : -1), -1, maxGear);
            if (next != state.gear)
            {
                state.gear = next;
                state.shiftTimer = spec.gearbox.shiftTime;
                state.autoShiftLockTimer = 1.5f;
            }
        }
        if (state.autoShiftLockTimer <= 0.0f)
        {
            if (state.gear == 0)
                state.gear = state.brake > 0.5f ? -1 : 1;
            if (state.gear == -1 && state.throttle > 0.1f &&
                std::fabs(state.speed) < 1.0f)
                state.gear = 1;
        }
        if (state.gear < -1)
            state.gear = -1;
        if (state.gear > maxGear)
            state.gear = maxGear;
    }
    state.flagsShiftUp = false;
    state.flagsShiftDown = false;

    // Wheel-driven engine speed.
    float drivenAngular = 0.0f;
    int driven = 0;
    for (size_t i = 0; i < spec.wheels.size() && i < state.wheels.size(); ++i)
    {
        if (!wheelIsDriven(spec, spec.wheels[i]))
            continue;
        drivenAngular += state.wheels[i].spinVelocity;
        ++driven;
    }
    if (driven > 0)
        drivenAngular /= static_cast<float>(driven);

    const float ratio = gearRatio(spec, state.gear) * spec.gearbox.finalDrive;
    float targetRpm = std::fabs(drivenAngular) * std::fabs(ratio) *
                      60.0f / (2.0f * kPi);
    if (!state.engineOn)
        targetRpm = 0.0f;
    else if (state.gear == 0 || state.clutch > 0.5f)
        targetRpm = spec.engine.idleRpm +
                    state.throttle *
                        (spec.engine.redlineRpm - spec.engine.idleRpm);

    targetRpm = std::clamp(targetRpm, 0.0f, spec.engine.redlineRpm * 1.05f);
    const float followRate =
        (state.gear == 0 || state.clutch > 0.5f) ? 8.0f : 24.0f;
    state.engineRpm += (targetRpm - state.engineRpm) *
                       std::min(1.0f, followRate * dt);
    state.engineRpm = std::clamp(state.engineRpm, 0.0f,
                                 spec.engine.redlineRpm * 1.05f);

    if (state.mode == VehicleControlMode::Automatic && state.engineOn &&
        state.shiftTimer <= 0.0f && state.autoShiftLockTimer <= 0.0f &&
        state.gear > 0)
    {
        if (state.engineRpm > spec.engine.redlineRpm * 0.85f &&
            state.gear < maxGear)
        {
            ++state.gear;
            state.shiftTimer = spec.gearbox.shiftTime;
        }
        else if (state.engineRpm < spec.engine.redlineRpm * 0.35f &&
                 state.gear > 1)
        {
            --state.gear;
            state.shiftTimer = spec.gearbox.shiftTime;
        }
    }

    float torque = sampleTorque(spec, state.engineRpm) * state.throttle;
    const float boostTarget =
        state.engineOn
            ? spec.engine.turboMaxBoost * state.throttle *
                  std::clamp(state.engineRpm / std::max(spec.engine.redlineRpm,
                                                        1.0f),
                             0.0f, 1.0f)
            : 0.0f;
    const float spool = std::max(spec.engine.turboLag, 0.05f);
    state.boost += (boostTarget - state.boost) *
                   std::min(1.0f, dt / spool);
    state.boost = std::clamp(state.boost, 0.0f, spec.engine.turboMaxBoost);
    torque *= 1.0f + state.boost;

    if (state.engineOn)
        torque -= spec.engine.frictionTorque;
    else
        torque = 0.0f;

    state.engineTorque = std::max(torque, 0.0f);

    // Engine torque reaction on the chassis (roll about local forward).
    if (PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(state.entityId))
    {
        if (state.engineTorque > 0.0f)
        {
            const glm::vec3 axis =
                glm::normalize(entity->orientation *
                               glm::vec3(1.0f, 0.0f, 0.0f));
            applyPhysicalEntityAngularImpulse(
                *entity, axis * (-state.engineTorque * 0.05f * dt));
        }
    }
}

void VehicleSystem::updateWheel(VehicleState& state, const VehicleSpec& spec,
                                int wheelIndex, float dt, const World& world,
                                const std::vector<int>& candidates)
{
    if (wheelIndex < 0 || wheelIndex >= static_cast<int>(spec.wheels.size()) ||
        wheelIndex >= static_cast<int>(state.wheels.size()))
        return;

    const VehicleWheelSpec& wheelSpec = spec.wheels[wheelIndex];
    VehicleWheelState& wheel = state.wheels[wheelIndex];
    PhysicalEntity* entity =
        PhysicalEntitySystem::instance().find(state.entityId);
    if (!entity)
        return;

    const glm::vec3 hub =
        glm::vec3(entity->transform * glm::vec4(wheelSpec.hub, 1.0f));
    glm::vec3 axis = entity->orientation * wheelSpec.suspensionAxis;
    if (glm::dot(axis, axis) < 1e-6f)
        axis = glm::vec3(0.0f, 0.0f, -1.0f);
    axis = glm::normalize(axis);

    const float ratio = gearRatio(spec, state.gear) * spec.gearbox.finalDrive;
    const int drivenCount = std::max(1, drivenWheelCount(spec));
    const float reflectedInertia =
        spec.engine.inertia * ratio * ratio / static_cast<float>(drivenCount) *
        (1.0f - state.clutch);
    const float spinInertia =
        wheelInertia(wheelSpec) +
        (wheelIsDriven(spec, wheelSpec) ? reflectedInertia : 0.0f);

    const float maxDistance =
        wheelSpec.restLength + wheelSpec.travel + wheelSpec.radius + 0.5f;
    float hitDistance = 0.0f;
    glm::vec3 normal(0.0f, 0.0f, 1.0f);
    int hitTriangleId = -1;
    const bool hit = raycastCandidates(world, hub, axis, maxDistance,
                                       candidates, hitDistance, normal,
                                       &hitTriangleId);
    wheel.rayHit = hit;
    wheel.contactTriangleId = hitTriangleId;
    wheel.rayDistance = hit ? hitDistance : 0.0f;
    wheel.rayMaxDistance = maxDistance;
    wheel.suspensionLength = hit ? hitDistance - wheelSpec.radius : 0.0f;
    const float restDistance = wheelSpec.restLength + wheelSpec.radius;
    const bool inContact =
        hit && hitDistance <= restDistance + wheelSpec.travel;

    // Wall-contact diagnostic. At speed the car can be held near a curved wall
    // by adhesion while every wheel ray misses or is out of contact range;
    // grounded_wheels then stays 0 and drive/jump do not work. This bounded
    // sample shows whether the gap (hit but out of range) or a ray miss is the
    // first divergence.
    if (state.localDriver)
    {
        const glm::vec3 carUp = glm::normalize(
            entity->orientation * glm::vec3(0.0f, 0.0f, 1.0f));
        const float speed = glm::length(entity->velocity);
        if (std::fabs(carUp.z) < 0.7f && speed > 8.0f)
        {
            static uint64_t sLastWallGapTick = 0;
            const uint64_t nowTick =
                PhysicalEntitySystem::instance().simulationTick();
            if (sLastWallGapTick == 0 || nowTick > sLastWallGapTick + 30u)
            {
                sLastWallGapTick = nowTick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.wall.gap", std::to_string(state.id),
                    "wall wheel ray gap diagnostic", nowTick,
                    {{"vehicle_id", state.id},
                     {"speed_mps", speed},
                     {"car_up_z", carUp.z},
                     {"chassis_contact", entity->lastContactedWorld},
                     {"hub", {hub.x, hub.y, hub.z}},
                     {"axis", {axis.x, axis.y, axis.z}},
                     {"ray_hit", hit},
                     {"ray_distance_m", hitDistance},
                     {"ray_max_distance_m", maxDistance},
                     {"rest_distance_m", restDistance},
                     {"travel_m", wheelSpec.travel},
                     {"in_contact_range", inContact},
                     {"grounded", wheel.grounded},
                     {"contact_normal", {normal.x, normal.y, normal.z}},
                     {"triangle", hitTriangleId}},
                    __FILE__, __LINE__, __func__);
            }
        }
    }

    wheel.previousCompression = wheel.compression;
    wheel.grounded = false;
    wheel.load = 0.0f;
    wheel.slipRatio = 0.0f;
    wheel.slipAngle = 0.0f;

    if (inContact)
    {
        if (glm::dot(normal, axis) > 0.0f)
            normal = -normal;
        normal = glm::normalize(normal);
        // The ramp profile is a triangulated curve; the nearest-triangle
        // normal steps at each seam and the suspension/friction direction
        // jerks with it. Low-pass only when the new normal is close, so a real
        // surface change (floor -> wall) is not smoothed away.
        if (glm::dot(wheel.contactNormal, wheel.contactNormal) > 1e-4f &&
            glm::dot(wheel.contactNormal, normal) > 0.3f)
            normal = glm::normalize(
                glm::mix(wheel.contactNormal, normal, 0.20f));
        const float suspensionLength = hitDistance - wheelSpec.radius;
        const float rawCompression =
            wheelSpec.restLength - suspensionLength;
        wheel.compression =
            std::clamp(rawCompression, 0.0f, wheelSpec.travel);
        const float compressionVelocity =
            std::clamp((wheel.compression - wheel.previousCompression) / dt,
                       -5.0f, 5.0f);
        wheel.compressionVelocity = compressionVelocity;
        const float damperScale =
            compressionVelocity < 0.0f ? spec.reboundScale : 1.0f;
        float springForce = wheelSpec.springRate * state.springScale *
                                wheel.compression +
                            wheelSpec.damperRate * state.damperScale *
                                damperScale * compressionVelocity;
        if (rawCompression > wheelSpec.travel)
        {
            const float bump = std::min(rawCompression - wheelSpec.travel,
                                        wheelSpec.travel);
            const float bumpStiffness =
                spec.bumpStopStiffness > 0.0f
                    ? spec.bumpStopStiffness
                    : wheelSpec.springRate * 4.0f;
            const float bumpDamping =
                spec.bumpStopDamping > 0.0f ? spec.bumpStopDamping
                                            : wheelSpec.damperRate;
            springForce +=
                (bumpStiffness * state.springScale * bump +
                 bumpDamping * state.damperScale * compressionVelocity) *
                0.5f;
        }
        // Rebound damping must be allowed to pull the chassis down. Clamping
        // the spring force at zero removed rebound entirely and produced a
        // 60 Hz pogo/roll oscillation; the tire still only sees positive load.
        springForce = std::clamp(springForce, -spec.tire.nominalLoad,
                                 spec.maxSuspensionForce);
        wheel.grounded = true;
        wheel.load = std::max(springForce, 0.0f);
        wheel.contactPoint = hub + axis * hitDistance;
        wheel.contactNormal = normal;

        // Suspension pushes the chassis up along -axis.
        applyPhysicalEntityImpulse(*entity, (-axis * springForce) * dt, hub);

        glm::vec3 forward = entity->orientation * glm::vec3(1.0f, 0.0f, 0.0f);
        forward -= normal * glm::dot(forward, normal);
        if (glm::dot(forward, forward) < 1e-6f)
            forward = glm::vec3(1.0f, 0.0f, 0.0f);
        forward = glm::normalize(forward);
        glm::vec3 right = glm::normalize(glm::cross(normal, forward));

        auto profile = profileFor(state);
        const float maxAngleDeg = profile
                                      ? profile->steering.maxAngleDeg
                                      : spec.steering.maxAngleDeg;
        const float speedFalloff = profile
                                       ? profile->steering.speedFalloff
                                       : spec.steering.speedFalloff;
        const float steeringReturnRate = profile
                                             ? profile->steering.returnRate
                                             : spec.steering.returnRate;

        float steerTarget = glm::radians(wheelSpec.toeDeg);
        if (wheelSpec.steer)
        {
            const float falloff =
                1.0f - std::clamp(std::fabs(state.speed) *
                                      speedFalloff / 30.0f,
                                  0.0f, 0.85f);
            float ackermannScale = 1.0f;
            if (spec.steering.ackermann > 0.0f &&
                std::fabs(state.steer) > 0.01f)
            {
                const bool inner =
                    (state.steer > 0.0f) == (wheelSpec.hub.y < 0.0f);
                ackermannScale = inner
                                     ? 1.0f + 0.25f *
                                                  spec.steering.ackermann
                                     : 1.0f - 0.15f *
                                                  spec.steering.ackermann;
            }
            steerTarget += state.steer * spec.steering.directionSign *
                           glm::radians(maxAngleDeg) *
                           falloff * ackermannScale;
        }
        const float returnRate =
            std::fabs(steerTarget) < 1e-4f ? steeringReturnRate : 10.0f;
        wheel.steerAngle +=
            (steerTarget - wheel.steerAngle) *
            std::min(1.0f, returnRate * dt);

        const glm::quat steerRotation =
            glm::angleAxis(wheel.steerAngle, normal);
        const glm::vec3 wheelForward = steerRotation * forward;
        const glm::vec3 wheelRight = steerRotation * right;

        const glm::vec3 contactVelocity =
            physicalEntityPointVelocity(*entity, wheel.contactPoint);
        const float longSpeed = glm::dot(contactVelocity, wheelForward);
        const float latSpeed = glm::dot(contactVelocity, wheelRight);
        const float lowSpeed = std::max(spec.tire.lowSpeed, 0.01f);
        const float surfaceSpeed = wheel.spinVelocity * wheelSpec.radius;
        wheel.slipRatio =
            (surfaceSpeed - longSpeed) /
            std::max(std::fabs(longSpeed), lowSpeed);
        wheel.slipAngle = std::atan2(latSpeed,
                                     std::max(std::fabs(longSpeed), lowSpeed));

        const float normalizedRatio =
            wheel.slipRatio / std::max(spec.tire.peakSlipRatio, 0.01f);
        const float normalizedAngle =
            wheel.slipAngle / std::max(spec.tire.peakSlipAngle, 0.01f);
        const float combined =
            std::sqrt(normalizedRatio * normalizedRatio +
                      normalizedAngle * normalizedAngle);
        if (combined > 1e-4f)
        {
            float mu = spec.tire.mu * state.gripScale *
                       (1.0f - spec.tire.loadSensitivity *
                                   (wheel.load - spec.tire.nominalLoad));
            mu = std::clamp(mu, 0.05f, spec.tire.mu * state.gripScale * 2.0f);
            // RocketSim NON_STICKY_FRICTION_FACTOR_CURVE: with no throttle,
            // wheel friction drops to 0.1 on a wall, 0.5 at 45 degrees, and 1.0
            // on the floor. This is what lets a car slide along a wall or roof
            // without catching while still gripping a flat floor.
            if (std::fabs(state.throttle) < 0.05f)
            {
                const float nz = std::clamp(
                    std::fabs(wheel.contactNormal.z), 0.0f, 1.0f);
                const float nonSticky =
                    nz < 0.7075f
                        ? 0.1f + (0.5f - 0.1f) * (nz / 0.7075f)
                        : 0.5f + (1.0f - 0.5f) *
                                     ((nz - 0.7075f) / (1.0f - 0.7075f));
                mu *= nonSticky;
            }
            const float speed01 =
                std::clamp(std::fabs(longSpeed) / lowSpeed, 0.0f, 1.0f);
            mu *= spec.tire.lowSpeedGrip +
                  (1.0f - spec.tire.lowSpeedGrip) * speed01;
            if (state.handbrake > 0.01f && wheelSpec.hub.x < 0.0f)
                mu *= profile ? profile->powerslide.gripScale
                              : spec.brakes.handbrakeGripScale;
            const float tireLoad =
                std::min(wheel.load,
                         spec.tire.nominalLoad * spec.tire.maxLoadScale);
            const float forceFraction = std::min(combined, 1.0f);
            const float forceMagnitude = mu * tireLoad * forceFraction *
                                         spec.tire.slipStiffness;
            const glm::vec3 forceDirection =
                (wheelForward * normalizedRatio -
                 wheelRight * normalizedAngle) /
                combined;
            glm::vec3 force = forceDirection * forceMagnitude;
            force += wheelRight *
                     (spec.tire.camberGain *
                      glm::radians(wheelSpec.camberDeg) * wheel.load);
            applyPhysicalEntityImpulse(*entity, force * dt,
                                       wheel.contactPoint);
            wheel.spinVelocity -=
                glm::dot(force, wheelForward) * wheelSpec.radius /
                spinInertia * dt;

            // A non-driven wheel has no engine torque to balance the tire
            // reaction; relax it toward the rolling speed so it cannot enter a
            // numerical spin-up loop on a seam or slope.
            if (!wheelIsDriven(spec, wheelSpec))
            {
                const float targetSpin =
                    longSpeed / std::max(wheelSpec.radius, 0.01f);
                wheel.spinVelocity +=
                    (targetSpin - wheel.spinVelocity) *
                    std::min(1.0f, 12.0f * dt);
            }
        }

        if (spec.tire.rollingResistance > 0.0f && wheel.load > 0.0f)
        {
            const glm::vec2 planar(contactVelocity.x, contactVelocity.y);
            const float planarSpeed = glm::length(planar);
            if (planarSpeed > 0.01f)
            {
                const glm::vec3 rollingDirection =
                    glm::vec3(-planar.x / planarSpeed,
                              -planar.y / planarSpeed, 0.0f);
                applyPhysicalEntityImpulse(
                    *entity,
                    rollingDirection * (wheel.load *
                                        spec.tire.rollingResistance * dt),
                    wheel.contactPoint);
            }
        }
    }
    else
    {
        wheel.compression = 0.0f;
        wheel.compressionVelocity = 0.0f;
    }

    // Drivetrain and brakes act on the wheel spin even in the air.
    if (state.engineOn && wheelIsDriven(spec, wheelSpec) &&
        ratio != 0.0f)
    {
        const float kick = state.clutchKickTimer > 0.0f
                               ? (1.0f + spec.engine.clutchKickBoost)
                               : 1.0f;
        const float driveTorque =
            state.engineTorque * state.torqueScale * kick *
            (1.0f - state.clutch) * ratio * 0.9f /
            static_cast<float>(drivenCount);
        wheel.spinVelocity += driveTorque / spinInertia * dt;
    }

    if (wheelSpec.brake)
    {
        float brakeTorque = state.brake * spec.brakes.maxTorque;
        if (state.handbrake > 0.0f && wheelSpec.hub.x < 0.0f)
            brakeTorque += state.handbrake * spec.brakes.handbrakeTorque;
        const float maxDelta = brakeTorque * dt / spinInertia;
        if (std::fabs(wheel.spinVelocity) <= maxDelta)
            wheel.spinVelocity = 0.0f;
        else
            wheel.spinVelocity -=
                std::copysign(maxDelta, wheel.spinVelocity);
    }

    if (spec.coastSpinDamping > 0.0f &&
        state.throttle < 0.01f && state.brake < 0.01f &&
        state.handbrake < 0.01f)
    {
        wheel.spinVelocity *= std::max(
            0.0f, 1.0f - spec.coastSpinDamping * dt);
    }
    wheel.spinVelocity = std::clamp(wheel.spinVelocity,
                                    -wheelSpec.maxSpinVelocity,
                                    wheelSpec.maxSpinVelocity);
    if (!wheel.grounded)
        wheel.spinVelocity *= std::max(0.0f, 1.0f - 2.0f * dt);
    wheel.spinAngle += wheel.spinVelocity * dt;
    if (wheel.spinAngle > 2.0f * kPi)
        wheel.spinAngle -= 2.0f * kPi;
    else if (wheel.spinAngle < -2.0f * kPi)
        wheel.spinAngle += 2.0f * kPi;
}

namespace {
// RocketSim car model: four raycast wheels, suspension force at the contact
// point, lateral friction applied at the centre-of-mass height (so it produces
// no rolling torque), drive along the contact tangent. This replaces the
// legacy spring/tire/wall-assist stack for profiles with `rocketsimModel`.
struct RlParityContact
{
    bool contact = false;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
};
std::unordered_map<uint32_t, std::array<RlParityContact, 4>> gRlParityContacts;

void rlParityWheels(VehicleState& state, const VehicleSpec& spec,
                    const VehicleProfile& profile, float dt,
                    const World& world, const std::vector<int>& candidates)
{
    PhysicalEntity* entity =
        PhysicalEntitySystem::instance().find(state.entityId);
    if (!entity)
        return;

    const int count =
        std::min<int>({static_cast<int>(spec.wheels.size()),
                       static_cast<int>(state.wheels.size()), 4});
    auto& contacts = gRlParityContacts[state.id];
    for (RlParityContact& c : contacts)
        c = RlParityContact{};

    const glm::vec3 up =
        glm::normalize(entity->orientation * glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 forward =
        glm::normalize(entity->orientation * glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::vec3 right =
        glm::normalize(entity->orientation * glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::vec3 com = physicalEntityCenterOfMassWorld(*entity);
    const float mass = std::max(entity->mass, 1.0f);
    // Per-tick experiment samples are owner diagnostics: they are built only
    // when the vehicle physics trace category is on, so ordinary play pays
    // nothing and the journal stays bounded (docs/specs/vehicles/rl-freeplay-1to1.md §8a).
    const bool samplesEnabled = vehiclePhysicsTraceEnabled();
    // Creator feel-tuning surface: every value below defaults to the
    // compile-time constant, so an absent profile block is the baseline.
    const VehiclePhysicsTuningProfile& tuning = profile.physicsTuning;
    // Profile curves override the reference curves only when present, so the
    // default path keeps reading rl-constants.h as the single baseline owner.
    const auto sampleLateralFriction = [&tuning](float input) {
        return tuning.lateralFriction.empty()
                   ? mimita::rl::curve(mimita::rl::kLateralFriction, input)
                   : vehicleProfileCurveSample(tuning.lateralFriction, input,
                                               0.2f);
    };
    const auto sampleHandbrakeLat = [&tuning](float input) {
        return tuning.handbrakeLatFrictionFactor.empty()
                   ? mimita::rl::curve(mimita::rl::kHandbrakeLatFrictionFactor,
                                       input)
                   : vehicleProfileCurveSample(
                         tuning.handbrakeLatFrictionFactor, input, 0.1f);
    };
    const auto sampleHandbrakeLong = [&tuning](float input) {
        return tuning.handbrakeLongFrictionFactor.empty()
                   ? mimita::rl::curve(mimita::rl::kHandbrakeLongFrictionFactor,
                                       input)
                   : vehicleProfileCurveSample(
                         tuning.handbrakeLongFrictionFactor, input, 0.5f);
    };
    const auto sampleSteerAngle = [&tuning](float input) {
        return tuning.steerAngleFromSpeed.empty()
                   ? mimita::rl::curve(mimita::rl::kSteerAngleFromSpeed, input)
                   : vehicleProfileCurveSample(tuning.steerAngleFromSpeed,
                                               input, 0.03454f);
    };
    const auto samplePowerslideSteer = [&tuning](float input) {
        return tuning.powerslideSteerAngleFromSpeed.empty()
                   ? mimita::rl::curve(
                         mimita::rl::kPowerslideSteerAngleFromSpeed, input)
                   : vehicleProfileCurveSample(
                         tuning.powerslideSteerAngleFromSpeed, input, 0.12610f);
    };
    const glm::vec3 preVelocity = entity->velocity;
    const glm::vec3 preAngularVelocity = entity->angularVelocity;

    // RocketSim's two passes. Pass 1 computes every wheel's raycast, suspension
    // force, friction impulse and drive delta from the SAME pre-force chassis
    // state; pass 2 applies them. The old loop applied suspension before the
    // next wheel's friction was measured, so wheel 0 changed wheel 1's result.
    std::array<glm::vec3, 4> pushbackImpulses{};
    std::array<glm::vec3, 4> suspensionImpulses{};
    std::array<glm::vec3, 4> frictionImpulses{};
    std::array<glm::vec3, 4> frictionPoints{};
    std::array<glm::vec3, 4> driveDeltas{};

    // Pass 1: raycasts and suspension geometry.
    int contactCount = 0;
    // Bounded wall/ceiling contact envelope. The rl_arena shell bows outward
    // between the lower wall and the top curve by up to ~0.24 m, beyond the
    // reference ray reach (rest + travel + radius - SUSPENSION_SUBTRACTION).
    // A wheel may still report a real ray hit inside this envelope; it gets no
    // load until the suspension compresses, so this is contact evidence, not a
    // hidden force. Never applied when the car is upright (up.z >= 0.7), so a
    // car hovering above the floor cannot report grounded.
    const float wallContactExtraReachM = tuning.wallExtraReachM;
    // R-RL-WHEEL-CONTACT-KIND-01: a sample's solid source is journaled both for
    // the best ray and per sample so the overlay's endpoint can be attributed.
    const auto solidIdFor = [&world](int triangle) -> unsigned int {
        if (triangle < 0 ||
            static_cast<size_t>(triangle) >= world.collision().collisionMesh.solidIds.size())
            return 0u;
        return world.collision().collisionMesh.solidIds[static_cast<size_t>(triangle)];
    };
    for (int i = 0; i < count; ++i)
    {
        const VehicleWheelSpec& ws = spec.wheels[i];
        VehicleWheelState& wheel = state.wheels[i];
        const glm::vec3 previousContactNormal = wheel.contactNormal;
        const int previousContactTriangle = wheel.contactTriangleId;
        const glm::vec3 hub =
            glm::vec3(entity->transform * glm::vec4(ws.hub, 1.0f));
        glm::vec3 dir = entity->orientation * ws.suspensionAxis;
        if (glm::dot(dir, dir) < 1e-6f)
            dir = glm::vec3(0.0f, 0.0f, -1.0f);
        dir = glm::normalize(dir);
        wheel.rayOrigin = hub;
        wheel.rayDirection = dir;

        const float travel = std::max(ws.travel, 0.01f);
        // RocketSim subtracts MAX_SUSPENSION_TRAVEL from the configured rest
        // length before handing it to the raycast vehicle.
        const float rest = std::max(
            ws.restLength - tuning.suspensionMaxTravelM, 0.01f);
        const float radius =
            std::max(ws.radius * profile.wheelContact.radiusScale, 0.01f);
        const float rayLength = std::max(
            (rest + travel + radius) * profile.wheelContact.reachScale -
                tuning.suspensionSubtractionM,
            0.01f);
        // Three rays across the visual wheel width. One centre line cannot
        // represent a 0.22 m wheel; the inner/outer rays make the collider
        // match what the player sees without changing the RocketSim numbers.
        const glm::vec3 widthAxis = glm::normalize(
            entity->orientation * ws.spinAxis);
        const float halfWidth =
            0.5f * std::max(ws.width, 0.01f) *
            profile.wheelContact.widthScale;
        float distance = std::numeric_limits<float>::max();
        glm::vec3 normal(0.0f, 0.0f, 1.0f);
        int triangleId = -1;
        bool hit = false;
        glm::vec3 bestOrigin = hub;
        // Continuous wheel query. The ray is the vehicle's only wall contact at
        // speed; when the car crosses the floor-to-wall seam between 120 Hz
        // poses the current hardpoint ray can miss while the previous pose was
        // still on the surface. Sample the suspension along the tick's motion
        // instead of lengthening the ray (RocketSim/Bullet use rest+radius).
        const bool previouslyGrounded = wheel.grounded;
        const glm::vec3 prevHub = glm::vec3(
            entity->previousTransform * glm::vec4(ws.hub, 1.0f));
        bool sweptHitAny = false;
        bool extendedReachHit = false;
        bool anyPrimaryInReach = false;
        VehicleWheelState::ContactKind bestKind =
            VehicleWheelState::ContactKind::Miss;
        float bestMaxDistance = rayLength;
        glm::vec3 bestPoint = hub;
        for (int ray = 0; ray < VehicleWheelState::kContactRayCount; ++ray)
        {
            const float offset =
                (static_cast<float>(ray) -
                 static_cast<float>(VehicleWheelState::kContactRayCount / 2)) *
                halfWidth;
            const glm::vec3 origin = hub + widthAxis * offset;
            float rayDistance = 0.0f;
            glm::vec3 rayNormal(0.0f, 0.0f, 1.0f);
            int rayTriangle = -1;
            bool rayHit = raycastCandidates(
                world, origin, dir, rayLength, candidates, rayDistance,
                rayNormal, &rayTriangle);
            glm::vec3 rayOrigin = origin;
            bool sweptHit = false;
            VehicleWheelState::ContactKind kind =
                VehicleWheelState::ContactKind::Miss;
            float sampleMaxDistance = rayLength;
            if (rayHit)
                kind = VehicleWheelState::ContactKind::PrimaryInReach;
            if (!rayHit && previouslyGrounded)
            {
                const float samples[2] = {0.5f, 0.0f};
                for (float alpha : samples)
                {
                    const glm::vec3 sampleOrigin =
                        glm::mix(prevHub, hub, alpha) + widthAxis * offset;
                    float sampleDistance = 0.0f;
                    glm::vec3 sampleNormal(0.0f, 0.0f, 1.0f);
                    int sampleTriangle = -1;
                    if (!raycastCandidates(world, sampleOrigin, dir, rayLength,
                                           candidates, sampleDistance,
                                           sampleNormal, &sampleTriangle))
                        continue;
                    rayHit = true;
                    sweptHit = true;
                    kind = VehicleWheelState::ContactKind::Swept;
                    rayOrigin = sampleOrigin;
                    // R-RL-WHEEL-CONTACT-KIND-01: the distance belongs to the
                    // sample's own origin. Measuring |point - hub| here and
                    // re-applying it from the sample origin displaced the
                    // contact point by up to one tick of motion.
                    rayDistance = sampleDistance;
                    rayNormal = sampleNormal;
                    rayTriangle = sampleTriangle;
                    break;
                }
            }
            if (sweptHit)
            {
                sweptHitAny = true;
                // R-RL-WALL-SEAM-01: sweep recovery is a special case.
                static thread_local uint64_t sLastSpecialSweepTick = 0;
                const uint64_t sweepTick =
                    PhysicalEntitySystem::instance().simulationTick();
                if (sweepTick > sLastSpecialSweepTick + 30u)
                {
                    sLastSpecialSweepTick = sweepTick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics,
                        StructuredLevel::Important,
                        "vehicle.special_case", std::to_string(state.id),
                        "swept wheel recovery kept a seam contact",
                        static_cast<uint32_t>(sweepTick),
                        {{"vehicle_id", state.id},
                         {"kind", "wheel_sweep"},
                         {"wheel", i},
                         {"ray_distance_m", rayDistance},
                         {"ray_length_m", rayLength}},
                        __FILE__, __LINE__, __func__);
                }
            }
            if (!rayHit && up.z < 0.7f)
            {
                // Wall/ceiling-only extended contact envelope. Requires a real
                // ray hit; the suspension clamps compression to zero beyond the
                // free length, so no force is applied from this distance.
                float extendedDistance = 0.0f;
                glm::vec3 extendedNormal(0.0f, 0.0f, 1.0f);
                int extendedTriangle = -1;
                if (raycastCandidates(world, origin, dir,
                                      rayLength + wallContactExtraReachM,
                                      candidates, extendedDistance,
                                      extendedNormal, &extendedTriangle))
                {
                    rayHit = true;
                    rayDistance = extendedDistance;
                    rayNormal = extendedNormal;
                    rayTriangle = extendedTriangle;
                    extendedReachHit = true;
                    kind = VehicleWheelState::ContactKind::PrimaryExtended;
                    sampleMaxDistance =
                        rayLength + wallContactExtraReachM;
                    // R-RL-WALL-SEAM-01: every envelope use is explicit.
                    static thread_local uint64_t sLastSpecialReachTick = 0;
                    const uint64_t reachTick =
                        PhysicalEntitySystem::instance().simulationTick();
                    if (reachTick > sLastSpecialReachTick + 30u)
                    {
                        sLastSpecialReachTick = reachTick;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Physics,
                            StructuredLevel::Important,
                            "vehicle.special_case", std::to_string(state.id),
                            "wall/ceiling contact envelope used",
                            static_cast<uint32_t>(reachTick),
                            {{"vehicle_id", state.id},
                             {"kind", "wall_extra_reach"},
                             {"wheel", i},
                             {"extra_reach_m", wallContactExtraReachM},
                             {"ray_distance_m", extendedDistance},
                             {"ray_length_m", rayLength},
                             {"factor", extendedDistance /
                                            std::max(rayLength, 1e-4f)}},
                            __FILE__, __LINE__, __func__);
                    }
                }
            }
            if (!rayHit)
            {
                wheel.raySampleHit[ray] = false;
                wheel.raySampleOrigin[ray] = rayOrigin;
                wheel.raySampleDistance[ray] = 0.0f;
                wheel.raySampleMaxDistance[ray] = sampleMaxDistance;
                wheel.raySampleKind[ray] = VehicleWheelState::ContactKind::Miss;
                wheel.raySampleHitPoint[ray] = rayOrigin + dir * sampleMaxDistance;
                wheel.raySampleTriangle[ray] = -1;
                wheel.raySampleSolidId[ray] = 0u;
                wheel.raySampleNormal[ray] = -dir;
                continue;
            }
            const glm::vec3 rayPoint = rayOrigin + dir * rayDistance;
            glm::vec3 seamNormal;
            if (physicalEntityInternalEdgeNormal(world.collision().collisionMesh,
                                                 rayTriangle, rayPoint,
                                                 seamNormal))
                rayNormal = seamNormal;
            if (glm::dot(rayNormal, dir) > 0.0f)
                rayNormal = -rayNormal;
            rayNormal = glm::normalize(rayNormal);
            wheel.raySampleHit[ray] = true;
            wheel.raySampleOrigin[ray] = rayOrigin;
            wheel.raySampleDistance[ray] = rayDistance;
            wheel.raySampleMaxDistance[ray] = sampleMaxDistance;
            wheel.raySampleKind[ray] = kind;
            wheel.raySampleHitPoint[ray] = rayPoint;
            wheel.raySampleTriangle[ray] = rayTriangle;
            wheel.raySampleSolidId[ray] = solidIdFor(rayTriangle);
            wheel.raySampleNormal[ray] = rayNormal;
            if (kind == VehicleWheelState::ContactKind::PrimaryInReach)
                anyPrimaryInReach = true;
            const float contactDistance = glm::length(rayPoint - hub);
            if (!hit || contactDistance < distance)
            {
                hit = true;
                distance = contactDistance;
                normal = rayNormal;
                triangleId = rayTriangle;
                bestOrigin = rayOrigin;
                bestPoint = rayPoint;
                bestKind = kind;
                bestMaxDistance = sampleMaxDistance;
            }
        }

        // Along-surface probes. The three width rays spread across the wheel
        // width, which is horizontal when the car drives on a wall, so a
        // surface that curves along the climb direction is invisible to them.
        // Probe fore and aft in the suspension plane and accept a real
        // in-reach hit as the load-bearing contact. Only runs when no width ray
        // is in reach, so normal driving pays nothing.
        if (!anyPrimaryInReach)
        {
            glm::vec3 alongAxis = glm::cross(widthAxis, dir);
            if (glm::dot(alongAxis, alongAxis) > 1e-8f)
                alongAxis = glm::normalize(alongAxis);
            else
                alongAxis = glm::vec3(0.0f);
            const float alongOffset = std::max(0.5f * std::max(ws.width, 0.01f) *
                                                   profile.wheelContact.widthScale,
                                               0.08f) * 1.6f;
            for (float sign : {1.0f, -1.0f})
            {
                const glm::vec3 origin = hub + alongAxis * (alongOffset * sign);
                float probeDistance = 0.0f;
                glm::vec3 probeNormal(0.0f, 0.0f, 1.0f);
                int probeTriangle = -1;
                if (!raycastCandidates(world, origin, dir, rayLength, candidates,
                                       probeDistance, probeNormal,
                                       &probeTriangle))
                    continue;
                const glm::vec3 probePoint = origin + dir * probeDistance;
                const float contactDistance = glm::length(probePoint - hub);
                if (hit && contactDistance >= distance)
                    continue;
                hit = true;
                distance = contactDistance;
                normal = probeNormal;
                triangleId = probeTriangle;
                bestOrigin = origin;
                bestPoint = probePoint;
                bestKind = VehicleWheelState::ContactKind::PrimaryInReach;
                bestMaxDistance = rayLength;
                anyPrimaryInReach = true;
            }
        }

        wheel.rayHit = hit;
        wheel.contactTriangleId = triangleId;
        wheel.rayDistance = hit ? distance : 0.0f;
        wheel.rayKind = anyPrimaryInReach
                            ? VehicleWheelState::ContactKind::PrimaryInReach
                            : bestKind;
        // Per-sample limits are the truth (R-RL-WHEEL-CONTACT-KIND-01); the
        // wheel-level value is only the selected sample's limit.
        wheel.rayMaxDistance = hit ? bestMaxDistance : rayLength;
        const uint32_t solidId = solidIdFor(triangleId);
        const char* surfaceSource = solidId == 0u ? "glb" : "authored_block";
        // R-RL-WALL-SEAM-01: surface-source and normal-step evidence on a
        // grounded wheel. A seam is a real normal/source change, not a reason
        // to add adhesion.
        if (previouslyGrounded && hit)
        {
            const float normalDot = glm::dot(previousContactNormal, normal);
            const bool triangleChanged =
                previousContactTriangle >= 0 && triangleId >= 0 &&
                previousContactTriangle != triangleId;
            if (triangleChanged || normalDot < 0.94f)
            {
                static thread_local uint64_t sLastSeamLogTick = 0;
                const uint64_t seamTick =
                    PhysicalEntitySystem::instance().simulationTick();
                if (seamTick > sLastSeamLogTick + 15u)
                {
                    sLastSeamLogTick = seamTick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics,
                        StructuredLevel::Important,
                        "vehicle.wall.seam", std::to_string(state.id),
                        "wheel contact crossed a surface seam", seamTick,
                        {{"vehicle_id", state.id},
                         {"wheel", i},
                         {"previous_triangle", previousContactTriangle},
                         {"triangle", triangleId},
                         {"previous_solid_id", solidIdFor(previousContactTriangle)},
                         {"solid_id", solidId},
                         {"surface_source", surfaceSource},
                         {"triangle_changed", triangleChanged},
                         {"normal_dot", normalDot},
                         {"previous_normal",
                          {previousContactNormal.x, previousContactNormal.y,
                           previousContactNormal.z}},
                         {"normal", {normal.x, normal.y, normal.z}},
                         {"ray_distance_m", hit ? distance : 0.0f},
                         {"ray_length_m", rayLength},
                         {"previous_load_n", wheel.load},
                         {"speed_mps", glm::length(entity->velocity)}},
                        __FILE__, __LINE__, __func__);
                }
            }
        }
        // Wall-contact diagnostic for the RocketSim path: ray miss vs hit
        // beyond the suspension reach. Bounded to fast wall/ceiling states.
        {
            const glm::vec3 carUp = glm::normalize(
                entity->orientation * glm::vec3(0.0f, 0.0f, 1.0f));
            const float speed = glm::length(entity->velocity);
            if (std::fabs(carUp.z) < 0.7f && speed > 8.0f)
            {
                static thread_local uint64_t sLastRlWallGapTick = 0;
                const uint64_t nowTick =
                    PhysicalEntitySystem::instance().simulationTick();
                if (sLastRlWallGapTick == 0 ||
                    nowTick > sLastRlWallGapTick + 30u)
                {
                    sLastRlWallGapTick = nowTick;
                    int sampleHits = 0;
                    float sampleMin = 0.0f;
                    for (int ray = 0;
                         ray < VehicleWheelState::kContactRayCount; ++ray)
                    {
                        if (!wheel.raySampleHit[ray])
                            continue;
                        ++sampleHits;
                        const float d = wheel.raySampleDistance[ray];
                        sampleMin = sampleMin == 0.0f ? d
                                                      : std::min(sampleMin, d);
                    }
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics, StructuredLevel::Important,
                        "vehicle.wall.gap", std::to_string(state.id),
                        "RocketSim wheel ray gap diagnostic", nowTick,
                        {{"vehicle_id", state.id},
                         {"wheel_index", i},
                         {"speed_mps", speed},
                         {"car_up_z", carUp.z},
                         {"chassis_contact", entity->lastContactedWorld},
                         {"hub", {hub.x, hub.y, hub.z}},
                         {"direction", {dir.x, dir.y, dir.z}},
                         {"ray_length_m", rayLength},
                         {"rest_m", rest},
                         {"travel_m", travel},
                         {"radius_m", radius},
                         {"ray_hit", hit},
                         {"ray_distance_m", hit ? distance : 0.0f},
                         {"sample_hits", sampleHits},
                         {"sample_min_distance_m", sampleMin},
                         {"reach_scale", profile.wheelContact.reachScale},
                         {"extended_reach", extendedReachHit},
                         {"swept_hit", sweptHitAny},
                         {"previous_grounded", wheel.grounded},
                         {"triangle", triangleId},
                         {"solid_id", solidId},
                         {"surface_source", surfaceSource}},
                        __FILE__, __LINE__, __func__);
                }
            }
        }
        wheel.contactRadius = radius;
        wheel.contactWidth = halfWidth * 2.0f;
        if (previouslyGrounded && !hit)
        {
            // First-loss tick: the wheel was grounded last tick and neither the
            // current ray nor the swept samples found the surface. Bounded
            // evidence for the wall-transition owner.
            static thread_local uint64_t sLastWheelLossTick = 0;
            const uint64_t lossTick =
                PhysicalEntitySystem::instance().simulationTick();
            if (lossTick > sLastWheelLossTick + 5u)
            {
                sLastWheelLossTick = lossTick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.wheel.loss", std::to_string(state.id),
                    "wheel lost all contact after a grounded tick", lossTick,
                    {{"vehicle_id", state.id},
                     {"wheel_index", i},
                     {"speed_mps", glm::length(entity->velocity)},
                     {"hub", {hub.x, hub.y, hub.z}},
                     {"previous_hub",
                      {prevHub.x, prevHub.y, prevHub.z}},
                     {"direction", {dir.x, dir.y, dir.z}},
                     {"ray_length_m", rayLength},
                     {"swept_samples", 2},
                     {"swept_hit", sweptHitAny},
                     {"chassis_contact", entity->lastContactedWorld},
                     {"car_up", {up.x, up.y, up.z}}},
                    __FILE__, __LINE__, __func__);
            }
        }
        wheel.previousCompression = wheel.compression;
        wheel.grounded = false;
        wheel.load = 0.0f;
        wheel.slipRatio = 0.0f;
        wheel.slipAngle = 0.0f;

        if (hit)
        {
            if (glm::dot(normal, dir) > 0.0f)
                normal = -normal;
            normal = glm::normalize(normal);

            RlParityContact& c = contacts[i];
            // R-RL-WHEEL-CONTACT-KIND-01: geometry is recorded for every kind,
            // but only a current-pose in-reach ray may become a load-bearing
            // contact. Envelope/sweep samples stay evidence.
            c.contact = anyPrimaryInReach;
            c.normal = normal;
            c.point = bestPoint;

            const float length =
                glm::dot(hub - c.point, up) - radius;
            const float suspension = std::clamp(
                length, rest - travel, rest + travel);
            wheel.suspensionLength = suspension;
            wheel.compression =
                std::clamp(rest - suspension, 0.0f, travel);
            wheel.contactPoint = c.point;
            wheel.contactNormal = normal;
            wheel.worldCenter = hub + dir * suspension;

            // RocketSim/Bullet pushback. When the ray is shorter than the
            // suspension's free length, the wheel envelope is already inside
            // the surface. Bullet resolves that collision and stores
            // m_extraPushback; without it the chassis shell can stay caught in
            // the floor even while the ray reports a contact. Apply a bounded
            // normal impulse at the contact point, shared across four wheels.
            // R-RL-WHEEL-CONTACT-KIND-01: only a current-pose in-reach ray
            // may produce this force; envelope/sweep hits are evidence only.
            const float pushbackThreshold =
                rest + radius - tuning.suspensionSubtractionM;
            if (anyPrimaryInReach && distance < pushbackThreshold)
            {
                const float overlap = pushbackThreshold - distance;
                const glm::vec3 velocityAtContact =
                    physicalEntityPointVelocity(*entity, c.point);
                const float intoSurface =
                    -glm::dot(velocityAtContact, normal);
                // Approach-only, and never reverse it: cancel at most the
                // current approach speed. The old `desiredDeltaV - intoSurface`
                // added the separation speed and launched the car on every
                // rebound (run 20261204_013749: 64/80 firing wheel-ticks were
                // separating, implied delta-v up to 26.5 m/s). Reaching a
                // positive separation target here would also bounce a slow
                // landing; the suspension owns the push-out.
                const float desiredDeltaV = std::min(
                    overlap / std::max(dt, 1e-5f),
                    mimita::rl::kSuspensionPushbackMaxSpeedMps);
                const float deltaV = std::min(intoSurface, desiredDeltaV);
                const float impulse = deltaV * mass *
                    mimita::rl::kSuspensionPushbackWheelShare;
                if (intoSurface > 0.0f && impulse > 0.0f)
                {
                    pushbackImpulses[i] = normal * impulse;
                    const uint64_t tick =
                        PhysicalEntitySystem::instance().simulationTick();
                    static thread_local uint64_t sLastPushbackLogTick = 0;
                    if (tick > sLastPushbackLogTick + 30u)
                    {
                        sLastPushbackLogTick = tick;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Physics,
                            StructuredLevel::Important,
                            "physics.wheel.pushback", std::to_string(state.id),
                            "suspension ray over-compressed; chassis pushed out",
                            static_cast<uint32_t>(tick),
                            nlohmann::json{
                                {"vehicle_id", state.id},
                                {"wheel", i},
                                {"ray_distance_m", distance},
                                {"threshold_m", pushbackThreshold},
                                {"overlap_m", overlap},
                                {"into_surface_mps", intoSurface},
                                {"desired_delta_v_mps", desiredDeltaV},
                                {"delta_v_mps", deltaV},
                                {"impulse", impulse},
                                {"normal", {normal.x, normal.y, normal.z}}},
                            __FILE__, __LINE__, __func__);
                    }
                }
            }
            if (anyPrimaryInReach)
                ++contactCount;
        }
        else
        {
            wheel.suspensionLength = rest + travel;
            wheel.compression = 0.0f;
            wheel.contactNormal = up;
        }
        wheel.compressionVelocity =
            (wheel.compression - wheel.previousCompression) /
            std::max(dt, 1e-5f);
    }

    const bool boosting =
        state.boostInput > 0.05f && state.boostCharge > 0.0f;
    // Rocket League uses signed throttle: L2 is brake while moving forward,
    // then reverse once the forward speed is gone. The old path used only
    // positive throttle and treated brake as a pure decel, so reverse never
    // moved the car.
    const float realThrottle =
        boosting ? 1.0f : std::clamp(state.throttle - state.brake, -1.0f, 1.0f);
    // Update the analog handbrake before friction. RocketSim ramps it at 5/s
    // up and 2/s down; the wheel friction must see this tick's value, not the
    // previous tick's.
    {
        const float hbRate = state.powerslide
                                 ? profile.ground.powerslideRisePerSecond
                                 : -profile.ground.powerslideFallPerSecond;
        state.handbrakeVal =
            std::clamp(state.handbrakeVal + hbRate * dt, 0.0f, 1.0f);
    }
    const float driveScale = mimita::rl::curve(
        mimita::rl::kDriveSpeedTorque,
        std::fabs(glm::dot(entity->velocity, forward)));
    const float wheelDriveScale =
        contactCount < 3 ? driveScale * tuning.wheelDriveReducedScale : driveScale;

    // Pass 2: suspension, friction, drive.
    for (int i = 0; i < count; ++i)
    {
        const VehicleWheelSpec& ws = spec.wheels[i];
        VehicleWheelState& wheel = state.wheels[i];
        const RlParityContact& c = contacts[i];
        if (!c.contact)
            continue;

        const bool front = ws.hub.x > 0.0f;
        const float forceScale = front
            ? tuning.suspensionForceScaleFront
            : tuning.suspensionForceScaleBack;
        const float denom = glm::dot(c.normal, up);
        // 2026-12-13 experiment: the reference zeroes the suspension relative
        // velocity when the contact normal is at/below 0.1 against car up.
        // Baseline keeps the unconditional 10x fallback projection. Selector A
        // changes only this branch; the clip, spring and caps are shared.
        const bool lowNormalDot = !(denom > 0.1f);
        const float clipInv = lowNormalDot ? 10.0f : 1.0f / denom;
        const glm::vec3 vAt = physicalEntityPointVelocity(*entity, c.point);
        const float normalSpeed = glm::dot(vAt, c.normal);
        const bool relVelThresholdApplied =
            profile.physicsExperiment.alignSuspensionRelativeVelocityThreshold &&
            lowNormalDot;
        const float relVel =
            relVelThresholdApplied ? 0.0f : normalSpeed * clipInv;

        const float rest = std::max(
            ws.restLength - tuning.suspensionMaxTravelM, 0.01f);
        const float springK =
            tuning.suspensionStiffness * forceScale;
        // RocketSim/Bullet's 25/40 damping coefficients are tuned for Bullet's
        // internal vehicle solver. This port applies the spring directly, so use
        // the critical damping of the same spring per wheel; otherwise a landing
        // stores the impact and ejects the chassis.
        const float wheelMass = mass / std::max(contactCount, 1);
        // RocketSim/Bullet damping: compression 25, relaxation 40, multiplied
        // by the same front/rear force scale as the spring. The old 2.5x
        // critical damping held the chassis at full suspension extension, so
        // the spring never carried the car and it settled at a visible tilt.
        const float dampingRate = relVel < 0.0f
            ? tuning.suspensionDampingCompression
            : tuning.suspensionDampingRelaxation;
        const float damping = dampingRate * forceScale;

        float spring = std::max(
            0.0f, (rest - wheel.suspensionLength) * springK * clipInv);
        float dampingImpulse = 0.0f;
        if (relVel < 0.0f)
        {
            // Compression damping may slow the approach but must never reverse
            // it in one tick; otherwise the car is launched off its own spring
            // (the repeated z 0.17 -> 0.31 pogo).
            dampingImpulse = std::min(
                damping * (-relVel) * dt, (-relVel) * wheelMass);
        }
        else if (relVel > 0.0f)
        {
            // Relaxation damping reduces the spring, it does not pull down.
            spring = std::max(0.0f, spring - damping * relVel);
        }
        float impulse = (spring * dt + dampingImpulse) * state.springScale;
        impulse = std::min(impulse, tuning.impulseCapPerSecond * dt);

        wheel.load = impulse / std::max(dt, 1e-5f);
        wheel.grounded = true;
        suspensionImpulses[i] = c.normal * impulse;

        glm::vec3 driveDir =
            forward - c.normal * glm::dot(forward, c.normal);
        if (glm::dot(driveDir, driveDir) < 1e-6f)
            driveDir = forward;
        driveDir = glm::normalize(driveDir);
        glm::vec3 axle =
            right - c.normal * glm::dot(right, c.normal);
        if (glm::dot(axle, axle) < 1e-6f)
            axle = glm::cross(c.normal, driveDir);
        axle = glm::normalize(axle);

        // RocketSim steering: front wheels take the speed-scaled steer angle
        // from STEER_ANGLE_FROM_SPEED_CURVE. The yaw comes from the lateral
        // friction at the steered wheels, not from a scripted yaw rate.
        if (ws.steer)
        {
            const float speed = std::fabs(glm::dot(entity->velocity, driveDir));
            // RocketSim blends a separate powerslide steering curve by
            // handbrakeVal; at medium speed it is larger, which tightens the
            // U-turn. The template owns the sign convention (right stick
            // positive must yaw right).
            float steerAngle =
                sampleSteerAngle(speed);
            if (state.handbrakeVal > 0.0f)
            {
                const float powerslide = samplePowerslideSteer(speed);
                steerAngle += (powerslide - steerAngle) * state.handbrakeVal;
            }
            steerAngle *= state.steer * spec.steering.directionSign;
            const glm::quat steerRotation =
                glm::angleAxis(steerAngle, c.normal);
            driveDir = glm::normalize(steerRotation * driveDir);
            axle = glm::normalize(steerRotation * axle);
            wheel.steerAngle = steerAngle;
        }

        const glm::vec3 vContact =
            physicalEntityPointVelocity(*entity, c.point);
        const float side = glm::dot(vContact, axle);
        const float along = glm::dot(vContact, driveDir);

        // 2026-12-13 experiment B: the reference selects the friction curve
        // from the wheel-hardpoint point velocity, while the bilateral solve
        // and impulse below stay on the contact point. Only the curve input
        // changes.
        const bool sampleAtHardpoint =
            profile.physicsExperiment.sampleFrictionCurveAtWheelHardpoint;
        glm::vec3 hardpointWorld(0.0f);
        glm::vec3 vSample = vContact;
        if (sampleAtHardpoint || samplesEnabled)
        {
            hardpointWorld =
                glm::vec3(entity->transform * glm::vec4(ws.hub, 1.0f));
            if (sampleAtHardpoint)
                vSample = physicalEntityPointVelocity(*entity, hardpointWorld);
        }
        const float sideSample = glm::dot(vSample, axle);
        const float alongSample = glm::dot(vSample, driveDir);

        // RocketSim lateral friction: side / (side + forward), then a curve
        // from sticky-forward to slippery-sideways, scaled by the ground
        // normal when not driving.
        float curveInput = 0.0f;
        if (std::fabs(sideSample) > tuning.curveSideThresholdMps)
            curveInput = std::fabs(sideSample) /
                (std::fabs(alongSample) + std::fabs(sideSample) + 1e-4f);
        float lateral = sampleLateralFriction(curveInput);
        float longitudinal = 1.0f;
        if (std::fabs(realThrottle) <= 0.05f)
        {
            const float nonSticky = mimita::rl::curve(
                mimita::rl::kNonStickyFriction, c.normal.z);
            lateral *= nonSticky;
            longitudinal *= nonSticky;
        }
        // RocketSim handbrake factors. The old code used a constant lateral
        // gripScale and left the long axis untouched, which produced a spin
        // instead of a controlled 180.
        const float handbrakeAmount =
            std::clamp(state.handbrakeVal, 0.0f, 1.0f);
        if (handbrakeAmount > 0.0f)
        {
            const float latFactor = sampleHandbrakeLat(curveInput);
            const float longFactor = sampleHandbrakeLong(curveInput);
            lateral *= (latFactor - 1.0f) * handbrakeAmount + 1.0f;
            longitudinal *=
                (longFactor - 1.0f) * handbrakeAmount + 1.0f;
        }

        // Apply at the contact point projected to the COM height. This is the
        // RL trick that removes the rolling torque, so no attitude lock is
        // needed.
        const glm::vec3 pointAtCom =
            c.point - up * glm::dot(c.point - com, up);
        const glm::vec3 projectedLever = pointAtCom - com;
        const glm::vec3 contactLever = c.point - com;
        // 2026-12-13 experiment C: Bullet/RocketSim build the bilateral
        // denominator from the actual contact lever arm, then apply the
        // resulting impulse at the COM-height projected point. Selector C
        // changes only which lever arm feeds the denominator.
        const bool useContactLever =
            profile.physicsExperiment.calculateFrictionEffectiveMassAtContact;
        const glm::vec3 massLever =
            useContactLever ? contactLever : projectedLever;
        const glm::vec3 rn = glm::cross(massLever, axle);
        const float inverseMassTerm = 1.0f / mass;
        const float angularMassTerm =
            glm::dot(rn, physicalEntityInverseInertiaWorld(*entity, rn));
        const float invEff = inverseMassTerm + angularMassTerm;
        const float effectiveMass =
            invEff > 1e-6f ? 1.0f / invEff : mass;
        // RocketSim resolveSingleBilateral applies 0.2 of the bilateral
        // impulse, then btVehicleRL scales by the lateral curve, mass/3 and
        // dt. Applying the full effective-mass impulse cancelled all sideways
        // velocity in one tick; the creator felt that as stickiness.
        const float frictionScale = mass / tuning.frictionMassDivisor;
        const float sideImpulse =
            -side * effectiveMass * lateral * spec.tire.mu * tuning.bilateralScale *
            frictionScale * dt;
        frictionImpulses[i] = axle * sideImpulse;
        frictionPoints[i] = pointAtCom;

        if (samplesEnabled)
        {
            const glm::vec3 deltaOmega = physicalEntityInverseInertiaWorld(
                *entity, glm::cross(pointAtCom - com, frictionImpulses[i]));
            const uint64_t sampleTick =
                PhysicalEntitySystem::instance().simulationTick();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Trace,
                "vehicle.physics.suspension", std::to_string(state.id),
                "per-wheel suspension solve", static_cast<uint32_t>(sampleTick),
                {{"vehicle_id", state.id},
                 {"profile", profile.id},
                 {"profile_revision", profile.revision},
                 {"wheel", i},
                 {"front", front},
                 {"denom", denom},
                 {"clip_inv", clipInv},
                 {"normal_speed_mps", normalSpeed},
                 {"rel_vel_mps", relVel},
                 {"threshold_applied", relVelThresholdApplied},
                 {"compression_m", wheel.compression},
                 {"suspension_length_m", wheel.suspensionLength},
                 {"damping_branch", relVel < 0.0f ? "compression"
                                                   : (relVel > 0.0f
                                                          ? "relaxation"
                                                          : "zero")},
                 {"damping_rate", dampingRate},
                 {"damping_force_scale", forceScale},
                 {"wheel_mass_kg", wheelMass},
                 {"spring_force_n", spring},
                 {"damping_impulse", dampingImpulse},
                 {"damping_impulse_cap",
                  (-relVel) * wheelMass},
                 {"total_impulse_cap", tuning.impulseCapPerSecond * dt},
                 {"impulse_n_s", impulse},
                 {"load_n", wheel.load},
                 {"spring_scale", state.springScale},
                 {"contact_count", contactCount}},
                __FILE__, __LINE__, __func__);

            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Trace,
                "vehicle.physics.friction.curve", std::to_string(state.id),
                "per-wheel friction curve sample", static_cast<uint32_t>(sampleTick),
                {{"vehicle_id", state.id},
                 {"profile", profile.id},
                 {"profile_revision", profile.revision},
                 {"wheel", i},
                 {"sample_point", sampleAtHardpoint ? "wheel_hardpoint"
                                                     : "contact"},
                 {"contact_point", {c.point.x, c.point.y, c.point.z}},
                 {"hardpoint",
                  {hardpointWorld.x, hardpointWorld.y, hardpointWorld.z}},
                 {"contact_velocity",
                  {vContact.x, vContact.y, vContact.z}},
                 {"sample_velocity", {vSample.x, vSample.y, vSample.z}},
                 {"side_speed_mps", sideSample},
                 {"along_speed_mps", alongSample},
                 {"solve_side_speed_mps", side},
                 {"threshold_mps", 0.05f},
                 {"curve_input", curveInput},
                 {"lateral_factor", lateral},
                 {"longitudinal_factor", longitudinal},
                 {"handbrake", state.handbrakeVal},
                 {"non_sticky_applied",
                  std::fabs(realThrottle) <= 0.05f}},
                __FILE__, __LINE__, __func__);

            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Trace,
                "vehicle.physics.friction.mass", std::to_string(state.id),
                "per-wheel bilateral effective mass", static_cast<uint32_t>(sampleTick),
                {{"vehicle_id", state.id},
                 {"profile", profile.id},
                 {"profile_revision", profile.revision},
                 {"wheel", i},
                 {"selected_lever", useContactLever ? "contact"
                                                    : "projected"},
                 {"contact_lever",
                  {contactLever.x, contactLever.y, contactLever.z}},
                 {"projected_lever",
                  {projectedLever.x, projectedLever.y, projectedLever.z}},
                 {"axle", {axle.x, axle.y, axle.z}},
                 {"inverse_mass_term", inverseMassTerm},
                 {"angular_term", angularMassTerm},
                 {"inverse_effective_mass", invEff},
                 {"effective_mass_kg", effectiveMass},
                 {"side_speed_mps", side},
                 {"lateral_factor", lateral},
                 {"tire_mu", spec.tire.mu},
                 {"impulse_n_s", sideImpulse},
                 {"application_point",
                  {pointAtCom.x, pointAtCom.y, pointAtCom.z}},
                 {"delta_v_mps",
                  {frictionImpulses[i].x / mass, frictionImpulses[i].y / mass,
                   frictionImpulses[i].z / mass}},
                 {"delta_w_rad_s",
                  {deltaOmega.x, deltaOmega.y, deltaOmega.z}}},
                __FILE__, __LINE__, __func__);
        }

        // Drive along the surface tangent. RocketSim applies the engine force
        // to every wheel; 400 uu/s^2 per wheel is 4 m/s^2 in SI.
        float accel = 0.0f;
        if (std::fabs(realThrottle) > profile.ground.throttleDeadzone)
        {
            const float dirSign = realThrottle > 0.0f ? 1.0f : -1.0f;
            if (along * dirSign < -0.25f)
                accel = dirSign *
                        (profile.ground.brakingDecelMps2 * 0.25f);
            else
                accel = dirSign * (tuning.wheelDriveAccelMps2 * wheelDriveScale *
                                   std::fabs(realThrottle));
        }
        else if (std::fabs(along) > 1e-4f)
        {
            const float coast = std::min(
                profile.ground.coastingDecelMps2 * 0.25f,
                std::fabs(along) / std::max(dt, 1e-5f));
            accel = -std::copysign(coast, along);
        }
        driveDeltas[i] = driveDir * (accel * longitudinal * dt);

        // Visual wheel spin follows the contact speed.
        wheel.spinVelocity = along / std::max(ws.radius, 0.01f);
        wheel.spinAngle += wheel.spinVelocity * dt;
        if (wheel.spinAngle > 2.0f * kPi)
            wheel.spinAngle -= 2.0f * kPi;
        else if (wheel.spinAngle < -2.0f * kPi)
            wheel.spinAngle += 2.0f * kPi;
    }

    // Publish wheel support to the shared chassis contact solve. The suspension
    // owns a wheel-supported surface; the chassis must not take the same
    // contact and bounce/stop the car.
    {
        int groundedWheels = 0;
        glm::vec3 normalSum(0.0f);
        for (int i = 0; i < count; ++i)
        {
            if (!state.wheels[i].grounded)
                continue;
            ++groundedWheels;
            normalSum += state.wheels[i].contactNormal;
        }
        entity->vehicleWheelContacts = groundedWheels;
        entity->vehicleWheelContactNormal =
            glm::dot(normalSum, normalSum) > 1e-8f
                ? glm::normalize(normalSum)
                : glm::vec3(0.0f, 0.0f, 1.0f);
    }

    // Apply phase: every wheel's forces were computed from the same pre-force
    // state above. Suspension/pushback go first (normal), then friction at COM
    // height, then the central drive delta.
    for (int i = 0; i < count; ++i)
    {
        if (!contacts[i].contact)
            continue;
        const glm::vec3 normalImpulse =
            pushbackImpulses[i] + suspensionImpulses[i];
        if (glm::dot(normalImpulse, normalImpulse) > 1e-12f)
            applyPhysicalEntityImpulse(*entity, normalImpulse,
                                       contacts[i].point);
    }
    for (int i = 0; i < count; ++i)
    {
        if (!contacts[i].contact)
            continue;
        if (glm::dot(frictionImpulses[i], frictionImpulses[i]) > 1e-12f)
            applyPhysicalEntityImpulse(*entity, frictionImpulses[i],
                                       frictionPoints[i]);
        if (glm::dot(driveDeltas[i], driveDeltas[i]) > 1e-12f)
            entity->velocity += driveDeltas[i];
    }

    // Bounded wheel-contact evidence for wall landings. The per-wheel ray data
    // is the first thing to inspect when a visually flush wall contact is not
    // counted as a landing.
    const uint64_t wheelTick =
        PhysicalEntitySystem::instance().simulationTick();
    if (samplesEnabled)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Trace,
            "vehicle.physics.experiment.tick", std::to_string(state.id),
            "pre/post body state guard for a physics experiment trial",
            static_cast<uint32_t>(wheelTick),
            {{"vehicle_id", state.id},
             {"profile", profile.id},
             {"profile_revision", profile.revision},
             {"wheel_mask", entity->vehicleWheelContacts},
             {"contact_count", contactCount},
             {"pre_velocity", {preVelocity.x, preVelocity.y, preVelocity.z}},
             {"post_velocity",
              {entity->velocity.x, entity->velocity.y, entity->velocity.z}},
             {"pre_angular_velocity",
              {preAngularVelocity.x, preAngularVelocity.y,
               preAngularVelocity.z}},
             {"post_angular_velocity",
              {entity->angularVelocity.x, entity->angularVelocity.y,
               entity->angularVelocity.z}},
             {"align_suspension_relative_velocity_threshold",
              profile.physicsExperiment
                  .alignSuspensionRelativeVelocityThreshold},
             {"sample_friction_curve_at_wheel_hardpoint",
              profile.physicsExperiment.sampleFrictionCurveAtWheelHardpoint},
             {"calculate_friction_effective_mass_at_contact",
              profile.physicsExperiment
                  .calculateFrictionEffectiveMassAtContact}},
            __FILE__, __LINE__, __func__);
    }

    if (wheelTick % 30u == 0u)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.wheel.contact", std::to_string(state.id),
            "per-wheel ray and suspension contact", wheelTick,
            {{"vehicle_id", state.id},
             {"profile", profile.id},
             {"candidate_count", candidates.size()},
             {"wheel_count", count},
             {"grounded_wheels", entity->vehicleWheelContacts},
             {"chassis_contact", entity->lastContactedWorld},
             {"wheels", wheelContactRecords(state)}},
            __FILE__, __LINE__, __func__);
    }
}
} // namespace

void VehicleSystem::updateChassisAero(VehicleState& state,
                                      const VehicleSpec& spec, float dt)
{
    PhysicalEntity* entity =
        PhysicalEntitySystem::instance().find(state.entityId);
    if (!entity)
        return;
    const float speed = glm::length(entity->velocity);
    if (speed > 0.01f && spec.drag > 0.0f)
    {
        const glm::vec3 dragForce =
            -glm::normalize(entity->velocity) * spec.drag *
            state.dragScale * speed * speed;
        applyPhysicalEntityImpulse(
            *entity, dragForce * dt,
            physicalEntityCenterOfMassWorld(*entity));
    }
    if (spec.downforce > 0.0f)
    {
        applyPhysicalEntityImpulse(
            *entity,
            glm::vec3(0.0f, 0.0f, -spec.downforce * speed * speed * dt),
            physicalEntityCenterOfMassWorld(*entity));
    }
    state.speed = glm::length(glm::vec2(entity->velocity.x,
                                       entity->velocity.y));
}

void VehicleSystem::updateArcadeControls(VehicleState& state,
                                         const VehicleProfile& profile,
                                         PhysicalEntity& entity, float dt)
{
    const uint64_t tick =
        PhysicalEntitySystem::instance().simulationTick();
    const float tickScale = dt * 60.0f;
    const VehicleSpec* spec =
        VehicleConfigRegistry::instance().find(state.templateId);

    int grounded = 0;
    for (const VehicleWheelState& wheel : state.wheels)
        if (wheel.grounded)
            ++grounded;
    state.allWheelsGrounded =
        grounded > 0 && grounded == static_cast<int>(state.wheels.size());

    glm::vec3 forward =
        glm::normalize(entity.orientation * glm::vec3(1.0f, 0.0f, 0.0f));
    glm::vec3 right =
        glm::normalize(entity.orientation * glm::vec3(0.0f, 1.0f, 0.0f));
    glm::vec3 up =
        glm::normalize(entity.orientation * glm::vec3(0.0f, 0.0f, 1.0f));

    // The profile owns gravity so the car and ball share Rocket League's
    // 6.5 m/s^2 instead of the global object gravity.
    const float gravity = std::max(profile.gravityMps2, 0.1f);
    const float worldGravity = std::fabs(
        MimitaImpact::DestructibleWorldConfig::instance().objectGravity());
    if (worldGravity > 0.01f)
        entity.gravityScale = gravity / worldGravity;

    // Hand the profile's car->ball impulse parameters to the contact owner.
    {
        PhysicalEntityBallHitParams hitParams;
        hitParams.enabled = profile.ballHit.extraImpulseEnabled;
        hitParams.scale = profile.ballHit.extraImpulseScale;
        hitParams.zScale = profile.ballHit.extraImpulseZScale;
        hitParams.forwardScale = profile.ballHit.extraImpulseForwardScale;
        hitParams.maxDeltaVelMps = profile.ballHit.extraImpulseMaxDeltaVelMps;
        hitParams.minRelativeSpeedMps =
            profile.ballHit.extraImpulseMinRelativeSpeedMps;
        const int points = std::clamp(
            static_cast<int>(profile.ballHit.extraImpulseCurve.size()), 1, 4);
        hitParams.curvePoints = points;
        for (int i = 0; i < points; ++i)
            hitParams.curve[i] = profile.ballHit.extraImpulseCurve[i];
        setPhysicalEntityBallHitParams(hitParams);
    }

    // Grounded means every wheel is touching. Any wheel off the surface puts the
    // car in its air-control state, which is what makes air roll respond the
    // moment the car leaves the ground instead of only after a long hop.
    const int wheelCount = static_cast<int>(state.wheels.size());
    // RocketSim treats three floor wheels as grounded. A wall/ceiling landing
    // often has only two rays on the surface; requiring three dropped the
    // sticky force and drive support on exactly the imperfect landings the
    // creator reported. Floor stays at three, wall/ceiling accepts two.
    glm::vec3 groundedNormalSum(0.0f);
    for (const VehicleWheelState& wheel : state.wheels)
        if (wheel.grounded)
            groundedNormalSum += wheel.contactNormal;
    const float groundedNormalLength = glm::length(groundedNormalSum);
    const float groundedNormalZ =
        groundedNormalLength > 1e-5f
            ? (groundedNormalSum / groundedNormalLength).z
            : 0.0f;
    const int requiredGrounded =
        profile.rocketsimModel
            ? (groundedNormalZ > 0.70f
                   ? std::min(3, wheelCount)
                   : std::min(2, wheelCount))
            : wheelCount;
    const bool onGround =
        wheelCount > 0 && grounded >= requiredGrounded;
    // "Supported" is any ground contact: wheels, or the chassis resting on its
    // side or roof. A car lying on two wheels is on the ground, not flying.
    // Landing/rest logic uses this; stick air control uses `wheelContact` so a
    // roof/chassis-supported car can still right itself.
    const bool wheelContact = wheelCount > 0 && grounded > 0;
    const bool supported = wheelContact || entity.lastContactedWorld;
    // Bounded contact transitions. These answer "which part touched first" and
    // "were the wheels grounded" from the journal without the creator
    // explaining the run.
    {
        static std::unordered_map<uint32_t, bool> sWasGrounded;
        static std::unordered_map<uint32_t, bool> sWasWheelContact;
        bool& wasGrounded = sWasGrounded[state.id];
        bool& wasWheel = sWasWheelContact[state.id];
        if (onGround != wasGrounded || wheelContact != wasWheel)
        {
            const float normalZ = entity.lastContactNormal.z;
            const char* surface = !entity.lastContactedWorld
                                      ? "air"
                                      : (normalZ > 0.7f
                                             ? "floor"
                                             : (normalZ < -0.7f ? "ceiling"
                                                                : "wall"));
            int contactMask = 0;
            for (int i = 0; i < wheelCount; ++i)
                if (state.wheels[static_cast<size_t>(i)].grounded)
                    contactMask |= (1 << i);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.grounded", std::to_string(state.id),
                "grounded/support transition", tick,
                {{"vehicle_id", state.id},
                 {"wheel_mask", contactMask},
                 {"wheels_contact", grounded},
                 {"wheel_contact", wheelContact},
                 {"on_ground", onGround},
                 {"supported", supported},
                 {"last_contact_normal",
                  {entity.lastContactNormal.x, entity.lastContactNormal.y,
                   entity.lastContactNormal.z}},
                 {"surface", surface},
                 {"velocity",
                  {entity.velocity.x, entity.velocity.y, entity.velocity.z}},
                 {"tick", tick}},
                __FILE__, __LINE__, __func__);
            if (onGround && !wasGrounded)
            {
                int firstWheel = -1;
                for (int i = 0; i < wheelCount; ++i)
                    if ((state.wheelMask & (1 << i)) != 0)
                    {
                        firstWheel = i;
                        break;
                    }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.contact.first", std::to_string(state.id),
                    "first contact of a landing", tick,
                    {{"vehicle_id", state.id},
                     {"first_part",
                      firstWheel >= 0 ? "wheel" : "chassis"},
                     {"first_wheel", firstWheel},
                     {"wheel_mask", state.wheelMask},
                     {"wheels_contact", grounded},
                     {"contact_parts",
                      contactPartsLabel(grounded, wheelCount)},
                     {"supported", supported},
                     {"surface", surface},
                     {"last_contact_normal",
                      {entity.lastContactNormal.x,
                       entity.lastContactNormal.y,
                       entity.lastContactNormal.z}},
                     {"position",
                      {entity.transform[3].x, entity.transform[3].y,
                       entity.transform[3].z}},
                     {"velocity",
                      {entity.velocity.x, entity.velocity.y,
                       entity.velocity.z}},
                     {"wheels", wheelContactRecords(state)}},
                    __FILE__, __LINE__, __func__);
            }
            wasGrounded = onGround;
            wasWheel = wheelContact;
        }
    }
    // While an upright car has wheels on a floor-like surface, the suspension
    // owns floor/slope support; the shared chassis solver filters upward-normal
    // contacts. On walls, ceilings and inverted corner seams the wheels do not
    // hold the box out of geometry, so the chassis must keep those contacts.
    // Run 20261129_003906: an upright car that hit the rounded corner at 17 m/s
    // had its upward chassis contacts filtered while a wheel reported support,
    // slipped under the transition and stayed there.
    // Keep the box contacts in the wall-transition band. The authored wall
    // ramps start ~2.6 m inside the wall plane, and their lower seam has a
    // downward normal; handing that seam entirely to the suspension let the
    // chassis sink to z=-0.2 and pin at the wall (run 20261129_012128: 55
    // penetration samples, 8 out_of_world). On the open floor the suspension
    // still owns support.
    const glm::vec3 chassisPosition(entity.transform[3]);
    const bool nearWallBand =
        std::fabs(chassisPosition.x) > 47.0f ||
        std::fabs(chassisPosition.y) > 36.8f;
    const bool floorLikeWheelSupport =
        wheelCount > 0 && grounded > 0 && up.z > 0.7f && !nearWallBand;
    glm::vec3 wheelSupportNormal(0.0f);
    for (const VehicleWheelState& wheel : state.wheels)
        if (wheel.grounded)
            wheelSupportNormal += wheel.contactNormal;
    setPhysicalEntityWheelSupported(entity.id, floorLikeWheelSupport);
    setPhysicalEntityWheelSupportNormal(entity.id, wheelSupportNormal);

    // ── Flip-reset surface ──────────────────────────────────────────────
    // All four wheels touching any surface restores the aerial flip. The ball
    // is one of those surfaces, which is what makes flip resets chainable.
    const bool wasOnBall = state.wheelOnBall;
    state.wheelOnBall = false;
    if (!onGround && wheelCount >= 4)
    {
        for (const PhysicalEntity& candidate :
             PhysicalEntitySystem::instance().entities())
        {
            if (candidate.persistenceId != "arena-ball")
                continue;
            const glm::vec3 ballCenter(candidate.transform[3]);
            const float ballRadius =
                candidate.halfExtents.x > 0.01f ? candidate.halfExtents.x : 0.9125f;
            int touching = 0;
            for (const VehicleWheelState& wheel : state.wheels)
            {
                const glm::vec3 wheelCenter =
                    glm::dot(wheel.worldCenter, wheel.worldCenter) > 1e-6f
                        ? wheel.worldCenter
                        : glm::vec3(entity.transform * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
                if (glm::length(wheelCenter - ballCenter) <= ballRadius + 0.30f)
                    ++touching;
            }
            if (touching >= 4)
                state.wheelOnBall = true;
            break;
        }
    }

    // ── Jump / flip availability ────────────────────────────────────────
    if (onGround)
    {
        state.lastGroundedTick = tick;
        // JUMP_RESET_TIME_PAD: the wheels are still in contact while the jump
        // force runs, so do not clear the jump until the force has finished (or
        // a short pad after a tap). Without this the ground reset cancels the
        // sustained jump after three ticks.
        const bool jumpPadActive =
            state.isJumping ||
            (state.hasJumped &&
             state.jumpTimer < profile.jump.minSustainSeconds + 0.025f);
        if (!jumpPadActive)
        {
            state.hasFlipped = false;
            state.hasJumped = false;
            state.isFlipping = false;
            state.isJumping = false;
            state.jumpCount = 0;
            state.flipTimer = 0.0f;
            state.jumpTimer = 0.0f;
            state.jumpHoldLatched = false;
            state.jumpExtraAppliedMps = 0.0f;
            state.jumpHoldTicks = 0;
            state.flipCancelLatch = false;
            state.airTimeSinceJump = 0.0f;
            // Keep the apex of the jump we just finished until it has been
            // reported, otherwise the landing tick overwrites it with 0.
            if (!state.airborneLogged)
            {
                state.takeoffHeightM = entity.transform[3].z;
                state.apexHeightM = state.takeoffHeightM;
            }
        }
    }
    else if (state.wheelOnBall)
    {
        // Touching the world with all four wheels re-arms the flip while still
        // airborne. Leaving the surface keeps it armed.
        state.hasFlipped = false;
        state.hasJumped = false;
        state.jumpCount = 0;
        state.isFlipping = false;
        state.flipTimer = 0.0f;
        // Restart the double-jump clock so the restored flip is immediately
        // usable, exactly like a jump from the ground.
        state.airTimeSinceJump = 0.0f;
        if (!wasOnBall)
        {
            ++state.flipResetCount;
            state.lastFlipResetTick = tick;
            glm::vec3 baseLocal(0.0f);
            if (spec)
            {
                for (const VehicleWheelSpec& wheel : spec->wheels)
                    baseLocal += wheel.hub;
                if (!spec->wheels.empty())
                    baseLocal /= static_cast<float>(spec->wheels.size());
                baseLocal.z = spec->collisionCenter.z -
                              spec->collisionHalfExtents.z + 0.02f;
            }
            const glm::vec3 resetPos =
                glm::vec3(entity.transform * glm::vec4(baseLocal, 1.0f));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.flip.reset", std::to_string(state.id),
                "all four wheels touched the ball: aerial flip restored", tick,
                {{"vehicle_id", state.id},
                 {"profile", profile.id},
                 {"source", "ball_reset"},
                 {"color", {1, 255, 1}},
                 {"sound", "vehicle/flip_reset"},
                 {"position", {resetPos.x, resetPos.y, resetPos.z}},
                 {"wheel_mask", state.wheelMask},
                 {"flip_resets", state.flipResetCount},
                 {"height_m", entity.transform[3].z}},
                __FILE__, __LINE__, __func__);
            if (state.localDriver && !mServerProcess)
            {
                vehicleFeedbackSound("vehicle/flip_reset", resetPos, 0.8f);
                vehicleFeedbackBurst(resetPos, glm::vec3(1.0f / 255.0f, 1.0f,
                                                          1.0f / 255.0f),
                                     0.34f, 0.22f, false,
                                     "vehicle_flip_reset_fx");
            }
        }
    }

    if (!onGround)
        state.apexHeightM = std::max(
            state.apexHeightM, static_cast<float>(entity.transform[3].z));

    const bool jumpPressed = state.jumpHeld && !state.jumpHeldPrev;
    const glm::vec3 com = physicalEntityCenterOfMassWorld(entity);
    const float mass = std::max(entity.mass, 1.0f);

    if (jumpPressed)
    {
        // RocketSim `_UpdateAutoFlip`: jump while inverted on a floor-like
        // contact. The impulse lifts the car off the surface; a timed
        // forward-axis torque rolls it back toward the wheels. No pose is set.
        const glm::vec3 autoFlipNormal =
            glm::length(entity.lastContactNormal) > 1e-5f
                ? glm::normalize(entity.lastContactNormal)
                : glm::vec3(0.0f, 0.0f, 1.0f);
        const float autoFlipRoll =
            std::atan2(glm::dot(right, glm::vec3(0.0f, 0.0f, 1.0f)),
                       glm::dot(up, glm::vec3(0.0f, 0.0f, 1.0f)));
        if (entity.lastContactedWorld &&
            autoFlipNormal.z > profile.settle.autoFlipNormalZThreshold &&
            std::fabs(autoFlipRoll) > profile.settle.autoFlipRollThresholdRad)
        {
            applyPhysicalEntityImpulse(
                entity, -up * (profile.settle.autoFlipImpulseMps * mass), com);
            state.isAutoFlipping = true;
            state.autoFlipTimer =
                profile.settle.autoFlipSeconds *
                (std::fabs(autoFlipRoll) / glm::pi<float>());
            state.autoFlipTorqueScale = autoFlipRoll >= 0.0f ? 1.0f : -1.0f;
            state.jumpCount = 2;
            state.isJumping = false;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.autoflip", std::to_string(state.id),
                "auto-flip from an inverted contact", tick,
                {{"vehicle_id", state.id},
                 {"up_dot", state.upDotWorldUp},
                 {"roll_rad", autoFlipRoll},
                 {"normal_z", autoFlipNormal.z},
                 {"impulse_mps", profile.settle.autoFlipImpulseMps},
                 {"angular_accel", profile.settle.autoFlipAngularAccel}},
                __FILE__, __LINE__, __func__);
            state.jumpHeldPrev = state.jumpHeld;
        }
        else if (onGround && state.jumpCount == 0)
        {
            state.jumpCount = 1;
            state.jumpStartedTick = tick;
            state.lastJumpPressedTick = tick;
            state.hasJumped = true;
            state.isJumping = true;
            state.jumpTimer = 0.0f;
            state.jumpHoldLatched = false;
            state.jumpExtraAppliedMps = 0.0f;
            state.jumpHoldTicks = 0;
            state.airTimeSinceJump = 0.0f;
            state.takeoffHeightM = entity.transform[3].z;
            state.apexHeightM = state.takeoffHeightM;
            applyPhysicalEntityImpulse(
                entity, up * (profile.jump.immediateDeltaVelMps * mass), com);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.jump", std::to_string(state.id),
                "rocket league jump impulse applied", tick,
                {{"vehicle_id", state.id},
                 {"profile", profile.id},
                 {"jump_count", state.jumpCount},
                 {"delta_vel_mps", profile.jump.immediateDeltaVelMps},
                 {"min_hold_ticks", profile.jump.minJumpHoldTicks},
                 {"max_hold_ticks", profile.jump.maxJumpHoldTicks},
                 {"extra_delta_mps", profile.jump.extraJumpDeltaVelMps},
                 {"predicted_apex_m",
                  (profile.jump.immediateDeltaVelMps *
                   profile.jump.immediateDeltaVelMps) /
                      (2.0f * std::max(profile.gravityMps2, 0.1f))}},
                __FILE__, __LINE__, __func__);
            if (state.localDriver && !mServerProcess)
            {
                const glm::vec3 fxPos(entity.transform[3]);
                vehicleFeedbackSound("vehicle/jump", fxPos, 0.8f);
                vehicleFeedbackBurst(fxPos, glm::vec3(0.55f, 0.85f, 1.0f),
                                     0.38f, 0.28f, false, "vehicle_jump_fx");
            }
        }
        else if (!onGround &&
                 (state.jumpCount <= 1 || profile.jump.infiniteJumps) &&
                 state.airTimeSinceJump <=
                     profile.jump.doubleJumpWindowSeconds)
        {
            state.lastJumpPressedTick = tick;
            // Dodge activation uses the MAGNITUDE of the rotational inputs;
            // direction uses the SIGNS. Opposing yaw and roll therefore still
            // consume the dodge while producing zero direction.
            const float magnitude = std::fabs(state.pitchInput) +
                                    std::fabs(state.yawInput) +
                                    std::fabs(state.rollInput);
            if (magnitude >= profile.jump.dodgeDeadzone)
            {
                state.jumpCount = 2;
                state.hasFlipped = true;
                state.isFlipping = true;
                state.flipTimer = 0.0f;
                // The dark green flip-available sphere consumes on the dodge
                // itself, not on a later indicator transition. A landing
                // between arm and dodge must not swallow the use evidence.
                if (state.localDriver && !mServerProcess && spec)
                {
                    glm::vec3 baseLocal(0.0f);
                    for (const VehicleWheelSpec& wheel : spec->wheels)
                        baseLocal += wheel.hub;
                    if (!spec->wheels.empty())
                        baseLocal /= static_cast<float>(spec->wheels.size());
                    baseLocal.z = spec->collisionCenter.z -
                                  spec->collisionHalfExtents.z + 0.02f;
                    const glm::vec3 usedPos = glm::vec3(
                        entity.transform * glm::vec4(baseLocal, 1.0f));
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics, StructuredLevel::Important,
                        "vehicle.flip.used", std::to_string(state.id),
                        "dark green flip-available indicator consumed", tick,
                        {{"vehicle_id", state.id},
                         {"source", "dodge"},
                         {"color", {1, 123, 1}},
                         {"sound", "vehicle/dodge"},
                         {"position", {usedPos.x, usedPos.y, usedPos.z}},
                         {"wheel_mask", state.wheelMask}},
                        __FILE__, __LINE__, __func__);
                    vehicleFeedbackBurst(
                        usedPos,
                        glm::vec3(1.0f / 255.0f, 123.0f / 255.0f,
                                  1.0f / 255.0f),
                        0.30f, 0.18f, false, "vehicle_flip_used_fx");
                }
                state.flipRotationRad = 0.0f;
                state.flipCancelLogged = false;
                state.flipCancelLatch = false;
                // Flip cancel is car-relative: remember the stick direction in
                // the car's own input axes. Keep the channels separate; summing
                // yaw and roll made a yaw dodge impossible to cancel while air
                // roll was held.
                state.flipCancelLocal = glm::vec2(state.pitchInput,
                                                  state.yawInput +
                                                      state.rollInput);
                state.dodgeInputPitch = state.pitchInput;
                state.dodgeInputYaw = state.yawInput;
                state.dodgeInputRoll = state.rollInput;
                state.isJumping = false;

                const float vertical = state.pitchInput;
                const float horizontal = state.yawInput + state.rollInput;
                glm::vec3 dodgeWorld(0.0f);
                if (std::fabs(vertical) >=
                        profile.flip.directionCancelThreshold ||
                    std::fabs(horizontal) >=
                        profile.flip.directionCancelThreshold)
                {
                    // y is the car's left, so a rightward dodge is -right.
                    const glm::vec3 raw =
                        forward * vertical - right * horizontal;
                    if (glm::dot(raw, raw) > 1e-6f)
                        dodgeWorld = glm::normalize(raw);
                }
                state.dodgeWorldDir = dodgeWorld;
                state.flipAxisWorld =
                    glm::dot(dodgeWorld, dodgeWorld) > 1e-6f
                        ? glm::normalize(glm::cross(up, dodgeWorld))
                        : glm::vec3(0.0f);
                // RocketSim applies the dodge torque in the car's local frame
                // every tick; a fixed world axis diverges on diagonal dodges.
                state.flipAxisLocal =
                    glm::dot(state.flipAxisWorld, state.flipAxisWorld) > 1e-6f
                        ? glm::normalize(glm::inverse(entity.orientation) *
                                         state.flipAxisWorld)
                        : glm::vec3(0.0f);
                state.flipPreviousOrientation = entity.orientation;
                state.flipActualRotationRad = 0.0f;

                if (glm::dot(dodgeWorld, dodgeWorld) > 1e-6f)
                {
                    glm::vec3 forward2D(forward.x, forward.y, 0.0f);
                    glm::vec3 right2D(right.x, right.y, 0.0f);
                    if (glm::dot(forward2D, forward2D) > 1e-6f)
                        forward2D = glm::normalize(forward2D);
                    if (glm::dot(right2D, right2D) > 1e-6f)
                        right2D = glm::normalize(right2D);
                    const float forwardSpeed = glm::dot(entity.velocity, forward2D);
                    const float ratio = std::clamp(
                        std::fabs(forwardSpeed) /
                            std::max(profile.ground.maxSpeedMps, 0.1f),
                        0.0f, 1.0f);
                    const float forwardComponent = glm::dot(dodgeWorld, forward2D);
                    const bool backwards =
                        std::fabs(forwardSpeed) < 1.0f
                            ? forwardComponent < 0.0f
                            : ((forwardComponent >= 0.0f) != (forwardSpeed >= 0.0f));
                    const float maxSpeedScale =
                        backwards ? profile.flip.backwardMaxSpeedScale
                                  : profile.flip.forwardMaxSpeedScale;
                    float deltaForward =
                        forwardComponent * profile.flip.initialDeltaVelMps *
                        (((maxSpeedScale - 1.0f) * ratio) + 1.0f);
                    if (backwards)
                        deltaForward *= profile.flip.backwardScaleX;
                    const float deltaSide =
                        glm::dot(dodgeWorld, right2D) *
                        profile.flip.initialDeltaVelMps *
                        (((profile.flip.sideMaxSpeedScale - 1.0f) * ratio) + 1.0f);
                    glm::vec3 deltaVel =
                        forward2D * deltaForward + right2D * deltaSide;
                    deltaVel.z = 0.0f;
                    applyPhysicalEntityImpulse(entity, deltaVel * mass, com);
                }

                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.dodge", std::to_string(state.id),
                    "dodge program started", tick,
                    {{"vehicle_id", state.id},
                     {"profile", profile.id},
                     {"pitch", state.pitchInput},
                     {"yaw", state.yawInput},
                     {"roll", state.rollInput},
                     {"magnitude", magnitude},
                     {"stall", glm::dot(state.flipAxisWorld,
                                        state.flipAxisWorld) < 1e-6f},
                     {"dodge_dir",
                      {state.dodgeWorldDir.x, state.dodgeWorldDir.y,
                       state.dodgeWorldDir.z}}},
                    __FILE__, __LINE__, __func__);
                if (state.localDriver && !mServerProcess)
                {
                    // Creator decision: every dodge flashes bright red for
                    // about one tick and plays the dodge sound at the start,
                    // not at the end of the torque window.
                    const glm::vec3 fxPos = com;
                    vehicleFeedbackSound("vehicle/dodge", fxPos, 0.75f);
                    vehicleFeedbackBurst(
                        fxPos,
                        glm::vec3(1.0f, 1.0f / 255.0f, 1.0f / 255.0f),
                        0.30f, 1.0f / 120.0f, false, "vehicle_dodge_fx");
                }
            }
            else
            {
                state.jumpCount = 2;
                state.hasJumped = true;
                applyPhysicalEntityImpulse(
                    entity, up * (profile.jump.doubleJumpDeltaVelMps * mass), com);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.jump.double", std::to_string(state.id),
                    "rocket league double jump applied", tick,
                    {{"vehicle_id", state.id},
                     {"profile", profile.id},
                     {"jump_count", state.jumpCount},
                     {"delta_vel_mps", profile.jump.doubleJumpDeltaVelMps}},
                    __FILE__, __LINE__, __func__);
                if (state.localDriver && !mServerProcess)
                {
                    const glm::vec3 fxPos(entity.transform[3]);
                    vehicleFeedbackSound("vehicle/airjump", fxPos, 0.85f);
                    vehicleFeedbackBurst(fxPos, glm::vec3(1.0f, 0.55f, 0.15f),
                                         0.45f, 0.32f, false,
                                         "vehicle_airjump_fx");
                }
            }
        }
        else
        {
            // A press that produced nothing. Recorded so a test can tell an
            // input that never arrived from a jump that was rejected.
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.jump.rejected", std::to_string(state.id),
                "jump press rejected", tick,
                {{"vehicle_id", state.id},
                 {"on_ground", onGround},
                 {"jump_count", state.jumpCount},
                 {"air_time_since_jump", state.airTimeSinceJump},
                 {"window_seconds", profile.jump.doubleJumpWindowSeconds}},
                __FILE__, __LINE__, __func__);
        }
    }

    // Creator decision: the dark green flip-available indicator lives at the
    // base of the car between the wheels while a flip is available. Refresh a
    // one-tick sphere each 120 Hz tick and explode it when the flip is used.
    if (state.localDriver && !mServerProcess)
    {
        static std::unordered_map<uint32_t, bool> sFlipIndicatorActive;
        static std::unordered_map<uint32_t, glm::vec3> sFlipIndicatorPos;
        const bool flipAvailable =
            !onGround && !state.hasFlipped && state.jumpCount < 2 &&
            !state.isFlipping;
        glm::vec3 baseLocal(0.0f);
        if (spec)
        {
            for (const VehicleWheelSpec& wheel : spec->wheels)
                baseLocal += wheel.hub;
            if (!spec->wheels.empty())
                baseLocal /= static_cast<float>(spec->wheels.size());
            baseLocal.z = spec->collisionCenter.z -
                          spec->collisionHalfExtents.z + 0.02f;
        }
        const glm::vec3 basePos =
            glm::vec3(entity.transform * glm::vec4(baseLocal, 1.0f));
        bool& active = sFlipIndicatorActive[state.id];
        if (flipAvailable)
        {
            if (!active)
            {
                active = true;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.flip.available", std::to_string(state.id),
                    "dark green flip-available indicator armed", tick,
                    {{"vehicle_id", state.id},
                     {"source", "surface_leave"},
                     {"color", {1, 123, 1}},
                     {"sound", "vehicle/flip_available"},
                     {"position", {basePos.x, basePos.y, basePos.z}},
                     {"wheel_mask", state.wheelMask},
                     {"jump_count", state.jumpCount}},
                    __FILE__, __LINE__, __func__);
                vehicleFeedbackSound("vehicle/flip_available", basePos, 0.55f);
            }
            sFlipIndicatorPos[state.id] = basePos;
            if (EffectPart* fx = EffectPartSystem::instance().spawnCustom(
                    basePos,
                    glm::vec3(1.0f / 255.0f, 123.0f / 255.0f,
                              1.0f / 255.0f),
                    0.06f, "vehicle_flip_available_fx"))
            {
                fx->billboardText = false;
                fx->scale = 0.16f;
                fx->endScale = 0.12f;
                fx->halfSize = glm::vec3(0.08f);
                fx->alpha = 0.85f;
                fx->endAlpha = 0.0f;
                fx->useEndAlpha = true;
            }
        }
        else if (active)
        {
            // The dodge-start owner emits vehicle.flip.used and the explosion;
            // this block only stops refreshing the live indicator.
            active = false;
        }
    }

    // One bounded summary per second so a run can be read without aggregating
    // hundreds of per-tick rows.
    if (state.localDriver)
    {
        static auto sLastSummary = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration<double>(now - sLastSummary).count() >= 1.0)
        {
            sLastSummary = now;
            const float normalZ = entity.lastContactNormal.z;
            const char* surface = !entity.lastContactedWorld
                                      ? "air"
                                      : (normalZ > 0.7f
                                             ? "floor"
                                             : (normalZ < -0.7f ? "ceiling"
                                                                : "wall"));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "physics.summary", std::to_string(state.id),
                "one-second vehicle physics summary", tick,
                {{"vehicle_id", state.id},
                 {"profile", profile.id},
                 {"wheel_mask", state.wheelMask},
                 {"wheels_contact", grounded},
                 {"on_ground", onGround},
                 {"supported", supported},
                 {"surface", surface},
                 {"speed_mps", glm::length(entity.velocity)},
                 {"angular_speed_rad_s",
                  glm::length(entity.angularVelocity)},
                 {"position",
                  {entity.transform[3].x, entity.transform[3].y,
                   entity.transform[3].z}},
                 {"tick", tick}},
                __FILE__, __LINE__, __func__);
        }
    }

    // Creator-selected deterministic hold model. The physics tick is 120 Hz,
    // so two ticks are one 60 Hz client tick. A tap (1-5 ticks) keeps the
    // immediate minimum jump; 6-15 ticks ramps the extra delta-v linearly to
    // the maximum; above 15 holds the maximum. Releasing applies the ramp
    // value for the release tick once and ends the hold, so a short tap can
    // never latch into a maximum jump.
    const bool wasJumping = state.isJumping;
    if (state.hasJumped && state.jumpStartedTick != 0)
    {
        const uint64_t heldTicks120 =
            tick >= state.jumpStartedTick ? tick - state.jumpStartedTick : 0;
        const uint32_t holdTicks = static_cast<uint32_t>(
            std::min<uint64_t>(heldTicks120 / 2u, 1000u));
        state.jumpHoldTicks = holdTicks;
        const int minTicks = std::max(profile.jump.minJumpHoldTicks, 0);
        const int maxTicks =
            std::max(profile.jump.maxJumpHoldTicks, minTicks);
        const float span =
            static_cast<float>(std::max(1, maxTicks - minTicks));
        const float frac = std::clamp(
            (static_cast<float>(holdTicks) - static_cast<float>(minTicks)) /
                span,
            0.0f, 1.0f);
        const float targetExtra = profile.jump.extraJumpDeltaVelMps * frac;
        const float delta = targetExtra - state.jumpExtraAppliedMps;
        if (delta > 1e-5f && (state.jumpHeld || holdTicks > 0))
        {
            applyPhysicalEntityImpulse(entity, up * (delta * mass), com);
            state.jumpExtraAppliedMps = targetExtra;
        }
        if (state.isJumping &&
            (!state.jumpHeld ||
             holdTicks >= static_cast<uint32_t>(maxTicks)))
            state.isJumping = false;
    }
    if (state.hasJumped)
        state.jumpTimer += dt;
    if (wasJumping && !state.isJumping)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.jump.hold", std::to_string(state.id),
            "deterministic 60 Hz jump hold completed", tick,
            {{"vehicle_id", state.id},
             {"hold_ticks", state.jumpHoldTicks},
             {"hold_seconds", static_cast<float>(state.jumpHoldTicks) / 60.0f},
             {"min_hold_ticks", profile.jump.minJumpHoldTicks},
             {"max_hold_ticks", profile.jump.maxJumpHoldTicks},
             {"extra_applied_mps", state.jumpExtraAppliedMps},
             {"apex_height_m", state.apexHeightM},
             {"jump_count", state.jumpCount}},
            __FILE__, __LINE__, __func__);
    }

    // Surface adhesion still pulls for a few ticks after a jump, so a jump from
    // a wall or ceiling leaves the surface instead of sticking.
    if (state.hasJumped && state.jumpTimer <= profile.jump.stickyTicks * dt)
    {
        applyPhysicalEntityImpulse(
            entity, -up * (profile.jump.stickyAccelMps2 * mass * dt), com);
    }

    if (!onGround && !state.isJumping && state.hasJumped)
        state.airTimeSinceJump += dt;

    state.jumpHeldPrev = state.jumpHeld;

    // ── RocketSim auto-flip timer ───────────────────────────────────────
    if (state.isAutoFlipping)
    {
        if (state.autoFlipTimer <= 0.0f)
        {
            state.isAutoFlipping = false;
            state.autoFlipTimer = 0.0f;
        }
        else
        {
            const float invI =
                glm::dot(forward,
                         physicalEntityInverseInertiaWorld(entity, forward));
            const float inertia = invI > 1e-6f ? 1.0f / invI : 1.0f;
            applyPhysicalEntityAngularImpulse(
                entity, forward * (profile.settle.autoFlipAngularAccel *
                                   state.autoFlipTorqueScale * inertia * dt));
            state.autoFlipTimer -= dt;
        }
    }

    // ── Wheel-contact adhesion (R-RL-WHEEL-ADHESION-01) ─────────────────
    // Adhesion is generated only while a wheel reports a current real ray
    // contact on a wall or ceiling. At rest this is 0.5 g into the surface;
    // with throttle or forward speed the wall/ceiling term rises to 1.5 g.
    // Zero current wheel contacts means zero adhesion: there is deliberately
    // no grace timer, remembered normal, chassis fallback, or climb assist.
    // Those masked the missing-contact defect (issue-3a955ae11568) and made the
    // car feel glued to a wall its wheels were not touching.
    glm::vec3 groundUp(0.0f);
    int wheelContacts = 0;
    for (const VehicleWheelState& wheel : state.wheels)
    {
        if (!wheel.grounded)
            continue;
        groundUp += wheel.contactNormal;
        ++wheelContacts;
    }
    if (wheelContacts > 0 && glm::length(groundUp) > 1e-5f)
    {
        groundUp = glm::normalize(groundUp);
        const bool fullStick = std::fabs(state.throttle) > 0.05f ||
                               std::fabs(state.speed) > 0.25f ||
                               state.boostInput > 0.05f;
        float scale = gVehicleStickyScaleOverride >= 0.0f
                          ? gVehicleStickyScaleOverride
                          : profile.settle.stickyForceGravityScale;
        const float wallScale =
            gVehicleStickyWallOverride >= 0.0f
                ? gVehicleStickyWallOverride
                : profile.settle.stickyWallGravityScale;
        if (fullStick)
            scale += wallScale * (1.0f - std::fabs(groundUp.z));
        // Speed-gated adhesion: wall/ceiling grip fades below ~10 m/s and is
        // gone below ~5 m/s, so a slow car peels off instead of sticking.
        // RocketSim has no speed fade: the sticky force is present while a
        // wheel contacts, and boost/throttle raises it to full stick.
        const glm::vec3 tangentVelocity =
            entity.velocity - groundUp * glm::dot(entity.velocity, groundUp);
        const float tangentSpeed = glm::length(tangentVelocity);
        float stickGate = std::clamp((tangentSpeed - 5.0f) / 5.0f, 0.0f, 1.0f);
        if (groundUp.z > 0.7f)
            stickGate = 1.0f; // gravity already holds a car on the floor
        if (profile.rocketsimModel)
            stickGate = 1.0f;
        scale *= stickGate;
        // Adhesion must point INTO the surface. groundUp is the wheel contact
        // normal (up on the floor, out of the wall), so the old +groundUp
        // impulse lifted the car off the floor every tick and pushed it away
        // from walls/ceilings. That was the flat-ground pogo and the poor
        // wall/ceiling grip.
        applyPhysicalEntityImpulse(
            entity, -groundUp * (scale * gravity * mass * dt), com);
        if (tick > state.lastStickyLogTick + 30u &&
            std::fabs(groundUp.z) < 0.7f)
        {
            state.lastStickyLogTick = tick;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.stick", std::to_string(state.id),
                "live wall/ceiling adhesion sample", tick,
                {{"vehicle_id", state.id},
                 {"profile", profile.id},
                 {"source", "wheel"},
                 {"up_z", groundUp.z},
                 {"wheel_contacts", wheelContacts},
                 {"scale", scale},
                 {"override", gVehicleStickyScaleOverride},
                 {"accel_mps2", scale * gravity},
                 {"full_stick", fullStick},
                 {"throttle", state.throttle},
                 {"speed_mps", glm::length(entity.velocity)},
                 {"chassis_contact", entity.lastContactedWorld},
                 {"last_contact_normal",
                  {state.lastWheelContactNormal.x,
                   state.lastWheelContactNormal.y,
                   state.lastWheelContactNormal.z}},
                 {"wheels", wheelContactRecords(state)}},
                __FILE__, __LINE__, __func__);
        }
    }

    // ── Wall hold (R-RL-WALL-HOLD-01, creator-approved 2026-12-14) ───────
    // The creator's contract: once a wheel has touched a wall the car does not
    // come off it unless the driver jumps, the chassis is hit, or the surface
    // stops being a wall. Being on a wall should feel like being on the ground:
    // you can slide down it when you stop boosting, but you keep wheel contact.
    // The hold presses the car into the surface it already touched so the
    // wheel rays keep finding real contact; it invents no grounded state and
    // does nothing on the floor.
    if (profile.physicsTuning.wallHoldEnable)
    {
        struct WallHoldState
        {
            glm::vec3 normal{0.0f, 0.0f, 1.0f};
            uint64_t lastTouchTick = 0;
            uint64_t releaseUntilTick = 0;
            bool active = false;
            bool jumpHeldLast = false;
        };
        static std::unordered_map<uint32_t, WallHoldState> sWallHold;
        WallHoldState& hold = sWallHold[state.id];
        const bool wallTouch =
            wheelContacts > 0 && glm::length(groundUp) > 1e-5f &&
            std::fabs(groundUp.z) < 0.7f;
        if (wallTouch)
        {
            hold.normal = groundUp;
            hold.lastTouchTick = tick;
            hold.active = true;
        }
        // A jump is the creator's exit. A deep chassis contact means the car
        // was hit or wedged, so the hold releases instead of fighting it.
        const bool jumpEdge = state.jumpHeld && !hold.jumpHeldLast;
        hold.jumpHeldLast = state.jumpHeld;
        if (jumpEdge || entity.lastContactPenetration > 0.05f)
        {
            hold.active = false;
            hold.releaseUntilTick = tick + 30u;
        }
        // Reaching a floor-like surface ends the wall state.
        if (wheelContacts > 0 && glm::length(groundUp) > 1e-5f &&
            std::fabs(groundUp.z) >= 0.7f)
            hold.active = false;
        const uint64_t grace = static_cast<uint64_t>(
            std::max(0, profile.physicsTuning.wallHoldGraceTicks));
        if (hold.active && tick >= hold.releaseUntilTick &&
            tick - hold.lastTouchTick <= grace &&
            std::fabs(hold.normal.z) < 0.7f &&
            profile.physicsTuning.wallHoldAccelMps2 > 0.0f)
        {
            applyPhysicalEntityImpulse(
                entity,
                -hold.normal * (profile.physicsTuning.wallHoldAccelMps2 * mass *
                               dt),
                com);
            static thread_local uint64_t sLastHoldLogTick = 0;
            if (tick > sLastHoldLogTick + 30u)
            {
                sLastHoldLogTick = tick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.wall.hold", std::to_string(state.id),
                    "wall hold pressing the car into its wall surface", tick,
                    {{"vehicle_id", state.id},
                     {"normal", {hold.normal.x, hold.normal.y, hold.normal.z}},
                     {"wheel_contacts", wheelContacts},
                     {"accel_mps2", profile.physicsTuning.wallHoldAccelMps2},
                     {"ticks_since_touch", tick - hold.lastTouchTick},
                     {"speed_mps", glm::length(entity.velocity)},
                     {"throttle", state.throttle},
                     {"boost", state.boostInput}},
                    __FILE__, __LINE__, __func__);
            }
        }
        else if (hold.active && tick - hold.lastTouchTick > grace)
        {
            hold.active = false;
        }
    }

    // ── RocketSim auto-roll ─────────────────────────────────────────────
    // RocketSim applies this with throttle when 0 < wheels < 4 OR the chassis
    // has world contact (Car.cpp:135, 834-867). The old roof-only trigger left
    // a car leaning on an edge or corner with 1-3 wheels permanently stuck.
    // Ceiling driving with four wheels is excluded because wheelContacts is
    // full and the chassis is not touching.
    const bool partialWheelContact =
        wheelContacts > 0 && wheelContacts < wheelCount;
    const bool worldContact = entity.lastContactedWorld;
    if (std::fabs(state.throttle) > 0.05f &&
        (partialWheelContact || worldContact))
    {
        glm::vec3 rollUp = groundUp;
        if (glm::length(rollUp) < 1e-5f && worldContact &&
            glm::length(entity.lastContactNormal) > 1e-5f)
            rollUp = glm::normalize(entity.lastContactNormal);
        if (glm::length(rollUp) > 1e-5f)
        {
            const glm::vec3 groundDown = -rollUp;
            const glm::vec3 crossRight = glm::cross(rollUp, forward);
            const glm::vec3 crossForward = glm::cross(groundDown, crossRight);
            const float rightFactor = 1.0f - std::clamp(
                glm::dot(right, crossRight), 0.0f, 1.0f);
            const float forwardFactor = 1.0f - std::clamp(
                glm::dot(forward, crossForward), 0.0f, 1.0f);
            const glm::vec3 torqueDirRight =
                forward * (glm::dot(right, rollUp) >= 0.0f ? -1.0f : 1.0f);
            const glm::vec3 torqueDirForward =
                right * (glm::dot(forward, rollUp) >= 0.0f ? 1.0f : -1.0f);
            const glm::vec3 torqueDir =
                torqueDirRight * rightFactor + torqueDirForward * forwardFactor;
            if (glm::length(torqueDir) > 1e-5f)
            {
                const glm::vec3 axis = glm::normalize(torqueDir);
                const float invI = glm::dot(
                    axis, physicalEntityInverseInertiaWorld(entity, axis));
                const float inertia = invI > 1e-6f ? 1.0f / invI : 1.0f;
                applyPhysicalEntityImpulse(
                    entity, groundDown * (profile.settle.autoRollForceMps2 *
                                          mass * dt), com);
                applyPhysicalEntityAngularImpulse(
                    entity, axis * (profile.settle.autoRollAngularAccel *
                                    inertia * dt));
                static uint64_t sLastAutoRollLogTick = 0;
                if (tick - sLastAutoRollLogTick >= 30u)
                {
                    sLastAutoRollLogTick = tick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics, StructuredLevel::Important,
                        "vehicle.autoroll", std::to_string(state.id),
                        "RocketSim auto-roll force and torque applied", tick,
                        {{"vehicle_id", state.id},
                         {"wheel_mask", state.wheelMask},
                         {"ground_up", {rollUp.x, rollUp.y, rollUp.z}},
                         {"right_factor", rightFactor},
                         {"forward_factor", forwardFactor},
                         {"axis", {axis.x, axis.y, axis.z}},
                         {"force_mps2", profile.settle.autoRollForceMps2},
                         {"angular_accel", profile.settle.autoRollAngularAccel},
                         {"throttle", state.throttle}},
                        __FILE__, __LINE__, __func__);
                }
            }
        }
    }

    // ── Slow settle righting ────────────────────────────────────────────
    // Below 0.5 m/s a chassis may come to rest only on its wheels or roof.
    // If it is on a side, edge, or back, roll it toward the nearest stable
    // face instead of letting the generic settle freeze an in-between pose.
    // The RocketSim model has no scripted righting; auto-roll with throttle
    // owns recovery there.
    if (!profile.rocketsimModel)
    {
        const float settleSpeed = glm::length(entity.velocity);
        const bool supportedNow = onGround || entity.lastContactedWorld;
        if (supportedNow && !state.isJumping && !state.isFlipping &&
            settleSpeed <= 0.5f &&
            std::fabs(state.upDotWorldUp) < entity.restingUprightDot)
        {
            const glm::vec3 worldUp(0.0f, 0.0f, 1.0f);
            const glm::vec3 targetUp =
                state.upDotWorldUp >= 0.0f ? worldUp : -worldUp;
            glm::vec3 axis = glm::cross(up, targetUp);
            const float axisLength = glm::length(axis);
            if (axisLength > 1e-4f)
            {
                axis /= axisLength;
                const float invI = glm::dot(
                    axis, physicalEntityInverseInertiaWorld(entity, axis));
                const float inertia = invI > 1e-6f ? 1.0f / invI : 1.0f;
                // Stronger than the roof auto-roll: this must finish from a
                // side/edge rest, not just start a roll.
                constexpr float kSettleRollAngularAccel = 22.0f;
                applyPhysicalEntityAngularImpulse(
                    entity, axis * (kSettleRollAngularAccel * inertia * dt));
                static uint64_t sLastSettleRollLogTick = 0;
                if (tick - sLastSettleRollLogTick >= 30u)
                {
                    sLastSettleRollLogTick = tick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics,
                        StructuredLevel::Important,
                        "vehicle.settle.roll", std::to_string(state.id),
                        "slow car rolled toward wheels or roof", tick,
                        {{"vehicle_id", state.id},
                         {"up_dot_world_up", state.upDotWorldUp},
                         {"speed_mps", settleSpeed},
                         {"target", state.upDotWorldUp >= 0.0f ? "wheels"
                                                               : "roof"},
                         {"angular_accel", kSettleRollAngularAccel}},
                        __FILE__, __LINE__, __func__);
                }
            }
            entity.sleeping = false;
            entity.sleepTicks = 0;
        }
    }

    // ── Boost: force along the car's nose ───────────────────────────────
    if (state.boostInput > 0.01f && state.boostCharge > 0.0f)
    {
        const float accel = onGround ? profile.boost.groundAccelMps2
                                     : profile.boost.airAccelMps2;
        applyPhysicalEntityImpulse(
            entity, forward * (accel * state.boostInput * mass * dt), com);
        state.boostCharge = std::max(
            0.0f, state.boostCharge -
                      profile.boost.drainPerTick * tickScale *
                          state.boostInput);
        if (state.infiniteBoost)
            state.boostCharge = profile.boost.max;
        if (!state.boostActive)
        {
            state.boostActive = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.boost", std::to_string(state.id),
                "rocket league boost force applied", tick,
                {{"vehicle_id", state.id},
                 {"profile", profile.id},
                 {"charge", state.boostCharge},
                 {"accel_mps2", accel}},
                __FILE__, __LINE__, __func__);
            if (state.localDriver && !mServerProcess)
            {
                const glm::vec3 fxPos(entity.transform[3]);
                vehicleFeedbackSound("vehicle/boost", fxPos,
                                     gVehicleBoostFx.soundVolume);
                vehicleFeedbackBurst(
                    fxPos - state.orientation * glm::vec3(0.8f, 0.0f, 0.0f),
                    gVehicleBoostFx.color, gVehicleBoostFx.scale * 0.9f,
                    0.22f, false, "vehicle_boost_fx");
            }
        }
        // Boost orb behind the car while boost is held. Visual values live in
        // config/effects/vehicle-boost.json and hot reload.
        if (state.localDriver && !mServerProcess &&
            (tick % static_cast<uint64_t>(
                 std::max(1, gVehicleBoostFx.spawnIntervalTicks))) == 0u)
        {
            const glm::vec3 behind =
                glm::vec3(entity.transform[3]) -
                state.orientation * glm::vec3(0.95f, 0.0f, 0.0f) +
                state.orientation * glm::vec3(0.0f, 0.0f, 0.12f);
            if (EffectPart* fx = EffectPartSystem::instance().spawnCustom(
                    behind, gVehicleBoostFx.color, 0.10f,
                    "vehicle_boost_sphere"))
            {
                // A sphere, not the label text. spawnCustom defaults to a
                // billboard, which is why "vehicle_boost_sphere" was visible.
                fx->billboardText = false;
                fx->scale = gVehicleBoostFx.scale;
                fx->halfSize = glm::vec3(gVehicleBoostFx.halfSize);
                fx->alpha = gVehicleBoostFx.alpha;
                fx->endAlpha = gVehicleBoostFx.endAlpha;
                fx->useEndAlpha = true;
            }
        }
    }
    else if (state.boostActive)
    {
        state.boostActive = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.boost.stop", std::to_string(state.id),
            "arena profile boost stopped", tick,
            {{"vehicle_id", state.id},
             {"charge", state.boostCharge}},
            __FILE__, __LINE__, __func__);
    }

    // ── Client boost pad prediction ─────────────────────────────────────
    // The local car owns its boost meter, so a server-only pickup never reaches
    // it. Grant on the entry edge, mark the pad depleted (grey + timer), and
    // let the server's pad state reconcile the cooldown. The server also grants
    // the same amount, and the upward-only boost correction below covers a
    // missed client prediction.
    if (state.localDriver && !mServerProcess)
    {
        static bool sPadInside[64] = {};
        const MapObjectiveConfig& padMap =
            MapConfigRegistry::instance().current();
        const MimitaNet::MultiplayerContext* mp =
            ::mimita::game::mpContextPtr();
        if (mp && mp->active)
        {
            const glm::vec3 carPosition(entity.transform[3]);
            for (size_t i = 0; i < padMap.boostPads.size() && i < 64; ++i)
            {
                const BoostPadConfig& pad = padMap.boostPads[i];
                if (!pad.enabled)
                {
                    sPadInside[i] = false;
                    continue;
                }
                const bool inside =
                    glm::length(carPosition - pad.position) <=
                    boostPadVisualRadius(pad) + 0.6f;
                const bool entered = inside && !sPadInside[i];
                sPadInside[i] = inside;
                if (!entered || arenaBoostPadRemainingSeconds(i) > 0.01f)
                    continue;
                const float amount =
                    pad.kind == "big" ? profile.boost.max : 12.0f;
                const float before = state.boostCharge;
                state.boostCharge = std::clamp(
                    state.boostCharge + amount, 0.0f, profile.boost.max);
                mpPredictBoostPadDepleted(
                    i, static_cast<float>(pad.rechargeTicks) / 60.0f);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "arena.boostpad.predicted", pad.id,
                    "client predicted a boost pad pickup", tick,
                    {{"pad_id", pad.id},
                     {"pad_kind", pad.kind},
                     {"pad_index", i},
                     {"vehicle_id", state.id},
                     {"boost_before", before},
                     {"boost_after", state.boostCharge},
                     {"boost_max", profile.boost.max}},
                    __FILE__, __LINE__, __func__);
            }
        }
    }

    // ── Dodge program ───────────────────────────────────────────────────
    // A finite torque, not a scripted rotation. Holding the stick against the
    // flip's pitch component scales it to zero (flip cancel) while the linear
    // impulse already granted is kept.
    const bool stall =
        glm::dot(state.flipAxisWorld, state.flipAxisWorld) < 1e-6f;
    const glm::quat currentOrientation = glm::normalize(entity.orientation);
    // Actual rotation is the chassis quaternion delta, not |ω|·dt. Keep
    // accumulating after the torque window until touchdown so the landing event
    // can tell whether post-flip air control over-rotated the car.
    if (state.isFlipping ||
        (!supported && state.flipActualRotationRad > 0.0f))
    {
        const glm::quat delta =
            currentOrientation * glm::inverse(state.flipPreviousOrientation);
        state.flipActualRotationRad +=
            2.0f * std::acos(std::clamp(std::fabs(delta.w), 0.0f, 1.0f));
        state.flipPreviousOrientation = currentOrientation;
    }
    bool airControlAllowed = !state.isFlipping && !state.isAutoFlipping;
    if (state.isFlipping)
    {
        // RocketSim is time-based: torque for FLIP_TORQUE_TIME and let the
        // residual angular velocity carry the rest. The old 360 counter and
        // post-flip damping stopped the car at ~229 deg.
        if (glm::dot(state.flipAxisLocal, state.flipAxisLocal) > 1e-6f)
            state.flipAxisWorld =
                glm::normalize(currentOrientation * state.flipAxisLocal);
        if (state.flipTimer > profile.flip.torqueSeconds)
        {
            state.isFlipping = false;
            airControlAllowed = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.flip", std::to_string(state.id),
                "dodge finished", tick,
                {{"vehicle_id", state.id},
                 {"rotation_deg_total",
                  glm::degrees(state.flipRotationRad)},
                 {"actual_rotation_deg_total",
                  glm::degrees(state.flipActualRotationRad)},
                 {"cancelled", state.flipCancelLogged},
                 {"cancel_damping_rate", vehicleCancelDamping()},
                 {"flip_spin",
                  glm::dot(entity.angularVelocity,
                           glm::dot(state.flipAxisWorld,
                                    state.flipAxisWorld) > 1e-6f
                               ? glm::normalize(state.flipAxisWorld)
                               : state.flipAxisWorld)},
                 {"flip_limit", profile.flip.maxAngularVelocity},
                 {"applied_limit",
                  gVehicleDodgeMaxOverride > 0.0f
                      ? gVehicleDodgeMaxOverride
                      : profile.flip.maxAngularVelocity},
                 {"air_limit", profile.airControl.maxAngularVelocity},
                 {"flip_seconds", profile.flip.torqueSeconds},
                 {"angular_speed", glm::length(entity.angularVelocity)}},
                __FILE__, __LINE__, __func__);
        }
        else
        {
            const float axisPitch = glm::dot(state.flipAxisWorld, right);
            float pitchScale = 1.0f;
            if (std::fabs(axisPitch) > 0.01f &&
                std::fabs(state.pitchInput) > 0.01f &&
                state.pitchInput * axisPitch < 0.0f)
            {
                pitchScale = 1.0f - std::min(std::fabs(state.pitchInput), 1.0f);
                airControlAllowed = true;
            }
            // RocketSim proportional cancel: while the opposing stick is held,
            // scale the dodge torque by 1 - opposing input and keep the
            // residual spin. The old latch zeroed the torque and removed
            // 10*dt of spin, which felt like an instant stop.
            float cancelScale = 1.0f;
            const float cancelDamping = vehicleCancelDamping();
            // Compare only the channels that started this dodge. For a side
            // dodge that is yaw (or roll), not yaw+roll; air roll held during a
            // yaw dodge no longer cancels the cancel.
            float cancelDot = 0.0f;
            float dodgeEnergy = 0.0f;
            float currentEnergy = 0.0f;
            auto addCancelChannel = [&](float dodge, float current) {
                if (std::fabs(dodge) <= 0.1f)
                    return;
                cancelDot += dodge * current;
                dodgeEnergy += dodge * dodge;
                currentEnergy += current * current;
            };
            addCancelChannel(state.dodgeInputPitch, state.pitchInput);
            addCancelChannel(state.dodgeInputYaw, state.yawInput);
            addCancelChannel(state.dodgeInputRoll, state.rollInput);
            if (state.flipTimer <= profile.flip.pitchLockSeconds &&
                dodgeEnergy > 1e-4f && currentEnergy > 1e-4f)
            {
                const float cosine =
                    cancelDot / std::sqrt(dodgeEnergy * currentEnergy);
                if (cosine < -profile.flip.directionCancelThreshold)
                {
                    const float opposing = std::clamp(-cosine, 0.0f, 1.0f);
                    if (opposing >= profile.flip.cancelOppositeThreshold)
                    {
                        state.flipCancelLatch = true;
                        cancelScale = 0.0f;
                    }
                    else
                    {
                        cancelScale = std::clamp(1.0f - opposing, 0.0f, 1.0f);
                    }
                    airControlAllowed = true;
                    if (!state.flipCancelLogged)
                    {
                        state.flipCancelLogged = true;
                        const float flipSpin = glm::dot(
                            entity.angularVelocity, state.flipAxisWorld);
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Physics,
                            StructuredLevel::Important,
                            "vehicle.flip.cancel", std::to_string(state.id),
                            "flip cancel input scales the dodge torque", tick,
                            {{"vehicle_id", state.id},
                             {"cosine", cosine},
                             {"opposing", opposing},
                             {"latch", state.flipCancelLatch},
                             {"cancel_scale", cancelScale},
                             {"flip_timer", state.flipTimer},
                             {"flip_spin", flipSpin},
                             {"damping_rate", cancelDamping},
                             {"spin_after",
                              flipSpin * std::exp(-cancelDamping * dt)},
                             {"linear_velocity",
                              {entity.velocity.x, entity.velocity.y,
                               entity.velocity.z}},
                             {"angular_velocity",
                              {entity.angularVelocity.x,
                               entity.angularVelocity.y,
                               entity.angularVelocity.z}}},
                            __FILE__, __LINE__, __func__);
                    }
                }
            }
            const float pitchWeight = std::fabs(axisPitch);
            const float rollWeight =
                std::fabs(glm::dot(state.flipAxisWorld, forward));
            const float pitchAccel =
                gVehicleDodgePitchAccelOverride > 0.0f
                    ? gVehicleDodgePitchAccelOverride
                    : profile.flip.angularAccelPitch;
            const float rollAccel =
                gVehicleDodgeRollAccelOverride > 0.0f
                    ? gVehicleDodgeRollAccelOverride
                    : profile.flip.angularAccelRoll;
            const float accel =
                (pitchAccel * pitchWeight * pitchScale +
                 rollAccel * rollWeight) * cancelScale;
            if (accel > 0.0f)
                entity.angularVelocity += state.flipAxisWorld * (accel * dt);

            // Cancel also kills the residual spin that the proportional torque
            // scale cannot remove. Damp only the component about the flip axis
            // so the car keeps its linear momentum and does not stop instantly.
            if (cancelScale < 0.999f && cancelDamping > 0.0f &&
                glm::dot(state.flipAxisWorld, state.flipAxisWorld) > 1e-6f)
            {
                const glm::vec3 flipAxis =
                    glm::normalize(state.flipAxisWorld);
                const float spin = glm::dot(entity.angularVelocity, flipAxis);
                const float decay = std::exp(-cancelDamping * dt);
                entity.angularVelocity +=
                    flipAxis * (spin * (decay - 1.0f));
            }

            // Vertical damping is independent of the directional torque. This
            // is why a zero-direction dodge (a stall) hangs rather than drops.
            if (state.flipTimer >= profile.flip.zDampStartSeconds &&
                (entity.velocity.z < 0.0f ||
                 state.flipTimer < profile.flip.zDampEndSeconds))
            {
                entity.velocity.z *= std::pow(
                    std::max(0.0f, 1.0f - profile.flip.zDampFactor),
                    dt * 120.0f);
            }
            state.flipTimer += dt;
            state.flipRotationRad +=
                glm::length(entity.angularVelocity) * dt;
        }
    }
    else if (state.flipCancelLatch && state.hasJumped &&
             vehicleCancelDamping() > 0.0f &&
             glm::dot(state.flipAxisWorld, state.flipAxisWorld) > 1e-6f)
    {
        // A cancel requested after the torque window still has to remove the
        // residual flip-axis spin. Keep it until landing; the latch clears on
        // the next ground reset or dodge.
        const glm::vec3 flipAxis = glm::normalize(state.flipAxisWorld);
        const float spin = glm::dot(entity.angularVelocity, flipAxis);
        const float decay = std::exp(-vehicleCancelDamping() * dt);
        entity.angularVelocity += flipAxis * (spin * (decay - 1.0f));
    }
    if (stall && state.isFlipping)
        airControlAllowed = true;

    // ── Air control: alpha = A*u - D*w per local axis ───────────────────
    // Wheel contact owns floor/wall/ceiling driving. A car resting on its roof
    // or chassis has no wheel contact, so the stick must be able to right it.
    if (!wheelContact)
    {
        if (airControlAllowed)
        {
            const float wPitch = glm::dot(entity.angularVelocity, right);
            const float wYaw = glm::dot(entity.angularVelocity, up);
            const float wRoll = glm::dot(entity.angularVelocity, forward);
            const float pitchDampScale =
                profile.airControl.inputScaledDamping
                    ? (1.0f - std::fabs(state.pitchInput))
                    : 1.0f;
            const float yawDampScale =
                profile.airControl.inputScaledDamping
                    ? (1.0f - std::fabs(state.yawInput))
                    : 1.0f;
            const float aPitch =
                profile.airControl.pitchAccel * state.pitchInput -
                profile.airControl.pitchDamping * pitchDampScale * wPitch;
            const float aYaw =
                profile.airControl.yawAccel * state.yawInput -
                profile.airControl.yawDamping * yawDampScale * wYaw;
            const float aRoll =
                profile.airControl.rollAccel * state.rollInput -
                profile.airControl.rollDamping * wRoll;
            // Axis convention: x is forward, z is up, so y is the car's LEFT
            // (the template compensates with steering.directionSign = -1).
            // Screen-right is therefore -y. +pitch about +y pitches the nose
            // down (correct), while roll and yaw must be negated so the car
            // rotates toward the side the player pushes the stick.
            //   +roll  -> clockwise seen from behind -> top toward screen right
            //   +yaw   -> nose toward screen right
            entity.angularVelocity +=
                (right * aPitch + forward * aRoll - up * aYaw) * dt;
        }

        const float airThrottle = state.throttle - state.brake;
        if (std::fabs(airThrottle) > 0.01f)
            applyPhysicalEntityImpulse(
                entity, forward * (profile.airControl.throttleAirAccelMps2 *
                                   airThrottle * mass * dt), com);

        const bool active = std::fabs(state.pitchInput) +
                                std::fabs(state.yawInput) +
                                std::fabs(state.rollInput) >
                            0.1f;
        if (active && !state.airRollActive)
        {
            state.airRollActive = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.airroll", std::to_string(state.id),
                "air control torque started", tick,
                {{"vehicle_id", state.id},
                 {"pitch", state.pitchInput},
                 {"yaw", state.yawInput},
                 {"roll", state.rollInput}},
                __FILE__, __LINE__, __func__);
        }
        else if (!active)
        {
            state.airRollActive = false;
            // No rotational input and not flipping: bleed the last of any
            // residual angular velocity so the car does not keep turning in the
            // air for no reason. This is a deadzone on leftover spin, not a
            // control behaviour.
            if (!state.isFlipping)
            {
                if (glm::length(entity.angularVelocity) < 0.30f)
                    entity.angularVelocity = glm::vec3(0.0f);
                else
                    entity.angularVelocity *= std::max(0.0f, 1.0f - 6.0f * dt);
            }
        }
    }
    else
    {
        state.airRollActive = false;
    }

    // ── Angular velocity clamp ─────────────────────────────────────────
    // RocketSim caps every car at CAR_MAX_ANG_SPEED = 5.5 rad/s in
    // _FinishPhysicsTick, including dodges. The old separate 12 rad/s dodge
    // limit made the flip roll about 2.2x too fast (run 20261204_022212:
    // angular speed 12.0 during a dodge). Keep the profile value and the live
    // override, but default it to the reference cap.
    const float omega = glm::length(entity.angularVelocity);
    const float flipLimit =
        gVehicleDodgeMaxOverride > 0.0f
            ? gVehicleDodgeMaxOverride
            : profile.flip.maxAngularVelocity;
    const float angularLimit =
        state.isFlipping && flipLimit > 0.0f
            ? flipLimit
            : profile.airControl.maxAngularVelocity;
    if (angularLimit > 0.0f && omega > angularLimit)
        entity.angularVelocity *= angularLimit / omega;

    // ── Ground drive: throttle / brake / coast curves ───────────────────
    // Any wheel with contact can drive the car. Requiring all four meant that a
    // front wheel lifting under reverse braked the rear wheels too, so R2 did
    // nothing. Rocket League drives through whichever wheels are touching.
    // Contact normal of the supporting wheels. Hoisted out of the ground-drive
    // block so the wall/ceiling drive assist below can use it; behavior is
    // unchanged (it is only ever read when a wall/ceiling contact exists).
    glm::vec3 contactNormal(0.0f);
    if (grounded > 0)
    {
        if (profile.rocketsimModel)
        {
            // The RocketSim wheel model owns drive, brake, coast and the wall
            // tangent force; the analog handbrake is ramped before friction in
            // rlParityWheels.
            state.handbrake = state.handbrakeVal;
        }
        else
        {
        // Drive along the surface the wheels are on: horizontal on the floor,
        // projected onto the contact plane on walls and the ceiling.
        glm::vec3 driveDir(forward);
        if (grounded > 0)
        {
            for (const VehicleWheelState& wheel : state.wheels)
                if (wheel.grounded)
                    contactNormal += wheel.contactNormal;
            if (glm::dot(contactNormal, contactNormal) > 1e-6f)
                contactNormal = glm::normalize(contactNormal);
            if (contactNormal.z > 0.5f)
            {
                driveDir = glm::vec3(forward.x, forward.y, 0.0f);
            }
            else
            {
                driveDir = forward - contactNormal *
                                       glm::dot(forward, contactNormal);
            }
        }
        if (glm::dot(driveDir, driveDir) > 1e-6f)
            driveDir = glm::normalize(driveDir);
        else
            driveDir = forward;
        const float vf = glm::dot(entity.velocity, driveDir);
        float drive =
            std::clamp(state.throttle - state.brake, -1.0f, 1.0f);
        // RocketSim Car::_UpdateWheels sets realThrottle = 1 while boosting.
        // Without this, the coasting brake fought the boost force and a
        // boost-only car never reached the 23 m/s cap.
        const bool boostDriving =
            state.boostInput > 0.05f && state.boostCharge > 0.0f;
        if (boostDriving && drive <= 0.05f)
            drive = 1.0f;
        float desired = vf;
        if (std::fabs(drive) <= profile.ground.throttleDeadzone)
        {
            const float step = profile.ground.coastingDecelMps2 * dt;
            desired = vf > 0.0f ? std::max(0.0f, vf - step)
                                : std::min(0.0f, vf + step);
        }
        else
        {
            const float dir = drive > 0.0f ? 1.0f : -1.0f;
            if (vf * dir < -0.25f)
            {
                desired = vf + dir * profile.ground.brakingDecelMps2 * dt;
                if (desired * dir > 0.0f)
                    desired = 0.0f;
            }
            else
            {
                // Velocity-dependent approach to the unboosted top speed. The
                // 0.75 s time constant matches the documented RL acceleration
                // fit, so 0 -> 14.1 m/s is an outcome, not a hardcoded ramp.
                const float along = std::max(0.0f, vf * dir);
                const float approach =
                    (profile.ground.maxUnboostedMps - along) / 0.75f;
                const float accel =
                    std::clamp(approach, 0.0f, 20.0f) * std::fabs(drive);
                desired = vf + dir * accel * dt;
            }
        }
        // Wall/ceiling drive assist: gravity cancels the normal engine force
        // on a vertical wall, so a boosting car would stall and fall at ~15 m.
        // Hold at least 10 m/s along the surface tangent while the driver is
        // still asking to go forward. This is the arcade wall-drive rule, not
        // extra gravity: without input the car coasts and peels off.
        const float normalZ = (glm::dot(contactNormal, contactNormal) > 1e-6f)
                                  ? glm::normalize(contactNormal).z
                                  : 1.0f;
        if (std::fabs(normalZ) < 0.7f &&
            (drive > 0.05f || state.boostInput > 0.05f))
        {
            constexpr float kWallDriveMinSpeed = 10.0f;
            constexpr float kWallDriveAssist = 120.0f;
            const float wallTarget = std::max(vf, kWallDriveMinSpeed);
            VehicleWallDrive& wallDrive = gVehicleWallDrive[state.id];
            if (vf < wallTarget)
            {
                // The wall contact/friction solve runs after this tick and
                // absorbs part of the tangent velocity added here, which is
                // why a plain 10 m/s target settled near 8 m/s. Add the
                // measured loss back so the post-solve speed reaches the
                // target instead of fighting the solver every tick.
                const float solverLoss =
                    wallDrive.active
                        ? std::clamp(wallDrive.setSpeed - vf, 0.0f, 3.0f)
                        : 0.0f;
                const float add = std::min(wallTarget - vf + solverLoss,
                                           kWallDriveAssist * dt);
                entity.velocity += driveDir * add;
                wallDrive.active = true;
                wallDrive.setSpeed = vf + add;
                desired = vf; // do not apply the same delta twice
            }
            else
            {
                wallDrive.active = false;
                desired = std::max(desired, vf); // 10 m/s is a floor, not a target to exceed
            }
        }
        else
            gVehicleWallDrive[state.id].active = false;
        const float deltaV = desired - vf;
        if (std::fabs(deltaV) > 1e-5f)
            applyPhysicalEntityImpulse(entity, driveDir * (deltaV * mass), com);

        const float rate = state.powerslide
                               ? profile.ground.powerslideRisePerSecond
                               : -profile.ground.powerslideFallPerSecond;
        state.handbrakeVal =
            std::clamp(state.handbrakeVal + rate * dt, 0.0f, 1.0f);
        state.handbrake = state.handbrakeVal;
        } // end legacy drive branch
    }
    else
    {
        state.handbrakeVal = std::clamp(
            state.handbrakeVal - profile.ground.powerslideFallPerSecond * dt,
            0.0f, 1.0f);
        state.handbrake = state.handbrakeVal;
    }

    // ── Total speed clamp: cars never exceed the RL maximum ─────────────
    if (profile.ground.maxSpeedMps > 0.0f)
    {
        const float speed = glm::length(entity.velocity);
        if (speed > profile.ground.maxSpeedMps)
            entity.velocity *= profile.ground.maxSpeedMps / speed;
    }

    // ── Ground attitude: the car follows the surface ────────────────────
    // Rocket League cars are rigid on the ground. Tyre and suspension forces
    // are applied at the contact patch, which otherwise pitches the chassis
    // under acceleration or reverse (weight transfer). A grounded car keeps
    // only its yaw rate and rotates its up axis onto the averaged wheel
    // contact normal, so it drives flat on the floor and still follows ramps.
    if (profile.ground.attitudeLock && supported &&
        !state.isFlipping &&
        !state.wheelOnBall)
    {
        glm::vec3 surfaceNormal(0.0f);
        for (const VehicleWheelState& wheel : state.wheels)
            if (wheel.grounded)
                surfaceNormal += wheel.contactNormal;
        if (glm::dot(surfaceNormal, surfaceNormal) > 1e-6f)
        {
            surfaceNormal = glm::normalize(surfaceNormal);
            VehicleSurfaceFilter& filter = gVehicleSurfaceFilters[state.id];
            // Bounded jitter evidence: a raw support-normal step larger than
            // ~20 degrees between fixed ticks is the slope-seam snap source.
            const float rawNormalDot =
                glm::dot(filter.lastRaw, surfaceNormal);
            if (rawNormalDot < 0.94f)
            {
                static uint64_t sLastNormalJitterLogTick = 0;
                if (tick - sLastNormalJitterLogTick >= 30u)
                {
                    sLastNormalJitterLogTick = tick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics,
                        StructuredLevel::Important,
                        "vehicle.jitter", std::to_string(state.id),
                        "raw support normal jumped between ticks", tick,
                        {{"vehicle_id", state.id},
                         {"kind", "support_normal"},
                         {"normal_dot", rawNormalDot},
                         {"step_deg", glm::degrees(std::acos(std::clamp(
                             rawNormalDot, -1.0f, 1.0f)))},
                         {"speed_mps", glm::length(entity.velocity)},
                         {"wheel_mask", state.wheelMask}},
                        __FILE__, __LINE__, __func__);
                }
            }
            filter.lastRaw = surfaceNormal;
            // Low-pass the target normal. Raw wheel normals step at ramp
            // triangle seams; the chassis follows a rate-limited target so a
            // slope cannot snap back and forth.
            if (glm::dot(filter.smoothed, filter.smoothed) < 0.5f)
            {
                filter.smoothed = surfaceNormal;
            }
            else
            {
                const float maxStep = glm::radians(120.0f) * dt;
                const float normalAngle = std::acos(std::clamp(
                    glm::dot(filter.smoothed, surfaceNormal),
                    -1.0f, 1.0f));
                const float blend = normalAngle > 1e-5f
                    ? std::min(1.0f, maxStep / normalAngle) : 1.0f;
                filter.smoothed = glm::normalize(glm::mix(
                    filter.smoothed, surfaceNormal, blend));
            }
            const glm::vec3 targetNormal = filter.smoothed;
            const glm::vec3 chassisUp = glm::normalize(
                entity.orientation * glm::vec3(0.0f, 0.0f, 1.0f));
            const float alignment = glm::dot(chassisUp, targetNormal);
            if (profile.ground.alignToSurface && alignment < 0.9999f &&
                alignment > -0.999f)
            {
                const float angle =
                    std::acos(std::clamp(alignment, -1.0f, 1.0f));
                const float step = std::min(
                    angle,
                    glm::radians(profile.ground.alignRateDegPerSecond) * dt);
                const glm::quat delta =
                    glm::rotation(chassisUp, targetNormal);
                const glm::quat partial = glm::slerp(
                    glm::quat(1.0f, 0.0f, 0.0f, 0.0f), delta,
                    angle > 1e-6f ? step / angle : 0.0f);
                entity.orientation =
                    glm::normalize(partial * entity.orientation);
            }
            // Steering owns the grounded yaw rate. A car cannot rotate in
            // place: the tyres turn it at a rate set by the steering input and
            // how fast it is rolling. Writing the rate directly (instead of
            // letting contact friction decide it) is what makes the car drive
            // straight, stop creeping while parked, and stop spinning when
            // the steering is held. Contact friction previously integrated a
            // tiny asymmetric ground torque into 4 degrees of drift while the
            // car sat still, and 225 degrees of curve over 9 s while driving.
            // Rocket League's yaw rate is roughly constant with speed (about
            // 2.3 rad/s at both 5 and 14 m/s), so the ramp to full rate is
            // short. A /6 ramp turned the car at 0.17 rad/s at 1 m/s, which
            // took 18 s to turn around and left the arena bots circling in a
            // corner.
            const float speedFactor =
                std::clamp(state.speed / 1.5f, 0.0f, 1.0f);
            // Stick right must yaw right. The wheels already apply
            // steering.directionSign (-1); the yaw model used the raw stick, so
            // the body turned left while the wheels pointed right.
            // Car-local +y is left and steering.directionSign is -1 for every
            // template, so a rightward stick is a negative yaw. The wheels
            // already apply the same sign; this is the one place the body yaw
            // is set.
            constexpr float kSteerToYaw = -1.0f;
            const float targetYawRate =
                state.steer * kSteerToYaw *
                profile.ground.maxYawRateRadPerSecond * speedFactor;
            float yawRate = glm::dot(entity.angularVelocity, targetNormal);
            const float yawStep =
                profile.ground.yawAccelRadPerSecond2 * dt;
            yawRate +=
                std::clamp(targetYawRate - yawRate, -yawStep, yawStep);
            // Parked cars do not creep: below 0.02 rad/s the residual is noise
            // from the chassis slab resting on the floor.
            if (std::fabs(yawRate) < 0.02f)
                yawRate = 0.0f;
            entity.angularVelocity = targetNormal * yawRate;
        }
        // Lateral grip: a grounded car with no steering input does not slide
        // sideways. Powerslide is the exception - that is the whole point of it.
        if (!profile.rocketsimModel &&
            std::fabs(state.steer) < 0.05f && state.speed > 2.0f &&
            !state.powerslide)
        {
            const glm::vec3 flatRight = glm::normalize(
                glm::vec3(right.x, right.y, 0.0f));
            const float lateral =
                glm::dot(glm::vec3(entity.velocity.x, entity.velocity.y, 0.0f),
                         flatRight);
            entity.velocity -= flatRight * (lateral *
                                            std::min(1.0f, 10.0f * dt));
        }
        forward = glm::normalize(
            entity.orientation * glm::vec3(1.0f, 0.0f, 0.0f));
        right = glm::normalize(
            entity.orientation * glm::vec3(0.0f, 1.0f, 0.0f));
        up = glm::normalize(entity.orientation * glm::vec3(0.0f, 0.0f, 1.0f));
    }

    // ── Attitude sample: intent versus actual rotation ──────────────────
    // One event carries everything a proof needs: the decoded intent, the
    // resulting rotation about the car's own axes, how upright it is, and the
    // deepest wheel penetration. "Intent sign == rotation sign", "no pitch or
    // roll while grounded" and "no wheel below the surface" are all literal
    // assertions on these fields.
    if (tick % 6u == 0u)
    {
        float surfaceNormalZ = 0.0f;
        {
            glm::vec3 n(0.0f);
            for (const VehicleWheelState& wheel : state.wheels)
                if (wheel.grounded)
                    n += wheel.contactNormal;
            const float len = glm::length(n);
            surfaceNormalZ = len > 1e-5f ? (n / len).z : 0.0f;
        }
        // Chassis penetration comes from the contact solver, so it measures the
        // deepest point of the car's real collision shape inside world geometry.
        // A compressed suspension is not penetration: the wheel simply sits
        // higher relative to the hub.
        // A sleeping body is not re-measured, so its last value is stale: a
        // body can only sleep below the 0.05 m penetration gate anyway.
        const float maxPenetration =
            entity.sleeping ? 0.0f : entity.lastContactPenetration;
        // A hard impact can overshoot the solver by a step or two; that is not
        // "caught under the ground". Only a body that is already slow and still
        // inside geometry is the defect this proof looks for.
        const float speedNow = glm::length(entity.velocity);
        const float restingPenetration =
            speedNow < 2.0f ? maxPenetration : 0.0f;
        const float angularSpeed = glm::length(entity.angularVelocity);
        const float pitchRate = glm::dot(entity.angularVelocity, right);
        // Signed so positive is always the driver's right: the car's local +y
        // axis is its left (steering.directionSign = -1), so a right yaw has a
        // negative rate about up. Negating keeps "intent sign == rate sign"
        // true for roll and yaw both.
        const float yawRate = -glm::dot(entity.angularVelocity, up);
        const float rollRate = glm::dot(entity.angularVelocity, forward);
        // Direction contract: in the air, a held roll/yaw must rotate the car
        // the way the stick points. The sample only counts when the input and
        // the response are both meaningful, so drift does not fake agreement.
        const bool airborne = !supported && !state.isFlipping;
        // Only measure an axis while the other one is quiet; a car that is
        // still rolling mixes roll into the yaw reading and vice versa.
        const bool rollMeaningful =
            airborne && std::fabs(state.rollInput) > 0.5f &&
            std::fabs(rollRate) > 0.5f && std::fabs(yawRate) < 0.5f;
        const bool yawMeaningful =
            airborne && std::fabs(state.yawInput) > 0.5f &&
            std::fabs(yawRate) > 0.5f && std::fabs(rollRate) < 0.5f;
        const bool rollAgrees = !rollMeaningful ||
                                ((state.rollInput > 0.0f) == (rollRate > 0.0f));
        const bool yawAgrees = !yawMeaningful ||
                               ((state.yawInput > 0.0f) == (yawRate > 0.0f));
        nlohmann::json attitudeFields = {
            {"vehicle_id", state.id},
            {"grounded", onGround},
            {"wheel_mask", state.wheelMask},
            {"up_dot_world_up", state.upDotWorldUp},
            {"tilt_deg", glm::degrees(std::acos(std::clamp(
                             state.upDotWorldUp, -1.0f, 1.0f)))},
            {"pitch_rate_local", pitchRate},
            {"yaw_rate_local", yawRate},
            {"roll_rate_local", rollRate},
            {"pitch_input", state.pitchInput},
            {"yaw_input", state.yawInput},
            {"roll_input", state.rollInput},
            {"angular_speed", angularSpeed},
            {"max_penetration_m", maxPenetration},
            {"resting_penetration_m", restingPenetration},
            {"supported", supported},
            {"all_wheels", onGround},
            {"resting_contact_count", grounded},
            {"surface_z", surfaceNormalZ},
            {"penetration_normal_z", entity.lastContactNormal.z},
            {"chassis_z", entity.transform[3].z},
            {"roll_meaningful", rollMeaningful},
            {"yaw_meaningful", yawMeaningful},
            {"roll_agrees", rollAgrees},
            {"yaw_agrees", yawAgrees}};
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.attitude", std::to_string(state.id),
            "orientation intent against actual rotation", tick,
            attitudeFields, __FILE__, __LINE__, __func__);

        if (rollMeaningful && !rollAgrees)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.aircontrol.mismatch", std::to_string(state.id),
                "roll intent and rotation direction disagree", tick,
                {{"vehicle_id", state.id},
                 {"axis", "roll"},
                 {"intent", state.rollInput},
                 {"rate", rollRate}},
                __FILE__, __LINE__, __func__);
        }
        if (yawMeaningful && !yawAgrees)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.aircontrol.mismatch", std::to_string(state.id),
                "yaw intent and rotation direction disagree", tick,
                {{"vehicle_id", state.id},
                 {"axis", "yaw"},
                 {"intent", state.yawInput},
                 {"rate", yawRate}},
                __FILE__, __LINE__, __func__);
        }

        if (restingPenetration > 0.01f &&
            tick - state.lastPenetrationLogTick >= 30u)
        {
            state.lastPenetrationLogTick = tick;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.penetration", std::to_string(state.id),
                "the car is below the surface while slow", tick,
                {{"vehicle_id", state.id},
                 {"max_penetration_m", maxPenetration},
                 {"resting_penetration_m", restingPenetration},
                 {"source", "chassis_contact"},
                 {"normal_z", entity.lastContactNormal.z},
                 {"chassis_z", entity.transform[3].z},
                 {"grounded", onGround},
                 {"up_dot_world_up", state.upDotWorldUp},
                 {"speed_mps", speedNow}},
                __FILE__, __LINE__, __func__);
        }
    }

    // Surface and loop-phase transition evidence (spec 2b). Change-edge only:
    // one row when the surface kind or the loop phase changes, plus a segment
    // summary when the segment ends. RL profiles only, so legacy car telemetry
    // is unchanged.
    if (profile.rocketsimModel)
    {
        struct RlPhaseTrack
        {
            std::string surface;
            uint64_t surfaceTick = 0;
            std::string phase;
            uint64_t phaseStart = 0;
            float minSpeed = 1e9f;
            float maxPenetration = 0.0f;
        };
        static std::unordered_map<uint32_t, RlPhaseTrack> sPhaseTracks;
        RlPhaseTrack& track = sPhaseTracks[state.id];
        if (track.surfaceTick == 0)
            track.surfaceTick = tick;
        if (track.phaseStart == 0)
            track.phaseStart = tick;

        const char* surfaceNow =
            up.z > 0.7f ? "floor"
                        : (up.z < -0.7f
                               ? "ceiling"
                               : (std::fabs(up.z) < 0.35f ? "wall"
                                                          : "transition"));
        const float speedNow = glm::length(entity.velocity);
        if (track.surface != surfaceNow)
        {
            if (!track.surface.empty())
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.surface.transition", std::to_string(state.id),
                    "surface kind changed", tick,
                    {{"vehicle_id", state.id},
                     {"from", track.surface},
                     {"to", surfaceNow},
                     {"normal",
                      {entity.lastContactNormal.x,
                       entity.lastContactNormal.y,
                       entity.lastContactNormal.z}},
                     {"contact_part", grounded > 0 ? "wheels" : "chassis"},
                     {"point",
                      {entity.transform[3].x, entity.transform[3].y,
                       entity.transform[3].z}},
                     {"speed", speedNow},
                     {"boost", state.boostCharge},
                     {"tick", tick}},
                    __FILE__, __LINE__, __func__);
            }
            track.surface = surfaceNow;
            track.surfaceTick = tick;
        }

        // Coarse loop phase: what the boost-only loop is doing right now.
        const char* phaseNow =
            (!supported && grounded == 0)
                ? (entity.velocity.z < 0.0f ? "fall" : "air")
                : (up.z > 0.7f ? "floor"
                              : (up.z < -0.7f
                                     ? (grounded > 0 ? "ceiling" : "roof")
                                     : "wall"));
        if (track.phase != phaseNow)
        {
            if (!track.phase.empty())
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.loop.phase", std::to_string(state.id),
                    "loop segment ended", tick,
                    {{"vehicle_id", state.id},
                     {"phase", track.phase},
                     {"duration_ticks", tick - track.phaseStart},
                     {"duration_s",
                      static_cast<float>(tick - track.phaseStart) / 120.0f},
                     {"min_speed", track.minSpeed == 1e9f ? 0.0f
                                                          : track.minSpeed},
                     {"max_penetration", track.maxPenetration},
                     {"corrections", 0}},
                    __FILE__, __LINE__, __func__);
            }
            track.phase = phaseNow;
            track.phaseStart = tick;
            track.minSpeed = speedNow;
            track.maxPenetration = 0.0f;
        }
        else
        {
            track.minSpeed = std::min(track.minSpeed, speedNow);
            track.maxPenetration =
                std::max(track.maxPenetration, entity.lastContactPenetration);
        }
    }

    if (tick % 12u == 0u)
    {
        // Chassis-vs-support geometry: proves the wheels are the lowest part of
        // the car and that they sit on the surface, not below it.
        {
            float lowestWheelZ = std::numeric_limits<float>::max();
            float groundZ = std::numeric_limits<float>::max();
            float surfaceZ = 0.0f;
            glm::vec3 normalSum(0.0f);
            for (const VehicleWheelState& wheel : state.wheels)
            {
                if (!wheel.rayHit)
                    continue;
                const float radius =
                    std::max(wheel.rayDistance - wheel.suspensionLength, 0.0f);
                lowestWheelZ = std::min(lowestWheelZ,
                                        wheel.worldCenter.z - radius);
                if (wheel.grounded)
                {
                    groundZ = std::min(groundZ, wheel.contactPoint.z);
                    normalSum += wheel.contactNormal;
                }
            }
            const float normalLength = glm::length(normalSum);
            if (normalLength > 1e-5f)
                surfaceZ = (normalSum / normalLength).z;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.chassis", std::to_string(state.id),
                "chassis, wheel and support heights", tick,
                {{"vehicle_id", state.id},
                 {"origin_z", entity.transform[3].z},
                 {"lowest_wheel_z",
                  lowestWheelZ == std::numeric_limits<float>::max()
                      ? 0.0f
                      : lowestWheelZ},
                 {"wheel_contact_z",
                  groundZ == std::numeric_limits<float>::max() ? 0.0f
                                                               : groundZ},
                 {"support_normal_z", surfaceZ},
                 {"up_dot_world_up", up.z},
                 {"supported", supported},
                 {"grounded_wheels", grounded},
                 {"speed_mps", glm::length(entity.velocity)},
                 {"angular_speed", glm::length(entity.angularVelocity)}},
                __FILE__, __LINE__, __func__);
        }

        // Consolidated state sample: orientation, per-wheel contact, decoded
        // inputs and settle state in one event so a proof can assert on it.
        const char* support = "none";
        if (wheelCount > 0 && grounded == wheelCount)
            support = state.upDotWorldUp > 0.7f ? "wheels" : "surface";
        else if (grounded > 0)
            support = "partial";
        // Coarse surface classification for wall/ceiling proofs. `up` is the
        // chassis up axis: +1 is floor, 0 is a vertical wall, -1 is ceiling.
        const char* surfaceKind =
            up.z > 0.7f ? "floor"
                        : (up.z < -0.7f
                               ? "ceiling"
                               : (std::fabs(up.z) < 0.35f ? "wall"
                                                          : "transition"));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.state", std::to_string(state.id),
            "orientation, wheels and decoded inputs", tick,
            {{"vehicle_id", state.id},
             {"orientation",
              {entity.orientation.w, entity.orientation.x,
               entity.orientation.y, entity.orientation.z}},
             {"forward", {forward.x, forward.y, forward.z}},
             {"up", {up.x, up.y, up.z}},
             {"up_dot_world_up", state.upDotWorldUp},
             {"tilt_deg", glm::degrees(std::acos(std::clamp(
                              state.upDotWorldUp, -1.0f, 1.0f)))},
             {"angular_velocity",
              {entity.angularVelocity.x, entity.angularVelocity.y,
               entity.angularVelocity.z}},
             {"angular_speed", glm::length(entity.angularVelocity)},
             {"velocity",
              {entity.velocity.x, entity.velocity.y, entity.velocity.z}},
             {"speed_mps", glm::length(entity.velocity)},
             {"airborne", !supported},
             {"grounded_wheels", grounded},
             {"wheel_mask", state.wheelMask},
             {"support", support},
             {"surface_kind", surfaceKind},
             {"wall_grounded",
              surfaceKind == "wall" && grounded > 0 ? 1 : 0},
             {"pitch_input", state.pitchInput},
             {"yaw_input", state.yawInput},
             {"roll_input", state.rollInput},
             {"steer_input", state.steer},
             {"throttle_input", state.throttle},
             {"brake_input", state.brake},
             {"boost_input", state.boostInput},
             {"boost_charge", state.boostCharge},
             {"jump_held", state.jumpHeld},
             {"jump_count", state.jumpCount},
             {"is_jumping", state.isJumping},
             {"is_flipping", state.isFlipping},
             {"powerslide", state.powerslide},
             {"handbrake", state.handbrakeVal},
             {"air_control", state.airRollActive},
             {"wheel0_grounded", state.wheels.size() > 0 ? state.wheels[0].grounded : false},
             {"wheel0_compression", state.wheels.size() > 0 ? state.wheels[0].compression : 0.0f},
             {"wheel0_spin", state.wheels.size() > 0 ? state.wheels[0].spinVelocity : 0.0f},
             {"wheel1_grounded", state.wheels.size() > 1 ? state.wheels[1].grounded : false},
             {"wheel1_compression", state.wheels.size() > 1 ? state.wheels[1].compression : 0.0f},
             {"wheel1_spin", state.wheels.size() > 1 ? state.wheels[1].spinVelocity : 0.0f},
             {"wheel2_grounded", state.wheels.size() > 2 ? state.wheels[2].grounded : false},
             {"wheel2_compression", state.wheels.size() > 2 ? state.wheels[2].compression : 0.0f},
             {"wheel2_spin", state.wheels.size() > 2 ? state.wheels[2].spinVelocity : 0.0f},
             {"wheel3_grounded", state.wheels.size() > 3 ? state.wheels[3].grounded : false},
             {"wheel3_compression", state.wheels.size() > 3 ? state.wheels[3].compression : 0.0f},
             {"wheel3_spin", state.wheels.size() > 3 ? state.wheels[3].spinVelocity : 0.0f}},
            __FILE__, __LINE__, __func__);
    }

    // ── Orientation / resting state (diagnostics only) ──────────────────
    // Orienting the car is ordinary contact physics: the wheels are real
    // colliders and the collision slab is narrower and lower than them, so a
    // tipped car has no stable face to rest on. Nothing here applies a torque.
    state.upDotWorldUp = up.z;
    state.wheelMask = 0;
    for (int i = 0; i < wheelCount; ++i)
        if (state.wheels[static_cast<size_t>(i)].grounded)
            state.wheelMask |= (1 << i);

    // Bounded powerslide evidence: proves the ground input reached the
    // wheel model and shows whether lateral grip actually dropped.
    if (state.powerslide && grounded > 0 &&
        tick - state.lastPowerslideLogTick >= 6u)
    {
        state.lastPowerslideLogTick = tick;
        glm::vec3 contactNormalSum(0.0f);
        for (const VehicleWheelState& wheel : state.wheels)
            if (wheel.grounded)
                contactNormalSum += wheel.contactNormal;
        const float contactLength = glm::length(contactNormalSum);
        const glm::vec3 supportNormal =
            contactLength > 1e-5f ? contactNormalSum / contactLength
                                  : glm::vec3(0.0f, 0.0f, 1.0f);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.powerslide", std::to_string(state.id),
            "ground powerslide grip evidence", tick,
            {{"vehicle_id", state.id},
             {"wheel_mask", state.wheelMask},
             {"wheels_contact", grounded},
             {"handbrake", state.handbrakeVal},
             {"grip_scale", profile.powerslide.gripScale},
             {"lateral_speed_mps", glm::dot(entity.velocity, right)},
             {"yaw_rate_rad_s", glm::dot(entity.angularVelocity, up)},
             {"speed_mps", glm::length(entity.velocity)},
             {"surface_normal_z", supportNormal.z}},
            __FILE__, __LINE__, __func__);
    }

    // Settled rest latch. The suspension can leave a few cm/s of vertical
    // creep that keeps the body awake forever; the car then never reports rest
    // even though it is visually still. A wheel rest requires all four wheels
    // on one common contact plane; a partial-wheel or edge pose keeps
    // simulating. The only other accepted rest is a flat roof.
    //
    // Cache note (2026-12-03): this TU was skipped by the object cache after
    // the rest gate changed. Keep this content edit so the next build
    // recompiles the source instead of reusing the older object.
    const bool settledOnWheels =
        onGround && up.z > 0.95f && grounded == wheelCount &&
        groundedWheelSupportPlaneOk(state);
    // A flat roof is a stable rest even when the shared solver's slop makes
    // the roof contact flicker for a few ticks. Requiring a continuous
    // lastContactedWorld flag here kept an upside-down car awake forever at
    // 0.1-0.4 m/s while it hovered 5 mm above the floor. The low-speed and
    // angular limits below still reject a moving/airborne car.
    const bool settledOnRoof = up.z < -0.90f && grounded == 0;
    if (settledOnWheels || settledOnRoof)
    {
        const float restSpeed = glm::length(entity.velocity);
        const float restAngular = glm::length(entity.angularVelocity);
        const float restSpeedLimit = settledOnWheels ? 0.12f : 0.5f;
        const float restAngularLimit = settledOnWheels ? 0.12f : 0.5f;
        if (restSpeed < restSpeedLimit && restAngular < restAngularLimit)
        {
            uint32_t& restTicks = gVehicleRestTicks[state.id];
            if (++restTicks >= 30u)
            {
                entity.velocity = glm::vec3(0.0f);
                entity.angularVelocity = glm::vec3(0.0f);
                state.originVelocity = glm::vec3(0.0f);
                state.originAngularVelocity = glm::vec3(0.0f);
                entity.sleeping = true;
                entity.sleepTicks = 0;
            }
        }
        else
            gVehicleRestTicks[state.id] = 0;
    }
    else
        gVehicleRestTicks[state.id] = 0;

    if (!state.wasSleeping && entity.sleeping)
    {
        state.wasSleeping = true;
        const float restSpread = groundedWheelZSpread(state);
        const bool restPlaneOk = groundedWheelSupportPlaneOk(state);
        const bool roofRest = state.upDotWorldUp <= -0.90f;
        const bool wheelRest = state.upDotWorldUp > 0.95f &&
                               grounded == wheelCount && restPlaneOk;
        const bool edgeRest = !roofRest && !wheelRest;
        const char* restPose =
            roofRest ? "roof" : (wheelRest ? "wheels" : "edge");
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            edgeRest ? "vehicle.rest.edge" : "vehicle.rest",
            std::to_string(state.id),
            "body came to rest through contact physics", tick,
            {{"vehicle_id", state.id},
             {"profile", profile.id},
             {"up_dot_world_up", state.upDotWorldUp},
             {"tilt_deg", glm::degrees(std::acos(std::clamp(
                              state.upDotWorldUp, -1.0f, 1.0f)))},
             {"wheel_mask", state.wheelMask},
             {"wheels_contact", grounded},
             {"settled_on_wheels", wheelRest},
             {"tilted", edgeRest},
             {"rest_pose", restPose},
             {"contact_parts", contactPartsLabel(grounded, wheelCount)},
             {"wheel_contact_z_spread_m", restSpread},
             {"support_plane_ok", restPlaneOk},
             {"wheels", wheelContactRecords(state)},
             {"speed_mps", glm::length(entity.velocity)},
             {"mass_kg", entity.mass}},
            __FILE__, __LINE__, __func__);
    }
    else if (state.wasSleeping && !entity.sleeping)
    {
        state.wasSleeping = false;
    }

    // ── Settle righting ─────────────────────────────────────────────────
    // Rocket League cannot leave a car lying on an edge, corner or side: a
    // supported car that is rocking in any pose other than wheels or roof is
    // flipped out after 0.2 s. Wheels and roof are the only accepted rests.
    // This is an outcome assist, not a second physics solver: the contact model
    // still decides the landing; the assist applies the same kind of angular
    // velocity and small hop a player uses to flip off an edge.
    {
        const uint32_t fullMask =
            wheelCount >= 32 ? 0xFFFFFFFFu : ((1u << wheelCount) - 1u);
        constexpr uint32_t kRecoveryRestTicks = 24u;
        constexpr uint64_t kRecoveryCooldownTicks = 240u;
        const float restSpeed = glm::length(entity.velocity);
        const float restAngular = glm::length(entity.angularVelocity);
        // All four wheels down and still is a valid settled pose at any tilt:
        // a car parked on a ramp or a wall-transition fillet is resting on its
        // wheels, not on an edge. Only a body that is actually leaning on the
        // chassis (fewer than all wheels, not flat on its roof) needs the hop.
        const bool upright =
            (state.wheelMask == fullMask &&
             groundedWheelSupportPlaneOk(state)) ||
            groundedWheelWallSupport(state);
        const bool roof = up.z < -0.90f;
        const bool supported = state.wheelMask != 0 || grounded > 0 ||
                               entity.lastContactedWorld || entity.sleeping;
        // Allow recovery while the car is still rocking, not only after it has
        // stopped. A corner rest can oscillate for a long time without ever
        // crossing the old 0.5 m/s / 0.5 rad/s gate.
        const bool rocking = restSpeed < 2.5f && restAngular < 3.0f;
        const bool cooldownReady =
            tick >= state.sideRecoveryCooldownUntilTick;
        const bool edgeAssistEnabled =
            gVehicleEdgeAssistOverride >= 0
                ? gVehicleEdgeAssistOverride != 0
                : profile.settle.manualRightingEnabled;
        if (edgeAssistEnabled && supported && rocking &&
            cooldownReady && !upright && !roof)
            ++state.sideRestTicks;
        else
        {
            state.sideRestTicks = 0;
            state.sideRecoveryLogged = false;
        }
        if (edgeAssistEnabled &&
            state.sideRestTicks >= kRecoveryRestTicks)
        {
            // Choose the nearest stable face. Rotating the car's up toward the
            // contact normal puts wheels on the surface; rotating it toward the
            // opposite normal puts the roof down. Whichever is closer wins, so
            // a car on its side does not flip past the roof.
            glm::vec3 surfaceUp(0.0f, 0.0f, 1.0f);
            if (glm::length(groundUp) > 1e-5f)
                surfaceUp = glm::normalize(groundUp);
            else if (entity.lastContactedWorld &&
                     glm::length(entity.lastContactNormal) > 1e-5f)
                surfaceUp = glm::normalize(entity.lastContactNormal);
            const float wheelsDot = glm::dot(up, surfaceUp);
            const float roofDot = glm::dot(up, -surfaceUp);
            const bool targetRoof = roofDot > wheelsDot;
            const glm::vec3 recoveryUp =
                targetRoof ? -surfaceUp : surfaceUp;
            glm::vec3 axis = glm::cross(up, recoveryUp);
            if (glm::length(axis) < 0.2f)
                axis = right; // nearly aligned: roll off the near face
            axis = glm::normalize(axis);
            entity.angularVelocity += axis * 10.5f;
            if (supported)
                entity.velocity.z = std::max(entity.velocity.z, 1.5f);
            entity.sleeping = false;
            entity.sleepTicks = 0;
            state.sideRestTicks = 0;
            state.sideRecoveryLogged = true;
            state.sideRecoveryCooldownUntilTick =
                tick + kRecoveryCooldownTicks;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.side.recovery", std::to_string(state.id),
                "node/edge/side rocking flipped toward wheels or roof", tick,
                {{"vehicle_id", state.id},
                 {"profile", profile.id},
                 {"up_dot_world_up", up.z},
                 {"wheel_mask", state.wheelMask},
                 {"grounded", grounded},
                 {"last_contacted_world", entity.lastContactedWorld},
                 {"sleeping", entity.sleeping},
                 {"speed_mps", restSpeed},
                 {"angular_speed", restAngular},
                 {"rocking", rocking},
                 {"edge_assist_enabled", edgeAssistEnabled},
                 {"rest_ticks", kRecoveryRestTicks},
                 {"cooldown_ticks", kRecoveryCooldownTicks},
                 {"cooldown_until_tick",
                  state.sideRecoveryCooldownUntilTick},
                 {"target_roof", targetRoof},
                 {"wheels_dot", wheelsDot},
                 {"roof_dot", roofDot},
                 {"angular_impulse", 10.5},
                 {"hop_mps", 1.5},
                 {"recovery_up", {recoveryUp.x, recoveryUp.y,
                                  recoveryUp.z}},
                 {"axis", {axis.x, axis.y, axis.z}}},
                __FILE__, __LINE__, __func__);
        }
    }

    // ── Metric telemetry ────────────────────────────────────────────────
    const glm::vec3 position(entity.transform[3]);
    if (state.lastTelemetryTick == 0)
    {
        state.lastTelemetryPosition = position;
        state.lastTelemetryTick = tick;
    }
    if (tick - state.lastTelemetryTick >= 30)
    {
        const float step = glm::length(
            glm::vec2(position.x - state.lastTelemetryPosition.x,
                      position.y - state.lastTelemetryPosition.y));
        state.distanceTravelled += step;
        state.lastTelemetryPosition = position;
        state.lastTelemetryTick = tick;
        const float speed = glm::length(entity.velocity);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.telemetry", std::to_string(state.id),
            "metric vehicle state sample", tick,
            {{"vehicle_id", state.id},
             {"profile", profile.id},
             {"speed_mps", speed},
             {"speed_kmh", speed * 3.6f},
             {"up_dot_world_up", state.upDotWorldUp},
             {"tilt_deg", glm::degrees(std::acos(std::clamp(
                              state.upDotWorldUp, -1.0f, 1.0f)))},
             {"wheel_mask", state.wheelMask},
             {"asleep", entity.sleeping},
             {"position", {position.x, position.y, position.z}},
             {"altitude_agl_m", position.z},
             {"airborne", !supported},
             {"wheels_contact", grounded},
             {"throttle_input", state.throttle},
             {"steer_input", state.steer},
             {"pitch_input", state.pitchInput},
             {"yaw_input", state.yawInput},
             {"roll_input", state.rollInput},
             {"angular_speed", glm::length(entity.angularVelocity)},
             {"yaw_deg", glm::degrees(std::atan2(forward.y, forward.x))},
             {"velocity", {entity.velocity.x, entity.velocity.y,
                           entity.velocity.z}},
             {"angular_velocity", {entity.angularVelocity.x,
                                   entity.angularVelocity.y,
                                   entity.angularVelocity.z}},
             {"distance_travelled_m", state.distanceTravelled},
             {"apex_height_m", state.apexHeightM},
             {"flip_resets", state.flipResetCount},
             {"jump_timer", state.jumpTimer},
             {"is_jumping", state.isJumping},
             {"jump_held", state.jumpHeld},
             {"jump_count", state.jumpCount},
             {"ballcam", state.ballCam}},
            __FILE__, __LINE__, __func__);
    }

    // R-RL-LANDING-EVIDENCE-01: landing detection is a fixed-tick state
    // machine, not a 30-tick telemetry sample. Four real supported ticks
    // (about 33 ms at 120 Hz) confirm touchdown; a later unsupported tick
    // re-arms the next landing.
    if (supported)
        ++state.groundedRunTicks;
        else
            state.groundedRunTicks = 0;
        if (!supported && !state.airborneLogged)
        {
            state.airborneLogged = true;
            state.airborneSinceTick = tick;
        }
        else if (supported && state.airborneLogged &&
                 state.groundedRunTicks >= 4u)
        {
            // Four consecutive supported ticks. A car resting on its side
            // flickers between grounded and airborne every few ticks and used
            // to log 126 "landings" in one run (20261126_233803).
            state.airborneLogged = false;
            // Landing sample: the pose at touchdown, the impact speed and the
            // deepest wheel penetration on this tick. Proves whether a landing
            // arrived on the wheels and whether any wheel went under the
            // surface.
            float landingPenetration = 0.0f;
            glm::vec3 landingNormalSum(0.0f);
            for (const VehicleWheelState& wheel : state.wheels)
                if (wheel.grounded)
                    landingNormalSum += wheel.contactNormal;
            const float landingNormalLen = glm::length(landingNormalSum);
            const float landingNormalZ =
                landingNormalLen > 1e-5f
                    ? (landingNormalSum / landingNormalLen).z
                    : 0.0f;
            for (const VehicleWheelState& wheel : state.wheels)
                if (wheel.rayHit)
                    landingPenetration = std::max(
                        landingPenetration,
                        std::max(0.0f, -wheel.suspensionLength));
            const float landingSpread = groundedWheelZSpread(state);
            const bool wallSupport = groundedWheelWallSupport(state);
            const bool landingPlaneOk =
                groundedWheelSupportPlaneOk(state) || wallSupport;
            const bool roofLanding = grounded == 0 && up.z < -0.90f;
            const bool edgeLanding = !roofLanding && !landingPlaneOk;
            const char* landingParts =
                contactPartsLabel(grounded, wheelCount);
            const nlohmann::json landingWheels =
                wheelContactRecords(state);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.landing", std::to_string(state.id),
                "vehicle touched down after being airborne", tick,
                {{"vehicle_id", state.id},
                 {"air_time_seconds",
                  static_cast<float>(tick - state.airborneSinceTick) / 120.0f},
                 {"impact_speed_mps", glm::length(entity.velocity)},
                 {"impact_vz", entity.velocity.z},
                 {"up_dot_world_up", up.z},
                 {"tilt_deg", glm::degrees(std::acos(std::clamp(
                                  up.z, -1.0f, 1.0f)))},
                 {"wheel_mask", state.wheelMask},
                 {"wheels_contact", grounded},
                 {"wall_support", wallSupport},
                 {"wheel_count", wheelCount},
                 {"settled_on_wheels",
                  up.z > 0.95f && grounded == wheelCount &&
                      landingPlaneOk},
                 {"max_penetration_m", landingPenetration},
                 {"surface_normal_z", landingNormalZ},
                 {"contact_parts", landingParts},
                 {"chassis_contact", entity.lastContactedWorld},
                 {"previous_chassis_contact",
                  state.previousTickChassisContact},
                 {"first_contact",
                  (state.previousTickChassisContact && grounded < wheelCount)
                      ? "chassis"
                      : "wheels"},
                 {"wheel_contact_z_spread_m", landingSpread},
                 {"support_plane_ok", landingPlaneOk},
                 {"roof_landing", roofLanding},
                 {"edge_contact", edgeLanding},
                 {"wheels", landingWheels},
                 {"angular_speed", glm::length(entity.angularVelocity)},
                 {"flip_actual_rotation_deg_total",
                  glm::degrees(state.flipActualRotationRad)},
                 {"flip_reported_rotation_deg_total",
                  glm::degrees(state.flipRotationRad)},
                 {"flip_cancelled", state.flipCancelLogged},
                 {"pitch_rate_local", glm::dot(entity.angularVelocity, right)},
                 {"roll_rate_local",
                  glm::dot(entity.angularVelocity, forward)}},
                __FILE__, __LINE__, __func__);
            // The landing event above is the last read of the flip rotation.
            // Reset so the next flight does not inherit this flip's total.
            state.flipActualRotationRad = 0.0f;
            state.flipRotationRad = 0.0f;
            state.flipCancelLogged = false;
            state.flipPreviousOrientation = glm::normalize(entity.orientation);
            if (edgeLanding)
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics,
                    StructuredLevel::Important,
                    "vehicle.landing.edge", std::to_string(state.id),
                    "landing arrived on an edge or partial wheel support",
                    tick,
                    {{"vehicle_id", state.id},
                     {"wheel_mask", state.wheelMask},
                     {"wheels_contact", grounded},
                     {"contact_parts", landingParts},
                     {"chassis_contact", entity.lastContactedWorld},
                     {"previous_chassis_contact",
                      state.previousTickChassisContact},
                     {"first_contact",
                      (state.previousTickChassisContact &&
                       grounded < wheelCount)
                          ? "chassis"
                          : "wheels"},
                     {"wheel_contact_z_spread_m", landingSpread},
                     {"support_plane_ok", false},
                     {"surface_normal_z", landingNormalZ},
                     {"wheels", landingWheels}},
                    __FILE__, __LINE__, __func__);
            }
            if (state.localDriver && !mServerProcess)
            {
                const float impact = glm::length(entity.velocity);
                vehicleFeedbackSound(
                    "vehicle/land", glm::vec3(entity.transform[3]),
                    std::clamp(0.25f + impact / 30.0f, 0.25f, 1.0f));
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.jump.apex", std::to_string(state.id),
                "measured jump apex and airtime", tick,
                {{"vehicle_id", state.id},
                 {"apex_height_m", state.apexHeightM - state.takeoffHeightM},
                 {"air_time_seconds",
                  static_cast<float>(tick - state.airborneSinceTick) / 120.0f}},
                __FILE__, __LINE__, __func__);
            state.takeoffHeightM = entity.transform[3].z;
            state.apexHeightM = state.takeoffHeightM;
        }

    // ── Heading diagnostic ──────────────────────────────────────────────
    // Bounded sample of chassis heading against planar velocity. The car has
    // been observed sliding at very large slip with no steering input; this
    // pins whether the forward convention or the spawn orientation is at fault.
    {
        const float planarSpeed =
            glm::length(glm::vec2(entity.velocity.x, entity.velocity.y));
        if (planarSpeed > 2.0f && tick - state.lastHeadingTick >= 60)
        {
            state.lastHeadingTick = tick;
            glm::vec3 forward2D(forward.x, forward.y, 0.0f);
            if (glm::dot(forward2D, forward2D) > 1e-6f)
                forward2D = glm::normalize(forward2D);
            const glm::vec3 velocity2D = glm::normalize(
                glm::vec3(entity.velocity.x, entity.velocity.y, 0.0f));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.heading", std::to_string(state.id),
                "chassis forward against planar velocity", tick,
                {{"vehicle_id", state.id},
                 {"forward", {forward.x, forward.y, forward.z}},
                 {"velocity2d", {velocity2D.x, velocity2D.y}},
                 {"slip_deg",
                  glm::degrees(std::acos(std::clamp(
                      glm::dot(forward2D, velocity2D), -1.0f, 1.0f)))},
                 {"speed_mps", planarSpeed},
                 {"steer", state.steer},
                 {"up_dot", state.upDotWorldUp}},
                __FILE__, __LINE__, __func__);
        }
    }

    state.speed =
        glm::length(glm::vec2(entity.velocity.x, entity.velocity.y));
}

namespace {
// Client-side vehicle feedback. Placeholder assets live in
// assets/sound/vehicle/*.wav and are meant to be replaced later.
void vehicleFeedbackSound(const char* name, const glm::vec3& position,
                          float volume)
{
    playWorldSound(name, position, volume, 1.0f, 45.0f);
}

EffectPart* vehicleFeedbackBurst(const glm::vec3& position,
                                 const glm::vec3& color, float scale,
                                 float lifetime, bool gravity,
                                 const char* label)
{
    EffectPart* fx = EffectPartSystem::instance().spawnCustom(
        position, color, lifetime, label);
    if (!fx)
        return nullptr;
    // spawnCustom labels are billboard text by default; vehicle feedback is a
    // soft sphere burst, never the label.
    fx->billboardText = false;
    fx->scale = scale;
    fx->endScale = scale * 1.6f;
    fx->halfSize = glm::vec3(std::max(scale * 0.5f, 0.05f));
    fx->alpha = 0.85f;
    fx->endAlpha = 0.0f;
    fx->useEndAlpha = true;
    fx->affectedByGravity = gravity;
    fx->gravity = gravity ? 6.0f : 0.0f;
    return fx;
}
} // namespace

namespace {
// Last-resort containment for arena cars. Wall geometry must stop the car, but
// a high-speed seam or solver failure must never leave it outside the world.
void containArenaVehicle(VehicleState& state, PhysicalEntity& entity,
                         uint64_t tick)
{
    const MapObjectiveConfig& map = MapConfigRegistry::instance().current();
    if (!map.arena.present)
        return;
    float goalHalf = 8.92755f;
    float goalHeight = 6.42775f;
    for (const ArenaGoalConfig& goal : map.arena.goals)
    {
        goalHalf = std::max(goalHalf, goal.halfExtents.y);
        goalHeight = std::max(goalHeight, goal.halfExtents.z * 2.0f);
    }
    const glm::vec3 p(entity.transform[3]);
    // Arena2 playfield: back/goal walls at x=+/-51.2, long walls at
    // y=+/-40.96. The old guard used x 53 / y 43, which let the car sit inside
    // the 2 m back wall (live car at x=-51.7, y=13). Keep the car's half-size
    // clear of the inner face.
    constexpr float kFieldHalfX = 51.2f;
    constexpr float kFieldHalfY = 40.96f;
    // The car's smallest half-extent (width 0.42) is the correct clearance for
    // a car on a wall. A larger value clamped valid wall driving early.
    constexpr float kCarHalf = 0.42f;
    // Contact slop: a car pressed against the wall by the solver sits a few
    // centimetres past the exact half-width. Treating that as out-of-field made
    // `vehicle.out_of_world` fire every two seconds during a normal wall run
    // (run 20261129_011148 at x=50.8). The clamp still corrects real escapes.
    constexpr float kContactSlop = 0.05f;
    const float boundX = kFieldHalfX - kCarHalf + kContactSlop;
    const float boundY = kFieldHalfY - kCarHalf + kContactSlop;
    // The arena floor is z=0. The old lower bound (-3) treated a car below the
    // floor as valid, so a corner/seam impact could leave it sitting at z=-1.6
    // with downward-normal contacts, flipping in place forever (run
    // 20261129_003906: 43 vehicle.penetration samples, no out_of_world).
    // Anything below the floor is out of the field and is projected back onto
    // it. The void kill plane remains a separate, lower authority.
    const bool inField = std::fabs(p.x) <= boundX &&
                         std::fabs(p.y) <= boundY && p.z >= 0.0f &&
                         p.z <= 20.6f;
    // The physical goal recess runs from the goal line to x=+/-60. It is much
    // deeper than the goal detection volume in config/maps/rl_arena.json
    // (halfExtents.x = 1.0). A car a few centimetres outside the mouth is still
    // inside the recess; treating it as out-of-field teleported it 7-9 m.
    constexpr float kGoalBackX = 60.0f;
    const float goalBoundX = kGoalBackX - kCarHalf + kContactSlop;
    const float goalInnerY = goalHalf - kCarHalf + kContactSlop;
    const float goalSelectY = goalHalf + kCarHalf + kContactSlop;
    const float goalBoundZ = goalHeight + 0.2f;
    const bool inGoalRecess = std::fabs(p.x) <= goalBoundX &&
                              std::fabs(p.y) <= goalInnerY &&
                              p.z >= 0.0f && p.z <= goalBoundZ;
    if (inField || inGoalRecess)
        return;

    // Clamp to the nearest valid region instead of always snapping to the field.
    // A near-post car gets a small y correction into the mouth, not a 7-9 m
    // jump to x=+/-50.83. The goal region only competes near goal height; a car
    // above the goal belongs to the field/back-wall clamp.
    glm::vec3 fieldClamped(p);
    fieldClamped.x = std::clamp(p.x, -boundX, boundX);
    fieldClamped.y = std::clamp(p.y, -boundY, boundY);
    fieldClamped.z = std::clamp(p.z, 0.35f, 20.2f);

    glm::vec3 goalClamped(p);
    goalClamped.x = std::clamp(p.x, -goalBoundX, goalBoundX);
    goalClamped.y =
        std::clamp(p.y, -(goalHalf - kCarHalf), goalHalf - kCarHalf);
    goalClamped.z = std::clamp(p.z, 0.35f, goalBoundZ);

    const bool goalEligible =
        p.z <= goalBoundZ + kCarHalf && std::fabs(p.y) <= goalSelectY;
    const bool useGoal =
        goalEligible && glm::length(goalClamped - p) <
                            glm::length(fieldClamped - p);
    const glm::vec3 clamped = useGoal ? goalClamped : fieldClamped;
    const char* region = useGoal ? "goal_recess" : "field";

    glm::vec3 velocity = entity.velocity;
    if (clamped.x < p.x) velocity.x = std::min(velocity.x, 0.0f);
    if (clamped.x > p.x) velocity.x = std::max(velocity.x, 0.0f);
    if (clamped.y < p.y) velocity.y = std::min(velocity.y, 0.0f);
    if (clamped.y > p.y) velocity.y = std::max(velocity.y, 0.0f);
    if (clamped.z < p.z) velocity.z = std::min(velocity.z, 0.0f);
    if (clamped.z > p.z) velocity.z = std::max(velocity.z, 0.0f);

    entity.transform[3] = glm::vec4(clamped, 1.0f);
    entity.previousTransform[3] = entity.transform[3];
    entity.velocity = velocity;
    state.origin = clamped;
    state.originVelocity = velocity;
    state.originAngularVelocity = entity.angularVelocity;

    const float correctionDistance = glm::length(clamped - p);
    static uint64_t sLastContainLogTick = 0;
    // A centimetre of contact-slop clamp is not an out-of-world event. Log a
    // real projection so the diagnostic means "the car escaped"; the region
    // says whether the nearest valid volume was the field or the goal recess.
    if (correctionDistance > 0.10f && tick > sLastContainLogTick + 60u)
    {
        sLastContainLogTick = tick;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.out_of_world", std::to_string(state.id),
            "arena containment projected the car to the nearest valid region",
            tick,
            {{"vehicle_id", state.id},
             {"region", region},
             {"was", {p.x, p.y, p.z}},
             {"now", {clamped.x, clamped.y, clamped.z}},
             {"correction_m", correctionDistance},
             {"velocity", {velocity.x, velocity.y, velocity.z}},
             {"last_contact_normal",
              {entity.lastContactNormal.x, entity.lastContactNormal.y,
               entity.lastContactNormal.z}},
             {"last_contacted_world", entity.lastContactedWorld},
             {"goal_half", goalHalf},
             {"goal_height", goalHeight},
             {"map", map.mapId}},
            __FILE__, __LINE__, __func__);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.special_case", std::to_string(state.id),
            "arena containment corrected an escaped car", tick,
            {{"vehicle_id", state.id},
             {"kind", "containment"},
             {"region", region},
             {"correction_m", correctionDistance},
             {"was", {p.x, p.y, p.z}},
             {"now", {clamped.x, clamped.y, clamped.z}}},
            __FILE__, __LINE__, __func__);
    }
}
} // namespace

void VehicleSystem::update(float dt, const World& world)
{
    MIMITA_PERF_SCOPE("Vehicle::Update");
    if (dt <= 0.0f)
        return;

    auto& structuredLogger = StructuredLogger::instance();
    static bool vehicleTraceWasEnabled = false;
    const bool vehicleTraceEnabled = vehiclePhysicsTraceEnabled();
    if (vehicleTraceEnabled != vehicleTraceWasEnabled)
    {
        structuredLogger.tryWriteEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            vehicleTraceEnabled ? "vehicle.physics.trace.started"
                                : "vehicle.physics.trace.stopped",
            "", vehicleTraceEnabled ? "vehicle per-tick trace enabled"
                                     : "vehicle per-tick trace disabled",
            static_cast<uint32_t>(
                PhysicalEntitySystem::instance().simulationTick()),
            {{"trace_category", "vehicle_physics"},
             {"queue_capacity", 16384},
             {"journal", "events.jsonl"}},
            __FILE__, __LINE__, __func__);
        vehicleTraceWasEnabled = vehicleTraceEnabled;
    }

    const auto started = std::chrono::steady_clock::now();
    MimitaPerf::Scope updatePerfScope(
        &MimitaPerf::counters().vehicleUpdateUs);
    int awakeVehicles = 0;

    // Randomized settling probe: MIMITA_VEHICLE_FUZZ seeds repeated kicks so a
    // run can prove "lands on wheels most of the time" across many drops.
    static const char* sFuzzEnv = std::getenv("MIMITA_VEHICLE_FUZZ");
    static const char* sFuzzStateEnv =
        std::getenv("MIMITA_VEHICLE_FUZZ_STATE");
    static std::array<float, 13> sFuzzInitialState{};
    static bool sFuzzInitialStateValid = false;
    static bool sFuzzInitialStateParsed = false;
    if (sFuzzStateEnv && !sFuzzInitialStateParsed)
    {
        sFuzzInitialStateParsed = true;
        const int parsed = std::sscanf(
            sFuzzStateEnv,
            "%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f",
            &sFuzzInitialState[0], &sFuzzInitialState[1],
            &sFuzzInitialState[2], &sFuzzInitialState[3],
            &sFuzzInitialState[4], &sFuzzInitialState[5],
            &sFuzzInitialState[6], &sFuzzInitialState[7],
            &sFuzzInitialState[8], &sFuzzInitialState[9],
            &sFuzzInitialState[10], &sFuzzInitialState[11],
            &sFuzzInitialState[12]);
        sFuzzInitialStateValid = parsed == static_cast<int>(sFuzzInitialState.size()) &&
            std::all_of(sFuzzInitialState.begin(), sFuzzInitialState.end(),
                        [](float value) { return std::isfinite(value); });
        const glm::quat q(sFuzzInitialState[6], sFuzzInitialState[3],
                          sFuzzInitialState[4], sFuzzInitialState[5]);
        sFuzzInitialStateValid = sFuzzInitialStateValid &&
                                  glm::dot(q, q) > 1e-6f;
    }
    static std::mt19937 sFuzzRng(
        sFuzzEnv ? static_cast<uint32_t>(std::strtoul(sFuzzEnv, nullptr, 10))
                 : 0u);
    static uint64_t sLastFuzzTick = 0;
    static bool sFuzzHasAttempt = false;
    static uint32_t sFuzzAttempts = 0;
    static bool sFuzzGateReported = false;
    // Random air-control/boost window after each fuzz kick. The probe must
    // exercise every pose (air roll, boost, wall/ceiling bounce), not only a
    // passive drop.
    static VehicleInput sFuzzAirInput;
    static uint32_t sFuzzAirTicks = 0;
    // The kick window also exercises jump -> dodge and boost on/off. Throttle
    // is applied late in the window so auto-roll has input once the car lands.
    static bool sFuzzBoostOn = false;
    static bool sFuzzThrottleOn = false;
    // The probe models a player holding throttle through the recovery, which
    // is what Rocket League's throttle-conditional auto-roll needs. The
    // budget starts at each new wheel contact and lasts 2 s so the car can
    // still come to rest and be classified instead of driving forever.
    static uint32_t sFuzzRecoveryTicks = 0;
    static bool sFuzzWasWheelContact = false;
    static bool sFuzzDriveEnabled = false;
    static uint64_t sFuzzJumpAtTick = 0;
    static uint64_t sFuzzDodgeAtTick = 0;

    // F is the local vehicle in/out key. Poll once per tick, not per vehicle:
    // on foot it enters the nearest car, seated it exits and the freeplay seat
    // policy keeps the pilot on foot until F is pressed again.
    pollLocalVehicleKey(static_cast<uint32_t>(
        PhysicalEntitySystem::instance().simulationTick()));

    const char* backendEnv = std::getenv("MIMITA_RL_PHYSICS_BACKEND");
    const bool explicitBackendOverride = backendEnv && *backendEnv;
    const bool rlPhysicsProfile =
        isRocketLeaguePhysicsProfileId(mActiveProfileId);
    // R-RL-BACKEND-DEFAULT-01: Rocket League profiles select RocketGPU by
    // default. An explicit MIMITA_RL_PHYSICS_BACKEND remains a debugging
    // override only; a normal dev-loop launch needs no environment variable.
    const std::string backendRequested =
        requestedRlPhysicsBackend(rlPhysicsProfile);
    const char* selectionSource =
        explicitBackendOverride ? "env" : "default";
    if (rlPhysicsProfile && explicitBackendOverride &&
        backendRequested != "mimita" && backendRequested != "rocketsim" &&
        backendRequested != "rocketgpu")
    {
        const uint64_t tick =
            PhysicalEntitySystem::instance().simulationTick();
        for (VehicleState& state : mVehicles)
            if (PhysicalEntity* entity =
                    PhysicalEntitySystem::instance().find(state.entityId))
                entity->externalPhysicsOwned = true;
        if (PhysicalEntity* ball = ArenaBall::find())
            ball->externalPhysicsOwned = true;
        static std::string sLastInvalidBackendLogged;
        if (sLastInvalidBackendLogged != backendRequested)
        {
            sLastInvalidBackendLogged = backendRequested;
            structuredLogger.writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.physics.backend.init_failed", "invalid",
                "unknown Rocket League physics backend requested; refusing silent fallback",
                static_cast<uint32_t>(tick),
                {{"backend", backendRequested},
                 {"reason", "unknown MIMITA_RL_PHYSICS_BACKEND value"},
                 {"fallback", false},
                 {"selection_source", selectionSource}},
                __FILE__, __LINE__, __func__);
        }
        return;
    }
    const bool rocketGpuClientMirror = rlPhysicsProfile &&
        backendRequested == "rocketgpu" && !isServerProcess() &&
        MP_CONTEXT.active;
    const bool rocketsimRequested = rlPhysicsProfile &&
        !rocketGpuClientMirror &&
        (backendRequested == "rocketsim" || backendRequested == "rocketgpu");
    RocketSimBackend& rocketsim = RocketSimBackend::instance();
    static bool rocketsimWasRequested = false;
    static std::string lastBackendSelection;
    if (rocketGpuClientMirror)
    {
        if (rocketsimWasRequested)
        {
            for (VehicleState& state : mVehicles)
                if (PhysicalEntity* entity =
                        PhysicalEntitySystem::instance().find(state.entityId))
                    entity->externalPhysicsOwned = false;
            if (PhysicalEntity* ball = ArenaBall::find())
                ball->externalPhysicsOwned = false;
        }
        rocketsim.reset();
        rocketsimWasRequested = false;
        if (lastBackendSelection != "rocketgpu-mirror" &&
            lastBackendSelection != "rocketgpu-mirror-failed")
        {
            const uint64_t tick =
                PhysicalEntitySystem::instance().simulationTick();
            rl_physics::RocketGpuSimulationOptions mirrorOptions;
            rl_physics::BackendIdentity mirrorIdentity;
            std::string mirrorError;
            if (!rl_physics::describeRocketGpu(
                    mirrorOptions, mirrorIdentity, mirrorError))
            {
                for (VehicleState& state : mVehicles)
                    if (PhysicalEntity* entity =
                            PhysicalEntitySystem::instance().find(state.entityId))
                        entity->externalPhysicsOwned = true;
                if (PhysicalEntity* ball = ArenaBall::find())
                    ball->externalPhysicsOwned = true;
                structuredLogger.writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.physics.backend.init_failed", "rocketgpu",
                    "RocketGPU client mirror failed identity/arena validation; refusing silent fallback",
                    static_cast<uint32_t>(tick),
                    {{"backend", "rocketgpu"},
                     {"reason", mirrorError},
                     {"fallback", false},
                     {"selection_source", selectionSource},
                     {"explicit_override", explicitBackendOverride}},
                    __FILE__, __LINE__, __func__);
                lastBackendSelection = "rocketgpu-mirror-failed";
            }
            else
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.physics.backend.selected", "rocketgpu",
                    "RocketGPU client renders authoritative server snapshots; no local solver",
                    static_cast<uint32_t>(tick),
                    {{"backend", "rocketgpu"},
                     {"tick_rate_hz", mirrorIdentity.tickRateHz},
                     {"engine_version", mirrorIdentity.engineVersion},
                     {"reference_revision", mirrorIdentity.revision},
                     {"library_sha256", mirrorIdentity.librarySha256},
                     {"cache_key", mirrorIdentity.cacheKey},
                     {"geometry_hash", mirrorIdentity.geometryHash},
                     {"arena_manifest_sha256",
                      mirrorIdentity.arenaManifestSha256},
                     {"collision_triangle_count",
                      mirrorIdentity.geometryTriangles},
                     {"entity_owner", "server:rocketgpu-backend"},
                     {"client_role", "authoritative_snapshot_mirror"},
                     {"local_solver", false},
                     {"selection_source", selectionSource},
                     {"explicit_override", explicitBackendOverride}},
                    __FILE__, __LINE__, __func__);
                lastBackendSelection = "rocketgpu-mirror";
            }
        }
        // Keep local input sampling/forwarding and the server-mirror
        // presentation branch active; do not select a local external solver.
    }
    else if (!rocketsimRequested)
    {
        if (rocketsimWasRequested)
        {
            for (VehicleState& state : mVehicles)
                if (PhysicalEntity* entity =
                        PhysicalEntitySystem::instance().find(state.entityId))
                    entity->externalPhysicsOwned = false;
            if (PhysicalEntity* ball = ArenaBall::find())
                ball->externalPhysicsOwned = false;
        }
        rocketsim.reset();
        rocketsimWasRequested = false;
        if (rlPhysicsProfile && lastBackendSelection != "mimita")
        {
            const uint64_t tick =
                PhysicalEntitySystem::instance().simulationTick();
            structuredLogger.writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.physics.backend.selected", "mimita",
                "MiMITA selected as authoritative RL physics backend",
                static_cast<uint32_t>(tick),
                {{"backend", "mimita"}, {"tick_rate_hz", 120},
                 {"entity_owner", "MiMITA VehicleSystem and PhysicalEntitySystem"},
                 {"selection_source", selectionSource},
                 {"explicit_override", explicitBackendOverride}},
                __FILE__, __LINE__, __func__);
            lastBackendSelection = "mimita";
        }
    }
    else
    {
        // R-RL-BACKEND-OWNER-01: one selected backend owns each entity for this tick.
        const RLPhysicsBackendKind requestedKind =
            backendRequested == "rocketgpu"
                ? RLPhysicsBackendKind::RocketGpu
                : RLPhysicsBackendKind::RocketSim;
        rocketsim.selectBackend(requestedKind);
        rocketsimWasRequested = true;
        const uint64_t tick =
            PhysicalEntitySystem::instance().simulationTick();
        const char* selectedBackendName = rocketsim.backendName();
        static std::string lastBackendFailureKey;
        auto ownershipFailure = [&](const std::string& reason) {
            // Fail closed: leave the selected entities frozen and report why.
            // Never silently fall through to the MiMITA integrator.
            for (VehicleState& state : mVehicles)
                if (PhysicalEntity* entity =
                        PhysicalEntitySystem::instance().find(state.entityId))
                    entity->externalPhysicsOwned = true;
            if (PhysicalEntity* ball = ArenaBall::find())
                ball->externalPhysicsOwned = true;
            const std::string failureKey =
                std::string(selectedBackendName) + ":" + reason;
            if (lastBackendFailureKey == failureKey)
                return;
            lastBackendFailureKey = failureKey;
            structuredLogger.writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.physics.backend.ownership_conflict",
                std::to_string(tick),
                std::string(selectedBackendName) +
                    " backend failed to retain exclusive entity ownership",
                static_cast<uint32_t>(tick),
                {{"backend", selectedBackendName}, {"reason", reason},
                 {"requested_backend", backendRequested},
                 {"selection_source", selectionSource},
                 {"fallback", false}}, __FILE__, __LINE__, __func__);
            structuredLogger.writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.physics.backend.failed", selectedBackendName,
                std::string(selectedBackendName) +
                    " backend initialization failed; refusing silent fallback",
                static_cast<uint32_t>(tick),
                {{"backend", selectedBackendName},
                 {"requested_backend", backendRequested},
                 {"selection_source", selectionSource},
                 {"reason", reason},
                 {"fallback", false}}, __FILE__, __LINE__, __func__);
            Debug::error(Debug::Category::Physics,
                         "[RL] %s backend initialization failed: %s (no fallback)\n",
                         selectedBackendName, reason.c_str());
        };

        for (VehicleState& state : mVehicles)
            if (PhysicalEntity* entity =
                    PhysicalEntitySystem::instance().find(state.entityId))
                entity->externalPhysicsOwned = false;
        if (PhysicalEntity* ball = ArenaBall::find())
            ball->externalPhysicsOwned = false;

        std::string backendError;
        if (!rocketsim.initialize(world, backendError))
        {
            // ownershipFailure emits the deduplicated visible
            // vehicle.physics.backend.failed + ownership_conflict events and
            // leaves entities frozen (no silent fallback to MiMITA).
            ownershipFailure(backendError);
            return;
        }
        const rl_physics::BackendIdentity backendIdentity =
            rocketsim.backendIdentity();
        if (lastBackendSelection != selectedBackendName)
        {
            structuredLogger.writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.physics.backend.selected", selectedBackendName,
                std::string(selectedBackendName) +
                    " selected as authoritative RL physics backend",
                static_cast<uint32_t>(tick),
                {{"backend", selectedBackendName},
                 {"tick_rate_hz", backendIdentity.tickRateHz},
                 {"engine_version", backendIdentity.engineVersion},
                 {"reference_revision", backendIdentity.revision},
                 {"library_sha256", backendIdentity.librarySha256},
                 {"cache_key", backendIdentity.cacheKey},
                 {"geometry_hash", backendIdentity.geometryHash},
                 {"arena_manifest_sha256",
                  backendIdentity.arenaManifestSha256},
                 {"collision_triangle_count",
                  rocketsim.geometryTriangleCount()},
                 {"entity_owner", std::string(selectedBackendName) + "-backend"},
                 {"selection_source", selectionSource},
                 {"explicit_override", explicitBackendOverride}},
                __FILE__, __LINE__, __func__);
            lastBackendSelection = selectedBackendName;
        }

        std::vector<std::pair<uint32_t, PhysicalEntity*>> activeCars;
        activeCars.reserve(mVehicles.size());
        {
        MimitaPerf::Scope prepareScope(
            &MimitaPerf::counters().vehiclePrepareUs);
        for (VehicleState& state : mVehicles)
        {
            PhysicalEntity* entity =
                PhysicalEntitySystem::instance().find(state.entityId);
            const VehicleSpec* spec =
                VehicleConfigRegistry::instance().find(state.templateId);
            if (!entity || !spec || (state.serverMirror &&
                                     !state.clientPredicted))
                continue;
            pollLocalBallCam(state, static_cast<uint32_t>(tick));
            pollLocalPass(state, static_cast<uint32_t>(tick));
            pollLocalAirDribble(state, static_cast<uint32_t>(tick));
            pollLocalTrainingAction(
                state, static_cast<uint32_t>(tick),
                GamepadInput::instance().takePossession(),
                mPrevTakePossessionHeld, "va_take_possession");
            pollLocalTrainingAction(
                state, static_cast<uint32_t>(tick),
                GamepadInput::instance().defendShot(),
                mPrevDefendShotHeld, "va_defend_shot");
            if (!rocketsim.ensureCar(state, *spec, *entity, backendError))
            {
                ownershipFailure(backendError);
                return;
            }
            entity->externalPhysicsOwned = true;
            entity->vehicleBallCollisionOwner = false;
            if (state.inputOverride && state.inputOverrideTicks > 0 &&
                --state.inputOverrideTicks == 0)
                state.inputOverride = false;
            if (!state.localDriver && !state.inputOverride &&
                state.lastInputReceivedTick > 0 && !state.inputTimedOut &&
                static_cast<uint64_t>(tick) - state.lastInputReceivedTick > 6u)
            {
                // Input packets are unreliable per frame and releases are sent
                // explicitly. If that release is lost, neutral input after
                // 100 ms prevents a brief press from becoming a permanent hold.
                state.pendingInput = VehicleInput{};
                state.inputTimedOut = true;
                structuredLogger.writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "vehicle.input.timeout", std::to_string(state.id),
                    "no driver input packet for 6 ticks; released to neutral",
                    static_cast<uint32_t>(tick),
                    {{"vehicle_id", state.id},
                     {"last_input_tick", state.lastInputReceivedTick}},
                    __FILE__, __LINE__, __func__);
            }
            VehicleInput input = (state.localDriver && !state.inputOverride)
                ? readLocalInput(state) : state.pendingInput;
            {
                const VehicleControlTicket ct = mControlArbiter.ticket(state.id);
                if (ct.generation != 0 && mControlArbiter.frozen(ct))
                    input = VehicleInput{};
            }
            state.throttle = input.throttle;
            state.brake = input.brake;
            state.steer = input.steer;
            state.handbrake = input.handbrake;
            state.boostInput = input.boost;
            state.jumpHeld = input.jumpHeld;
            state.powerslide = input.powerslide;
            state.pitchInput = input.pitch;
            state.yawInput = input.yaw;
            state.rollInput = input.roll;
            if (!state.localDriver || state.inputOverride)
            {
                state.pendingInput.engineToggle = false;
                state.pendingInput.modeToggle = false;
                state.pendingInput.shiftUp = false;
                state.pendingInput.shiftDown = false;
            }
            rocketsim.setInput(state.id, input);
            rocketsim.setInfiniteBoost(state.id, state.infiniteBoost);
            activeCars.emplace_back(state.id, entity);
        }
        }

        PhysicalEntity* ball = ArenaBall::find();
        {
        MimitaPerf::Scope stepSyncScope(
            &MimitaPerf::counters().vehicleStepAndSyncUs);
        if (ball)
        {
            rocketsim.ensureBall(*ball);
            ball->externalPhysicsOwned = true;
        }
        if (!rocketsim.stepAndSync(activeCars, ball, backendError))
        {
            ownershipFailure(backendError);
            return;
        }
        }
        {
        MimitaPerf::Scope postSyncScope(
            &MimitaPerf::counters().vehiclePostSyncUs);
        for (const auto& entry : activeCars)
        {
            VehicleState* state = find(entry.first);
            rl_physics::CarState rsState;
            if (!state || !entry.second ||
                !rocketsim.carState(entry.first, rsState))
                continue;
            state->origin = glm::vec3(entry.second->transform[3]);
            state->orientation = entry.second->orientation;
            state->originVelocity = entry.second->velocity;
            state->originAngularVelocity = entry.second->angularVelocity;
            state->wheelMask = 0;
            rl_physics::NativeCarConfig effectiveNative;
            uint64_t effectiveNativeRevision = 0;
            bool hasEffectiveNative = false;
            {
            MimitaPerf::Scope configQueryScope(
                &MimitaPerf::counters().nativeConfigQueryUs);
            hasEffectiveNative = rocketsim.appliedNativeCarConfig(
                entry.first, effectiveNative, effectiveNativeRevision);
            }
            for (int wheel = 0; wheel < 4; ++wheel)
            {
                if (rsState.wheelsWithContact[wheel])
                    state->wheelMask |= 1 << wheel;
                state->wheels[wheel].grounded = rsState.wheelsWithContact[wheel];
                state->wheels[wheel].rayHit = rsState.wheelsWithContact[wheel];
                const VehicleSpec* spec =
                    VehicleConfigRegistry::instance().find(state->templateId);
                if (spec && wheel < static_cast<int>(spec->wheels.size()))
                {
                    VehicleWheelState& ws = state->wheels[wheel];
                    const VehicleWheelSpec& wheelSpec = spec->wheels[wheel];
                    const bool front = wheel < 2;
                    const bool left = (wheel % 2) == 0;
                    const float nativeRadius = front
                        ? effectiveNative.frontWheelRadiusM
                        : effectiveNative.backWheelRadiusM;
                    const float radius = hasEffectiveNative
                        ? std::max(nativeRadius, 0.01f)
                        : std::max(wheelSpec.radius, 0.01f);
                    const glm::vec3 forward = state->orientation *
                        glm::vec3(0.0f, 1.0f, 0.0f);
                    ws.spinVelocity =
                        glm::dot(state->originVelocity, forward) / radius;
                    ws.spinAngle += ws.spinVelocity * dt;
                    if (wheel < 2)
                        ws.steerAngle = state->steer *
                            glm::radians(spec->steering.maxAngleDeg);

                    glm::vec3 axis;
                    glm::vec3 origin;
                    float rest = 0.0f;
                    float travel = 0.0f;
                    float reach = 0.0f;
                    if (hasEffectiveNative) {
                        // Effective native CarConfig geometry. RocketGPU uses
                        // the hitbox-offset Z as the ray origin Z, mirrors the
                        // axle Y to the left side, and treats the published
                        // suspension value as including 12 uu (0.12 m) of
                        // travel with 14.5 uu (0.145 m) available extension.
                        const rl_physics::Vec3& axle = front
                            ? effectiveNative.frontWheelsOffsetM
                            : effectiveNative.backWheelsOffsetM;
                        const glm::vec3 localOrigin(
                            axle.x, left ? -std::fabs(axle.y)
                                         : std::fabs(axle.y),
                            effectiveNative.hitboxOffsetM.z);
                        origin = state->origin +
                            state->orientation * localOrigin;
                        axis = glm::normalize(state->orientation *
                            glm::vec3(0.0f, 0.0f, -1.0f));
                        const float publishedRest = front
                            ? effectiveNative.frontSuspensionRestM
                            : effectiveNative.backSuspensionRestM;
                        rest = std::max(0.01f, publishedRest - 0.12f);
                        travel = 0.145f;
                        reach = rest + travel + radius;
                    } else {
                        axis = glm::normalize(
                            state->orientation * wheelSpec.suspensionAxis);
                        origin = glm::vec3(entry.second->transform *
                            glm::vec4(wheelSpec.hub, 1.0f));
                        rest = std::max(0.05f, wheelSpec.restLength);
                        reach = rest;
                    }
                    float geomHitDistance = reach;
                    glm::vec3 geomHitNormal(0.0f, 0.0f, 1.0f);
                    bool geomHit = false;
                    {
                    MimitaPerf::Scope raycastScope(
                        &MimitaPerf::counters().wheelRaycastUs);
                    geomHit = raycastWorldCached(
                        world, origin, axis, reach, geomHitDistance,
                        geomHitNormal);
                    }
                    const glm::vec3 limit = origin + axis * reach;
                    ws.rayOrigin = origin;
                    ws.rayDirection = axis;
                    ws.rayMaxDistance = reach;
                    for (int r = 0;
                         r < VehicleWheelState::kContactRayCount; ++r) {
                        const bool centreRay = (r == 1);
                        ws.raySampleOrigin[r] = origin;
                        ws.raySampleMaxDistance[r] =
                            centreRay ? reach : 0.01f;
                        ws.raySampleKind[r] = (centreRay && geomHit)
                            ? VehicleWheelState::ContactKind::PrimaryInReach
                            : VehicleWheelState::ContactKind::Miss;
                        ws.raySampleHit[r] = centreRay && geomHit;
                        ws.raySampleHitPoint[r] =
                            (centreRay && geomHit)
                                ? origin + axis * geomHitDistance : limit;
                        ws.raySampleNormal[r] = geomHitNormal;
                    }
                    ws.contactRadius = radius;
                    ws.contactWidth = wheelSpec.width;
                    if (hasEffectiveNative) {
                        // Derived presentation placement from effective native
                        // geometry + the same arena triangle mesh. Native
                        // per-wheel compression is not exposed by RocketGPU;
                        // this is labelled derived, not solver-queried.
                        const float maxCentreDrop = rest + travel;
                        const float centreDrop = geomHit
                            ? std::clamp(geomHitDistance - radius, 0.0f,
                                         maxCentreDrop)
                            : maxCentreDrop;
                        ws.suspensionLength = centreDrop;
                        // Packet compression is measured from full extension
                        // for native geometry, so remote/mirror clients can
                        // reconstruct the same drop without treating the
                        // published rest value as a hub-to-centre length.
                        ws.compression = std::max(0.0f,
                            maxCentreDrop - centreDrop);
                        ws.worldCenter = origin + axis * centreDrop;
                        ws.nativeGeometryResolved = true;
                        ws.contactPoint = geomHit
                            ? origin + axis * geomHitDistance : limit;
                        ws.contactNormal = geomHit ? geomHitNormal : -axis;
                    } else {
                        const float centreOffset =
                            std::max(0.0f, wheelSpec.restLength - radius);
                        ws.suspensionLength = centreOffset;
                        ws.worldCenter = origin + axis * centreOffset;
                        ws.nativeGeometryResolved = false;
                        ws.contactPoint = ws.grounded
                            ? origin + axis * std::max(0.0f, wheelSpec.restLength)
                            : origin;
                        ws.contactNormal = axis * -1.0f;
                    }
                }
            }
            state->upDotWorldUp = glm::dot(
                state->orientation * glm::vec3(0.0f, 0.0f, 1.0f),
                glm::vec3(0.0f, 0.0f, 1.0f));
            state->hasJumped = rsState.hasJumped;
            state->hasFlipped = rsState.hasFlipped;
            state->isFlipping = rsState.isFlipping;
            state->isJumping = rsState.isJumping;
            state->jumpCount = rsState.hasDoubleJumped ? 2
                : (rsState.hasJumped ? 1 : 0);
            state->jumpHeldPrev = rsState.lastControls.jump;
            state->flipTimer = rsState.flipTime;
            state->jumpTimer = rsState.jumpTime;
            state->airTimeSinceJump = rsState.airTimeSinceJump;
            state->flipTorqueLocal = glm::vec3(
                -rsState.flipRelTorque.y, -rsState.flipRelTorque.x,
                -rsState.flipRelTorque.z);
            state->isAutoFlipping = rsState.isAutoFlipping;
            state->autoFlipTimer = rsState.autoFlipTimer;
            state->autoFlipTorqueScale = rsState.autoFlipTorqueScale;
            if (rsState.isOnGround)
                state->lastGroundedTick = tick;
            state->boostCharge = rsState.boost;
            state->boostActive = rsState.isBoosting;
            state->dodgeAvailable = rsState.dodgeAvailable;
            state->isSupersonic = rsState.isSupersonic;
            state->ballContact = rsState.ballContact;
            state->carContact = rsState.carContact;
            state->otherCarId = rsState.otherCarId;
            state->contactPosition = glm::vec3(
                rsState.contactPosition.x, rsState.contactPosition.y,
                rsState.contactPosition.z);
            state->contactNormal = glm::vec3(
                rsState.contactNormal.x, rsState.contactNormal.y,
                rsState.contactNormal.z);
            if (glm::length(state->contactNormal) > 1e-4f)
                state->lastWheelContactNormal =
                    glm::normalize(state->contactNormal);
            logVehicleInputSolverApply(
                gSolverInputTrace[state->id], state->id,
                static_cast<uint32_t>(tick), static_cast<uint32_t>(tick),
                traceInputFromState(*state), entry.second->velocity,
                entry.second->angularVelocity,
                traceNativeControls(rsState));
            {
            MimitaPerf::Scope presentationScope(
                &MimitaPerf::counters().presentationUs);
            reduceRocketLeaguePresentationEvents(
                *state, rsState, glm::vec3(entry.second->transform[3]), tick);
            }
            state->engineRpm = state->engineOn
                ? std::max(850.0f, std::min(6800.0f,
                    glm::length(state->originVelocity) * 180.0f)) : 0.0f;
            state->distanceFromSpawn =
                glm::length(state->origin - state->spawnOrigin);
            const VehicleSpec* spec =
                VehicleConfigRegistry::instance().find(state->templateId);
            if (state->localDriver)
                pollLocalBallCam(*state, static_cast<uint32_t>(tick));
            if (spec && state->presentationEnabled)
                updateVehicleEngineAudio(*state, *spec, state->origin, tick);
            if (vehicleTraceEnabled)
            {
            MimitaPerf::Scope carTraceScope(
                &MimitaPerf::counters().traceJsonUs);
            structuredLogger.tryWriteEvent(
                StructuredCategory::Physics, StructuredLevel::Trace,
                "vehicle.physics.backend.sampled",
                std::string(selectedBackendName) + ":" +
                    std::to_string(state->id) + ":" + std::to_string(tick),
                std::string(selectedBackendName) +
                    " authoritative vehicle state mirror",
                static_cast<uint32_t>(tick),
                {{"backend", selectedBackendName},
                 {"entity_id", state->entityId},
                 {"vehicle_id", state->id}, {"tick", tick},
                 {"experiment_id", std::getenv("MIMITA_RL_EXPERIMENT_ID")
                     ? std::getenv("MIMITA_RL_EXPERIMENT_ID") : "freeplay"},
                 {"substep", 0}, {"operation_order", 3},
                 {"operation_sequence",
                  {std::string("1:map_input"),
                   std::string("2:") + rocketsim.stepOperation(),
                   std::string("3:sync_state_to_MiMITA")}},
                 {"branch_backend_selected", true},
                 {"backend_step_count", 1},
                 {"duplicate_owner_count", 0},
                 {"actual_equation",
                  std::string("state[k+1] = ") + rocketsim.stepOperation() +
                      " at dt=1/120 s"},
                 {"reference_operation", rocketsim.stepOperation()},
                 {"tick_rate_hz", 120},
                 {"backend_dependency_cache_key",
                  backendIdentity.cacheKey},
                 {"causal_parent_event_ids", nlohmann::json::array()},
                 {"input_state",
                  {{"throttle", state->throttle}, {"brake", state->brake},
                   {"steer", state->steer}, {"pitch", state->pitchInput},
                   {"yaw", state->yawInput}, {"roll", state->rollInput},
                   {"jump", state->jumpHeld}, {"boost", state->boostInput},
                   {"powerslide", state->powerslide}}},
                 {"position_m", {state->origin.x, state->origin.y,
                                  state->origin.z}},
                 {"velocity_mps", {state->originVelocity.x,
                                   state->originVelocity.y,
                                   state->originVelocity.z}},
                 {"angular_velocity_radps",
                  {state->originAngularVelocity.x,
                   state->originAngularVelocity.y,
                   state->originAngularVelocity.z}},
                 {"wheel_mask", state->wheelMask},
                 {"has_flip", rsState.hasFlipOrJump()},
                 {"boost", state->boostCharge}},
                __FILE__, __LINE__, __func__);
            }
        }
        if (ball && vehicleTraceEnabled)
        {
            const glm::vec3 position(ball->transform[3]);
            {
            MimitaPerf::Scope ballTraceScope(
                &MimitaPerf::counters().traceJsonUs);
            structuredLogger.tryWriteEvent(
                StructuredCategory::Physics, StructuredLevel::Trace,
                "vehicle.physics.backend.sampled",
                std::string(selectedBackendName) + ":ball:" +
                    std::to_string(ball->id) + ":" + std::to_string(tick),
                std::string(selectedBackendName) +
                    " authoritative ball state mirror",
                static_cast<uint32_t>(tick),
                {{"backend", selectedBackendName},
                 {"entity_id", ball->id},
                 {"entity_kind", "ball"}, {"tick", tick},
                 {"experiment_id", std::getenv("MIMITA_RL_EXPERIMENT_ID")
                     ? std::getenv("MIMITA_RL_EXPERIMENT_ID") : "freeplay"},
                 {"substep", 0}, {"operation_order", 3},
                 {"operation_sequence",
                  {std::string("1:seeded_or_retained_") +
                       selectedBackendName + "_ball_state",
                   std::string("2:") + rocketsim.stepOperation(),
                   std::string("3:sync_state_to_MiMITA")}},
                 {"backend_step_count", 1},
                 {"duplicate_owner_count", 0},
                 {"tick_rate_hz", 120},
                 {"position_m", {position.x, position.y, position.z}},
                 {"velocity_mps", {ball->velocity.x, ball->velocity.y,
                                    ball->velocity.z}},
                 {"spin_radps", {ball->angularVelocity.x,
                                 ball->angularVelocity.y,
                                 ball->angularVelocity.z}},
                 {"expected_result",
                  std::string(selectedBackendName) +
                      " ball state after one fixed Arena::Step"},
                 {"difference_from_mimita",
                  "requires paired-backend scenario measurement"}},
                __FILE__, __LINE__, __func__);
            }
        }
        }
        return;
    }

    for (VehicleState& state : mVehicles)
    {
        PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(state.entityId);
        const VehicleSpec* spec =
            VehicleConfigRegistry::instance().find(state.templateId);
        if (!entity || !spec)
            continue;

        // The client ball may resolve against the local predicted chassis and
        // the server authoritative chassis, never a server-mirror copy.
        entity->vehicleBallCollisionOwner = !state.serverMirror;

        containArenaVehicle(state, *entity,
                            PhysicalEntitySystem::instance().simulationTick());

        // Contact position correction and impulse response are owned by the
        // shared PhysicalEntity path (collectActorMeshContactsInto ->
        // solveBatchedCorrection -> solveEntityWorldContacts). A vehicle-local
        // "lift by lastContactPenetration" push used to run here too, so every
        // chassis contact was corrected twice. Removed: one contact response.

        const uint64_t simulationTick =
            PhysicalEntitySystem::instance().simulationTick();
        const char* simulationRole = state.clientPredicted
            ? "client_predicted"
            : (state.serverMirror
                   ? "client_mirror"
                   : (state.serverAuthoritative ? "server_authoritative"
                                                : "local_simulation"));

        if (!sFuzzGateReported && state.id == 1)
        {
            sFuzzGateReported = true;
            const auto fuzzProfile = profileFor(state);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.fuzz.gate", std::to_string(state.id),
                "seeded settling probe gate state",
                static_cast<uint32_t>(simulationTick),
                {{"vehicle_id", state.id},
                 {"enabled", sFuzzEnv != nullptr},
                 {"seed", sFuzzEnv
                      ? std::strtoul(sFuzzEnv, nullptr, 10) : 0u},
                 {"initial_state_env_present", sFuzzStateEnv != nullptr},
                 {"initial_state_valid", sFuzzInitialStateValid},
                 {"profile_available", fuzzProfile != nullptr},
                 {"profile_id", fuzzProfile ? fuzzProfile->id : std::string()},
                 {"simulation_role", simulationRole},
                 {"control_mode", sFuzzInitialStateValid
                      ? "passive" : "seeded_recovery"},
                 {"simulation_tick", simulationTick}},
                __FILE__, __LINE__, __func__);
        }

        if (sFuzzEnv && state.id == 1 && sFuzzDriveEnabled)
        {
            VehicleInput fuzzInput{};
            if (sFuzzAirTicks > 0)
            {
                fuzzInput = sFuzzAirInput;
                fuzzInput.boost = sFuzzBoostOn && sFuzzAirTicks > 90 ? 0.6f : 0.0f;
                if (simulationTick == sFuzzJumpAtTick ||
                    simulationTick == sFuzzDodgeAtTick)
                    fuzzInput.jumpHeld = true;
                --sFuzzAirTicks;
            }
            // Every fresh wheel contact gets a 2 s throttle recovery window.
            // This is the input Rocket League's auto-roll requires; releasing
            // throttle at the end of the kick alone allowed legal no-input side
            // rests (run 20261127_180452, up_dot 0.40 on one wheel).
            const bool wheelContact = state.wheelMask != 0;
            if (wheelContact && !sFuzzWasWheelContact)
                sFuzzRecoveryTicks = 120;
            // End air control only on a complete upright four-wheel landing.
            // Ending it on the first wheel touch removed the recovery input a
            // player uses to roll off a side/corner landing (run 20261206_205122:
            // 7 timeouts, 2 side/tilted rests). Keeping it on a grounded upright
            // car spun the chassis (run 20261206_203006: 3.5 rad/s, z=2.8,
            // 2 timeouts). A full upright landing is the correct boundary.
            const uint32_t fullMask =
                (1u << std::max(0, static_cast<int>(state.wheels.size()))) - 1u;
            if (state.wheels.size() > 0 && state.wheelMask == fullMask &&
                state.upDotWorldUp > 0.95f)
                sFuzzAirTicks = 0;
            sFuzzWasWheelContact = wheelContact;
            // Stop driving once the body is upright or on its roof: the probe
            // then measures the rest instead of holding throttle forever.
            const bool needsRecovery =
                state.upDotWorldUp < 0.95f && state.upDotWorldUp >= -0.90f;
            if (!needsRecovery)
                sFuzzRecoveryTicks = 0;
            if (sFuzzRecoveryTicks > 0)
                --sFuzzRecoveryTicks;
            fuzzInput.throttle =
                (sFuzzAirTicks > 0 || sFuzzRecoveryTicks > 0) ? 1.0f : 0.0f;
            if (sFuzzInitialStateValid)
                fuzzInput = VehicleInput{};
            VehicleSystem::instance().setInput(state.id, fuzzInput);
        }

        // A randomized kick can put the car through the goal mouth and behind
        // the back wall. Respawn it so the probe keeps sampling poses instead of
        // freezing outside the arena.
        static uint32_t sFuzzEscapes = 0;
        if (sFuzzEnv && state.id == 1)
        {
            const glm::vec3 probePosition(entity->transform[3]);
            const float absX = std::fabs(probePosition.x);
            const float absY = std::fabs(probePosition.y);
            // The playfield is |x| <= 51.2 and |y| <= 40.96. The goal recess
            // is legal inside the goal mouth (|y| <= 8.93 up to the back net at
            // |x| = 60). A car behind the back wall outside the mouth, or past
            // a side wall, has escaped and would otherwise sit in a pocket and
            // freeze the settle probe.
            // Small contact overlap with the 1 m wall is normal; only count a
            // real escape beyond the wall face. The old exact 40.96 threshold
            // respawned a car merely 0.14 m into the wall.
            const bool inField = absX <= 51.4f && absY <= 41.2f;
            const bool inGoalMouth = absX <= 60.0f && absY <= 8.93f;
            if ((!inField && !inGoalMouth) || probePosition.z < -3.0f ||
                probePosition.z > 25.0f)
            {
                const glm::vec3 safe(0.0f, 0.0f, 1.0f);
                entity->transform = glm::mat4(1.0f);
                entity->transform[3] = glm::vec4(safe, 1.0f);
                entity->previousTransform = entity->transform;
                entity->orientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
                entity->velocity = glm::vec3(0.0f);
                entity->angularVelocity = glm::vec3(0.0f);
                entity->sleeping = false;
                entity->sleepTicks = 0;
                state.origin = safe;
                state.originVelocity = glm::vec3(0.0f);
                state.originAngularVelocity = glm::vec3(0.0f);
                sFuzzAirTicks = 0;
                sFuzzDriveEnabled = false;
                sFuzzRecoveryTicks = 0;
                sFuzzWasWheelContact = false;
                VehicleSystem::instance().setInput(state.id, VehicleInput{});
                ++sFuzzEscapes;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.fuzz.respawn", std::to_string(state.id),
                    "fuzz car left the arena and was respawned",
                    static_cast<uint32_t>(simulationTick),
                    {{"vehicle_id", state.id},
                     {"position", {probePosition.x, probePosition.y,
                                   probePosition.z}},
                     {"escapes", sFuzzEscapes}},
                    __FILE__, __LINE__, __func__);
            }
        }

        // One randomized kick every four seconds on the first arena car.
        if (sFuzzEnv && state.id == 1 && profileFor(state) &&
            (!sFuzzHasAttempt || simulationTick - sLastFuzzTick >= 240u))
        {
            // A settle must be supported. Speed alone also matches a car at the
            // apex of a throw, which reported an airborne pose as a side rest
            // and kicked again from mid-air (run 20261127_052415: 11 reports had
            // last_contacted_world=false).
            const bool supported = state.wheelMask != 0 ||
                                   entity->lastContactedWorld ||
                                   entity->sleeping;
            const bool settled = sFuzzHasAttempt && supported &&
                                 state.wheels.size() > 0 &&
                                 state.speed < 0.5f &&
                                 glm::length(entity->angularVelocity) < 0.5f;
            // Counters for the settle report. The probe's question is "after a
            // random tumble, does the body come to rest on its wheels?" - so a
            // settle is classified just before the next kick, when the car has
            // actually stopped.
            static uint32_t sFuzzKicks = 0;
            static uint32_t sFuzzWheels = 0;
            static uint32_t sFuzzUprightPartial = 0;
            static uint32_t sFuzzTilted = 0;
            static uint32_t sFuzzRoof = 0;
            static uint32_t sFuzzSide = 0;
            static uint32_t sFuzzNose = 0;
            static uint32_t sFuzzTail = 0;
            static uint32_t sFuzzSettleHold = 0;
            static float sFuzzWorstUpDot = 1.0f;
            if (settled)
                ++sFuzzSettleHold;
            else
                sFuzzSettleHold = 0;
            // The acceptance is "a side rest that survives 0.4 s". Classifying
            // the first settled frame kicked the car before the recovery rule
            // could act, so hold a supported rest for ~0.5 s first.
            const bool classify = sFuzzHasAttempt && sFuzzSettleHold >= 30u;
            const bool timeoutKick =
                sFuzzHasAttempt && simulationTick - sLastFuzzTick >= 480u;
            if (!sFuzzHasAttempt || classify || timeoutKick)
            {
                sFuzzSettleHold = 0;
                sLastFuzzTick = simulationTick;
                if (classify)
                {
                    ++sFuzzKicks;
                    const uint32_t fullMask =
                        (1u << std::max(0, static_cast<int>(state.wheels.size()))) - 1u;
                    const char* settleClass = "side";
                    // Pose is judged by the body up vector first. A car resting
                    // upright against a wall can have only two or three wheels
                    // in contact without being "on its side"; that is reported
                    // separately, never as a side rest.
                    if (state.upDotWorldUp > 0.95f)
                    {
                        if (state.wheelMask == fullMask)
                        {
                            ++sFuzzWheels;
                            settleClass = "four_wheels";
                        }
                        else
                        {
                            ++sFuzzUprightPartial;
                            settleClass = "partial_upright";
                        }
                    }
                    else if (state.upDotWorldUp < -0.90f)
                    {
                        ++sFuzzRoof;
                        settleClass = "roof";
                    }
                    else
                    {
                        // Not upright, not roof: a side/nose/tail rest. This is
                        // the failure the probe exists to find.
                        const glm::vec3 restForward =
                            state.orientation * glm::vec3(1.0f, 0.0f, 0.0f);
                        if (restForward.z < -0.85f)
                        {
                            ++sFuzzNose;
                            settleClass = "nose";
                        }
                        else if (restForward.z > 0.85f)
                        {
                            ++sFuzzTail;
                            settleClass = "tail";
                        }
                        ++sFuzzTilted;
                        ++sFuzzSide;
                        sFuzzWorstUpDot = std::min(sFuzzWorstUpDot,
                                                   state.upDotWorldUp);
                    }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.fuzz.report", std::to_string(state.id),
                    "cumulative settling probe report", 
                    static_cast<uint32_t>(simulationTick),
                    {{"vehicle_id", state.id},
                     {"attempt_index", sFuzzAttempts},
                     {"simulation_role", simulationRole},
                     {"control_mode", sFuzzInitialStateValid
                          ? "passive" : "seeded_recovery"},
                     {"settle_class", settleClass},
                     {"kicks", sFuzzKicks},
                     {"wheels_landings", sFuzzWheels},
                     {"upright_partial_rests", sFuzzUprightPartial},
                     {"tilted_rests", sFuzzTilted},
                     {"roof_rests", sFuzzRoof},
                     {"side_rests", sFuzzSide},
                     {"nose_rests", sFuzzNose},
                     {"tail_rests", sFuzzTail},
                     {"position", {entity->transform[3].x,
                                   entity->transform[3].y,
                                   entity->transform[3].z}},
                     {"orientation_xyzw", {entity->orientation.x,
                                           entity->orientation.y,
                                           entity->orientation.z,
                                           entity->orientation.w}},
                     {"linear_velocity_mps", {entity->velocity.x,
                                              entity->velocity.y,
                                              entity->velocity.z}},
                     {"angular_velocity_radps", {entity->angularVelocity.x,
                                                 entity->angularVelocity.y,
                                                 entity->angularVelocity.z}},
                     {"speed_mps", state.speed},
                     {"angular_speed_radps",
                      glm::length(entity->angularVelocity)},
                     {"settled_up_dot", state.upDotWorldUp},
                     {"settled_wheel_mask", state.wheelMask},
                     {"last_contacted_world", entity->lastContactedWorld},
                     {"sleeping", entity->sleeping},
                     {"side_rest_ticks", state.sideRestTicks},
                     {"escapes", sFuzzEscapes},
                     {"worst_settled_up_dot", sFuzzWorstUpDot}},
                    __FILE__, __LINE__, __func__);
                }
                else if (timeoutKick)
                {
                    // A car can be pinned in a non-accepted pose without ever
                    // satisfying the "supported settle" test. Kick it anyway so
                    // the probe keeps sampling instead of freezing for minutes.
                    // This also makes the fuzz run bounded after any collision
                    // that leaves the car resting on the ball instead of the
                    // world; the kick cycles it back into the probe.
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics, StructuredLevel::Important,
                        "vehicle.fuzz.timeout", std::to_string(state.id),
                        "fuzz settle timeout, forcing the next kick",
                        static_cast<uint32_t>(simulationTick),
                        {{"vehicle_id", state.id},
                         {"attempt_index", sFuzzAttempts},
                         {"simulation_role", simulationRole},
                         {"control_mode", sFuzzInitialStateValid
                              ? "passive" : "seeded_recovery"},
                         {"up_dot_world_up", state.upDotWorldUp},
                         {"wheel_mask", state.wheelMask},
                         {"supported", supported},
                         {"position", {entity->transform[3].x,
                                       entity->transform[3].y,
                                       entity->transform[3].z}},
                         {"orientation_xyzw", {entity->orientation.x,
                                               entity->orientation.y,
                                               entity->orientation.z,
                                               entity->orientation.w}},
                         {"linear_velocity_mps", {entity->velocity.x,
                                                  entity->velocity.y,
                                                  entity->velocity.z}},
                         {"angular_velocity_radps", {entity->angularVelocity.x,
                                                     entity->angularVelocity.y,
                                                     entity->angularVelocity.z}},
                         {"speed_mps", state.speed},
                         {"angular_speed_radps",
                          glm::length(entity->angularVelocity)}},
                        __FILE__, __LINE__, __func__);
                }
                glm::vec3 kick(0.0f);
                glm::vec3 spinVel(0.0f);
                if (!sFuzzInitialStateValid)
                {
                    std::uniform_real_distribution<float> vy(-8.0f, 8.0f);
                    std::uniform_real_distribution<float> vz(4.0f, 9.0f);
                    std::uniform_real_distribution<float> spin(-6.0f, 6.0f);
                    kick = glm::vec3(vy(sFuzzRng), vy(sFuzzRng), vz(sFuzzRng));
                    spinVel = glm::vec3(spin(sFuzzRng), spin(sFuzzRng),
                                        spin(sFuzzRng));
                    std::uniform_real_distribution<float> ctrl(-1.0f, 1.0f);
                    sFuzzAirInput = VehicleInput{};
                    sFuzzAirInput.roll = ctrl(sFuzzRng);
                    sFuzzAirInput.pitch = ctrl(sFuzzRng);
                    sFuzzAirInput.yaw = ctrl(sFuzzRng);
                    std::uniform_int_distribution<int> chance(0, 1);
                    sFuzzBoostOn = chance(sFuzzRng) != 0;
                    sFuzzThrottleOn = true;
                    std::uniform_int_distribution<int> jumpDelay(1, 8);
                    std::uniform_int_distribution<int> dodgeDelay(10, 28);
                    sFuzzJumpAtTick = simulationTick + jumpDelay(sFuzzRng);
                    sFuzzDodgeAtTick = simulationTick + dodgeDelay(sFuzzRng);
                    sFuzzAirTicks = 180;
                }
                else
                {
                    // A fully specified initial state measures passive
                    // rigid-body settling; recovery controls are a different
                    // probe and would hide a stable corner rest.
                    sFuzzAirInput = VehicleInput{};
                    sFuzzBoostOn = false;
                    sFuzzThrottleOn = false;
                    sFuzzJumpAtTick = 0;
                    sFuzzDodgeAtTick = 0;
                    sFuzzAirTicks = 0;
                }
                sFuzzDriveEnabled = true;
                sFuzzRecoveryTicks = 0;
                sFuzzWasWheelContact = false;
                entity->velocity = kick;
                entity->angularVelocity = spinVel;
                if (sFuzzInitialStateValid)
                {
                    const glm::vec3 position(sFuzzInitialState[0],
                                             sFuzzInitialState[1],
                                             sFuzzInitialState[2]);
                    const glm::quat initialOrientation = glm::normalize(glm::quat(
                        sFuzzInitialState[6], sFuzzInitialState[3],
                        sFuzzInitialState[4], sFuzzInitialState[5]));
                    entity->orientation = initialOrientation;
                    entity->transform = glm::mat4_cast(initialOrientation);
                    entity->transform[3] = glm::vec4(position, 1.0f);
                    entity->previousTransform = entity->transform;
                    entity->velocity = glm::vec3(sFuzzInitialState[7],
                                                 sFuzzInitialState[8],
                                                 sFuzzInitialState[9]);
                    entity->angularVelocity = glm::vec3(
                        sFuzzInitialState[10], sFuzzInitialState[11],
                        sFuzzInitialState[12]);
                    entity->sleeping = false;
                    entity->sleepTicks = 0;
                    entity->sleepAnchorValid = false;
                    entity->lastContactedWorld = false;
                    entity->lastContactNormal = glm::vec3(0.0f, 0.0f, 1.0f);
                    entity->lastContactPenetration = 0.0f;
                    entity->supportGraceTicks = 0;
                    entity->vehicleWheelContacts = 0;
                    state.origin = position;
                    state.originVelocity = entity->velocity;
                    state.originAngularVelocity = entity->angularVelocity;
                    state.orientation = initialOrientation;
                    state.wheelMask = 0;
                    state.sideRestTicks = 0;
                    std::fill(state.wheels.begin(), state.wheels.end(),
                              VehicleWheelState{});
                }
                const glm::vec3 dropPosition(entity->transform[3]);
                const glm::quat dropOrientation = glm::normalize(
                    entity->orientation);
                const glm::vec3 dropUpWorld =
                    dropOrientation * glm::vec3(0.0f, 0.0f, 1.0f);
                entity->sleeping = false;
                entity->sleepTicks = 0;
                ++sFuzzAttempts;
                sFuzzHasAttempt = true;
                sLastFuzzTick = simulationTick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.drop.fuzz", std::to_string(state.id),
                    "random settling probe kick",
                    static_cast<uint32_t>(simulationTick),
                    {{"vehicle_id", state.id},
                     {"attempt_index", sFuzzAttempts},
                     {"simulation_role", simulationRole},
                     {"control_mode", sFuzzInitialStateValid
                          ? "passive" : "seeded_recovery"},
                     {"seed", sFuzzEnv ? std::strtoul(sFuzzEnv, nullptr, 10) : 0u},
                     {"kick_index", sFuzzAttempts},
                     {"controlled_initial_state", sFuzzInitialStateValid},
                     {"position", {dropPosition.x, dropPosition.y,
                                    dropPosition.z}},
                     {"orientation_xyzw", {dropOrientation.x, dropOrientation.y,
                                           dropOrientation.z, dropOrientation.w}},
                     {"velocity", {entity->velocity.x, entity->velocity.y,
                                   entity->velocity.z}},
                     {"angular_velocity",
                      {entity->angularVelocity.x, entity->angularVelocity.y,
                       entity->angularVelocity.z}},
                     {"boost_on", sFuzzBoostOn},
                     {"throttle_on", sFuzzThrottleOn},
                     {"jump_at_tick", sFuzzJumpAtTick},
                     {"dodge_at_tick", sFuzzDodgeAtTick},
                     {"up_dot_world_up", dropUpWorld.z}},
                    __FILE__, __LINE__, __func__);
            }
        }

        if (state.wheels.size() != spec->wheels.size())
            state.wheels.resize(spec->wheels.size());

        if (state.presentationEnabled && state.interactionTargetId != 0)
        {
            const glm::vec3 origin(entity->transform[3]);
            const glm::vec3 promptOrigin =
                origin + glm::vec3(0.0f, 0.0f,
                                   spec->halfExtents.z + 1.0f);
            std::string label = "exit vehicle";
            if (!state.localDriver)
            {
                const int seat =
                    bestSeatForCamera(*spec, *entity, THE_CAMERA);
                const std::string seatName =
                    seat >= 0 &&
                            seat < static_cast<int>(spec->seats.size()) &&
                            !spec->seats[seat].name.empty()
                        ? spec->seats[seat].name
                        : "driver";
                label = "enter " + seatName + " seat";
            }
            // Prompt visibility is the profile's exitPrompt. The F seat key is a
            // separate path, so disabling the prompt never disables entry or
            // exit. Keep the target updated every tick so a toggled prompt and
            // its label/position refresh immediately.
            InteractionSystem::instance().updateTarget(
                state.interactionTargetId, promptOrigin, origin, label,
                spec->interactionRadius, mExitPrompt);
        }

        // Ball cam is presentation state owned by the local player. Poll it
        // here, outside the simulation branch, because a networked client owns
        // its car as a server mirror and returns before the input path.
        pollLocalBallCam(state, static_cast<uint32_t>(simulationTick));
        pollLocalPass(state, static_cast<uint32_t>(simulationTick));
        pollLocalAirDribble(state, static_cast<uint32_t>(simulationTick));
        pollLocalTrainingAction(
            state, static_cast<uint32_t>(simulationTick),
            GamepadInput::instance().takePossession(),
            mPrevTakePossessionHeld, "va_take_possession");
        pollLocalTrainingAction(
            state, static_cast<uint32_t>(simulationTick),
            GamepadInput::instance().defendShot(),
            mPrevDefendShotHeld, "va_defend_shot");

        if (state.serverMirror && !state.clientPredicted)
        {
            // Chassis motion and wheel presentation come from the server.
            // Never apply suspension/tire/engine forces to a mirror.
            if (state.localDriver && state.inputOverride &&
                state.inputOverrideTicks > 0 &&
                --state.inputOverrideTicks == 0)
                state.inputOverride = false;
            state.origin = glm::vec3(entity->transform[3]);
            state.orientation = entity->orientation;
            state.originVelocity = entity->velocity;
            state.originAngularVelocity = entity->angularVelocity;
            state.distanceFromSpawn =
                glm::length(state.origin - state.spawnOrigin);
            state.massKg = entity->mass;
            // Smooth visual wheel spin between 30 Hz state packets. The
            // authoritative spin velocity and the next packet correct drift.
            for (VehicleWheelState& wheel : state.wheels)
            {
                wheel.spinAngle += wheel.spinVelocity * dt;
                if (wheel.spinAngle > 2.0f * kPi)
                    wheel.spinAngle -= 2.0f * kPi;
                else if (wheel.spinAngle < -2.0f * kPi)
                    wheel.spinAngle += 2.0f * kPi;
            }
            if (state.presentationEnabled)
            {
                reduceRocketLeaguePresentationEventsMirror(
                    state, state.origin, simulationTick);
                updateVehicleEngineAudio(state, *spec, state.origin,
                                         simulationTick);
            }
            continue;
        }

        // Scripted test drivers must set pendingInput before this tick decodes
        // it. Setting it after the force layers let the network write overwrite
        // it before the next tick (the server wall drive never steered).
        tickVehicleWallRun(state, simulationTick);
        if (state.inputOverride && state.inputOverrideTicks > 0 &&
            --state.inputOverrideTicks == 0)
            state.inputOverride = false;
        VehicleInput input = (state.localDriver && !state.inputOverride)
                                 ? readLocalInput(state)
                                 : state.pendingInput;
        {
            const VehicleControlTicket ct = mControlArbiter.ticket(state.id);
            if (ct.generation != 0 && mControlArbiter.frozen(ct))
                input = VehicleInput{};
        }
        if (!state.localDriver && input.engineToggle)
            state.engineOn = !state.engineOn;
        if (!state.localDriver && input.modeToggle)
            state.mode = state.mode == VehicleControlMode::Manual
                             ? VehicleControlMode::Automatic
                             : VehicleControlMode::Manual;
        state.flagsShiftUp = input.shiftUp;
        state.flagsShiftDown = input.shiftDown;

        if (!state.localDriver || state.inputOverride)
        {
            // Pending input edges are one-shot; continuous axes stay latched
            // until the next terminal/network update.
            state.pendingInput.engineToggle = false;
            state.pendingInput.modeToggle = false;
            state.pendingInput.shiftUp = false;
            state.pendingInput.shiftDown = false;
        }

        if (state.localDriver)
        {
            if (input.engineToggle)
                state.engineOn = !state.engineOn;
            if (input.modeToggle)
                state.mode = state.mode == VehicleControlMode::Manual
                                 ? VehicleControlMode::Automatic
                                 : VehicleControlMode::Manual;
            state.throttle = input.throttle;
            state.brake = input.brake;
            state.steer = input.steer;
            state.clutch = input.clutch;
            state.handbrake = input.handbrake;
        }
        else
        {
            state.throttle = input.throttle;
            state.brake = input.brake;
            state.steer = input.steer;
            state.clutch = input.clutch;
            state.handbrake = input.handbrake;
        }
        state.boostInput = input.boost;
        state.jumpHeld = input.jumpHeld;
        state.powerslide = input.powerslide;
        state.pitchInput = input.pitch;
        state.yawInput = input.yaw;
        state.rollInput = input.roll;

        if (state.prevClutch > 0.5f && state.clutch < 0.5f &&
            state.throttle > 0.30f && state.engineRpm > 3000.0f)
        {
            state.clutchKickTimer = 0.25f;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.clutch.kick", std::to_string(state.id),
                "clutch kick released at high rpm", 0,
                {{"vehicle_id", state.id},
                 {"rpm", state.engineRpm},
                 {"throttle", state.throttle},
                 {"gear", state.gear},
                 {"boost", spec->engine.clutchKickBoost}},
                __FILE__, __LINE__, __func__);
        }
        state.prevClutch = state.clutch;

        // A sleeping chassis is skipped by the physics step, but the wheel
        // suspension would still inject impulses every tick. Those impulses
        // wake the body with a full spring kick, which is the 2-4 m/s pogo a
        // parked car showed. Do not touch a sleeping body until the driver
        // asks for something; the next input wakes it through the normal path.
        if (entity->sleeping &&
            !(state.throttle > 0.01f || state.brake > 0.01f ||
              state.steer != 0.0f || state.boostInput > 0.05f ||
              state.jumpHeld))
        {
            state.origin = glm::vec3(entity->transform[3]);
            state.orientation = entity->orientation;
            state.originVelocity = glm::vec3(0.0f);
            state.originAngularVelocity = glm::vec3(0.0f);
            state.speed = 0.0f;
            for (VehicleWheelState& wheel : state.wheels)
                wheel.spinVelocity = 0.0f;
            continue;
        }

        // An arcade profile owns acceleration directly (Rocket League curves),
        // so the template drivetrain must not add engine torque on top.
        {
            auto activeProfile = profileFor(state);
            state.torqueScale =
                (activeProfile && activeProfile->arcade) ? 0.0f : 1.0f;
        }
        updateDrivetrain(state, *spec, dt);

        if (state.gear != state.lastGearLogged)
        {
            state.lastGearLogged = state.gear;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.gear.changed", std::to_string(state.id),
                "vehicle gear changed", 0,
                {{"vehicle_id", state.id},
                 {"gear", state.gear},
                 {"mode", state.mode == VehicleControlMode::Automatic
                              ? "AUTO"
                              : "MANUAL"},
                 {"engineOn", state.engineOn},
                 {"rpm", state.engineRpm},
                 {"speed", state.speed},
                 {"autoShiftLock", state.autoShiftLockTimer}},
                __FILE__, __LINE__, __func__);
        }

        // One broadphase gather per vehicle per fixed tick. All wheel rays test
        // the same candidate triangle list instead of gathering four times.
        static thread_local std::vector<int> sWheelCandidates;
        sWheelCandidates.clear();
        {
            AABB wheelBox;
            bool first = true;
            for (size_t i = 0; i < spec->wheels.size(); ++i)
            {
                const VehicleWheelSpec& wheelSpec = spec->wheels[i];
                const glm::vec3 hub = glm::vec3(
                    entity->transform * glm::vec4(wheelSpec.hub, 1.0f));
                glm::vec3 axis = entity->orientation *
                                 wheelSpec.suspensionAxis;
                if (glm::dot(axis, axis) < 1e-6f)
                    axis = glm::vec3(0.0f, 0.0f, -1.0f);
                axis = glm::normalize(axis);
                const float maxDistance = wheelSpec.restLength +
                                          wheelSpec.travel +
                                          wheelSpec.radius + 0.5f;
                const glm::vec3 end = hub + axis * maxDistance;
                const glm::vec3 lo = glm::min(hub, end) -
                                     glm::vec3(0.06f);
                const glm::vec3 hi = glm::max(hub, end) +
                                     glm::vec3(0.06f);
                if (first)
                {
                    wheelBox.min = lo;
                    wheelBox.max = hi;
                    first = false;
                }
                else
                {
                    wheelBox.min = glm::min(wheelBox.min, lo);
                    wheelBox.max = glm::max(wheelBox.max, hi);
                }
            }
            if (!first)
            {
                appendChunkTrianglesForAABB(world, wheelBox, 0.0f,
                                            sWheelCandidates,
                                            "vehicleWheel", true);
                // Large floor/ground triangles live in the world tree rather
                // than a chunk. Wheel rays must see both owners or a vehicle
                // can rest on its chassis while all four wheels report air.
                world.collision().collisionTree.query(wheelBox, sWheelCandidates);
                // Exact bounds scan. The chunk index and either tree can miss a
                // long curved-wall triangle; when they do, every wheel ray
                // reports air while adhesion holds the car near the wall (run
                // 20261208_094701: grounded_wheels=0 on 14/15 wall samples).
                appendExactTriangleCandidatesForAABB(world, wheelBox, 0.0f,
                                                     sWheelCandidates);
                std::sort(sWheelCandidates.begin(), sWheelCandidates.end());
                sWheelCandidates.erase(
                    std::unique(sWheelCandidates.begin(),
                                sWheelCandidates.end()),
                    sWheelCandidates.end());
            }
        }

        const auto parityProfile = profileFor(state);

        // One bounded resolution record per vehicle. The client can resolve a
        // different profile or chassis shape than the server even though both
        // run the same wheel code; this names the first differing value.
        {
            static std::unordered_map<uint32_t,
                                      std::pair<std::string, uint64_t>>
                sLastResolvedProfile;
            const std::string resolvedProfile =
                parityProfile ? parityProfile->id : std::string();
            const uint64_t resolvedRevision =
                parityProfile ? parityProfile->revision : 0ull;
            if (sLastResolvedProfile[state.id] !=
                std::make_pair(resolvedProfile, resolvedRevision))
            {
                sLastResolvedProfile[state.id] =
                    std::make_pair(resolvedProfile, resolvedRevision);
                glm::vec3 boxMinimum(std::numeric_limits<float>::max());
                glm::vec3 boxMaximum(-std::numeric_limits<float>::max());
                if (!entity->localTriangles.empty())
                {
                    for (const CollisionTriangle& triangle :
                         entity->localTriangles)
                    {
                        for (const glm::vec3& vertex :
                             {triangle.a, triangle.b, triangle.c})
                        {
                            boxMinimum = glm::min(boxMinimum, vertex);
                            boxMaximum = glm::max(boxMaximum, vertex);
                        }
                    }
                }
                else
                {
                    boxMinimum = -entity->halfExtents;
                    boxMaximum = entity->halfExtents;
                }
                const glm::vec3 boxCenter =
                    0.5f * (boxMinimum + boxMaximum);
                const glm::vec3 boxHalf =
                    0.5f * (boxMaximum - boxMinimum);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.profile.resolved", std::to_string(state.id),
                    "vehicle resolved profile and chassis shape", simulationTick,
                    {{"vehicle_id", state.id},
                     {"state_profile", state.profileId},
                     {"active_profile", mActiveProfileId},
                     {"resolved_profile", resolvedProfile},
                     {"rocketsim_model",
                      parityProfile && parityProfile->rocketsimModel},
                     {"client_predicted", state.clientPredicted},
                     {"server_mirror", state.serverMirror},
                     {"mass_kg", entity->mass},
                     {"center_of_mass",
                      {entity->centerOfMass.x, entity->centerOfMass.y,
                       entity->centerOfMass.z}},
                     {"box_center",
                      {boxCenter.x, boxCenter.y, boxCenter.z}},
                     {"box_half", {boxHalf.x, boxHalf.y, boxHalf.z}},
                     {"local_triangles", entity->localTriangles.size()}},
                    __FILE__, __LINE__, __func__);

                // One config-revision record per vehicle. A physics trial is
                // invalid when the client and server rows disagree on the
                // profile revision or on any selector value.
                if (parityProfile)
                {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics,
                        StructuredLevel::Important,
                        "vehicle.physics.experiment.config",
                        std::to_string(state.id),
                        "vehicle profile physics experiment selectors",
                        simulationTick,
                        {{"vehicle_id", state.id},
                         {"profile", parityProfile->id},
                         {"profile_revision", parityProfile->revision},
                         {"registry_revision",
                          VehicleProfileRegistry::instance().revision()},
                         {"role", simulationRole},
                         {"align_suspension_relative_velocity_threshold",
                          parityProfile->physicsExperiment
                              .alignSuspensionRelativeVelocityThreshold},
                         {"sample_friction_curve_at_wheel_hardpoint",
                          parityProfile->physicsExperiment
                              .sampleFrictionCurveAtWheelHardpoint},
                         {"calculate_friction_effective_mass_at_contact",
                          parityProfile->physicsExperiment
                              .calculateFrictionEffectiveMassAtContact}},
                        __FILE__, __LINE__, __func__);
                }
            }
        }

        if (parityProfile && parityProfile->rocketsimModel)
        {
            // One full car step per 120 Hz fixed tick. This callback already
            // runs inside PhysicalEntitySystem::advanceKinematics' 1/120 s
            // accumulator; the old code halved dt and called twice, which ran
            // wheel forces at 240 Hz while integration/contact ran at 120.
            rlParityWheels(state, *spec, *parityProfile, dt, world,
                           sWheelCandidates);

            // Swept chassis clamp. The fixed step is 1/120 s, so at 23 m/s the
            // chassis travels 0.19 m in one step and can land inside a wall;
            // that showed up as 0.15-0.34 m vehicle.penetration samples and as
            // 3 containment corrections past the +Y wall plane. Cast the step
            // along the velocity and cap the speed to the free gap ahead so the
            // step lands on the surface instead of through it. Already-touching
            // contacts are left to the contact solver (gap <= 0), so wall
            // driving is untouched.
            {
                const float speed = glm::length(entity->velocity);
                if (speed > 2.0f)
                {
                    const glm::vec3 dir = entity->velocity / speed;
                    const glm::vec3 localX =
                        entity->orientation * glm::vec3(1.0f, 0.0f, 0.0f);
                    const glm::vec3 localY =
                        entity->orientation * glm::vec3(0.0f, 1.0f, 0.0f);
                    const glm::vec3 localZ =
                        entity->orientation * glm::vec3(0.0f, 0.0f, 1.0f);
                    const float extent =
                        std::fabs(spec->halfExtents.x *
                                  glm::dot(dir, localX)) +
                        std::fabs(spec->halfExtents.y *
                                  glm::dot(dir, localY)) +
                        std::fabs(spec->halfExtents.z *
                                  glm::dot(dir, localZ));
                    const float stepDistance = speed / 120.0f;
                    float hitDistance = 0.0f;
                    glm::vec3 hitNormal(0.0f, 0.0f, 1.0f);
                    int hitTriangle = -1;
                    if (raycastCandidates(
                            world, glm::vec3(entity->transform[3]), dir,
                            stepDistance + extent, sWheelCandidates,
                            hitDistance, hitNormal, &hitTriangle))
                    {
                        const float gap = hitDistance - extent - 0.005f;
                        const float intoSurface =
                            -glm::dot(entity->velocity, hitNormal);
                        // RocketSim/Bullet let the contact manifold resolve the
                        // approach. The old swept normal cap deleted real speed
                        // (run 20261205_215401_01: 67 drops, all sweep_normal,
                        // e.g. 22.9 -> 4.4 m/s with a 0.02-0.09 m gap). Keep
                        // the sweep as evidence only; a penetration is a
                        // manifold/contact defect, not a reason to cap velocity.
                        if (gap > 0.0f && gap < stepDistance &&
                            intoSurface > 0.0f &&
                            glm::dot(dir, hitNormal) < -0.05f)
                        {
                            static uint64_t sLastSweepLogTick = 0;
                            if (simulationTick > sLastSweepLogTick + 120u)
                            {
                                sLastSweepLogTick = simulationTick;
                                StructuredLogger::instance().writeEvent(
                                    StructuredCategory::Physics,
                                    StructuredLevel::Important,
                                    "vehicle.sweep.near",
                                    std::to_string(state.id),
                                    "swept chassis ray saw a surface; manifold owns the response",
                                    simulationTick,
                                    {{"vehicle_id", state.id},
                                     {"gap_m", gap},
                                     {"step_m", stepDistance},
                                     {"speed", speed},
                                     {"normal_speed", intoSurface},
                                     {"normal", {hitNormal.x,
                                                 hitNormal.y,
                                                 hitNormal.z}},
                                     {"triangle", hitTriangle}},
                                    __FILE__, __LINE__, __func__);
                            }
                        }
                    }
                }
            }
        }
        else
            for (int i = 0; i < static_cast<int>(spec->wheels.size()); ++i)
                updateWheel(state, *spec, i, dt, world, sWheelCandidates);

        if (parityProfile)
            updateArcadeControls(state, *parityProfile, *entity, dt);

        // The settle latch runs inside updateArcadeControls, but anti-roll,
        // differential and aero still apply impulses after it and wake the body
        // again. Re-assert the decided rest at the end of the tick so the
        // physics step and the next vehicle tick both skip it.
        const bool restLatchSleeping = entity->sleeping;

        // Anti-roll bars: couple the left/right wheels of each axle. Without
        // this, a small roll excites one side to the bump stop while the other
        // side unloads, producing a sustained 60 Hz rock even on flat ground.
        {
            const glm::vec3 up = state.orientation * glm::vec3(0.0f, 0.0f, 1.0f);
            for (size_t i = 0; i < spec->wheels.size(); ++i)
            {
                if (i >= state.wheels.size())
                    break;
                const VehicleWheelSpec& a = spec->wheels[i];
                if (a.antiRoll <= 0.0f)
                    continue;
                for (size_t j = i + 1; j < spec->wheels.size(); ++j)
                {
                    if (j >= state.wheels.size())
                        break;
                    const VehicleWheelSpec& b = spec->wheels[j];
                    if (std::fabs(a.hub.x - b.hub.x) > 0.05f)
                        continue;
                    if (a.hub.y * b.hub.y >= 0.0f)
                        continue;
                    const float delta =
                        state.wheels[i].compression -
                        state.wheels[j].compression;
                    const float velocityDelta =
                        state.wheels[i].compressionVelocity -
                        state.wheels[j].compressionVelocity;
                    const float rate = std::min(a.antiRoll, b.antiRoll);
                    float damping =
                        (a.antiRollDamping + b.antiRollDamping) * 0.5f;
                    if (damping <= 0.0f)
                        damping = rate * 0.20f;
                    const float maxForce =
                        spec->massKg * spec->antiRollForceScale;
                    const float force = std::clamp(
                        rate * delta + damping * velocityDelta,
                        -maxForce, maxForce);
                    if (std::fabs(force) <= 0.01f)
                        continue;
                    const glm::vec3 hubA = glm::vec3(
                        entity->transform * glm::vec4(a.hub, 1.0f));
                    const glm::vec3 hubB = glm::vec3(
                        entity->transform * glm::vec4(b.hub, 1.0f));
                    applyPhysicalEntityImpulse(*entity, (up * force) * dt,
                                               hubA);
                    applyPhysicalEntityImpulse(*entity, (-up * force) * dt,
                                               hubB);
                }
            }
        }

        // Differential coupling on each driven axle. "welded" is the default
        // and forces both wheels to one spin speed. "race_lsd" transfers torque
        // with preload + power/coast lock. "open" does nothing.
        if (spec->differential.type != "open")
        {
            for (size_t i = 0; i < spec->wheels.size(); ++i)
            {
                if (!wheelIsDriven(*spec, spec->wheels[i]))
                    continue;
                for (size_t j = i + 1; j < spec->wheels.size(); ++j)
                {
                    if (!wheelIsDriven(*spec, spec->wheels[j]))
                        continue;
                    if ((spec->wheels[i].hub.x < 0.0f) !=
                        (spec->wheels[j].hub.x < 0.0f))
                        continue;
                    float& left = state.wheels[i].spinVelocity;
                    float& right = state.wheels[j].spinVelocity;
                    if (spec->differential.type == "welded")
                    {
                        const float shared = (left + right) * 0.5f;
                        left = shared;
                        right = shared;
                    }
                    else
                    {
                        const float delta = left - right;
                        if (std::fabs(delta) < 1e-5f)
                            continue;
                        const float lock =
                            state.throttle > 0.05f
                                ? spec->differential.powerLock
                                : spec->differential.coastLock;
                        const float capacity =
                            spec->differential.preloadTorque +
                            lock * std::fabs(state.engineTorque);
                        const float maxDelta =
                            capacity * dt /
                            std::max(wheelInertia(spec->wheels[i]), 0.01f);
                        const float correction = std::clamp(
                            delta * 0.5f * spec->differential.lockStrength,
                            -maxDelta, maxDelta);
                        left -= correction;
                        right += correction;
                    }
                }
            }
        }

        // Vertical stability: an all-wheel-grounded chassis should not keep
        // bouncing after a landing. Nothing here damps rotation. A car that
        // landed on a corner must stay free to tip flat; the old "any grounded
        // wheel" angular damping froze it mid-tip and let it sleep on a corner.
        {
            int grounded = 0;
            for (const VehicleWheelState& wheel : state.wheels)
                if (wheel.grounded)
                    ++grounded;
            if (grounded > 0 &&
                grounded == static_cast<int>(state.wheels.size()))
            {
                entity->velocity.z *= std::max(
                    0.0f, 1.0f - spec->stabilityVerticalDamping * dt);
            }
        }

        {
            const glm::vec3 up =
                state.orientation * glm::vec3(0.0f, 0.0f, 1.0f);
            int grounded = 0;
            for (const VehicleWheelState& wheel : state.wheels)
                if (wheel.grounded)
                    ++grounded;
            const bool allGrounded =
                grounded == static_cast<int>(state.wheels.size());
            // A body may only sleep in an accepted pose: all four wheels
            // upright, or the roof. Any other supported pose stays awake so the
            // recovery rule can act. The old up.z <= 0.90 gate allowed a car at
            // 0.91-0.95 to sleep and be counted as a side rest.
            const bool acceptedPose =
                (up.z > 0.95f && grounded == static_cast<int>(state.wheels.size())) ||
                up.z < -0.90f;
            if (!acceptedPose && entity->sleeping)
            {
                entity->sleeping = false;
                entity->sleepTicks = 0;
            }
            const bool maybeSettled =
                allGrounded && state.speed < 0.20f &&
                glm::length(state.originAngularVelocity) < 0.20f &&
                up.z > 0.95f;
            const bool anchorMoved =
                !state.settleAnchorValid ||
                glm::length(state.origin - state.settleAnchor) > 0.02f;
            if (maybeSettled && !anchorMoved)
            {
                if (state.settleTicks < 0xFFFF)
                    ++state.settleTicks;
                if (state.settleTicks >= 60 && !state.settleReported)
                {
                    state.settleReported = true;
                    float maxCompression = 0.0f;
                    for (const VehicleWheelState& wheel : state.wheels)
                        maxCompression =
                            std::max(maxCompression, wheel.compression);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Physics, StructuredLevel::Important,
                        "vehicle.settle", std::to_string(state.id),
                        "vehicle reached a stable resting state",
                        static_cast<uint32_t>(
                            PhysicalEntitySystem::instance().simulationTick()),
                        {{"vehicle_id", state.id},
                         {"tick", PhysicalEntitySystem::instance()
                                      .simulationTick()},
                         {"settle_ticks", state.settleTicks},
                         {"up_dot", up.z},
                         {"grounded_count", grounded},
                         {"speed", state.speed},
                         {"vz", state.originVelocity.z},
                         {"angular_speed",
                          glm::length(state.originAngularVelocity)},
                         {"max_compression", maxCompression}});
                }
            }
            else
            {
                state.settleTicks = 0;
                state.settleReported = false;
                state.settleAnchor = state.origin;
                state.settleAnchorValid = true;
            }

            if (up.z < 0.55f && !state.flipReported)
            {
                state.flipReported = true;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.flip", std::to_string(state.id),
                    "vehicle up vector crossed the flip threshold",
                    static_cast<uint32_t>(
                        PhysicalEntitySystem::instance().simulationTick()),
                    {{"vehicle_id", state.id},
                     {"up", {up.x, up.y, up.z}},
                     {"origin", {state.origin.x, state.origin.y,
                                 state.origin.z}},
                     {"velocity", {state.originVelocity.x,
                                   state.originVelocity.y,
                                   state.originVelocity.z}},
                     {"angular_velocity",
                      {state.originAngularVelocity.x,
                       state.originAngularVelocity.y,
                       state.originAngularVelocity.z}},
                     {"grounded_count", grounded}});
            }
            else if (up.z > 0.90f)
            {
                state.flipReported = false;
            }
        }

        // Coast-down: with no driver input the car loses speed at a fixed
        // rate until it stops instead of coasting forever.
        if (spec->coastDeceleration > 0.0f &&
            state.throttle < 0.01f && state.brake < 0.01f &&
            state.handbrake < 0.01f &&
            std::fabs(state.steer) < 0.01f)
        {
            glm::vec2 planar(entity->velocity.x, entity->velocity.y);
            const float planarSpeed = glm::length(planar);
            if (planarSpeed > 0.01f)
            {
                const float drop = std::min(
                    planarSpeed, spec->coastDeceleration * dt);
                planar -= planar / planarSpeed * drop;
                entity->velocity.x = planar.x;
                entity->velocity.y = planar.y;
            }
        }

        updateChassisAero(state, *spec, dt);

        if (restLatchSleeping)
        {
            entity->velocity = glm::vec3(0.0f);
            entity->angularVelocity = glm::vec3(0.0f);
            entity->sleeping = true;
            entity->sleepTicks = 0;
        }

        // Origin and per-part telemetry. The same data will be replicated by
        // the future server vehicle owner.
        state.origin = glm::vec3(entity->transform[3]);
        state.orientation = entity->orientation;
        state.originVelocity = entity->velocity;
        state.originAngularVelocity = entity->angularVelocity;
        state.distanceFromSpawn =
            glm::length(state.origin - state.spawnOrigin);
        state.massKg = entity->mass;
        state.weightN =
            entity->mass *
            std::fabs(MimitaImpact::DestructibleWorldConfig::instance()
                          .objectGravity());
        for (size_t i = 0; i < spec->wheels.size() &&
                           i < state.wheels.size();
             ++i)
        {
            const VehicleWheelSpec& wheelSpec = spec->wheels[i];
            VehicleWheelState& wheel = state.wheels[i];
            const glm::vec3 hub = glm::vec3(
                entity->transform * glm::vec4(wheelSpec.hub, 1.0f));
            glm::vec3 axis = entity->orientation * wheelSpec.suspensionAxis;
            if (glm::dot(axis, axis) < 1e-6f)
                axis = glm::vec3(0.0f, 0.0f, -1.0f);
            axis = glm::normalize(axis);
            const float length = wheel.rayHit
                                     ? std::clamp(wheel.suspensionLength,
                                                  0.0f,
                                                  wheelSpec.restLength)
                                     : wheelSpec.restLength;
            wheel.worldCenter = hub + axis * length;
            glm::vec3 spinAxis = entity->orientation * wheelSpec.spinAxis;
            glm::vec3 steerAxis = entity->orientation * wheelSpec.steerAxis;
            wheel.spinAxisWorld =
                glm::dot(spinAxis, spinAxis) > 1e-8f
                    ? glm::normalize(spinAxis)
                    : glm::vec3(0.0f, 1.0f, 0.0f);
            wheel.steerAxisWorld =
                glm::dot(steerAxis, steerAxis) > 1e-8f
                    ? glm::normalize(steerAxis)
                    : glm::vec3(0.0f, 0.0f, 1.0f);
            wheel.worldVelocity = physicalEntityPointVelocity(
                *entity, wheel.worldCenter);
        }

        const uint64_t bounceTick =
            PhysicalEntitySystem::instance().simulationTick();
        const auto traceProfile = profileFor(state);
        if (vehicleTraceEnabled && traceProfile &&
            traceProfile->rocketsimModel)
        {
            const glm::vec3 bodyPosition(entity->transform[3]);
            const glm::vec3 bodyUp = entity->orientation *
                                     glm::vec3(0.0f, 0.0f, 1.0f);
            nlohmann::json wheels = nlohmann::json::array();
            int groundedCount = 0;
            for (size_t i = 0; i < state.wheels.size(); ++i)
            {
                const VehicleWheelState& wheel = state.wheels[i];
                if (wheel.grounded) ++groundedCount;
                glm::vec3 rayOrigin(0.0f);
                glm::vec3 rayDirection(0.0f, 0.0f, -1.0f);
                if (i < spec->wheels.size())
                {
                    rayOrigin = glm::vec3(entity->transform *
                        glm::vec4(spec->wheels[i].hub, 1.0f));
                    rayDirection = entity->orientation *
                        spec->wheels[i].suspensionAxis;
                    if (glm::dot(rayDirection, rayDirection) > 1e-8f)
                        rayDirection = glm::normalize(rayDirection);
                }
                wheels.push_back({
                    {"index", i},
                    {"ray_origin", {rayOrigin.x, rayOrigin.y, rayOrigin.z}},
                    {"ray_direction", {rayDirection.x, rayDirection.y,
                                        rayDirection.z}},
                    {"ray_max_distance_m", wheel.rayMaxDistance},
                    {"ray_hit", wheel.rayHit},
                    {"ray_result", wheel.rayHit ? "hit" : "no_hit"},
                    {"ray_hit_distance_m", wheel.rayDistance},
                    {"ray_hit_position_m", wheel.rayHit
                        ? nlohmann::json::array({wheel.contactPoint.x,
                                                 wheel.contactPoint.y,
                                                 wheel.contactPoint.z})
                        : nlohmann::json(nullptr)},
                    {"ray_hit_normal", wheel.rayHit
                        ? nlohmann::json::array({wheel.contactNormal.x,
                                                 wheel.contactNormal.y,
                                                 wheel.contactNormal.z})
                        : nlohmann::json(nullptr)},
                    {"response_contact_normal", wheel.rayHit
                        ? nlohmann::json::array({wheel.contactNormal.x,
                                                 wheel.contactNormal.y,
                                                 wheel.contactNormal.z})
                        : nlohmann::json(nullptr)},
                    {"contact_point_m", wheel.rayHit
                        ? nlohmann::json::array({wheel.contactPoint.x,
                                                 wheel.contactPoint.y,
                                                 wheel.contactPoint.z})
                        : nlohmann::json(nullptr)},
                    {"triangle_id", wheel.contactTriangleId},
                    {"grounded", wheel.grounded},
                    {"suspension_length_m", wheel.suspensionLength},
                    {"compression_m", wheel.compression},
                    {"compression_velocity_mps", wheel.compressionVelocity},
                    {"load_n", wheel.load},
                    {"slip_ratio", wheel.slipRatio},
                    {"slip_angle_rad", wheel.slipAngle},
                    {"spin_velocity_radps", wheel.spinVelocity},
                    {"point_velocity_mps", {wheel.worldVelocity.x,
                                             wheel.worldVelocity.y,
                                             wheel.worldVelocity.z}}
                });
            }
            // Prediction and mirror state describe this process's solve, so
            // they must win over the inherited server flag. A client's driven
            // car keeps serverAuthoritative=true from the spawn path; checking
            // that first labelled client rows "server_authoritative" and made a
            // predicted solve look like a second authoritative one.
            structuredLogger.tryWriteEvent(
                StructuredCategory::Physics, StructuredLevel::Trace,
                "vehicle.physics.tick",
                "vehicle:" + std::to_string(state.id) + ":tick:" +
                    std::to_string(bounceTick),
                "post vehicle forces, before shared entity integration",
                static_cast<uint32_t>(bounceTick),
                {{"schema_version", 1},
                 {"vehicle_id", state.id},
                 {"chassis_entity_id", state.entityId},
                 {"network_id", state.chassisNetworkId},
                 {"simulation_role", simulationRole},
                 {"physics_tick", bounceTick},
                 {"fuzz_attempt_index",
                  sFuzzEnv && state.id == 1 ? sFuzzAttempts : 0u},
                 {"fuzz_age_ticks",
                  sFuzzEnv && state.id == 1 && sFuzzHasAttempt
                      ? bounceTick - sLastFuzzTick : 0u},
                 {"control_mode", sFuzzEnv && state.id == 1 &&
                                      sFuzzInitialStateValid
                      ? "passive"
                      : (sFuzzEnv && state.id == 1
                             ? "seeded_recovery" : "not_probe")},
                 {"fixed_dt_seconds", dt},
                 {"snapshot_phase", "after_vehicle_forces_before_entity_integration"},
                 {"pose_position_m", {bodyPosition.x, bodyPosition.y,
                                       bodyPosition.z}},
                 {"orientation_xyzw", {entity->orientation.x,
                                       entity->orientation.y,
                                       entity->orientation.z,
                                       entity->orientation.w}},
                 {"up_dot_world_up", glm::dot(bodyUp,
                                               glm::vec3(0.0f, 0.0f, 1.0f))},
                 {"velocity_mps", {entity->velocity.x, entity->velocity.y,
                                   entity->velocity.z}},
                 {"angular_velocity_radps", {entity->angularVelocity.x,
                                              entity->angularVelocity.y,
                                              entity->angularVelocity.z}},
                 {"input", {{"throttle", state.throttle},
                             {"brake", state.brake},
                             {"steer", state.steer},
                             {"pitch", state.pitchInput},
                             {"yaw", state.yawInput},
                             {"roll", state.rollInput},
                             {"boost", state.boostInput},
                             {"jump_held", state.jumpHeld},
                             {"powerslide", state.powerslide}}},
                 {"powertrain", {{"engine_on", state.engineOn},
                                  {"rpm", state.engineRpm},
                                  {"torque_nm", state.engineTorque},
                                  {"gear", state.gear},
                                  {"boost_charge", state.boostCharge},
                                  {"boost_active", state.boostActive}}},
                 {"support", {{"grounded_wheel_count", groundedCount},
                               {"wheel_mask", state.wheelMask},
                               {"on_world_contact", entity->lastContactedWorld},
                               {"sleeping", entity->sleeping},
                               {"last_wall_normal",
                                   {entity->lastWallContactNormal.x,
                                    entity->lastWallContactNormal.y,
                                    entity->lastWallContactNormal.z}},
                               {"last_wall_impact_speed_mps",
                                   entity->lastWallImpactSpeed}}},
                 {"wheels", std::move(wheels)}},
                __FILE__, __LINE__, __func__);
        }
        const glm::vec3 forward =
            state.orientation * glm::vec3(1.0f, 0.0f, 0.0f);
        const float yaw = std::atan2(forward.y, forward.x);
        if (std::fabs(state.steer) > 0.01f && bounceTick % 6u == 0u)
        {
            std::vector<float> frontAngles;
            for (size_t i = 0; i < spec->wheels.size() &&
                               i < state.wheels.size();
                 ++i)
                if (spec->wheels[i].steer)
                    frontAngles.push_back(state.wheels[i].steerAngle);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.steer", std::to_string(state.id),
                "steering input and front wheel angle", bounceTick,
                {{"vehicle_id", state.id},
                 {"input", state.steer},
                 {"directionSign", spec->steering.directionSign},
                 {"frontWheelAngles", frontAngles},
                 {"yaw", yaw},
                 {"yawDelta", yaw - state.lastSteerYaw},
                 {"speed", state.speed}},
                __FILE__, __LINE__, __func__);
            state.lastSteerYaw = yaw;
        }
        if (entity->lastWallContactTick != state.lastWallContactTick)
        {
            state.lastWallContactTick = entity->lastWallContactTick;
            // Sustained wall driving re-touches every tick; log at most every
            // 0.5 s so 2263 lines per 8 minutes cannot bury the real events.
            static uint64_t sLastWallContactLogTick = 0;
            if (bounceTick > sLastWallContactLogTick + 60u)
            {
                sLastWallContactLogTick = bounceTick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "vehicle.wall.contact", std::to_string(state.id),
                    "vehicle chassis contacted a near-vertical wall", bounceTick,
                    {{"vehicle_id", state.id},
                     {"normal", {entity->lastWallContactNormal.x,
                                 entity->lastWallContactNormal.y,
                                 entity->lastWallContactNormal.z}},
                     {"impactSpeed", entity->lastWallImpactSpeed},
                     {"speed", state.speed},
                     {"velocity", {state.originVelocity.x,
                                   state.originVelocity.y,
                                   state.originVelocity.z}},
                     {"yaw", yaw},
                     {"wallFriction", spec->bodyWallFriction}},
                    __FILE__, __LINE__, __func__);
                if (state.localDriver && !mServerProcess)
                {
                    glm::vec3 contactNormal = entity->lastWallContactNormal;
                    if (glm::dot(contactNormal, contactNormal) < 1e-6f)
                        contactNormal = glm::vec3(0.0f, 0.0f, 1.0f);
                    contactNormal = glm::normalize(contactNormal);
                    const glm::vec3 contactPos =
                        glm::vec3(entity->transform[3]) - contactNormal * 0.6f;
                    vehicleFeedbackSound(
                        "vehicle/wall_bump", contactPos,
                        std::clamp(0.25f + entity->lastWallImpactSpeed / 20.0f,
                                   0.25f, 1.0f));
                    vehicleFeedbackBurst(contactPos,
                                         glm::vec3(1.0f, 0.55f, 0.15f),
                                         0.30f, 0.18f, true,
                                         "vehicle_wall_fx");
                }
            }
        }
        if ((state.serverAuthoritative || !state.serverMirror ||
             state.localDriver) &&
            bounceTick % 12u == 0u)
        {
            const glm::vec3 up = state.orientation * glm::vec3(0.0f, 0.0f, 1.0f);
            nlohmann::json wheelTrace = nlohmann::json::array();
            int groundedCount = 0;
            float minSuspension = 0.0f;
            float maxCompression = 0.0f;
            for (size_t i = 0; i < state.wheels.size(); ++i)
            {
                const VehicleWheelState& wheel = state.wheels[i];
                if (wheel.grounded)
                    ++groundedCount;
                minSuspension = std::min(minSuspension,
                                         wheel.suspensionLength);
                maxCompression = std::max(maxCompression,
                                          wheel.compression);
                glm::vec3 hub(0.0f);
                if (i < spec->wheels.size())
                    hub = glm::vec3(entity->transform *
                                    glm::vec4(spec->wheels[i].hub, 1.0f));
                wheelTrace.push_back({
                    {"index", i},
                    {"grounded", wheel.grounded},
                    {"hub", {hub.x, hub.y, hub.z}},
                    {"contactPoint", {wheel.contactPoint.x,
                                      wheel.contactPoint.y,
                                      wheel.contactPoint.z}},
                    {"contactNormal", {wheel.contactNormal.x,
                                       wheel.contactNormal.y,
                                       wheel.contactNormal.z}},
                    {"normalUpDot", glm::dot(wheel.contactNormal, up)},
                    {"triangleId", wheel.contactTriangleId},
                    {"rayDistance", wheel.rayDistance},
                    {"compression", wheel.compression},
                    {"suspensionLength", wheel.suspensionLength},
                    {"load", wheel.load},
                    {"slipRatio", wheel.slipRatio},
                    {"spinVelocity", wheel.spinVelocity},
                });
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.bounce", std::to_string(state.id),
                "numerical chassis/wheel bounce sample", bounceTick,
                {{"vehicle_id", state.id},
                 {"origin", {state.origin.x, state.origin.y, state.origin.z}},
                 {"velocity", {state.originVelocity.x,
                               state.originVelocity.y,
                               state.originVelocity.z}},
                 {"angularVelocity", {state.originAngularVelocity.x,
                                      state.originAngularVelocity.y,
                                      state.originAngularVelocity.z}},
                 {"orientation", {state.orientation.w, state.orientation.x,
                                  state.orientation.y, state.orientation.z}},
                 {"up", {up.x, up.y, up.z}},
                 {"speed", state.speed},
                 {"differential", spec->differential.type},
                 {"wheelSpin", [&]() {
                      std::vector<float> spins;
                      for (const VehicleWheelState& wheel : state.wheels)
                          spins.push_back(wheel.spinVelocity);
                      return spins;
                  }()},
                 {"throttle", state.throttle},
                 {"clutch", state.clutch},
                 {"gear", state.gear},
                 {"engineOn", state.engineOn},
                 {"sleeping", entity->sleeping},
                 {"sleepTicks", entity->sleepTicks},
                 {"serverSimulated", entity->serverSimulated},
                 {"serverDriven", entity->serverDriven},
                 {"motion", static_cast<int>(entity->motion)},
                 {"entityMass", entity->mass},
                 {"groundedCount", groundedCount},
                 {"allWheelsGrounded", groundedCount ==
                                           static_cast<int>(state.wheels.size())},
                 {"minSuspension", minSuspension},
                 {"maxCompression", maxCompression},
                 {"wheels", wheelTrace}},
                __FILE__, __LINE__, __func__);
        }

        if (state.throttle > 0.01f || state.brake > 0.01f ||
            state.steer != 0.0f || state.boostInput > 0.05f ||
            state.jumpHeld || std::fabs(state.speed) > 0.05f)
        {
            entity->sleeping = false;
            entity->sleepTicks = 0;
        }
        if (!entity->sleeping)
            ++awakeVehicles;

        if (state.presentationEnabled)
        {
            updateVehicleEngineAudio(state, *spec, state.origin,
                                     simulationTick);
        }

        if (simulationTick - state.lastSummaryTick >= 60)
        {
            state.lastSummaryTick = simulationTick;
            nlohmann::json fields;
            fields["vehicleId"] = state.id;
            fields["template"] = state.templateId;
            fields["entityId"] = state.entityId;
            fields["origin"] = {state.origin.x, state.origin.y,
                                state.origin.z};
            fields["spawnOrigin"] = {state.spawnOrigin.x,
                                     state.spawnOrigin.y,
                                     state.spawnOrigin.z};
            fields["distanceFromSpawn"] = state.distanceFromSpawn;
            fields["velocity"] = {state.originVelocity.x,
                                  state.originVelocity.y,
                                  state.originVelocity.z};
            fields["angularVelocity"] = {state.originAngularVelocity.x,
                                         state.originAngularVelocity.y,
                                         state.originAngularVelocity.z};
            fields["orientation"] = {state.orientation.x,
                                     state.orientation.y,
                                     state.orientation.z,
                                     state.orientation.w};
            fields["massKg"] = state.massKg;
            fields["weightN"] = state.weightN;
            fields["engineOn"] = state.engineOn;
            fields["mode"] = state.mode == VehicleControlMode::Automatic
                                 ? "AUTO"
                                 : "MANUAL";
            fields["gear"] = state.gear;
            fields["rpm"] = state.engineRpm;
            fields["torque"] = state.engineTorque;
            fields["boost"] = state.boost;
            fields["speed"] = state.speed;
            fields["throttle"] = state.throttle;
            fields["brake"] = state.brake;
            fields["steer"] = state.steer;
            fields["clutch"] = state.clutch;
            fields["handbrake"] = state.handbrake;
            fields["localDriver"] = state.localDriver;
            fields["driverSeat"] = state.driverSeat;
            nlohmann::json wheelsJson = nlohmann::json::array();
            for (size_t i = 0; i < state.wheels.size(); ++i)
            {
                const VehicleWheelState& wheel = state.wheels[i];
                wheelsJson.push_back({
                    {"index", i},
                    {"grounded", wheel.grounded},
                    {"worldCenter", {wheel.worldCenter.x,
                                     wheel.worldCenter.y,
                                     wheel.worldCenter.z}},
                    {"spinAxisWorld", {wheel.spinAxisWorld.x,
                                       wheel.spinAxisWorld.y,
                                       wheel.spinAxisWorld.z}},
                    {"steerAxisWorld", {wheel.steerAxisWorld.x,
                                        wheel.steerAxisWorld.y,
                                        wheel.steerAxisWorld.z}},
                    {"spinAngle", wheel.spinAngle},
                    {"spinVelocity", wheel.spinVelocity},
                    {"steerAngle", wheel.steerAngle},
                    {"suspensionLength", wheel.suspensionLength},
                    {"compression", wheel.compression},
                    {"load", wheel.load},
                    {"slipRatio", wheel.slipRatio},
                    {"slipAngle", wheel.slipAngle},
                    {"worldVelocity", {wheel.worldVelocity.x,
                                       wheel.worldVelocity.y,
                                       wheel.worldVelocity.z}}});
            }
            fields["wheels"] = wheelsJson;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.tick.summary", std::to_string(state.id),
                "sampled vehicle origin and per-part state",
                simulationTick, fields, __FILE__, __LINE__, __func__);
        }

        // Truth-layer transition state for the next fixed tick. Keep this at
        // the end so it reflects the final contact/velocity after all forces.
        bool anyWheelGrounded = false;
        glm::vec3 anyWheelNormal(0.0f);
        for (const VehicleWheelState& wheel : state.wheels)
            if (wheel.grounded)
            {
                anyWheelGrounded = true;
                anyWheelNormal += wheel.contactNormal;
            }
        if (anyWheelGrounded && glm::length(anyWheelNormal) > 1e-5f)
        {
            state.lastWheelContactNormal = glm::normalize(anyWheelNormal);
            state.lastWheelContactTick = simulationTick;
            if (std::fabs(state.lastWheelContactNormal.z) < 0.7f)
            {
                state.lastWallSupportNormal = state.lastWheelContactNormal;
                state.lastWallSupportTick = simulationTick;
            }
        }
        // Bounce window: first wheel contact after an airborne tick opens a
        // bounded window. The pushback/spring launch can arrive several ticks
        // after the first contact (run 20261204_013749: contact tick 38050,
        // launch tick 38058), so a single-transition check misses it.
        const uint64_t contactTick = simulationTick;
        if (!state.previousTickWheelGrounded && anyWheelGrounded)
        {
            state.wheelContactStartTick = contactTick;
            state.wheelContactEntryVz = state.previousTickVelocityZ;
            state.wheelContactBounceLogged = false;
        }
        const bool inBounceWindow =
            anyWheelGrounded && state.wheelContactStartTick != 0 &&
            contactTick <= state.wheelContactStartTick + 10u;
        if (inBounceWindow && !state.wheelContactBounceLogged &&
            state.wheelContactEntryVz < -0.5f &&
            entity->velocity.z >
                std::max(0.05f, state.wheelContactEntryVz + 0.75f))
        {
            state.wheelContactBounceLogged = true;
            int groundedCount = 0;
            for (const VehicleWheelState& wheel : state.wheels)
                if (wheel.grounded)
                    ++groundedCount;
            const glm::vec3 bounceUp = glm::normalize(
                state.orientation * glm::vec3(0.0f, 0.0f, 1.0f));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.physics.bounce_detected", std::to_string(state.id),
                "wheel-supported contact window produced upward velocity",
                contactTick,
                {{"vehicle_id", state.id},
                 {"contact_part",
                  contactPartsLabel(groundedCount,
                                    static_cast<int>(state.wheels.size()))},
                 {"support_transition", "air_to_wheel"},
                 {"vz_before", state.wheelContactEntryVz},
                 {"vz_after", entity->velocity.z},
                 {"rebound_mps", std::max(0.0f, entity->velocity.z)},
                 {"ticks_since_contact",
                  static_cast<uint64_t>(contactTick -
                                        state.wheelContactStartTick)},
                 {"impact_speed_mps", glm::length(entity->velocity)},
                 {"apex_height_m", state.apexHeightM - state.takeoffHeightM},
                 {"wheel_mask", state.wheelMask},
                 {"wheels_contact", groundedCount},
                 {"wheel_contact_z_spread_m", groundedWheelZSpread(state)},
                 {"support_plane_ok", groundedWheelSupportPlaneOk(state)},
                 {"tilt_deg", glm::degrees(std::acos(std::clamp(
                                  bounceUp.z, -1.0f, 1.0f)))},
                 {"wheels", wheelContactRecords(state)}},
                __FILE__, __LINE__, __func__);
        }

        state.previousTickVelocityZ = entity->velocity.z;
        state.previousTickWheelGrounded = anyWheelGrounded;
        state.previousTickChassisContact = entity->lastContactedWorld;
    }

    static uint64_t sLastPerfTick = 0;
    const uint64_t nowTick =
        PhysicalEntitySystem::instance().simulationTick();
    if (nowTick - sLastPerfTick >= 60)
    {
        sLastPerfTick = nowTick;
        const double elapsedMs =
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started)
                .count();
        nlohmann::json fields;
        fields["vehicles"] = mVehicles.size();
        fields["awakeVehicles"] = awakeVehicles;
        fields["updateMs"] = elapsedMs;
        fields["physicsEntities"] =
            PhysicalEntitySystem::instance().entities().size();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.performance", "vehicle-performance",
            "sampled vehicle fixed-tick cost", nowTick, fields, __FILE__,
            __LINE__, __func__);
    }
}
