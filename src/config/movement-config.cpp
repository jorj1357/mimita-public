// 08 15 2026, 20 52
/* purpose
* Implements the movement tuning preset loader and hot-reload watcher.
* Reads config/movement.json for the preset name, then loads that preset from config/movement/.
* Resolves by the preset "name" field, falls back to the filename, then to built-in defaults.
* Applies JSON overrides on top of the current runtime base so missing keys keep current behavior.
* Does NOT run movement formulas, poll input, send packets, render, or decide authority.
* Does NOT own the shared movement kernel or replace physics/config.h constants.
*/

#include "config/movement-config.h"
#include "physics/collision-tuning.h"
#include "physics/movement/movement-legacy-tuning.h"
#include "physics/physics-config.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <utility>

#include <nlohmann/json.hpp>

#include "debug/debug-log.h"
#include "config/collision-config.h"

using json = nlohmann::json;

namespace {

std::filesystem::file_time_type getLastWrite(const std::string& path)
{
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(path, ec);
    return ec ? std::filesystem::file_time_type{} : time;
}

std::string fileNameOf(const std::string& path)
{
    return std::filesystem::path(path).filename().string();
}

bool parseWalkMode(const json& value, MovementWalkMode& out)
{
    if (!value.is_string())
        return false;

    const std::string mode = value.get<std::string>();
    if (mode == "mimita") {
        out = MovementWalkMode::Override;
        return true;
    }
    if (mode == "accel") {
        out = MovementWalkMode::Accel;
        return true;
    }
    if (mode == "source") {
        out = MovementWalkMode::Source;
        return true;
    }
    if (mode == "smash" || mode == "compose") {
        out = MovementWalkMode::Compose;
        return true;
    }
    return false;
}

bool parseJumpMode(const json& value, MovementJumpMode& out)
{
    if (!value.is_string())
        return false;

    const std::string mode = value.get<std::string>();
    if (mode == "replace") {
        out = MovementJumpMode::Replace;
        return true;
    }
    if (mode == "additive" || mode == "add") {
        out = MovementJumpMode::Additive;
        return true;
    }
    return false;
}

bool parseImpulseFrictionMode(const json& value, MovementImpulseFrictionMode& out)
{
    if (!value.is_string())
        return false;

    const std::string mode = value.get<std::string>();
    if (mode == "exponential") {
        out = MovementImpulseFrictionMode::Exponential;
        return true;
    }
    if (mode == "source") {
        out = MovementImpulseFrictionMode::Source;
        return true;
    }
    return false;
}

bool parseSpeedCapMode(const json& value, MovementSpeedCapMode& out)
{
    if (!value.is_string())
        return false;

    const std::string mode = value.get<std::string>();
    if (mode == "none") {
        out = MovementSpeedCapMode::None;
        return true;
    }
    if (mode == "hard") {
        out = MovementSpeedCapMode::Hard;
        return true;
    }
    if (mode == "soft") {
        out = MovementSpeedCapMode::Soft;
        return true;
    }
    return false;
}

bool parseSpeedLimitMode(const json& value, MovementSpeedLimitMode& out)
{
    if (!value.is_string())
        return false;

    const std::string mode = value.get<std::string>();
    if (mode == "clamp") {
        out = MovementSpeedLimitMode::Clamp;
        return true;
    }
    if (mode == "fixed") {
        out = MovementSpeedLimitMode::Fixed;
        return true;
    }
    return false;
}

bool parseStationaryCameraInputMode(const json& value,
                                    StationaryCameraInputMode& out)
{
    if (!value.is_string())
        return false;

    const std::string mode = value.get<std::string>();
    if (mode == "strict") {
        out = StationaryCameraInputMode::Strict;
        return true;
    }
    if (mode == "steering") {
        out = StationaryCameraInputMode::Steering;
        return true;
    }
    return false;
}

// Base used before JSON overrides. Mirrors the constants in src/physics/config.h.
MovementConfig defaultMovementConfig()
{
    MovementConfig config;
    config.simulationHz = 60;
    config.fixedDeltaSeconds = 1.0f / 60.0f;
    config.maximumDeltaSeconds = 0.033f;
    config.groundSpeed = PHYS.moveSpeed;
    config.airSpeed = AIR_SPEED;
    config.movementSpeedSizeExponent = 0.5f;
    config.sourceMaxSpeed = 0.0f;
    config.sourceFriction = 0.0f;
    config.surfaceFriction = 1.0f;
    config.velocityClipEpsilon = 0.01f;
    config.groundSnap = true;
    config.landingOverspeedBleed = 1.0f;
    config.dashGraceSeconds = 0.0f;
    config.dashFrictionMultiplier = 1.0f;
    config.gravityZ = PHYS.gravity;
    config.maximumFallSpeed = MAX_FALL_SPEED;
    config.jumpVerticalSpeed = PHYS.jumpStrength;
    config.jumpHeightSizeExponent = 0.5f;
    config.jumpBufferSeconds = JUMP_BUFFER_TIME;
    config.coyoteSeconds = COYOTE_JUMP_TIME;
    config.maximumAirJumps = AIR_JUMPS_MAX;
    config.groundDashImpulse = DASH_IMPULSE;
    config.airDashImpulse = AIR_DASH_IMPULSE;
    config.dashHorizontalImpulse = AIR_DASH_IMPULSE;
    config.downDashVerticalSpeed = DOWN_DASH_SPEED;
    config.groundReturnVerticalSpeed = GROUND_RETURN_SPEED;
    config.dashEnabled = true;
    config.downDashEnabled = true;
    config.freezeEnabled = true;
    config.freezeDurationSeconds = FREEZE_MAX_TIME;
    config.freezeCurveExponent = 4.0f;
    config.freezeDashMinimumPassThrough = 0.001f;
    config.maximumExternalImpulseSpeed = MAX_EXTERNAL_IMPULSE_SPEED;
    config.externalImpulseResistanceMultiplier = 1.0f;
    config.externalImpulseDecay = EXTERNAL_IMPULSE_DECAY;
    config.externalImpulseSteerRate = EXTERNAL_IMPULSE_STEER_RATE;
    config.externalImpulseBrakeRate = EXTERNAL_IMPULSE_BRAKE_RATE;
    config.impulseFrictionMode = MovementImpulseFrictionMode::Exponential;
    config.impulseCarrySeconds = 0.0f;
    config.groundFrictionAmount = GROUND_FRICTION_AMOUNT;
    config.airFrictionAmount = AIR_FRICTION_AMOUNT;
    config.frictionSizeExponent = -0.5f;
    config.almostZeroSpeed = ALMOST_ZERO;
    // 0 means "follow MAX_WALKABLE_SLOPE_DOT", which config/collision.json
    // owns and hot-reloads. Presets may still set a non-zero override.
    config.walkableSlopeDot = 0.0f;
    config.collisionSkin = CollisionConfig::instance().collisionSkin();
    config.maximumStepHeight = MAX_STEP_HEIGHT;
    config.stableGroundGraceSeconds = 0.08f;
    config.landingMinimumAirborneSeconds = 0.08f;
    config.landingCooldownResetSeconds = 0.3f;

    config.walkMode = MovementWalkMode::Override;
    config.airControlEnabled = true;
    config.bunnyHopEnabled = false;
    config.autoBhopEnabled = true;
    config.preserveStraightSpeed = true;
    config.minimumStrafeAngleDegrees = 0.0f;
    config.maximumAccelerationPerTick = 0.0f;
    config.diagonalInputNormalization = true;
    config.speedCapEnabled = false;
    config.maximumBhopSpeedMode = MovementSpeedCapMode::None;
    config.accelerationFalloffNearCap = 0.0f;
    config.landingSpeedRetention = 0.0f;
    config.debugDrawEnabled = false;
    config.requireActiveWishRotation = true;
    config.stationaryCameraInputMode = StationaryCameraInputMode::Strict;
    config.airSteeringResponse = 1.0f;
    config.maximumSteeringDegreesPerSecond = 0.0f;
    config.minimumCameraYawDeltaDegrees = 0.25f;
    config.minimumWishRotationDegrees = 0.25f;
    config.strafeAngularToleranceDegrees = 60.0f;
    config.softCapStart = 0.0f;
    config.groundAcceleration = 55.0f;
    config.groundDeceleration = 0.0f;
    config.groundDirectionChangeResponse = 0.0f;
    config.airAcceleration = 22.0f;
    config.airMaxWishspeed = 0.0f;
    config.sourceAirAccelerateBugCompatible = true;
    config.airControl = 0.0f;
    config.airSpeedGainMultiplier = 0.0f;
    config.airInputBlendingEnabled = false;
    config.airInputBlending = 0.0f;
    config.airInputMouseThresholdDegrees = 2.0f;
    config.stopspeed = 0.0f;
    config.bunnyHopSpeedCap = 0.0f;
    return config;
}

void applyPresetOverrides(const json& root, MovementConfig& config)
{
    if (root.contains("movement_mode") &&
        !parseWalkMode(root["movement_mode"], config.walkMode)) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Invalid movement_mode; expected \"mimita\", \"accel\", \"source\", or \"smash\".\n");
    }

    if (root.contains("jump_mode") &&
        !parseJumpMode(root["jump_mode"], config.jumpMode)) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Invalid jump_mode; expected \"replace\" or \"additive\".\n");
    }

    if (root.contains("air_strafing") && root["air_strafing"].is_boolean())
        config.airControlEnabled = root["air_strafing"].get<bool>();
    if (root.contains("bunny_hop") && root["bunny_hop"].is_boolean())
        config.bunnyHopEnabled = root["bunny_hop"].get<bool>();
    if (root.contains("auto_bhop_enabled") && root["auto_bhop_enabled"].is_boolean())
        config.autoBhopEnabled = root["auto_bhop_enabled"].get<bool>();
    if (root.contains("preserve_straight_speed") && root["preserve_straight_speed"].is_boolean())
        config.preserveStraightSpeed = root["preserve_straight_speed"].get<bool>();
    if (root.contains("diagonal_input_normalization") &&
        root["diagonal_input_normalization"].is_boolean())
        config.diagonalInputNormalization = root["diagonal_input_normalization"].get<bool>();
    if (root.contains("speed_cap_enabled") && root["speed_cap_enabled"].is_boolean())
        config.speedCapEnabled = root["speed_cap_enabled"].get<bool>();
    if (root.contains("debug_draw_enabled") && root["debug_draw_enabled"].is_boolean())
        config.debugDrawEnabled = root["debug_draw_enabled"].get<bool>();
    if (root.contains("maximum_bhop_speed_mode") &&
        !parseSpeedCapMode(root["maximum_bhop_speed_mode"], config.maximumBhopSpeedMode)) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Invalid maximum_bhop_speed_mode; "
            "expected \"none\", \"hard\", or \"soft\".\n");
    }
    if (root.contains("stationary_camera_input_mode") &&
        !parseStationaryCameraInputMode(root["stationary_camera_input_mode"],
                                        config.stationaryCameraInputMode)) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Invalid stationary_camera_input_mode; "
            "expected \"strict\" or \"steering\".\n");
    }

    const auto readBool = [&root](const char* key, bool& target) {
        if (root.contains(key) && root[key].is_boolean())
            target = root[key].get<bool>();
    };
    const auto readFloat = [&root](const char* key, float& target) {
        if (root.contains(key) && root[key].is_number())
            target = root[key].get<float>();
    };

    readBool("require_active_wish_rotation", config.requireActiveWishRotation);
    readBool("preserve_speed_when_not_strafing", config.preserveStraightSpeed);
    readBool("source_airaccelerate_bug_compatible",
             config.sourceAirAccelerateBugCompatible);
    readBool("normalize_diagonal_input", config.diagonalInputNormalization);

    readFloat("minimum_strafe_angle", config.minimumStrafeAngleDegrees);
    config.minimumStrafeAngleDegrees =
        std::clamp(config.minimumStrafeAngleDegrees, 0.0f, 90.0f);
    readFloat("maximum_acceleration_per_tick", config.maximumAccelerationPerTick);
    readFloat("maximum_speed_gain_per_tick", config.maximumAccelerationPerTick);
    readFloat("acceleration_falloff_near_cap", config.accelerationFalloffNearCap);
    config.accelerationFalloffNearCap =
        std::clamp(config.accelerationFalloffNearCap, 0.0f, 1.0f);
    readFloat("landing_speed_retention", config.landingSpeedRetention);
    config.landingSpeedRetention =
        std::clamp(config.landingSpeedRetention, 0.0f, 1.0f);

    readFloat("air_steering_response", config.airSteeringResponse);
    config.airSteeringResponse = std::max(0.0f, config.airSteeringResponse);
    readFloat("maximum_steering_degrees_per_second",
              config.maximumSteeringDegreesPerSecond);
    config.maximumSteeringDegreesPerSecond =
        std::max(0.0f, config.maximumSteeringDegreesPerSecond);
    readFloat("minimum_camera_yaw_delta_degrees",
              config.minimumCameraYawDeltaDegrees);
    config.minimumCameraYawDeltaDegrees =
        std::clamp(config.minimumCameraYawDeltaDegrees, 0.0f, 180.0f);
    readFloat("minimum_wish_rotation_degrees", config.minimumWishRotationDegrees);
    config.minimumWishRotationDegrees =
        std::clamp(config.minimumWishRotationDegrees, 0.0f, 180.0f);
    readFloat("strafe_angular_tolerance_degrees",
              config.strafeAngularToleranceDegrees);
    config.strafeAngularToleranceDegrees =
        std::clamp(config.strafeAngularToleranceDegrees, 0.0f, 90.0f);
    readFloat("soft_cap_start", config.softCapStart);
    config.softCapStart = std::max(0.0f, config.softCapStart);

    readFloat("ground_speed", config.groundSpeed);
    readFloat("air_speed", config.airSpeed);
    readFloat("ground_acceleration", config.groundAcceleration);
    readFloat("ground_deceleration", config.groundDeceleration);
    readFloat("ground_direction_change_response",
              config.groundDirectionChangeResponse);
    readFloat("air_acceleration", config.airAcceleration);
    readFloat("air_speed_gain_acceleration", config.airAcceleration);
    readFloat("air_max_wishspeed", config.airMaxWishspeed);
    readFloat("air_wish_speed", config.airMaxWishspeed);
    readFloat("air_control", config.airControl);
    readFloat("air_speed_gain_multiplier", config.airSpeedGainMultiplier);
    config.airSpeedGainMultiplier = std::max(0.0f, config.airSpeedGainMultiplier);
    readBool("air_input_blending_enabled", config.airInputBlendingEnabled);
    readFloat("air_input_blending", config.airInputBlending);
    config.airInputBlending = std::clamp(config.airInputBlending, 0.0f, 1.0f);
    readFloat("air_input_mouse_threshold_degrees", config.airInputMouseThresholdDegrees);
    config.airInputMouseThresholdDegrees =
        std::max(0.1f, config.airInputMouseThresholdDegrees);
    readFloat("stopspeed", config.stopspeed);
    readFloat("stop_speed", config.stopspeed);
    readFloat("bhop_speed_cap", config.bunnyHopSpeedCap);
    readFloat("speed_cap", config.bunnyHopSpeedCap);
    readFloat("gravity", config.gravityZ);
    readFloat("max_fall_speed", config.maximumFallSpeed);
    readFloat("jump_strength", config.jumpVerticalSpeed);
    readFloat("jump_velocity", config.jumpVerticalSpeed);
    readFloat("jump_buffer_time", config.jumpBufferSeconds);
    readFloat("coyote_time", config.coyoteSeconds);

    // Melee-selectable jump input policy.
    if (root.contains("jump_input_mode") && root["jump_input_mode"].is_string()) {
        std::string mode = root["jump_input_mode"].get<std::string>();
        std::transform(mode.begin(), mode.end(), mode.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        config.jumpInputMode =
            (mode == "hold_scaled" || mode == "hold" || mode == "scaled")
                ? MovementJumpInputMode::HoldScaled
                : MovementJumpInputMode::Press;
    }
    readFloat("hold_jump_min_multiplier", config.holdJumpMinMultiplier);
    config.holdJumpMinMultiplier = std::max(0.0f, config.holdJumpMinMultiplier);
    readFloat("hold_jump_max_multiplier", config.holdJumpMaxMultiplier);
    config.holdJumpMaxMultiplier =
        std::max(config.holdJumpMinMultiplier, config.holdJumpMaxMultiplier);
    if (root.contains("hold_jump_charge_ticks") &&
        root["hold_jump_charge_ticks"].is_number_integer())
        config.holdJumpChargeTicks =
            std::clamp(root["hold_jump_charge_ticks"].get<int>(), 1, 60);
    readFloat("ground_friction", config.groundFrictionAmount);
    readFloat("air_friction", config.airFrictionAmount);
    readFloat("stable_ground_grace_seconds", config.stableGroundGraceSeconds);
    config.stableGroundGraceSeconds =
        std::clamp(config.stableGroundGraceSeconds, 0.0f, 1.0f);
    readBool("fast_fall_enabled", config.fastFallEnabled);
    readFloat("fast_fall_acceleration", config.fastFallAcceleration);
    config.fastFallAcceleration = std::max(0.0f, config.fastFallAcceleration);
    readFloat("fast_fall_max_speed", config.fastFallMaxSpeed);
    config.fastFallMaxSpeed = std::max(0.0f, config.fastFallMaxSpeed);
    readFloat("external_impulse_decay", config.externalImpulseDecay);
    readFloat("max_external_impulse_speed", config.maximumExternalImpulseSpeed);
    readFloat("external_impulse_max_speed", config.maximumExternalImpulseSpeed);
    readFloat("external_impulse_resistance_multiplier",
              config.externalImpulseResistanceMultiplier);
    config.externalImpulseResistanceMultiplier = std::max(
        0.0001f, config.externalImpulseResistanceMultiplier);
    readFloat("ground_dash_impulse", config.groundDashImpulse);
    readFloat("air_dash_impulse", config.airDashImpulse);
    readFloat("down_dash_speed", config.downDashVerticalSpeed);
    readBool("dash_enabled", config.dashEnabled);
    readBool("down_dash_enabled", config.downDashEnabled);
    readBool("freeze_enabled", config.freezeEnabled);

    // ── Source (CS/Quake PM_) model ──────────────────────────────────────
    readFloat("max_speed", config.sourceMaxSpeed);
    readFloat("friction", config.sourceFriction);
    readFloat("surface_friction", config.surfaceFriction);
    config.surfaceFriction = std::max(0.0f, config.surfaceFriction);
    readFloat("velocity_clip_epsilon", config.velocityClipEpsilon);
    config.velocityClipEpsilon = std::max(0.0f, config.velocityClipEpsilon);
    readBool("ground_snap", config.groundSnap);
    readFloat("landing_overspeed_bleed", config.landingOverspeedBleed);
    config.landingOverspeedBleed =
        std::clamp(config.landingOverspeedBleed, 0.0f, 1.0f);
    readFloat("dash_grace_seconds", config.dashGraceSeconds);
    config.dashGraceSeconds = std::max(0.0f, config.dashGraceSeconds);
    readFloat("dash_friction_multiplier", config.dashFrictionMultiplier);
    config.dashFrictionMultiplier = std::max(0.0f, config.dashFrictionMultiplier);
    readFloat("impulse_carry_seconds", config.impulseCarrySeconds);
    config.impulseCarrySeconds = std::max(0.0f, config.impulseCarrySeconds);
    if (root.contains("impulse_friction_mode") &&
        !parseImpulseFrictionMode(root["impulse_friction_mode"],
                                  config.impulseFrictionMode)) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Invalid impulse_friction_mode; "
            "expected \"exponential\" or \"source\".\n");
    }

    // ── Global speed limit ──────────────────────────────────────────────
    readBool("speed_limit_enabled", config.speedLimitEnabled);
    readFloat("speed_limit", config.speedLimit);
    config.speedLimit = std::max(0.0f, config.speedLimit);
    if (root.contains("speed_limit_mode") &&
        !parseSpeedLimitMode(root["speed_limit_mode"], config.speedLimitMode)) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Invalid speed_limit_mode; "
            "expected \"clamp\" or \"fixed\".\n");
    }

    if (root.contains("max_air_jumps") && root["max_air_jumps"].is_number())
        config.maximumAirJumps = std::max(0, root["max_air_jumps"].get<int>());

    readBool("sprint_enabled", config.sprintEnabled);
    readFloat("sprint_speed_multiplier", config.sprintSpeedMultiplier);
    config.sprintSpeedMultiplier = std::clamp(config.sprintSpeedMultiplier, 1.0f, 4.0f);
    readFloat("sprint_ramp_up_seconds", config.sprintRampUpSeconds);
    readFloat("sprint_ramp_down_seconds", config.sprintRampDownSeconds);
    config.sprintRampUpSeconds = std::clamp(config.sprintRampUpSeconds, 0.01f, 5.0f);
    config.sprintRampDownSeconds = std::clamp(config.sprintRampDownSeconds, 0.01f, 5.0f);
    readFloat("stamina_capacity", config.staminaCapacity);
    readFloat("stamina_drain_per_second", config.staminaDrainPerSecond);
    readFloat("stamina_recovery_per_second", config.staminaRecoveryPerSecond);
    readFloat("stamina_recovery_delay_seconds", config.staminaRecoveryDelaySeconds);
    readFloat("sprint_exhausted_recover_fraction", config.sprintExhaustedRecoverFraction);
    config.staminaCapacity = std::clamp(config.staminaCapacity, 1.0f, 1000.0f);
    config.staminaDrainPerSecond = std::max(0.0f, config.staminaDrainPerSecond);
    config.staminaRecoveryPerSecond = std::max(0.0f, config.staminaRecoveryPerSecond);
    config.staminaRecoveryDelaySeconds = std::clamp(
        config.staminaRecoveryDelaySeconds, 0.0f, 10.0f);
    config.sprintExhaustedRecoverFraction = std::clamp(
        config.sprintExhaustedRecoverFraction, 0.01f, 1.0f);
}

