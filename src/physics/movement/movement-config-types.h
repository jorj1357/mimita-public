// 2026-12-27
/* purpose
* Owns MovementConfig and its tuning enums used by movement policy,
* runtime config, NPC difficulty, match roles, and movement validation.
* Keeps tuning vocabulary independent from movement state/contact types.
* Does NOT simulate movement, serialize packets, or own runtime Player state.
*/
#pragma once

#include <cstdint>

enum class MovementWalkMode : uint8_t {
    Override = 0,
    Accel = 1,
    Source = 2,
    // Instant WASD steering that never clears or folds the external impulse.
    // Melee uses this so knockback remains composable with player control.
    Compose = 3
};

enum class MovementJumpMode : uint8_t {
    // Legacy behavior: a jump replaces the current vertical velocity.
    Replace = 0,
    // Add the configured jump impulse to the current vertical velocity.
    Additive = 1
};

// Melee-selectable Space input policy. Press = existing immediate jump.
// HoldScaled = jump at minimum strength, then add upward boost while held.
enum class MovementJumpInputMode : uint8_t {
    Press = 0,
    HoldScaled = 1
};

enum class MovementSpeedCapMode : uint8_t {
    None = 0,
    Hard = 1,
    Soft = 2
};

enum class MovementSpeedLimitMode : uint8_t {
    // Post-tick clamp: velocity can momentarily exceed the limit from
    // impulse/dash/bhop but gets clamped back each tick.
    Clamp = 0,
    // Hard cap: acceleration never pushes past the limit. Velocity never
    // exceeds the limit at any point during the step.
    Fixed = 1
};

enum class StationaryCameraInputMode : uint8_t {
    Strict = 0,
    Steering = 1
};

enum class MovementImpulseFrictionMode : uint8_t {
    // Legacy: external impulse decays exponentially every tick via
    // external_impulse_decay and is independent of the movement controllers.
    Exponential = 0,
    // Source style: no exponential decay; the impulse carries through input and
    // is only bled by ground friction (stopspeed-based), like a real knockback.
    Source = 1
};

struct MovementConfig {
    uint32_t simulationHz = 60;
    float fixedDeltaSeconds = 1.0f / 60.0f;
    float maximumDeltaSeconds = 0.033f;

    MovementWalkMode walkMode = MovementWalkMode::Override;
    // Optional direct ground steering for Source movement.
    bool directGroundDirection = false;
    // Keep the legacy replacement behavior as the built-in fallback. Presets
    // can opt into additive jumps explicitly (the active Source preset does).
    MovementJumpMode jumpMode = MovementJumpMode::Replace;
    bool airControlEnabled = true;
    bool bunnyHopEnabled = false;
    bool autoBhopEnabled = true;

    bool preserveStraightSpeed = true;
    float minimumStrafeAngleDegrees = 0.0f;
    float maximumAccelerationPerTick = 0.0f;
    bool diagonalInputNormalization = true;

    bool speedCapEnabled = false;
    MovementSpeedCapMode maximumBhopSpeedMode = MovementSpeedCapMode::None;
    float accelerationFalloffNearCap = 0.0f;

    // Global speed limit: caps total horizontal speed regardless of movement
    // mode. Applied after ground/air step as a post-tick clamp, and also
    // during acceleration in Fixed mode.
    bool speedLimitEnabled = false;
    float speedLimit = 0.0f;
    MovementSpeedLimitMode speedLimitMode = MovementSpeedLimitMode::Clamp;
    float landingSpeedRetention = 0.0f;
    bool debugDrawEnabled = false;

    bool requireActiveWishRotation = true;
    StationaryCameraInputMode stationaryCameraInputMode =
        StationaryCameraInputMode::Strict;
    // Air steering responsiveness: how closely the airborne velocity tracks the
    // rotating wish reference (unitless multiplier on the per-tick wish
    // rotation; 1.0 = velocity curves exactly with the camera turn).
    float airSteeringResponse = 1.0f;
    float maximumSteeringDegreesPerSecond = 0.0f;
    float minimumCameraYawDeltaDegrees = 0.25f;
    float minimumWishRotationDegrees = 0.25f;
    float strafeAngularToleranceDegrees = 60.0f;
    float softCapStart = 0.0f;

    float groundSpeed = 0.0f;
    float airSpeed = 0.0f;
    float groundAcceleration = 0.0f;
    float groundDeceleration = 0.0f;
    float groundDirectionChangeResponse = 0.0f;
    float airAcceleration = 0.0f;
    float airMaxWishspeed = 0.0f;
    // Valve compatibility: cap wishspd for projection but use uncapped
    // wishspeed in the acceleration term (the historical Source behavior).
    bool sourceAirAccelerateBugCompatible = true;
    float airControl = 0.0f;
    // Scale on the residual air speed-gain term in Source mode. 0 = WASD in
    // the air only steers and never adds speed (pure strafing).
    float airSpeedGainMultiplier = 0.0f;
    // Master toggle for air input blending (directional vs Source accel).
    // false = pure Source PM_AirAccelerate, no blending.
    bool airInputBlendingEnabled = false;
    // 0..1 blend between directional air accel (WASD pushes toward maxSpeed)
    // and Source PM_AirAccelerate (wishspd projection cap). 0 = mouse movement
    // linearly scales Source-ness, 1 = any mouse movement = full Source.
    float airInputBlending = 0.0f;
    // Degrees/sec yaw threshold used to normalize mouse movement into a 0..1
    // factor for air_input_blending. Lower = more sensitive to small flicks.
    float airInputMouseThresholdDegrees = 2.0f;
    float stopspeed = 0.0f;
    float bunnyHopSpeedCap = 0.0f;
    float movementSpeedSizeExponent = 0.5f;
    float gravityZ = 0.0f;
    float maximumFallSpeed = 0.0f;