// Parses a preset file into `out` without touching any global state.
// Returns false (and leaves `out` untouched) on any failure.
bool parsePresetFileInto(const std::string& path, MovementConfig& out)
{
    std::ifstream file(path);
    if (!file.is_open()) {
        Debug::warn(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Could not open preset file %s\n", path.c_str());
        return false;
    }

    json root;
    try {
        root = json::parse(file, nullptr, true, true);
    } catch (const json::parse_error& e) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Parse error in %s: %s. Keeping previous settings.\n",
            path.c_str(), e.what());
        return false;
    } catch (const std::exception& e) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Error loading %s: %s. Keeping previous settings.\n",
            path.c_str(), e.what());
        return false;
    }

    if (!root.is_object()) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Preset file %s is not a JSON object. Keeping previous settings.\n",
            path.c_str());
        return false;
    }

    MovementConfig next = defaultMovementConfig();
    applyPresetOverrides(root, next);
    out = next;
    return true;
}

} // namespace

MovementJsonConfig& MovementJsonConfig::instance()
{
    static MovementJsonConfig config;
    return config;
}

void MovementJsonConfig::applyRuntimeConfig(const MovementConfig& config,
                                            const std::string& presetName)
{
    mConfig = config;
    mActivePreset = presetName;
}

MovementJsonConfig::MovementJsonConfig()
{
    mConfig = defaultMovementConfig();
}

std::string MovementJsonConfig::resolvePresetPath(const std::string& preset) const
{
    // Prefer matching by the preset's "name" field inside each config/movement/*.json file.
    std::error_code ec;
    if (std::filesystem::is_directory(mPresetDir, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(mPresetDir, ec)) {
            if (!entry.is_regular_file() ||
                entry.path().extension().string() != ".json")
                continue;

            json root;
            std::ifstream file(entry.path().string());
            if (!file.is_open())
                continue;
            try {
                root = json::parse(file, nullptr, true, true);
            } catch (const json::parse_error&) {
                continue;
            }
            if (root.is_object() && root.contains("name") &&
                root["name"].is_string() &&
                root["name"].get<std::string>() == preset) {
                return entry.path().string();
            }
        }
    }

    // Fall back to a deterministic filename: config/movement/movement-<preset>.json
    const std::string byFile = mPresetDir + "/movement-" + preset + ".json";
    if (std::filesystem::exists(byFile, ec))
        return byFile;

    return "";
}

bool MovementJsonConfig::loadPresetFile(const std::string& path,
                                        const std::string& preset)
{
    MovementConfig next;
    if (!parsePresetFileInto(path, next))
        return false;

    mConfig = next;
    mActivePreset = preset;
    mActivePresetPath = path;
    mPresetWrite = getLastWrite(path);

    Debug::warn(Debug::Category::Physics,
        "[MOVEMENT CONFIG] Active preset: %s (%s) mode=%s air_strafing=%d bhop=%d\n",
        mActivePreset.c_str(), fileNameOf(path).c_str(),
        mConfig.walkMode == MovementWalkMode::Accel ? "accel" :
        mConfig.walkMode == MovementWalkMode::Source ? "source" :
        mConfig.walkMode == MovementWalkMode::Compose ? "smash" : "mimita",
        (int)mConfig.airControlEnabled, (int)mConfig.bunnyHopEnabled);
    Debug::warn(Debug::Category::Physics,
        "[MOVEMENT CONFIG] ground_speed=%.1f air_speed=%.1f ground_accel=%.1f air_accel=%.1f "
        "gravity=%.1f jump=%.1f\n",
        mConfig.groundSpeed, mConfig.airSpeed,
        mConfig.groundAcceleration, mConfig.airAcceleration,
        mConfig.gravityZ, mConfig.jumpVerticalSpeed);
    return true;
}