    // ── Source (CS/Quake PM_) movement model ─────────────────────────────
    // Single speed cap used for ground and air (Source sv_maxspeed). 0 = fall
    // back to groundSpeed. Scaled by sizeScale like groundSpeed.
    float sourceMaxSpeed = 0.0f;
    // Linear friction drop (Source sv_friction): drop = max(speed, stopspeed) * friction * dt.
    float sourceFriction = 0.0f;
    // Global surface-friction scalar multiplied into the friction drop (1.0 = normal).
    float surfaceFriction = 1.0f;
    // Landing snap: if downward velocity magnitude is within this epsilon, snap to 0.
    float velocityClipEpsilon = 0.01f;
    bool groundSnap = true;
    // 0..1 fraction of Source friction applied on the landing/autobhop tick.
    // 1.0 = full Source overspeed bleed, 0.0 = preserve overspeed through landings.
    float landingOverspeedBleed = 1.0f;
    // Dash boost protection window in Source mode (seconds).
    float dashGraceSeconds = 0.0f;
    // Friction scale applied to the dash boost while dashGraceTimer is active.
    float dashFrictionMultiplier = 1.0f;

    float jumpVerticalSpeed = 0.0f;
    float jumpHeightSizeExponent = 0.5f;
    float jumpBufferSeconds = 0.0f;
    float coyoteSeconds = 0.0f;
    int maximumAirJumps = 0;

    // Mode-owned sprint/stamina. Sprint ramps the ground speed target; stamina
    // drains only while sprinting and moving on the ground.
    bool sprintEnabled = false;
    float sprintSpeedMultiplier = 1.5f;
    float sprintRampUpSeconds = 0.35f;
    float sprintRampDownSeconds = 0.25f;
    float staminaCapacity = 100.0f;
    float staminaDrainPerSecond = 18.0f;
    float staminaRecoveryPerSecond = 12.0f;
    float staminaRecoveryDelaySeconds = 0.5f;
    float sprintExhaustedRecoverFraction = 0.25f;

    // Melee-selectable jump-input policy. `Press` keeps the existing immediate
    // behavior. `HoldScaled` starts the jump at `holdJumpMinMultiplier` strength
    // and adds upward velocity for up to `holdJumpChargeTicks` held server ticks
    // until `holdJumpMaxMultiplier`. This is a mode/profile policy, not a buffer
    // or cooldown.
    MovementJumpInputMode jumpInputMode = MovementJumpInputMode::Press;
    float holdJumpMinMultiplier = 1.0f;
    float holdJumpMaxMultiplier = 1.0f;
    int holdJumpChargeTicks = 10;

    // Master toggles for dash, down-dash, and freeze. When false the ability
    // is unavailable and presses are ignored (no event, no velocity change).
    bool dashEnabled = true;
    bool downDashEnabled = true;
    bool freezeEnabled = true;

    float groundDashImpulse = 0.0f;
    float airDashImpulse = 0.0f;
    float dashHorizontalImpulse = 0.0f;
    float downDashVerticalSpeed = 0.0f;
    float groundReturnVerticalSpeed = 0.0f;

    float freezeDurationSeconds = 0.0f;
    float freezeCurveExponent = 4.0f;
    float freezeDashMinimumPassThrough = 0.001f;

    float maximumExternalImpulseSpeed = 0.0f;
    // Divisor for incoming external impulse/knockback. 1 = unchanged,
    // 10 = one tenth strength, 0.1 = ten times strength.
    float externalImpulseResistanceMultiplier = 1.0f;
    float externalImpulseDecay = 0.0f;
    float externalImpulseSteerRate = 0.0f;
    float externalImpulseBrakeRate = 0.0f;
    // Source-style impulse shaping.
    MovementImpulseFrictionMode impulseFrictionMode =
        MovementImpulseFrictionMode::Exponential;
    // How long a fresh knockback is untouched before friction starts bleeding it.
    float impulseCarrySeconds = 0.0f;
    float groundFrictionAmount = 0.0f;
    float airFrictionAmount = 0.0f;
    float frictionSizeExponent = -0.5f;
    float almostZeroSpeed = 0.00001f;

    float walkableSlopeDot = 0.0f;
    float collisionSkin = 0.0f;
    float maximumStepHeight = 0.0f;
    float stableGroundGraceSeconds = 0.08f;
    float landingMinimumAirborneSeconds = 0.08f;
    float landingCooldownResetSeconds = 0.3f;
    // Melee-style held-down fast fall. Disabled outside profiles that opt in.
    bool fastFallEnabled = false;
    float fastFallAcceleration = 120.0f;
    float fastFallMaxSpeed = 90.0f;
};