bool MovementJsonConfig::loadPresetInto(const std::string& preset,
                                        MovementConfig& out,
                                        std::string* outPath)
{
    const std::string resolved = resolvePresetPath(preset);
    if (resolved.empty()) {
        Debug::warn(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Unknown preset '%s' for secondary use; not changing it.\n",
            preset.c_str());
        return false;
    }

    MovementConfig next;
    if (!parsePresetFileInto(resolved, next))
        return false;

    out = next;
    if (outPath)
        *outPath = resolved;
    return true;
}

bool MovementJsonConfig::loadPresetByName(const std::string& preset)
{
    const std::string resolved = resolvePresetPath(preset);
    if (resolved.empty()) {
        if (preset == "default") {
            mConfig = defaultMovementConfig();
            mActivePreset = "default";
            mActivePresetPath.clear();
            mPresetWrite = {};
            Debug::warn(Debug::Category::Physics,
                "[MOVEMENT CONFIG] No preset 'default' found; using built-in defaults.\n");
            return false;
        }
        Debug::warn(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Unknown preset '%s'; falling back to 'default'.\n",
            preset.c_str());
        return loadPresetByName("default");
    }
    return loadPresetFile(resolved, preset);
}

bool MovementJsonConfig::load(const std::string& path)
{
    if (mSelectorPath != path) {
        mSelectorPath = path;
        mWatchLogged = false;
    }

    if (!mWatchLogged) {
        Debug::warn(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Watching: %s\n", mSelectorPath.c_str());
        mWatchLogged = true;
    }

    mSelectorWrite = getLastWrite(mSelectorPath);

    json selector;
    {
        std::ifstream file(mSelectorPath);
        if (file.is_open()) {
            try {
                selector = json::parse(file, nullptr, true, true);
            } catch (const json::parse_error& e) {
                Debug::error(Debug::Category::Physics,
                    "[MOVEMENT CONFIG] Parse error in %s: %s. Using built-in defaults.\n",
                    mSelectorPath.c_str(), e.what());
            } catch (const std::exception& e) {
                Debug::error(Debug::Category::Physics,
                    "[MOVEMENT CONFIG] Error loading %s: %s. Using built-in defaults.\n",
                    mSelectorPath.c_str(), e.what());
            }
        }
    }

    std::string preset = "default";
    if (selector.is_object() && selector.contains("preset") &&
        selector["preset"].is_string()) {
        preset = selector["preset"].get<std::string>();
    }

    return loadPresetByName(preset);
}

bool MovementJsonConfig::savePresetSelection(const std::string& preset)
{
    std::ofstream file(mSelectorPath);
    if (!file.is_open()) {
        Debug::error(Debug::Category::Physics,
            "[MOVEMENT CONFIG] Could not write selector %s\n", mSelectorPath.c_str());
        return false;
    }
    file << "{\n    \"comment\": \"Selects the active movement preset from config/movement/.\",\n";
    file << "    \"preset\": \"" << preset << "\"\n}\n";
    file.close();
    return load(mSelectorPath);
}

bool MovementJsonConfig::pollReload()
{
    const auto selectorWrite = getLastWrite(mSelectorPath);
    const auto presetWrite =
        mActivePresetPath.empty() ? std::filesystem::file_time_type{}
                                  : getLastWrite(mActivePresetPath);

    if (selectorWrite == std::filesystem::file_time_type{} &&
        presetWrite == std::filesystem::file_time_type{}) {
        return false;
    }
    if (selectorWrite == mSelectorWrite && presetWrite == mPresetWrite)
        return false;

    Debug::warn(Debug::Category::Physics,
        "[MOVEMENT CONFIG] Detected change; reloading.\n");
    return load(mSelectorPath);
}

std::vector<std::string> MovementJsonConfig::availablePresets() const
{
    std::vector<std::string> presets;
    std::error_code ec;
    if (!std::filesystem::is_directory(mPresetDir, ec))
        return presets;

    for (const auto& entry : std::filesystem::directory_iterator(mPresetDir, ec)) {
        if (!entry.is_regular_file() ||
            entry.path().extension().string() != ".json")
            continue;

        json root;
        std::ifstream file(entry.path().string());
        if (!file.is_open())
            continue;
        try {
            root = json::parse(file, nullptr, true, true);
        } catch (const json::parse_error&) {
            continue;
        }

        if (root.is_object() && root.contains("name") && root["name"].is_string()) {
            presets.push_back(root["name"].get<std::string>());
        } else {
            std::string stem = entry.path().stem().string();
            const std::string prefix = "movement-";
            if (stem.rfind(prefix, 0) == 0)
                stem = stem.substr(prefix.size());
            presets.push_back(stem);
        }
    }
    std::sort(presets.begin(), presets.end());
    return presets;
}
