// 08 15 2026, 20 52
/* purpose
* Implements the shared movement kernel, pure formula helpers, and contact reset consumer.
* Preserves local collision boundaries by splitting pre and post collision phases.
* Reuses one formula for walking, gravity, jump, impulse, dash, down dash, freeze, and touch reset.
* Does NOT perform collision sweeps, packet handling, rendering, audio, or authority decisions.
* Does NOT generate collision facts, migrate networking, or own server prediction history.
* Does NOT own presentation state or mutate Player directly.
*/

#include "physics/movement/movement-step.h"
#include "physics/collision-tuning.h"
#include "debug/structured-log.h"
#include "motion/motion-policy.h"
#include "gamemode/map-config.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr float kDeveloperFlightBaseSpeed = 5.0f;
constexpr float kDeveloperFlightMaximumSpeed = 9999.0f;
constexpr float kDeveloperFlightFastMultiplier = 3.0f;

float positiveOrDefault(float value, float fallback)
{
    return value > 0.0f ? value : fallback;
}

float expDecay(float amount, float dt)
{
    return std::exp(-amount * dt);
}

// Shortest signed angular difference in degrees, in [-180, 180).
float wrapSignedDegrees(float value)
{
    value = std::fmod(value + 180.0f, 360.0f);
    if (value < 0.0f)
        value += 360.0f;
    return value - 180.0f;
}

float shortestSignedAngleDegrees(float from, float to)
{
    return wrapSignedDegrees(to - from);
}

void applyJumpVerticalVelocity(MovementState& state,
                               const MovementConfig& config)
{
    const float baseVelocity =
        movementScaledJumpVelocity(config, state.sizeScale);
    float jumpVelocity = baseVelocity;
    if (config.jumpInputMode == MovementJumpInputMode::HoldScaled) {
        // Start at minimum strength; the boost is added while Space stays held.
        jumpVelocity = baseVelocity * std::max(0.0f, config.holdJumpMinMultiplier);
        state.jump.holdJumpActive = true;
        state.jump.holdJumpTicksHeld = 0;
        state.jump.holdJumpBaseVelocity = baseVelocity;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "movement.jump.hold_scaled_start", "local",
            "hold-scaled jump started at minimum strength", 0,
            {{"base_velocity", baseVelocity},
             {"min_multiplier", config.holdJumpMinMultiplier},
             {"start_velocity_z", jumpVelocity},
             {"charge_ticks", config.holdJumpChargeTicks}});
    }
    if (config.jumpMode == MovementJumpMode::Additive)
        state.baseVelocity.z += jumpVelocity;
    else
        state.baseVelocity.z = jumpVelocity;
}

// Adds the hold-scaled jump boost for held ticks within the charge window.
// Runs every tick; does nothing unless a hold-scaled jump is active and held.
void applyHoldScaledJumpBoost(MovementState& state,
                              const MovementCommand& command,
                              const MovementConfig& config)
{
    if (!state.jump.holdJumpActive)
        return;
    if (!command.jumpHeld) {
        state.jump.holdJumpActive = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "movement.jump.hold_scaled_end", "local",
            "hold-scaled jump boost ended on release", 0,
            {{"ticks_held", state.jump.holdJumpTicksHeld},
             {"velocity_z", state.baseVelocity.z}});
        return;
    }
    const int chargeTicks = std::max(1, config.holdJumpChargeTicks);
    if (state.jump.holdJumpTicksHeld >= chargeTicks) {
        state.jump.holdJumpActive = false;
        return;
    }
    const float minMultiplier = std::max(0.0f, config.holdJumpMinMultiplier);
    const float maxMultiplier = std::max(minMultiplier, config.holdJumpMaxMultiplier);
    const float perTick =
        (maxMultiplier - minMultiplier) * state.jump.holdJumpBaseVelocity /
        (float)chargeTicks;
    state.baseVelocity.z += perTick;
    ++state.jump.holdJumpTicksHeld;
    if (state.jump.holdJumpTicksHeld >= chargeTicks) {
        state.jump.holdJumpActive = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "movement.jump.hold_scaled_end", "local",
            "hold-scaled jump boost reached maximum", 0,
            {{"ticks_held", state.jump.holdJumpTicksHeld},
             {"velocity_z", state.baseVelocity.z},
             {"max_multiplier", maxMultiplier}});
    }
}

float signedAngleDegrees(glm::vec2 a, glm::vec2 b)
{
    a = movementNormalizeDirectionOrZero(a);
    b = movementNormalizeDirectionOrZero(b);
    const float dot = glm::clamp(glm::dot(a, b), -1.0f, 1.0f);
    const float angle = std::acos(dot);
    const float cross = a.x * b.y - a.y * b.x;
    return (cross >= 0.0f ? 1.0f : -1.0f) * glm::degrees(angle);
}

float cross2D(glm::vec2 a, glm::vec2 b)
{
    return a.x * b.y - a.y * b.x;
}

// Returns vec capped to maxLength (direction preserved).
glm::vec2 clampVecLength(glm::vec2 v, float maxLength)
{
    const float len = glm::length(v);
    if (len <= maxLength || len <= 0.0001f)
        return v;
    return v * (maxLength / len);
}

// Rotates unit vector a toward unit vector b by at most maxAngleRadians.
glm::vec2 rotateToward(glm::vec2 a, glm::vec2 b, float maxAngleRadians)
{
    a = glm::normalize(a);
    b = glm::normalize(b);
    const float dot = glm::clamp(glm::dot(a, b), -1.0f, 1.0f);
    const float angle = std::acos(dot);
    if (angle <= 1e-5f || angle <= maxAngleRadians)
        return b;
    const glm::vec2 perp = glm::normalize(b - a * dot);
    return a * std::cos(maxAngleRadians) + perp * std::sin(maxAngleRadians);
}

enum class AirStrafeRejection : uint8_t {
    None,
    Grounded,
    NoInput,
    CameraStationary,
    WishStationary,
    WrongTurnRelationship,
    BelowAngularTolerance,
    AtSpeedCap,
    FeatureDisabled
};

struct AirStrafeEvaluation {
    bool hasInput = false;
    bool cameraIsTurning = false;
    bool wishIsRotating = false;
    bool inputMatchesTurn = false;
    bool withinTolerance = true;
    bool validSteering = false;
    bool validSpeedGain = false;
    AirStrafeRejection rejection = AirStrafeRejection::None;
    float cameraYawDelta = 0.0f;
    float wishAngleDelta = 0.0f;
    // Signed wish-direction rotation this tick (0 on a fresh key press), used
    // as the steering scale: the mouse rotates the wish reference and the
    // velocity curves around it.
    float steerRotationDegrees = 0.0f;
    int turnSign = 0;
    int side = 0;
};

AirStrafeEvaluation evaluateAirStrafe(const MovementState& state,
                                      const MovementCommand& command,
                                      const MovementConfig& config)
{
    AirStrafeEvaluation ev;
    ev.hasInput = movementHasMoveInput(command.moveAxes);
    if (!ev.hasInput) {
        ev.rejection = AirStrafeRejection::NoInput;
        return ev;
    }

    ev.cameraYawDelta =
        shortestSignedAngleDegrees(state.previousYaw, command.lookYaw);
    ev.cameraIsTurning =
        std::fabs(ev.cameraYawDelta) >= config.minimumCameraYawDeltaDegrees;

    // Wish rotation requires a previous wish: a fresh key press is not a turn.
    const bool hadPrevInput = movementHasMoveInput(state.previousMoveAxes);
    const glm::vec2 prevWish =
        hadPrevInput ? movementNormalizeDirectionOrZero(state.previousMoveAxes)
                     : glm::vec2(0.0f);
    const glm::vec2 curWish = movementNormalizeDirectionOrZero(command.moveAxes);
    ev.wishAngleDelta = signedAngleDegrees(prevWish, curWish);
    ev.steerRotationDegrees = hadPrevInput ? ev.wishAngleDelta : 0.0f;
    ev.wishIsRotating =
        hadPrevInput &&
        std::fabs(ev.wishAngleDelta) >= config.minimumWishRotationDegrees;

    const glm::vec2 vel(state.baseVelocity.x, state.baseVelocity.y);
    const float speed = glm::length(vel);
    if (speed > 1e-4f) {
        const glm::vec2 velDir = vel / speed;
        ev.side = cross2D(velDir, curWish) > 0.0f ? 1 : (cross2D(velDir, curWish) < 0.0f ? -1 : 0);
        const float maxDot = std::sin(glm::radians(config.strafeAngularToleranceDegrees));
        ev.withinTolerance = std::fabs(glm::dot(velDir, curWish)) <= maxDot;
    }
    ev.turnSign = ev.cameraYawDelta > 0.0f ? 1 : (ev.cameraYawDelta < 0.0f ? -1 : 0);
    ev.inputMatchesTurn =
        ev.side != 0 && ev.turnSign != 0 && ev.side == ev.turnSign;

    // Speed-gain rule: any movement key + camera turn = eligible. Per-key,
    // turn-direction, and angular-tolerance discrimination are kept as debug
    // metrics only (inputMatchesTurn / withinTolerance / wishIsRotating).
    if (!ev.cameraIsTurning)
        ev.rejection = AirStrafeRejection::CameraStationary;

    ev.validSpeedGain = ev.hasInput && ev.cameraIsTurning;

    if (config.stationaryCameraInputMode == StationaryCameraInputMode::Strict)
        ev.validSteering = ev.cameraIsTurning;
    else
        ev.validSteering = ev.hasInput;
    return ev;
}

float airSoftCapMultiplier(float totalSpeed, const MovementConfig& config)
{
    if (!config.speedCapEnabled || config.bunnyHopSpeedCap <= 0.0f ||
        config.maximumBhopSpeedMode != MovementSpeedCapMode::Soft)
        return 1.0f;
    const float start = config.softCapStart > 0.0f
        ? config.softCapStart
        : config.bunnyHopSpeedCap * 0.6f;
    if (totalSpeed <= start)
        return 1.0f;
    if (totalSpeed >= config.bunnyHopSpeedCap)
        return 0.0f;
    const float t = (totalSpeed - start) / (config.bunnyHopSpeedCap - start);
    return 1.0f - t;
}

// Grounded: converge the player-controlled horizontal velocity toward the
// desired camera-relative velocity vector (no additive per-key forces).
void applyGroundControl(MovementState& state,
                        const glm::vec2& wish,
                        const MovementConfig& config,
                        float dt)
{
    glm::vec2 vel(state.baseVelocity.x, state.baseVelocity.y);
    const bool hasInput = movementHasMoveInput(wish);
    const glm::vec2 desired =
        hasInput ? movementNormalizeDirectionOrZero(wish) *
                       movementScaledGroundSpeed(config, state.sizeScale)
                 : glm::vec2(0.0f);

    // Preserve bhop momentum on the landing tick: if the player is about to
    // auto-jump, the ground controller must not trim the airborne speed.
    if (state.jump.jumpIntentTimerSeconds > 0.0f)
        return;

    const glm::vec2 delta = desired - vel;
    const float speed = glm::length(vel);
    const float desiredSpeed = glm::length(desired);

    float rate;
    const float angle = (speed > 1e-4f)
        ? glm::degrees(std::acos(glm::clamp(glm::dot(vel / speed,
              desiredSpeed > 1e-4f ? desired / desiredSpeed : glm::vec2(0.0f)),
              -1.0f, 1.0f)))
        : 0.0f;
    if (!hasInput) {
        rate = config.groundFrictionAmount;
    } else if (angle > 60.0f) {
        rate = config.groundDirectionChangeResponse;
    } else if (desiredSpeed > speed) {
        rate = config.groundAcceleration;
    } else {
        rate = config.groundDeceleration;
    }

    const float stepMax = std::max(rate * dt, 0.0f);
    vel += clampVecLength(delta, stepMax);
    state.baseVelocity.x = vel.x;
    state.baseVelocity.y = vel.y;
}

// Airborne, speed-preserving steering toward the wish direction.
void applyAirSteering(MovementState& state,
                      const glm::vec2& wishDir,
                      const MovementConfig& config,
                      float dt,
                      const AirStrafeEvaluation& ev)
{
    if (!ev.validSteering)
        return;
    glm::vec2 vel(state.baseVelocity.x, state.baseVelocity.y);
    const float speed = glm::length(vel);
    if (speed <= 1e-4f)
        return; // never create velocity from zero

    // Pole-like steering: the movement key selects the camera-relative wish
    // reference; the mouse rotates it. The velocity curves around that
    // reference by a fraction of the wish-direction rotation this tick.
    const float wishRot = std::fabs(ev.steerRotationDegrees);
    if (wishRot <= 1e-3f)
        return;
    float maxRotate = glm::radians(config.airSteeringResponse * wishRot);
    if (config.maximumSteeringDegreesPerSecond > 0.0f)
        maxRotate = std::min(maxRotate,
            glm::radians(config.maximumSteeringDegreesPerSecond) * dt);
    if (maxRotate <= 0.0f)
        return;
    const glm::vec2 steered = rotateToward(vel / speed, wishDir, maxRotate);
    state.baseVelocity.x = steered.x * speed;
    state.baseVelocity.y = steered.y * speed;
}

// Airborne speed gain, only for a valid strafe.
void applyAirSpeedGain(MovementState& state,
                       const glm::vec2& wishDir,
                       const MovementConfig& config,
                       float dt,
                       const AirStrafeEvaluation& ev,
                       float inputMagnitude)
{
    if (!ev.validSpeedGain)
        return;

    glm::vec2 vel(state.baseVelocity.x, state.baseVelocity.y);
    const float totalSpeed = glm::length(vel);

    float wishSpeed = config.airMaxWishspeed > 0.0f
        ? config.airMaxWishspeed
        : movementScaledAirSpeed(config, state.sizeScale);
    wishSpeed *= std::min(inputMagnitude, 1.0f);

    const float currentSpeedAlongWish = glm::dot(vel, wishDir);
    const float remaining = wishSpeed - currentSpeedAlongWish;
    if (remaining > 0.0f) {
        float gain = std::min(remaining, config.airAcceleration * wishSpeed * dt);
        if (config.maximumAccelerationPerTick > 0.0f)
            gain = std::min(gain, config.maximumAccelerationPerTick);
        gain *= airSoftCapMultiplier(totalSpeed, config);
        vel += wishDir * gain;
    }

    // Hard cap: clamp only the player-controlled bhop component.
    if (config.speedCapEnabled &&
        config.maximumBhopSpeedMode == MovementSpeedCapMode::Hard &&
        config.bunnyHopSpeedCap > 0.0f) {
        const float planar = glm::length(vel);
        if (planar > config.bunnyHopSpeedCap && planar > 0.0f)
            vel *= config.bunnyHopSpeedCap / planar;
    }

    state.baseVelocity.x = vel.x;
    state.baseVelocity.y = vel.y;
}

void resetBasicOneTickState(MovementState& state)
{
    state.jump.didGroundJump = false;
    state.jump.didAirJump = false;
    state.ground.didLand = false;
    state.dash.didDash = false;
    state.downDash.didDownDash = false;
    state.freeze.didFreeze = false;
}

void applyBasicFrictionOverrideRecovery(MovementState& state,
                                        const MovementCommand& command)
{    if (state.dash.frictionOverride >= 1.0f || state.dash.didDash)
        return;

    const bool inputDetected =
        command.movementDirectionFreshPressed ||
        command.dashPressed ||
        command.freezeHeld ||
        command.downDashPressed;
    const bool abilityUsed = state.downDash.didDownDash || state.freeze.didFreeze;
    if (!inputDetected && !abilityUsed)
        return;

    state.dash.frictionOverride = 1.0f;
    state.dash.tickPerfectDash = false;
}

void applyBasicLandingTimers(MovementState& state,
                             const MovementConfig& config,
                             bool previousStableOnGround,
                             float previousAirborneSeconds,
                             float impactSpeed,
                             float fixedDt,
                             MovementStepEvents& events)
{
    if (state.ground.stableOnGround)
        state.ground.airborneTimerSeconds = 0.0f;
    else
        state.ground.airborneTimerSeconds += fixedDt;

    state.ground.landingCooldownSeconds =
        std::max(0.0f, state.ground.landingCooldownSeconds - fixedDt);

    const bool stableLanding =
        !previousStableOnGround && state.ground.stableOnGround;
    if (stableLanding &&
        previousAirborneSeconds > config.landingMinimumAirborneSeconds &&
        state.ground.landingCooldownSeconds <= 0.0f) {
        state.ground.didLand = true;
        state.ground.landingAirborneDurationSeconds = previousAirborneSeconds;
        state.ground.landingImpactSpeed = std::max(0.0f, impactSpeed);
        state.ground.landingCooldownSeconds = config.landingCooldownResetSeconds;
        events.didLand = true;
    }

    state.ground.wasOnGround = state.ground.stableOnGround;
}

uint8_t saturatingAddContactCount(uint8_t value, uint16_t add)
{
    const uint16_t next = static_cast<uint16_t>(value) + add;
    return static_cast<uint8_t>(std::min<uint16_t>(next, 255));
}

MovementAbilityResetResult restoreTouchAvailability(MovementState& state,
                                                    const MovementConfig* config,
                                                    bool includeAirJump)
{
    MovementAbilityResetResult result;

    if (includeAirJump && config) {
        result.airJumpRestored =
            state.jump.airJumpsLeft != config->maximumAirJumps ||
            !state.jump.airJumpArmed ||
            state.jump.airJumpLocked;
        state.jump.airJumpsLeft = config->maximumAirJumps;
        state.jump.airJumpArmed = true;
        state.jump.airJumpLocked = false;
    }

    result.dashRestored = !state.dash.dashAvailable;
    state.dash.dashAvailable = true;

    result.groundReturnRestored = !state.groundReturn.available;
    state.groundReturn.available = true;

    result.downDashRestored = !state.downDash.available;
    state.downDash.available = true;

    result.freezeRestored = !state.freeze.available;
    state.freeze.available = true;

    result.anyRestored =
        result.airJumpRestored ||
        result.dashRestored ||
        result.downDashRestored ||
        result.freezeRestored ||
        result.groundReturnRestored;
    return result;
}

void markContactEventKind(MovementStepEvents& events, MovementContactKind kind)
{
    if (kind == MovementContactKind::Ground ||
        kind == MovementContactKind::Step)
        events.touchedGround = true;
    else if (kind == MovementContactKind::Wall)
        events.touchedWall = true;
    else if (kind == MovementContactKind::Ceiling)
        events.touchedCeiling = true;
}

} // namespace

float movementMaxDeveloperFlightMultiplier()
{
    return kDeveloperFlightMaximumSpeed / kDeveloperFlightBaseSpeed;
}

float movementDeveloperFlightSpeed(float multiplier, bool fast)
{
    if (!std::isfinite(multiplier))
        multiplier = 1.0f;
    const float safeMultiplier = std::clamp(
        multiplier, 0.01f, movementMaxDeveloperFlightMultiplier());
    const float speed = kDeveloperFlightBaseSpeed * safeMultiplier *
        (fast ? kDeveloperFlightFastMultiplier : 1.0f);
    return std::min(speed, kDeveloperFlightMaximumSpeed);
}

float movementClampStepDelta(float dt, const MovementConfig& config)
{
    if (!std::isfinite(dt) || dt <= 0.0f)
        return 0.0f;
    return std::min(dt, positiveOrDefault(config.maximumDeltaSeconds, 0.033f));
}

float movementSafeSizeScale(float sizeScale)
{
    if (!std::isfinite(sizeScale))
        return 0.001f;
    return std::max(sizeScale, 0.001f);
}

float movementSizeScaleFactor(float sizeScale, float exponent)
{
    return std::pow(movementSafeSizeScale(sizeScale), exponent);
}

float movementScaledGroundSpeed(const MovementConfig& config, float sizeScale)
{
    return config.groundSpeed *
           movementSizeScaleFactor(sizeScale, config.movementSpeedSizeExponent);
}

float movementScaledAirSpeed(const MovementConfig& config, float sizeScale)
{
    return config.airSpeed *
           movementSizeScaleFactor(sizeScale, config.movementSpeedSizeExponent);
}

float movementScaledJumpVelocity(const MovementConfig& config, float sizeScale)
{
    return movementScaledJumpVelocity(
        config.jumpVerticalSpeed, sizeScale, config.jumpHeightSizeExponent);
}

float movementScaledJumpVelocity(float jumpVelocity, float sizeScale, float jumpHeightExponent)
{
    return jumpVelocity * movementSizeScaleFactor(sizeScale, jumpHeightExponent);
}

float movementDashImpulse(const MovementConfig& config)
{
    return positiveOrDefault(
        config.dashHorizontalImpulse,
        positiveOrDefault(config.airDashImpulse, 50.0f));
}

bool movementHasMoveInput(glm::vec2 axes, float epsilon)
{
    return axes.x * axes.x + axes.y * axes.y > epsilon * epsilon;
}

glm::vec2 movementHorizontalForwardFromYaw(float yawDegrees)
{
    if (!std::isfinite(yawDegrees))
        return glm::vec2(1.0f, 0.0f);

    constexpr float kPi = 3.14159265358979323846f;
    const float radians = yawDegrees * (kPi / 180.0f);
    return glm::vec2(std::cos(radians), std::sin(radians));
}

glm::vec2 movementDashDirection(const MovementCommand& command, float epsilon)
{
    const glm::vec2 move = movementNormalizeDirectionOrZero(command.moveAxes, epsilon);
    if (movementHasMoveInput(move, epsilon))
        return move;

    if (movementIsFinite(command.horizontalCameraForward)) {
        const glm::vec2 cameraForward(
            command.horizontalCameraForward.x,
            command.horizontalCameraForward.y);
        const glm::vec2 normalizedForward =
            movementNormalizeDirectionOrZero(cameraForward, epsilon);
        if (movementHasMoveInput(normalizedForward, epsilon))
            return normalizedForward;
    }

    return movementHorizontalForwardFromYaw(command.lookYaw);
}

bool movementDirectionsEquivalent(glm::vec2 a, glm::vec2 b, float epsilon)
{
    const glm::vec2 normalizedA = movementNormalizeDirectionOrZero(a, epsilon);
    const glm::vec2 normalizedB = movementNormalizeDirectionOrZero(b, epsilon);
    const bool aPressed = movementHasMoveInput(normalizedA, epsilon);
    const bool bPressed = movementHasMoveInput(normalizedB, epsilon);
    if (!aPressed || !bPressed)
        return aPressed == bPressed;

    const glm::vec2 delta = normalizedA - normalizedB;
    return delta.x * delta.x + delta.y * delta.y <= epsilon * epsilon;
}

float movementApplyGravityZ(float velocityZ,
                            float gravityZ,
                            float maximumFallSpeed,
                            float dt)
{
    float nextZ = velocityZ + gravityZ * dt;
    return std::max(nextZ, -maximumFallSpeed);
}

float movementReferenceImpulseForDistance(float distanceMeters,
                                          float decayPerSecond,
                                          float referenceSeconds)
{
    const float seconds = std::max(0.0001f, referenceSeconds);
    const float decay = std::max(0.0f, decayPerSecond);
    const float travelFactor = decay > 0.0001f
        ? (1.0f - std::exp(-decay * seconds)) / decay
        : seconds;
    return std::max(0.0f, distanceMeters) / std::max(0.0001f, travelFactor);
}

glm::vec2 movementWalkVelocityXY(glm::vec2 currentVelocity,
                                 glm::vec2 wishMoveXY,
                                 bool onGround,
                                 float sizeScale,
                                 const MovementConfig& config)
{
    const float wishLen = std::sqrt(wishMoveXY.x * wishMoveXY.x +
                                   wishMoveXY.y * wishMoveXY.y);
    if (wishLen < 0.0001f)
        return currentVelocity;

    const glm::vec2 wishDir = wishMoveXY / wishLen;
    const float speed =
        onGround ? movementScaledGroundSpeed(config, sizeScale)
                 : movementScaledAirSpeed(config, sizeScale);
    return wishDir * speed;
}

void movementApplyWalkVelocity(glm::vec3& baseVelocity,
                               glm::vec2 wishMoveXY,
                               bool onGround,
                               float sizeScale,
                               float groundSpeed,
                               float airSpeed,
                               float movementSpeedSizeExponent)
{
    MovementConfig config;
    config.groundSpeed = groundSpeed;
    config.airSpeed = airSpeed;
    config.movementSpeedSizeExponent = movementSpeedSizeExponent;
    const glm::vec2 next =
        movementWalkVelocityXY(glm::vec2(baseVelocity), wishMoveXY, onGround, sizeScale, config);
    baseVelocity.x = next.x;
    baseVelocity.y = next.y;
}

glm::vec2 movementApplyBaseFrictionXY(glm::vec2 velocityXY,
                                      bool onGround,
                                      bool hasMoveInput,
                                      float sizeScale,
                                      float frictionOverride,
                                      const MovementConfig& config,
                                      float dt)
{
    return movementApplyBaseFrictionXY(velocityXY,
                                      onGround,
                                      hasMoveInput,
                                      sizeScale,
                                      frictionOverride,
                                      config.groundFrictionAmount,
                                      config.airFrictionAmount,
                                      config.frictionSizeExponent,
                                      config.almostZeroSpeed,
                                      dt);
}

glm::vec2 movementApplyBaseFrictionXY(glm::vec2 velocityXY,
                                      bool onGround,
                                      bool hasMoveInput,
                                      float sizeScale,
                                      float frictionOverride,
                                      float groundFrictionAmount,
                                      float airFrictionAmount,
                                      float frictionSizeExponent,
                                      float almostZeroSpeed,
                                      float dt)
{
    if (onGround && hasMoveInput)
        return velocityXY;

    const float frictionMul = std::clamp(frictionOverride, 0.0f, 1.0f);
    const float frictionAmount =
        (onGround ? groundFrictionAmount : airFrictionAmount) *
        frictionMul *
        movementSizeScaleFactor(sizeScale, frictionSizeExponent);
    velocityXY *= expDecay(frictionAmount, dt);

    if (glm::length(velocityXY) < almostZeroSpeed)
        return glm::vec2(0.0f);
    return velocityXY;
}

void movementDecayAndClampExternalImpulse(glm::vec3& externalImpulse,
                                          const MovementConfig& config,
                                          float frictionOverride,
                                          float dt)
{
    movementDecayAndClampExternalImpulse(externalImpulse,
                                         config.externalImpulseDecay,
                                         frictionOverride,
                                         config.maximumExternalImpulseSpeed,
                                         config.almostZeroSpeed,
                                         dt);
}

void movementDecayAndClampExternalImpulse(glm::vec3& externalImpulse,
                                          float externalImpulseDecay,
                                          float frictionOverride,
                                          float maximumExternalImpulseSpeed,
                                          float almostZeroSpeed,
                                          float dt)
{
    const float frictionMul = std::clamp(frictionOverride, 0.0f, 1.0f);
    externalImpulse *= expDecay(externalImpulseDecay * frictionMul, dt);

    if (glm::length(externalImpulse) < almostZeroSpeed) {
        externalImpulse = glm::vec3(0.0f);
        return;
    }

    glm::vec2 impulseXY(externalImpulse.x, externalImpulse.y);
    const float impulseSpeed = glm::length(impulseXY);
    if (impulseSpeed > maximumExternalImpulseSpeed && impulseSpeed > 0.0f) {
        impulseXY *= maximumExternalImpulseSpeed / impulseSpeed;
        externalImpulse.x = impulseXY.x;
        externalImpulse.y = impulseXY.y;
    }
}

bool movementCanGroundJump(const MovementState& state)
{
    return state.ground.onGround || state.jump.coyoteTimerSeconds > 0.0f;
}

bool movementCanAirJump(const MovementState& state)
{
    return state.jump.airJumpsLeft > 0 && state.jump.airJumpArmed;
}

float freezeHorizontalPassThrough(const MovementFreezeState& freeze,
                                  const MovementConfig& config)
{
    if (!freeze.active)
        return 1.0f;
    return movementFreezeHorizontalPassThrough(freeze.timerSeconds,
                                               config.freezeDurationSeconds,
                                               config.freezeCurveExponent);
}

glm::vec2 effectiveHorizontalVelocity(const MovementState& state,
                                      float horizontalPassThrough)
{
    const glm::vec2 base(state.baseVelocity.x, state.baseVelocity.y);
    const glm::vec2 impulse(state.externalImpulse.x, state.externalImpulse.y);
    return (base + impulse) * horizontalPassThrough;
}

MovementVelocityView movementVelocityViewForCollision(const MovementState& state,
                                                      const MovementConfig& config)
{
    MovementVelocityView view;
    view.horizontalPassThrough = freezeHorizontalPassThrough(state.freeze, config);
    view.effectiveBaseVelocity = state.baseVelocity;
    view.effectiveExternalImpulse = state.externalImpulse;
    view.effectiveBaseVelocity.x *= view.horizontalPassThrough;
    view.effectiveBaseVelocity.y *= view.horizontalPassThrough;
    view.effectiveBaseVelocity.z *= view.horizontalPassThrough;
    view.effectiveExternalImpulse.x *= view.horizontalPassThrough;
    view.effectiveExternalImpulse.y *= view.horizontalPassThrough;
    view.effectiveExternalImpulse.z *= view.horizontalPassThrough;
    return view;
}

glm::vec3 calculateEffectiveMovementVelocity(const MovementState& state,
                                             const MovementConfig& config)
{
    const MovementVelocityView view = movementVelocityViewForCollision(state, config);
    return view.effectiveBaseVelocity + view.effectiveExternalImpulse;
}

MovementContactKind classifyMovementContactKindFromNormal(const glm::vec3& normal,
                                                          const MovementConfig& config,
                                                          bool grounded,
                                                          bool step)
{
    if (step)
        return MovementContactKind::Step;
    if (!movementIsFinite(normal))
        return MovementContactKind::StaticWorld;

    const float walkableDot =
        config.walkableSlopeDot > 0.0f ? config.walkableSlopeDot
                                       : MAX_WALKABLE_SLOPE_DOT;
    if (grounded && normal.z > 0.0f)
        return MovementContactKind::Ground;
    if (normal.z > walkableDot)
        return MovementContactKind::Ground;
    if (normal.z > 0.0f)
        return MovementContactKind::Slope;
    if (normal.z < -walkableDot)
        return MovementContactKind::Ceiling;
    return MovementContactKind::Wall;
}

MovementContact makeStaticWorldMovementContact(MovementContactKind kind,
                                               uint64_t simulationTick,
                                               MovementLifecycleIdentity targetLifecycle,
                                               const glm::vec3& point,
                                               const glm::vec3& normal,
                                               uint32_t surfaceId,
                                               float penetrationDepth,
                                               bool resetsAbilities)
{
    MovementContact contact;
    contact.kind = kind;
    contact.source = MovementContactSource::StaticWorld;
    contact.targetLifecycle = targetLifecycle;
    contact.surfaceId = surfaceId;
    contact.simulationTick = simulationTick;
    contact.point = movementIsFinite(point) ? point : glm::vec3(0.0f);
    contact.normal =
        movementIsFinite(normal) ? normal : glm::vec3(0.0f, 0.0f, 1.0f);
    contact.penetrationDepth = penetrationDepth;
    contact.strength = penetrationDepth;
    contact.resetsAbilities = resetsAbilities;
    return contact;
}

MovementContact makeEntityMovementContact(MovementContactKind kind,
                                          MovementContactSource source,
                                          uint32_t sourceEntityId,
                                          uint64_t contactId,
                                          uint64_t sourceEventId,
                                          uint64_t simulationTick,
                                          MovementLifecycleIdentity targetLifecycle,
                                          const glm::vec3& point,
                                          const glm::vec3& normal,
                                          float strength,
                                          bool resetsAbilities)
{
    MovementContact contact;
    contact.kind = kind;
    contact.source = source;
    contact.targetLifecycle = targetLifecycle;
    contact.contactId = contactId;
    contact.sourceEventId = sourceEventId;
    contact.sourceEntityId = sourceEntityId;
    contact.simulationTick = simulationTick;
    contact.point = movementIsFinite(point) ? point : glm::vec3(0.0f);
    contact.normal =
        movementIsFinite(normal) ? normal : glm::vec3(0.0f, 0.0f, 1.0f);
    contact.strength = strength;
    contact.resetsAbilities = resetsAbilities;
    return contact;
}

MovementContact makeProjectileMovementContact(uint32_t projectileId,
                                              uint64_t eventId,
                                              uint64_t simulationTick,
                                              MovementLifecycleIdentity targetLifecycle,
                                              const glm::vec3& point,
                                              const glm::vec3& normal,
                                              MovementContactSource source)
{
    return makeEntityMovementContact(MovementContactKind::Projectile,
                                     source,
                                     projectileId,
                                     0,
                                     eventId,
                                     simulationTick,
                                     targetLifecycle,
                                     point,
                                     normal,
                                     0.0f,
                                     true);
}

MovementContact makeExplosionMovementContact(uint64_t explosionEventId,
                                             uint32_t sourceEntityId,
                                             uint64_t simulationTick,
                                             MovementLifecycleIdentity targetLifecycle,
                                             const glm::vec3& center,
                                             float strength)
{
    return makeEntityMovementContact(MovementContactKind::Explosion,
                                     MovementContactSource::Explosion,
                                     sourceEntityId,
                                     0,
                                     explosionEventId,
                                     simulationTick,
                                     targetLifecycle,
                                     center,
                                     glm::vec3(0.0f, 0.0f, 1.0f),
                                     strength,
                                     true);
}

MovementAbilityResetResult resetTouchAbilities(MovementState& state,
                                               const MovementConfig& config)
{
    return restoreTouchAvailability(state, &config, true);
}

MovementContactConsumeResult consumeMovementContacts(
    MovementState& state,
    const MovementConfig& config,
    const MovementContactSet& contacts,
    MovementContactHistory& history,
    MovementStepEvents& events)
{
    MovementContactConsumeResult result;
    result.contactOverflowCount = contacts.overflowCount;
    result.duplicateContactCount =
        static_cast<uint8_t>(std::min<uint16_t>(contacts.duplicateCount, 255));

    history.ensureLifecycle(state.lifecycle);

    bool acceptedResetContact = false;
    for (const MovementContact& contact : contacts) {
        events.contacts.addDeduplicated(contact);
        markContactEventKind(events, contact.kind);

        if (!movementContactMatchesLifecycle(contact, state.lifecycle)) {
            result.ignoredLifecycleCount =
                saturatingAddContactCount(result.ignoredLifecycleCount, 1);
            continue;
        }
        if (!contact.resetsAbilities)
            continue;

        result.consumedAnyContact = true;
        result.qualifyingContactCount =
            saturatingAddContactCount(result.qualifyingContactCount, 1);

        if (history.containsStable(contact)) {
            result.duplicateContactCount =
                saturatingAddContactCount(result.duplicateContactCount, 1);
            continue;
        }

        history.recordStable(contact);
        acceptedResetContact = true;
    }

    result.contactOverflowCount =
        static_cast<uint16_t>(result.contactOverflowCount + events.contacts.overflowCount);
    result.duplicateContactCount = saturatingAddContactCount(
        result.duplicateContactCount, events.contacts.duplicateCount);

    events.qualifyingContactCount = saturatingAddContactCount(
        events.qualifyingContactCount, result.qualifyingContactCount);
    events.dedupedContactCount = saturatingAddContactCount(
        events.dedupedContactCount, result.duplicateContactCount);
    events.contactOverflowCount =
        static_cast<uint16_t>(events.contactOverflowCount + result.contactOverflowCount);

    if (!acceptedResetContact)
        return result;

    result.appliedReset = true;
    result.reset = resetTouchAbilities(state, config);
    if (!result.reset.anyRestored)
        return result;

    events.abilitiesReset = true;
    events.resetAirControlAbilities = true;
    events.airJumpRestored = result.reset.airJumpRestored;
    events.dashRestored = result.reset.dashRestored;
    events.downDashRestored = result.reset.downDashRestored;
    events.freezeRestored = result.reset.freezeRestored;
    events.groundReturnRestored = result.reset.groundReturnRestored;
    return result;
}

void restoreSpecialAbilityAvailability(MovementState& state)
{
    restoreTouchAvailability(state, nullptr, false);
}

void resetSpecialMovementLifecycleState(MovementState& state)
{
    state.dash = MovementDashState{};
    state.downDash = MovementDownDashState{};
    state.freeze = MovementFreezeState{};
    state.groundReturn = MovementGroundReturnState{};
    state.dashMomentumProtection = MovementDashMomentumProtectionState{};
    state.contactHistory.clear();
}

bool shouldWalkingOverwriteDashMomentum(const MovementState& state,
                                        const MovementCommand& command,
                                        float epsilon)
{
    if (!state.dashMomentumProtection.active)
        return true;
    if (!command.movementDirectionPressed)
        return false;
    if (command.movementDirectionFreshPressed || command.movementDirectionChanged)
        return true;
    if (state.dashMomentumProtection.usedCameraForwardFallback)
        return true;
    return !movementDirectionsEquivalent(command.moveAxes,
                                         state.dashMomentumProtection.protectedMoveAxes,
                                         epsilon);
}

void updateDashMomentumProtectionForWalk(MovementState& state,
                                         const MovementCommand& command,
                                         float epsilon)
{
    if (!state.dashMomentumProtection.active)
        return;

    if (!command.movementDirectionPressed) {
        if (command.movementDirectionReleased)
            ++state.dashMomentumProtection.movementInputGeneration;
        return;
    }

    if (!shouldWalkingOverwriteDashMomentum(state, command, epsilon))
        return;

    state.dashMomentumProtection.active = false;
    state.dashMomentumProtection.protectedMoveAxes = glm::vec2(0.0f);
    state.dashMomentumProtection.usedCameraForwardFallback = false;
    ++state.dashMomentumProtection.movementInputGeneration;
}

bool tryActivateDash(MovementState& state,
                     const MovementCommand& command,
                     const MovementConfig& config,
                     MovementStepEvents& events)
{
    if (!command.dashPressed)
        return false;
    if (!config.dashEnabled)
        return false;
    if (!state.dash.dashAvailable)
        return false;

    const float passThrough = freezeHorizontalPassThrough(state.freeze, config);
    if (state.freeze.active && passThrough <= config.freezeDashMinimumPassThrough) {
        events.dashRejectedByFreeze = true;
        return false;
    }

    const glm::vec2 direction = movementDashDirection(command);
    if (!movementHasMoveInput(direction, MOVEMENT_INPUT_EPSILON))
        return false;

    // Ground dash uses ground_dash_impulse, air dash uses air_dash_impulse,
    // so the boost strength can differ between ground and air.
    const float impulse = state.ground.onGround
        ? positiveOrDefault(config.groundDashImpulse, movementDashImpulse(config))
        : positiveOrDefault(config.airDashImpulse, movementDashImpulse(config));
    state.baseVelocity.x += direction.x * impulse;
    state.baseVelocity.y += direction.y * impulse;
    state.dash.dashAvailable = false;
    state.dash.didDash = true;
    state.dash.frictionOverride = 1.0f;
    state.dash.tickPerfectDash = false;
    state.dash.dashGraceTimerSeconds = std::max(config.dashGraceSeconds, 0.0f);
    state.jump.airJumpsLeft = 0;

    const bool usedMoveInput = movementHasMoveInput(command.moveAxes, MOVEMENT_INPUT_EPSILON);
    state.dashMomentumProtection.active = true;
    state.dashMomentumProtection.usedCameraForwardFallback = !usedMoveInput;
    state.dashMomentumProtection.protectedMoveAxes =
        usedMoveInput ? movementNormalizeDirectionOrZero(command.moveAxes)
                      : glm::vec2(0.0f);
    ++state.dashMomentumProtection.movementInputGeneration;

    events.didDash = true;
    return true;
}

bool tryActivateDownDash(MovementState& state,
                         const MovementCommand& command,
                         const MovementConfig& config,
                         MovementStepEvents& events)
{
    if (!command.downDashPressed)
        return false;
    if (!config.downDashEnabled)
        return false;
    if (!state.downDash.available)
        return false;

    state.baseVelocity.z = config.downDashVerticalSpeed;
    state.downDash.available = false;
    state.downDash.didDownDash = true;
    events.didDownDash = true;
    return true;
}

void updateFreeze(MovementState& state,
                  const MovementCommand& command,
                  const MovementConfig& config,
                  float fixedDt,
                  MovementStepEvents& events)
{
    const float dt = movementClampStepDelta(fixedDt, config);

    if (!config.freezeEnabled) {
        // Toggle off mid-freeze: release the freeze so the player is not stuck.
        if (state.freeze.active) {
            state.freeze.active = false;
            events.freezeEnded = true;
        }
        state.freeze.heldPreviously = command.freezeHeld;
        return;
    }

    const bool freezePressed =
        command.freezePressed ||
        (command.freezeHeld && !state.freeze.heldPreviously);
    const bool freezeReleased =
        !command.freezeHeld && state.freeze.heldPreviously;

    bool startedThisTick = false;
    if (freezePressed && state.freeze.available) {
        state.baseVelocity.x = 0.0f;
        state.baseVelocity.y = 0.0f;
        state.baseVelocity.z = 0.0f;
        // Freeze stops everything, including external velocity.
        state.externalImpulse = glm::vec3(0.0f);
        state.freeze.active = true;
        state.freeze.available = false;
        state.freeze.timerSeconds = 0.0f;
        state.freeze.didFreeze = true;
        events.didFreeze = true;
        events.freezeStarted = true;
        startedThisTick = true;
    }

    if (freezeReleased && state.freeze.active) {
        state.freeze.active = false;
        events.freezeEnded = true;
    }

    state.freeze.heldPreviously = command.freezeHeld;

    if (!state.freeze.active || !command.freezeHeld || startedThisTick)
        return;

    state.freeze.timerSeconds += dt;
    if (config.freezeDurationSeconds > 0.0f)
        state.freeze.timerSeconds =
            std::min(state.freeze.timerSeconds, config.freezeDurationSeconds);
}

void applyBasicGravity(MovementState& state,
                       const MovementConfig& config,
                       float fixedDt)
{
    const float dt = movementClampStepDelta(fixedDt, config);
    state.baseVelocity.z = movementApplyGravityZ(
        state.baseVelocity.z, config.gravityZ, config.maximumFallSpeed, dt);
}

// Melee held-down fast fall: extra downward acceleration while airborne. It
// never touches external knockback and never creates an input lock.
static void applyBasicFastFall(MovementState& state,
                               const MovementCommand& command,
                               const MovementConfig& config,
                               float fixedDt)
{
    if (!config.fastFallEnabled || !command.crouchHeld)
        return;
    if (state.ground.stableOnGround || state.ground.onGround)
        return;
    const float dt = std::max(movementClampStepDelta(fixedDt, config), 0.0001f);
    const float next = state.baseVelocity.z - config.fastFallAcceleration * dt;
    state.baseVelocity.z = std::max(next, -config.fastFallMaxSpeed);
}

void applyBasicExternalImpulseControl(MovementState& state,
                                      const MovementCommand& command)
{
    // Default (override) mode: movement input reclaims full control, killing
    // all external velocity (knockback, recoil, launches). Accel (CS) mode
    // never calls this and preserves external impulses through input.
    if (!command.movementDirectionPressed &&
        !command.dashPressed) {
        return;
    }
    state.externalImpulse = glm::vec3(0.0f);
}

static void applySpecialExternalImpulseControl(MovementState& state,
                                               const MovementCommand& command)
{
    if (!command.movementDirectionPressed)
        return;
    if (command.dashPressed ||
        command.downDashPressed ||
        command.freezeHeld ||
        state.dashMomentumProtection.active) {
        return;
    }
    applyBasicExternalImpulseControl(state, command);
}

// ── Source (CS/Quake PM_) movement model ──────────────────────────────
// Mirrors pm_shared.c: PM_Friction + PM_Accelerate (ground) and
// PM_AirAccelerate (air), with optional sv_aircontrol-style redirect and
// MiMITA-specific dash-grace + landing-bleed tuning knobs.

float sourceMaxSpeedValue(const MovementConfig& config, float sizeScale)
{
    const float base = config.sourceMaxSpeed > 0.0f
        ? config.sourceMaxSpeed
        : config.groundSpeed;
    return base * movementSizeScaleFactor(sizeScale, config.movementSpeedSizeExponent);
}

// Global speed limit: clamp horizontal velocity to the configured limit.
// Called at the end of each movement step regardless of movement mode.
void applySpeedLimitClamp(MovementState& state, const MovementConfig& config)
{
    if (!config.speedLimitEnabled || config.speedLimit <= 0.0f)
        return;

    glm::vec2 vel(state.baseVelocity.x, state.baseVelocity.y);
    const float speed = glm::length(vel);
    if (speed > config.speedLimit && speed > 0.0f)
        vel *= config.speedLimit / speed;
    state.baseVelocity.x = vel.x;
    state.baseVelocity.y = vel.y;
}

// Source-style external impulse: no exponential decay. The impulse carries
// through any input and is only bled by ground friction (stopspeed-based),
// plus a carry window where friction does not touch a fresh knockback.
void applySourceExternalImpulse(MovementState& state,
                                const MovementConfig& config,
                                float dt)
{
    glm::vec3& ext = state.externalImpulse;
    const float len = glm::length(ext);

    // A fresh impulse (magnitude grows) reopens the carry window.
    if (config.impulseCarrySeconds > 0.0f &&
        len > state.externalImpulseMagnitude + 0.01f)
        state.externalImpulseCarryTimerSeconds = config.impulseCarrySeconds;
    if (state.externalImpulseCarryTimerSeconds > 0.0f)
        state.externalImpulseCarryTimerSeconds =
            std::max(0.0f, state.externalImpulseCarryTimerSeconds - dt);
    state.externalImpulseMagnitude = len;

    if (len <= 0.0001f)
        return;

    if (state.ground.stableOnGround &&
        state.externalImpulseCarryTimerSeconds <= 0.0f) {
        glm::vec2 extXY(ext.x, ext.y);
        const float speed = glm::length(extXY);
        if (speed > 0.1f) {
            const float control = std::max(speed, config.stopspeed);
            const float drop = control * config.sourceFriction *
                               config.surfaceFriction * dt;
            const float newSpeed = std::max(0.0f, speed - drop);
            if (newSpeed != speed) {
                extXY *= newSpeed / speed;
                ext.x = extXY.x;
                ext.y = extXY.y;
            }
        } else {
            ext.x = 0.0f;
            ext.y = 0.0f;
        }
    }

    glm::vec2 extXY(ext.x, ext.y);
    const float impulseSpeed = glm::length(extXY);
    if ((!config.directGroundDirection || config.maximumExternalImpulseSpeed > 0.0f) &&
        impulseSpeed > config.maximumExternalImpulseSpeed && impulseSpeed > 0.0f) {
        extXY *= config.maximumExternalImpulseSpeed / impulseSpeed;
        ext.x = extXY.x;
        ext.y = extXY.y;
    }
}

// Grounded Source step: friction every tick, accelerate along wishdir. No hard
// clamp to maxspeed (overspeed carries and bleeds via friction, like Source).
void applySourceGround(MovementState& state,
                       const MovementCommand& command,
                       const MovementConfig& config,
                       float dt)
{
    glm::vec2 vel(state.baseVelocity.x, state.baseVelocity.y);
    float maxSpeed = sourceMaxSpeedValue(config, state.sizeScale);
    if (config.speedLimitEnabled &&
        config.speedLimitMode == MovementSpeedLimitMode::Fixed &&
        config.speedLimit > 0.0f)
        maxSpeed = std::min(maxSpeed, config.speedLimit);
    const bool dashGrace = state.dash.dashGraceTimerSeconds > 0.0f;

    float frictionAmount = config.sourceFriction * config.surfaceFriction;
    if (dashGrace)
        frictionAmount *= config.dashFrictionMultiplier;
    // Landing/autobhop tick: scale friction so bhop overspeed bleed is tunable
    // (1.0 = Source bleed, 0.0 = MiMITA preserve-through-landing).
    if (state.jump.jumpIntentTimerSeconds > 0.0f)
        frictionAmount *= config.landingOverspeedBleed;

    // R-MOVE-GROUND-DIRECT-01: ordinary walking owns base XY only.
    // Protected dash velocity and external impulse retain their existing owners.
    const glm::vec2 wish = movementClampUnitOrZero(command.moveAxes);
    if (config.directGroundDirection && movementHasMoveInput(wish) &&
        !state.dashMomentumProtection.active)
    {
        vel = movementNormalizeDirectionOrZero(wish) * maxSpeed;
        state.baseVelocity.x = vel.x;
        state.baseVelocity.y = vel.y;
        if (config.groundSnap &&
            std::fabs(state.baseVelocity.z) <= config.velocityClipEpsilon)
            state.baseVelocity.z = 0.0f;
        return;
    }

    // PM_Friction (horizontal only, every grounded tick).
    float speed = glm::length(vel);
    if (speed > 0.1f) {
        const float control = std::max(speed, config.stopspeed);
        const float drop = control * frictionAmount * dt;
        const float newSpeed = std::max(0.0f, speed - drop);
        if (newSpeed != speed)
            vel *= newSpeed / speed;
    } else {
        vel = glm::vec2(0.0f);
    }

    // PM_Accelerate along wishdir (wishspeed capped to maxspeed).
    if (movementHasMoveInput(wish)) {
        const glm::vec2 wishDir = movementNormalizeDirectionOrZero(wish);
        const float wishSpeed = maxSpeed;
        const float currentSpeed = glm::dot(vel, wishDir);
        const float addSpeed = wishSpeed - currentSpeed;
        if (addSpeed > 0.0f) {
            float accelSpeed = config.groundAcceleration * wishSpeed * dt;
            accelSpeed = std::min(accelSpeed, addSpeed);
            vel += wishDir * accelSpeed;
        }
    }

    // No hard clamp to maxspeed: overspeed (bhop/dash/knockback) carries and is
    // bled by friction, exactly like Source. The accel term above only adds up
    // to maxspeed along the wish, so grounded walk speed still converges there.

    state.baseVelocity.x = vel.x;
    state.baseVelocity.y = vel.y;

    // Landing vertical snap.
    if (config.groundSnap &&
        std::fabs(state.baseVelocity.z) <= config.velocityClipEpsilon)
        state.baseVelocity.z = 0.0f;
}

// Airborne Source step: Source PM_AirAccelerate projection with optional
// directional blending. WASD defines wishdir (camera-relative, rebuilt by the
// input layer as the camera turns). The air_input_blending parameter controls
// how mouse movement transitions between directional accel (WASD pushes toward
// maxSpeed) and Source PM_AirAccelerate (wishspd projection cap). At 0 the
// transition is linear with mouse yaw speed; at 1 any mouse movement triggers
// full Source strafing.
//
//   currentSpeed = dot(vel, wishDir)
//   addSpeed     = wishspd - currentSpeed
//   if addSpeed <= 0: apply nothing
//   accelSpeed   = min(air_accel * wishspeed * dt * surfaceFriction, addSpeed)
//   vel += wishDir * accelSpeed
void applySourceAir(MovementState& state,
                    const MovementCommand& command,
                    const MovementConfig& config,
                    float dt)
{
    const glm::vec2 wish = movementClampUnitOrZero(command.moveAxes);
    const bool hasInput = movementHasMoveInput(wish);
    state.airDebug = MovementAirDebug{};
    state.airDebug.hasInput = hasInput;
    state.airDebug.grounded = state.ground.onGround;
    state.airDebug.branch = MovementAirDebug::Branch::Air;
    if (state.ground.onGround)
        return;
    state.airDebug.sourceBugCompatible =
        config.sourceAirAccelerateBugCompatible;
    glm::vec2 cameraForward = movementNormalizeDirectionOrZero(
        glm::vec2(command.horizontalCameraForward.x,
                  command.horizontalCameraForward.y));
    if (!movementHasMoveInput(cameraForward))
        cameraForward = movementHorizontalForwardFromYaw(command.lookYaw);
    const glm::vec2 cameraRight(cameraForward.y, -cameraForward.x);
    state.airDebug.forwardMove = glm::dot(wish, cameraForward);
    state.airDebug.sideMove = glm::dot(wish, cameraRight);
    glm::vec2 vel(state.baseVelocity.x, state.baseVelocity.y);
    state.airDebug.horizontalVelocity = vel;
    state.airDebug.horizontalSpeed = glm::length(vel);
    state.airDebug.finalHorizontalSpeed = state.airDebug.horizontalSpeed;
    if (!hasInput)
        return;

    const float maxSpeed = config.speedLimitEnabled &&
        config.speedLimitMode == MovementSpeedLimitMode::Fixed &&
        config.speedLimit > 0.0f
        ? std::min(sourceMaxSpeedValue(config, state.sizeScale), config.speedLimit)
        : sourceMaxSpeedValue(config, state.sizeScale);
    const glm::vec2 wishVelocity = wish * maxSpeed;
    const float wishSpeed = glm::length(wishVelocity);
    const glm::vec2 wishDir = movementNormalizeDirectionOrZero(wishVelocity);
    state.airDebug.wishVelocity = wishVelocity;
    state.airDebug.wishSpeed = wishSpeed;
    state.airDebug.wishDir = wishDir;

    // Source caps wishspd for projection. The original code still uses the
    // uncapped wishspeed in accelspeed; expose that historical quirk explicitly.
    float wishspd = config.airMaxWishspeed > 0.0f
        ? config.airMaxWishspeed *
              movementSizeScaleFactor(state.sizeScale, config.movementSpeedSizeExponent)
        : maxSpeed;
    wishspd = std::min(wishspd, wishSpeed);
    state.airDebug.cappedWishSpeed = wishspd;

    const glm::vec2 projectedVelocity = config.directGroundDirection
        ? vel + glm::vec2(state.externalImpulse) : vel;
    if (config.directGroundDirection)
    {
        state.airDebug.horizontalVelocity = projectedVelocity;
        state.airDebug.horizontalSpeed = glm::length(projectedVelocity);
    }
    state.airDebug.currentSpeed = glm::dot(projectedVelocity, wishDir);
    if (state.airDebug.horizontalSpeed <= 0.1f)
        return; // MiMITA Source contract: air input cannot launch from rest.

    float blendedAddSpeed;
    if (config.airInputBlendingEnabled) {
        // Air input blending: directional accel (push toward maxSpeed) vs Source
        // PM_AirAccelerate (wishspd projection cap). The mouse yaw delta drives
        // a 0..1 mouseFactor; the blend parameter curves the transition.
        const float yawDelta = std::abs(
            shortestSignedAngleDegrees(state.previousYaw, command.lookYaw));
        const float threshold = std::max(0.1f, config.airInputMouseThresholdDegrees);
        const float mouseFactor = std::clamp(yawDelta / threshold, 0.0f, 1.0f);
        const bool mouseMoved = yawDelta > 0.01f;
        const float sourceWeight = glm::mix(
            mouseFactor,
            mouseMoved ? 1.0f : 0.0f,
            config.airInputBlending);
        state.airDebug.mouseFactor = mouseFactor;
        state.airDebug.sourceWeight = sourceWeight;

        const float directionalAddSpeed = maxSpeed - state.airDebug.currentSpeed;
        const float sourceAddSpeed = wishspd - state.airDebug.currentSpeed;
        blendedAddSpeed = glm::mix(directionalAddSpeed, sourceAddSpeed, sourceWeight);
    } else {
        // Pure Source: wishspd projection cap.
        blendedAddSpeed = wishspd - state.airDebug.currentSpeed;
    }
    state.airDebug.addSpeed = blendedAddSpeed;

    if (blendedAddSpeed > 0.0f) {
        const float accelerationWishSpeed =
            config.sourceAirAccelerateBugCompatible ? wishSpeed : wishspd;
        const float baseAccelSpeed = config.airAcceleration * accelerationWishSpeed *
                                     dt * config.surfaceFriction *
                                     config.airSpeedGainMultiplier;

        // Directional uses uncapped wishSpeed in the accel term; Source uses
        // the bug-compatible uncapped value too, so the accel term is the same
        // for both. Only the addSpeed cap differs (maxSpeed vs wishspd).
        const float accelSpeed = std::min(baseAccelSpeed, blendedAddSpeed);
        if (accelSpeed > 0.0f) {
            state.airDebug.accelSpeed = accelSpeed;
            state.airDebug.applied = true;
            vel += wishDir * accelSpeed;
        }
    }

    state.baseVelocity.x = vel.x;
    state.baseVelocity.y = vel.y;
    state.airDebug.finalHorizontalSpeed = glm::length(vel);
}

// R-MOVE-GROUND-DIRECT-01: collision can omit the raw ground flag for
// one tick while the actor remains on the same world support.
bool sourceDirectGrounded(const MovementState& state, const MovementConfig& config,
                          float dt)
{
    return state.ground.onGround ||
        (config.directGroundDirection && state.ground.stableOnGround &&
         state.ground.hasWorldContact && state.baseVelocity.z <= 0.0f &&
         state.ground.groundLostTimerSeconds <= dt * 1.01f);
}

// Dispatcher: runs the Source step every tick (friction even with no input).
void applySourceMovement(MovementState& state,
                         const MovementCommand& command,
                         const MovementConfig& config,
                         float dt)
{
    state.airDebug = MovementAirDebug{};
    state.airDebug.grounded = state.ground.onGround;
    state.airDebug.sourceBugCompatible =
        config.sourceAirAccelerateBugCompatible;
    if (state.dash.dashGraceTimerSeconds > 0.0f)
        state.dash.dashGraceTimerSeconds =
            std::max(0.0f, state.dash.dashGraceTimerSeconds - dt);

    const bool grounded = sourceDirectGrounded(state, config, dt);
    const bool jumpingNow = grounded &&
        (command.jumpPressed || (config.autoBhopEnabled && command.jumpHeld));
    if (grounded && !jumpingNow) {
        state.airDebug.branch = MovementAirDebug::Branch::Ground;
        state.airDebug.hasInput = movementHasMoveInput(command.moveAxes);
        state.airDebug.horizontalVelocity =
            glm::vec2(state.baseVelocity.x, state.baseVelocity.y);
        state.airDebug.horizontalSpeed =
            glm::length(state.airDebug.horizontalVelocity);
        state.airDebug.finalHorizontalSpeed = state.airDebug.horizontalSpeed;
        applySourceGround(state, command, config, dt);
    } else if (config.airControlEnabled) {
        state.airDebug.branch = MovementAirDebug::Branch::Air;
        applySourceAir(state, command, config, dt);
    }

    applySpeedLimitClamp(state, config);
}

void applyBasicWalk(MovementState& state,
                    const MovementCommand& command,
                    const MovementConfig& config,
                    float fixedDt)
{
    if (config.walkMode == MovementWalkMode::Source) {
        const float dt = std::max(movementClampStepDelta(fixedDt, config), 0.0001f);
        applySourceMovement(state, command, config, dt);
        return;
    }

    // Air strafing toggle: while airborne, WASD does not steer when disabled.
    if (!config.airControlEnabled && !state.ground.onGround)
        return;

    const glm::vec2 wish = movementClampUnitOrZero(command.moveAxes);

    // Override mode: instant velocity assignment (legacy behavior, unchanged).
    if (config.walkMode != MovementWalkMode::Accel) {
        if (!movementHasMoveInput(wish))
            return;
        const bool groundedForWalk =
            config.walkMode == MovementWalkMode::Compose
                ? state.ground.stableOnGround : state.ground.onGround;
        const glm::vec2 next =
            movementWalkVelocityXY(glm::vec2(state.baseVelocity),
                                   wish,
                                   groundedForWalk,
                                   state.sizeScale,
                                   config);
        state.baseVelocity.x = next.x;
        state.baseVelocity.y = next.y;
        applySpeedLimitClamp(state, config);
        return;
    }

    const float dt = std::max(movementClampStepDelta(fixedDt, config), 0.0001f);

    // Grounded: converge toward the desired camera-relative velocity.
    // Air acceleration must never run while grounded.
    if (state.ground.onGround) {
        applyGroundControl(state, wish, config, dt);
        return;
    }

    // Airborne: steering (speed-preserving) + speed gain (valid strafe only).
    if (!movementHasMoveInput(wish))
        return;
    const glm::vec2 wishDir = movementNormalizeDirectionOrZero(wish);
    const AirStrafeEvaluation ev = evaluateAirStrafe(state, command, config);
    applyAirSteering(state, wishDir, config, dt, ev);
    applyAirSpeedGain(state, wishDir, config, dt, ev, glm::length(wish));
    applySpeedLimitClamp(state, config);
}

void applyBasicJump(MovementState& state,
                    const MovementCommand& command,
                    const MovementConfig& config,
                    float fixedDt,
                    MovementStepEvents* events)
{
    const float dt = movementClampStepDelta(fixedDt, config);
    state.jump.jumpIntentTimerSeconds =
        std::max(0.0f, state.jump.jumpIntentTimerSeconds - dt);
    state.jump.coyoteTimerSeconds =
        std::max(0.0f, state.jump.coyoteTimerSeconds - dt);

    if (state.ground.onGround)
        state.jump.coyoteTimerSeconds = config.coyoteSeconds;

    if (command.jumpHeld && config.autoBhopEnabled)
        state.jump.jumpIntentTimerSeconds = config.jumpBufferSeconds;

    const bool jumpPressedThisFrame =
        command.jumpPressed ||
        (command.jumpHeld && !state.jump.jumpHeldPreviously);
    if (jumpPressedThisFrame)
        state.jump.jumpIntentTimerSeconds = config.jumpBufferSeconds;

    const bool jumpReleased =
        !command.jumpHeld && state.jump.jumpHeldPreviously;
    if (jumpReleased) {
        state.jump.airJumpArmed = true;
        state.jump.airJumpLocked = false;
        state.jump.jumpIntentTimerSeconds = 0.0f;
    }

    state.jump.jumpHeldPreviously = command.jumpHeld;

    applyHoldScaledJumpBoost(state, command, config);

    const bool wantsJump = state.jump.jumpIntentTimerSeconds > 0.0f;
    if (!wantsJump)
        return;

    if (movementCanGroundJump(state)) {
        state.dash.dashAvailable = true;
        applyJumpVerticalVelocity(state, config);
        state.ground.onGround = false;
        state.jump.coyoteTimerSeconds = 0.0f;
        state.jump.jumpIntentTimerSeconds = 0.0f;
        state.jump.airJumpsLeft = config.maximumAirJumps;
        state.jump.airJumpLocked = true;
        state.jump.airJumpArmed = false;
        state.jump.didGroundJump = true;
        if (events)
            events->didGroundJump = true;
        return;
    }

    if (movementCanAirJump(state)) {
        applyJumpVerticalVelocity(state, config);
        --state.jump.airJumpsLeft;
        state.jump.airJumpArmed = false;
        state.jump.airJumpLocked = true;
        state.jump.jumpIntentTimerSeconds = 0.0f;
        state.jump.didAirJump = true;
        if (events)
            events->didAirJump = true;
    }
}

void applyBasicFriction(MovementState& state,
                        const MovementConfig& config,
                        float fixedDt)
{
    const float dt = movementClampStepDelta(fixedDt, config);

    if (config.walkMode == MovementWalkMode::Source) {
        // Ground friction is owned by the Source ground step; here we only
        // shape the external impulse.
        const float frictionOverride =
            std::clamp(state.dash.frictionOverride, 0.0f, 1.0f);
        if (config.directGroundDirection ||
            config.impulseFrictionMode == MovementImpulseFrictionMode::Source)
            applySourceExternalImpulse(state, config, dt);
        else
            movementDecayAndClampExternalImpulse(
                state.externalImpulse, config, frictionOverride, dt);
        return;
    }

    const bool hasMoveInput = movementHasMoveInput(state.lastInputMoveAxes);
    const float frictionOverride = std::clamp(state.dash.frictionOverride, 0.0f, 1.0f);

    if (config.walkMode != MovementWalkMode::Accel) {
        const glm::vec2 frictioned = movementApplyBaseFrictionXY(
            glm::vec2(state.baseVelocity),
            state.ground.stableOnGround,
            hasMoveInput,
            state.sizeScale,
            frictionOverride,
            config,
            dt);
        state.baseVelocity.x = frictioned.x;
        state.baseVelocity.y = frictioned.y;
    } else if (!state.ground.onGround && config.airFrictionAmount > 0.0f) {
        // Airborne: optional air drag. Ground stopping is owned by the ground
        // control controller, so no player-controlled ground friction here.
        glm::vec2 vel(state.baseVelocity.x, state.baseVelocity.y);
        vel *= expDecay(config.airFrictionAmount * frictionOverride, dt);
        state.baseVelocity.x = vel.x;
        state.baseVelocity.y = vel.y;
    }

    movementDecayAndClampExternalImpulse(
        state.externalImpulse, config, frictionOverride, dt);
}

void applyPreCollisionBasicMovement(MovementState& state,
                                    const MovementCommand& command,
                                    const MovementConfig& config,
                                    float fixedDt)
{
    // 08 16 2026 — KNOCKBACK CONSUMPTION: COMBINED SINGLE-TICK IMPULSE
    // WAS: external impulse lived in a separate tank, was re-added to the move
    // every tick, and decayed/bled off over many ticks (lingering "sticky" push).
    // NOW: it is combined into the real velocity ONCE per tick, then cleared, so
    // gravity, friction, air control, and input own the momentum from the next
    // tick on (Source-style momentum you can bhop-carry).
    // TO REVERT: delete this block and external impulse goes back to the old
    // separate-tank decay behavior (impulse_friction_mode / external_impulse_decay
    // / impulse_carry_seconds in the movement preset), restoring the old tests.
    // Direct steering keeps horizontal impulses separate from walking.
    // Vertical impulse still enters base velocity so gravity integrates it.
    if (config.walkMode == MovementWalkMode::Source && config.directGroundDirection)
    {
        state.baseVelocity.z += state.externalImpulse.z / std::max(
            0.0001f, config.externalImpulseResistanceMultiplier);
        state.externalImpulse.z = 0.0f;
    }
    if (config.walkMode != MovementWalkMode::Compose &&
        !(config.walkMode == MovementWalkMode::Source && config.directGroundDirection))
    {
        const float impulseResistance = std::max(
            0.0001f, config.externalImpulseResistanceMultiplier);
        // The stored impulse remains authoritative and is consumed once here.
        // The preset controls how strongly it becomes movement velocity:
        // 1.0 = unchanged, 10.0 = 10x less, 0.1 = 10x more.
        const glm::vec3 pendingImpulse = state.externalImpulse / impulseResistance;
        if (glm::length(pendingImpulse) > 0.0001f)
        {
            glm::vec2 impulseXY(pendingImpulse.x, pendingImpulse.y);
            if (config.maximumExternalImpulseSpeed > 0.0f)
            {
                const float impulseSpeed = glm::length(impulseXY);
                if (impulseSpeed > config.maximumExternalImpulseSpeed && impulseSpeed > 0.0f)
                    impulseXY *= config.maximumExternalImpulseSpeed / impulseSpeed;
            }
            state.baseVelocity.x += impulseXY.x;
            state.baseVelocity.y += impulseXY.y;
            state.baseVelocity.z += pendingImpulse.z;
        }
        state.externalImpulse = glm::vec3(0.0f);
        state.externalImpulseCarryTimerSeconds = 0.0f;
        state.externalImpulseMagnitude = 0.0f;
    }

    // R-MOVE-GROUND-DIRECT-01: steer from support at the start of the tick.
    // A collision can lose its raw ground flag for one tick on a flat floor.
    // Leave jump and dash velocity to their existing action owners.
    const bool jumpRequested = command.jumpPressed ||
        (command.jumpHeld && (!state.jump.jumpHeldPreviously || config.autoBhopEnabled)) ||
        state.jump.jumpIntentTimerSeconds > 0.0f;
    const float dt = movementClampStepDelta(fixedDt, config);
    if (config.walkMode == MovementWalkMode::Source && config.directGroundDirection &&
        sourceDirectGrounded(state, config, dt) && !jumpRequested &&
        !command.dashPressed && !state.dashMomentumProtection.active &&
        movementHasMoveInput(command.moveAxes))
    {
        MovementConfig walkConfig = config;
        if (command.crouchHeld)
        {
            const float crouchSpeed = LuauMotionPolicy::crouchSpeedOverride();
            if (crouchSpeed > 0.0f)
            {
                walkConfig.groundSpeed = std::min(walkConfig.groundSpeed, crouchSpeed);
                if (walkConfig.sourceMaxSpeed > 0.0f)
                    walkConfig.sourceMaxSpeed =
                        std::min(walkConfig.sourceMaxSpeed, crouchSpeed);
            }
        }
        applySourceGround(state, command, walkConfig, dt);
    }

    state.previousMoveAxes = state.lastInputMoveAxes;
    state.lastInputMoveAxes = movementClampUnitOrZero(command.moveAxes);
    resetBasicOneTickState(state);
    applyBasicGravity(state, config, fixedDt);
    applyBasicFastFall(state, command, config, fixedDt);
}

namespace {

// Keep the climber outside the ladder volume's blocking clearance. The local
// collision capsule pushes players out of the marker box to about 1.2 m; a
// face offset below that would make collision and the ladder snap fight.
constexpr float kLadderActorFaceOffset = 1.15f;
constexpr float kLadderDefaultClimbSpeed = 4.0f;
constexpr float kLadderActorHalfHeight = 1.75f;

void setFixedId(std::array<char, 64>& out, const std::string& id)
{
    out.fill('\0');
    const size_t count = std::min(id.size(), out.size() - 1);
    std::copy_n(id.begin(), count, out.begin());
}

uint32_t ladderSerialFor(const std::string& id)
{
    return movementLadderIdHash(id.c_str());
}

struct LadderHit
{
    const AuthoredBlock* block = nullptr;
    float yawRadians = 0.0f;
    float localX = 0.0f;
    float localY = 0.0f;
    float sideSign = -1.0f;
    float bottomZ = 0.0f;
    float topZ = 0.0f;
    float width = 1.2f;
    float thickness = 0.3f;
    glm::vec3 outward{0.0f, -1.0f, 0.0f};
};

glm::vec2 ladderRotate(const glm::vec2& v, float radians)
{
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}

bool ladderHitForBlock(const AuthoredBlock& block, const glm::vec3& position,
                       float reach, LadderHit& out)
{
    if (block.shape != "ladder" || !block.enabled) return false;
    LadderHit hit;
    hit.block = &block;
    hit.yawRadians = glm::radians(block.rotationEuler.z);
    const float c = std::cos(hit.yawRadians);
    const float s = std::sin(hit.yawRadians);
    const glm::vec2 delta(position.x - block.position.x,
                          position.y - block.position.y);
    hit.localX = delta.x * c + delta.y * s;
    hit.localY = -delta.x * s + delta.y * c;
    hit.width = std::max(0.1f, block.size.x);
    hit.thickness = std::max(0.05f, block.size.y);
    hit.bottomZ = block.position.z - std::max(0.1f, block.size.z) * 0.5f;
    hit.topZ = block.position.z + std::max(0.1f, block.size.z) * 0.5f;
    if (std::fabs(hit.localX) > hit.width * 0.5f + 0.6f) return false;
    if (std::fabs(hit.localY) > hit.thickness * 0.5f + reach) return false;
    const float feetZ = position.z - kLadderActorHalfHeight;
    if (feetZ < hit.bottomZ - 0.25f || feetZ > hit.topZ - 0.05f)
        return false;
    hit.sideSign = hit.localY >= 0.0f ? 1.0f : -1.0f;
    if (std::fabs(hit.localY) < 0.05f) hit.sideSign = -1.0f;
    // Ladder local +Y rotated by yaw gives the outward face normal.
    const glm::vec2 outwardLocal(0.0f, hit.sideSign);
    const glm::vec2 outward = ladderRotate(outwardLocal, hit.yawRadians);
    hit.outward = glm::vec3(outward.x, outward.y, 0.0f);
    out = hit;
    return true;
}

void updateLadderGeometry(MovementLadderState& ladder, const AuthoredBlock& block)
{
    ladder.yawDegrees = block.rotationEuler.z;
    ladder.center = block.position;
    ladder.width = std::max(0.1f, block.size.x);
    ladder.thickness = std::max(0.05f, block.size.y);
    ladder.bottomZ = block.position.z - std::max(0.1f, block.size.z) * 0.5f;
    ladder.topZ = block.position.z + std::max(0.1f, block.size.z) * 0.5f;
    const float yaw = glm::radians(ladder.yawDegrees);
    const float c = std::cos(yaw);
    const float s = std::sin(yaw);
    const glm::vec2 outwardLocal(0.0f, ladder.sideSign);
    const glm::vec2 outward = ladderRotate(outwardLocal, yaw);
    ladder.outward = glm::vec3(outward.x, outward.y, 0.0f);
    ladder.localX = std::clamp(ladder.localX,
                               -ladder.width * 0.5f, ladder.width * 0.5f);
    (void)c;
    (void)s;
}

void attachLadder(MovementState& state, const MovementLadderState& ladder,
                  MovementStepEvents& events, glm::vec3 outward)
{
    state.ladder = ladder;
    state.ladder.attached = true;
    state.ladder.outward = outward;
    state.ladder.detachReason = 0;
    state.externalImpulse = glm::vec3(0.0f);
    state.ground.onGround = false;
    state.ground.stableOnGround = false;
    state.ground.wasOnGround = false;
    state.ground.hasWorldContact = false;
    state.ground.realWorldContactThisFrame = false;
    state.dash.dashMovementTicks = 0;
    events.ladderAttached = true;
    events.ladderId = state.ladder.ladderId;
    events.ladderHeight = std::max(
        0.0f, state.position.z - kLadderActorHalfHeight - state.ladder.bottomZ);
    events.ladderSpeed = state.ladder.climbVelocityZ;
}

void detachLadder(MovementState& state, int reason, MovementStepEvents& events)
{
    events.ladderId = state.ladder.ladderId;
    events.ladderDetachReason = reason;
    events.ladderDetached = true;
    events.ladderHeight = state.position.z - state.ladder.bottomZ;
    state.ladder.attached = false;
    state.ladder.detachReason = static_cast<uint32_t>(reason);
    state.ladder.climbVelocityZ = 0.0f;
}

void applyLadderMovement(MovementState& state, const MovementCommand& command,
                         const MovementConfig& config, float fixedDt,
                         MovementStepEvents& events)
{
    events.ladderAttached = false;
    events.ladderDetached = false;
    events.ladderJumpedOff = false;
    events.ladderClimbing = false;
    events.ladderAttachRejected = false;
    events.ladderRejectReason = 0;
    events.ladderDetachReason = 0;

    const auto& blocks = MapConfigRegistry::instance().blocks();
    if (state.ladder.attached)
    {
        const AuthoredBlock* block = nullptr;
        for (const AuthoredBlock& candidate : blocks)
        {
            if (std::strcmp(candidate.id.c_str(),
                            state.ladder.ladderId.data()) == 0)
            {
                block = &candidate;
                break;
            }
        }
        if (!block || block->shape != "ladder" || !block->enabled)
        {
            detachLadder(state, 1, events);
            state.baseVelocity = glm::vec3(0.0f);
            state.externalImpulse = glm::vec3(0.0f);
            return;
        }
        // Keep the authored side/attachment. Network reconciliation can move the
        // local prediction by a fraction of a metre for one tick; snapping back
        // is preferable to detaching every other tick.
        const float yawNow = glm::radians(block->rotationEuler.z);
        const float cNow = std::cos(yawNow);
        const float sNow = std::sin(yawNow);
        const glm::vec2 deltaNow(state.position.x - block->position.x,
                                 state.position.y - block->position.y);
        const float localXNow = deltaNow.x * cNow + deltaNow.y * sNow;
        const float localYNow = -deltaNow.x * sNow + deltaNow.y * cNow;
        const float feetNow = state.position.z - kLadderActorHalfHeight;
        if (std::fabs(localXNow) > block->size.x * 0.5f + 3.0f ||
            std::fabs(localYNow) > 4.0f ||
            feetNow < block->position.z - block->size.z * 0.5f - 1.5f ||
            feetNow > block->position.z + block->size.z * 0.5f + 2.0f)
        {
            detachLadder(state, 5, events);
            state.baseVelocity = state.ladder.outward * 2.0f;
            return;
        }
        state.ladder.localX = std::clamp(localXNow,
            -block->size.x * 0.5f, block->size.x * 0.5f);
        updateLadderGeometry(state.ladder, *block);

        if (command.jumpPressed ||
            (command.jumpHeld && !state.jump.jumpHeldPreviously))
        {
            detachLadder(state, 4, events);
            events.ladderJumpedOff = true;
            const float jumpZ = config.jumpVerticalSpeed > 0.0f
                ? config.jumpVerticalSpeed : 8.0f;
            state.baseVelocity = state.ladder.outward * 4.5f +
                                 glm::vec3(0.0f, 0.0f, jumpZ);
            state.externalImpulse = glm::vec3(0.0f);
            state.ground.onGround = false;
            state.ground.stableOnGround = false;
            state.jump.jumpHeldPreviously = command.jumpHeld;
            state.jump.jumpIntentTimerSeconds = 0.0f;
            state.jump.coyoteTimerSeconds = 0.0f;
            return;
        }
        // Movement input is world-space. Project it onto the ladder frame so
        // climb and lateral detach do not depend on camera facing.
        const glm::vec2 ladderTangent(std::cos(yawNow), std::sin(yawNow));
        const glm::vec2 ladderOutward(state.ladder.outward.x,
                                      state.ladder.outward.y);
        const float approach = -(command.moveAxes.x * ladderOutward.x +
                                 command.moveAxes.y * ladderOutward.y);
        const float lateral = command.moveAxes.x * ladderTangent.x +
                              command.moveAxes.y * ladderTangent.y;
        if (std::fabs(lateral) > 0.6f)
        {
            detachLadder(state, 5, events);
            state.baseVelocity = state.ladder.outward * 3.0f;
            state.externalImpulse = glm::vec3(0.0f);
            return;
        }

        const float climb = std::clamp(approach, -1.0f, 1.0f);
        const float speed = state.ladder.climbSpeed > 0.1f
            ? state.ladder.climbSpeed : kLadderDefaultClimbSpeed;
        const float feetZ = state.position.z - kLadderActorHalfHeight;
        if (feetZ >= state.ladder.topZ - 0.06f && climb > 0.1f)
        {
            // Mount the top surface across the ladder plane. The actor climbs
            // on the outward face; the platform/top surface is on the inward
            // side, so crossing by the face offset plus actor radius lands on
            // it instead of falling back down the approach side.
            const float topInward = state.ladder.thickness * 0.5f +
                kLadderActorFaceOffset + 0.85f;
            state.position.z = state.ladder.topZ + kLadderActorHalfHeight + 0.12f;
            state.position -= state.ladder.outward * topInward;
            detachLadder(state, 2, events);
            state.baseVelocity =
                state.ladder.outward * -0.4f + glm::vec3(0.0f, 0.0f, 0.8f);
            state.externalImpulse = glm::vec3(0.0f);
            return;
        }
        if (feetZ <= state.ladder.bottomZ + 0.12f && climb < -0.1f)
        {
            state.position.z =
                state.ladder.bottomZ + kLadderActorHalfHeight;
            detachLadder(state, 3, events);
            state.baseVelocity = glm::vec3(0.0f);
            state.externalImpulse = glm::vec3(0.0f);
            return;
        }
        state.position.z = std::clamp(state.position.z,
            state.ladder.bottomZ + kLadderActorHalfHeight + 0.01f,
            state.ladder.topZ + kLadderActorHalfHeight - 0.02f);
        // Snap the actor to the ladder face each tick while preserving yaw.
        const float yaw = glm::radians(state.ladder.yawDegrees);
        const float c = std::cos(yaw);
        const float s = std::sin(yaw);
        const float faceY = state.ladder.sideSign *
            (state.ladder.thickness * 0.5f + kLadderActorFaceOffset);
        state.position.x = state.ladder.center.x +
                           state.ladder.localX * c - faceY * s;
        state.position.y = state.ladder.center.y +
                           state.ladder.localX * s + faceY * c;
        state.ladder.climbVelocityZ = climb * speed;
        state.baseVelocity = glm::vec3(0.0f, 0.0f,
                                       state.ladder.climbVelocityZ);
        state.externalImpulse = glm::vec3(0.0f);
        state.ground.onGround = false;
        state.ground.stableOnGround = false;
        state.ground.hasWorldContact = false;
        state.ground.realWorldContactThisFrame = false;
        events.ladderClimbing = true;
        events.ladderId = state.ladder.ladderId;
        events.ladderHeight = std::max(
            0.0f, state.position.z - kLadderActorHalfHeight -
                  state.ladder.bottomZ);
        events.ladderSpeed = state.ladder.climbVelocityZ;
        return;
    }

    // Climb input: forward/up or backward/down while inside the authored
    // ladder volume. Jump alone never attaches.
    if (std::fabs(command.moveAxes.y) <= 0.15f &&
        std::fabs(command.moveAxes.x) <= 0.15f)
        return;
    const AuthoredBlock* best = nullptr;
    LadderHit bestHit;
    float bestApproach = 0.0f;
    float bestDistance = 9999.0f;
    int rejectReason = 0;
    std::array<char, 64> rejectId{};
    const bool allowRejectEvent = command.movementDirectionFreshPressed;
    for (const AuthoredBlock& block : blocks)
    {
        if (block.shape != "ladder" || !block.enabled)
            continue;
        LadderHit hit;
        const bool hitValid = ladderHitForBlock(block, state.position, 1.10f, hit);
        if (!hitValid)
            continue;
        const glm::vec2 hitTangent(std::cos(hit.yawRadians),
                                   std::sin(hit.yawRadians));
        const float approach = -(command.moveAxes.x * hit.outward.x +
                                 command.moveAxes.y * hit.outward.y);
        const float lateral = command.moveAxes.x * hitTangent.x +
                              command.moveAxes.y * hitTangent.y;
        const float distance = std::fabs(hit.localY);
        // Climb input must approach the ladder face. Negative approach moves
        // away from the face, and after the inward top exit the actor is on
        // the opposite side; accepting it would immediately reattach backwards.
        if (approach <= 0.15f) {
            if (allowRejectEvent && distance < bestDistance) {
                rejectReason = 1; // wrong_side
                setFixedId(rejectId, block.id);
                bestDistance = distance;
            }
            continue;
        }
        if (std::fabs(lateral) > 0.6f) {
            if (allowRejectEvent && distance < bestDistance) {
                rejectReason = 3; // lateral
                setFixedId(rejectId, block.id);
                bestDistance = distance;
            }
            continue;
        }
        if (distance < bestDistance)
        {
            best = &block;
            bestHit = hit;
            bestApproach = approach;
            bestDistance = distance;
            rejectReason = 0;
        }
    }
    if (!best) {
        // Bound the rejected-entry diagnostic to a fresh movement press so a
        // held input never spams the journal. Record the nearest rejected
        // ladder when climb input was clearly present.
        if (allowRejectEvent && rejectReason != 0 &&
            (std::fabs(command.moveAxes.x) > 0.15f ||
             std::fabs(command.moveAxes.y) > 0.15f)) {
            events.ladderAttachRejected = true;
            events.ladderRejectReason = rejectReason;
            events.ladderId = rejectId;
        }
        return;
    }
    MovementLadderState ladder;
    setFixedId(ladder.ladderId, best->id);
    ladder.ladderSerial = ladderSerialFor(best->id);
    // Per-actor attachment generation: carry the previous serial across
    // detach/reattach and never emit 0 on the wire.
    ladder.attachSerial = state.ladder.attachSerial;
    do {
        ladder.attachSerial = static_cast<uint16_t>(ladder.attachSerial + 1);
    } while ((ladder.attachSerial & 0xFFu) == 0u);
    ladder.yawDegrees = best->rotationEuler.z;
    ladder.center = best->position;
    ladder.width = bestHit.width;
    ladder.thickness = bestHit.thickness;
    ladder.bottomZ = bestHit.bottomZ;
    ladder.topZ = bestHit.topZ;
    ladder.sideSign = bestHit.sideSign;
    ladder.localX = std::clamp(bestHit.localX,
                               -bestHit.width * 0.5f, bestHit.width * 0.5f);
    ladder.outward = bestHit.outward;
    ladder.climbSpeed = kLadderDefaultClimbSpeed;
    ladder.climbVelocityZ = std::clamp(bestApproach, -1.0f, 1.0f) *
                            ladder.climbSpeed;
    const float yaw = glm::radians(ladder.yawDegrees);
    const float c = std::cos(yaw);
    const float s = std::sin(yaw);
    const float faceY = ladder.sideSign *
        (ladder.thickness * 0.5f + kLadderActorFaceOffset);
    state.position.x = ladder.center.x + ladder.localX * c - faceY * s;
    state.position.y = ladder.center.y + ladder.localX * s + faceY * c;
    state.position.z = std::clamp(state.position.z,
        ladder.bottomZ + kLadderActorHalfHeight + 0.01f,
        ladder.topZ + kLadderActorHalfHeight - 0.02f);
    state.baseVelocity = glm::vec3(0.0f, 0.0f, ladder.climbVelocityZ);
    attachLadder(state, ladder, events, ladder.outward);
    events.ladderClimbing = true;
    events.ladderHeight = std::max(
        0.0f, state.position.z - kLadderActorHalfHeight - state.ladder.bottomZ);
    events.ladderSpeed = state.ladder.climbVelocityZ;
}

} // namespace

void applySpecialMovementPreCollision(MovementState& state,
                                      const MovementCommand& command,
                                      const MovementConfig& config,
                                      float fixedDt,
                                      MovementStepEvents& events)
{
    applyLadderMovement(state, command, config, fixedDt, events);
    updateFreeze(state, command, config, fixedDt, events);
    tryActivateDownDash(state, command, config, events);
}

void applySpecialMovementPostCollision(MovementState& state,
                                       const MovementCommand& command,
                                       const MovementConfig& config,
                                       float fixedDt,
                                       MovementStepEvents& events)
{
    (void)fixedDt;
    tryActivateDash(state, command, config, events);
}

static MovementStepResult applyPostCollisionMovementInternal(
    MovementState& state,
    const MovementCommand& command,
    const MovementConfig& config,
    const MovementCollisionFeedback& collision,
    float fixedDt,
    bool specialMovementEnabled,
    MovementStepEvents& events)
{
    const float dt = movementClampStepDelta(fixedDt, config);
    const bool previousOnGround = state.ground.onGround;
    const bool previousStableOnGround = state.ground.stableOnGround;
    const float previousAirborneSeconds = state.ground.airborneTimerSeconds;

    // Track the previous camera yaw so the airborne strafe-eligibility layer
    // can measure per-tick camera rotation deterministically on client+server.
    state.previousYaw = state.yaw;
    state.yaw = command.lookYaw;

    // R-LADDER-01: while attached the ladder owner controls vertical velocity;
    // skip gravity, walking, jump and friction for this tick. Collision has
    // already applied the climb velocity to position.
    if (state.ladder.attached)
    {
        state.ground.onGround = false;
        state.ground.stableOnGround = false;
        state.ground.wasOnGround = false;
        state.ground.hasWorldContact = false;
        state.ground.realWorldContactThisFrame = false;
        state.externalImpulse = glm::vec3(0.0f);
        state.baseVelocity = glm::vec3(0.0f, 0.0f,
                                       state.ladder.climbVelocityZ);
        state.jump.jumpHeldPreviously = command.jumpHeld;
        state.jump.didGroundJump = false;
        state.jump.didAirJump = false;
        events.didGroundJump = false;
        events.didAirJump = false;
        events.didDash = false;
        events.didDownDash = false;
        events.didFreeze = false;
        MovementStepResult result;
        result.state = state;
        result.events = events;
        return result;
    }

    state.ground.onGround = collision.onGround;
    events.touchedGround = collision.onGround;
    events.leftGround = previousOnGround && !collision.onGround;

    if (collision.onGround)
        state.ground.groundLostTimerSeconds = 0.0f;
    else
        state.ground.groundLostTimerSeconds += dt;

    state.ground.stableOnGround =
        collision.onGround ||
        state.ground.groundLostTimerSeconds < config.stableGroundGraceSeconds;
    state.ground.hasWorldContact = collision.hasWorldContact;
    state.ground.realWorldContactThisFrame = collision.realWorldContactThisFrame;
    if (movementIsFinite(collision.groundNormal))
        state.ground.groundNormal = collision.groundNormal;

    MovementContactSet contacts = collision.contacts;
    if (contacts.empty() && collision.onGround) {
        contacts.addDeduplicated(makeStaticWorldMovementContact(
            MovementContactKind::Ground,
            collision.simulationTick,
            state.lifecycle,
            state.position,
            state.ground.groundNormal,
            0,
            0.0f));
    }
    consumeMovementContacts(
        state, config, contacts, state.contactHistory, events);

    if (!collision.onGround && command.movementDirectionPressed) {
        if (state.dash.dashMovementTicks < 99)
            ++state.dash.dashMovementTicks;
    } else {
        state.dash.dashMovementTicks = 0;
    }

    // Default (override) mode: WASD/dash input kills external velocity so the
    // player regains full control. Accel (CS) mode preserves external impulses
    // through input (its movement controllers own the player velocity).
    // Source mode also preserves impulses and runs every tick.
    const bool sourceMode = config.walkMode == MovementWalkMode::Source;
    if (config.walkMode == MovementWalkMode::Override) {
        if (specialMovementEnabled) {
            updateDashMomentumProtectionForWalk(state, command);
            applySpecialExternalImpulseControl(state, command);
        } else {
            applyBasicExternalImpulseControl(state, command);
        }
    } else if (specialMovementEnabled && (!sourceMode || config.directGroundDirection)) {
        updateDashMomentumProtectionForWalk(state, command);
    }

    // Resolve a valid jump before direct ground steering can replace carry.
    // The normal jump pass below still handles all other cases.
    const bool earlyJump = sourceMode && config.directGroundDirection &&
        sourceDirectGrounded(state, config, dt) &&
        (command.jumpPressed || (command.jumpHeld && !state.jump.jumpHeldPreviously) ||
         (config.autoBhopEnabled && command.jumpHeld) ||
         state.jump.jumpIntentTimerSeconds > 0.0f);
    if (earlyJump)
    {
        const bool rawGrounded = state.ground.onGround;
        state.ground.onGround = true;
        applyBasicJump(state, command, config, dt, &events);
        if (!events.didGroundJump)
            state.ground.onGround = rawGrounded;
    }

    // Luau-authored policy crouch speed (metres/second). Applied in the shared
    // kernel so client prediction and server authority use the same value.
    MovementConfig walkConfig = config;
    if (command.crouchHeld)
    {
        const float crouchSpeed = LuauMotionPolicy::crouchSpeedOverride();
        if (crouchSpeed > 0.0f)
        {
            walkConfig.groundSpeed = std::min(walkConfig.groundSpeed, crouchSpeed);
            if (walkConfig.sourceMaxSpeed > 0.0f)
                walkConfig.sourceMaxSpeed =
                    std::min(walkConfig.sourceMaxSpeed, crouchSpeed);
        }
    }

    if (sourceMode) {
        // Source step runs every tick (friction always applies on the ground,
        // input never overwrites velocity).
        applyBasicWalk(state, command, walkConfig, dt);
    } else {
        const bool walkingMayOverwriteDash =
            !specialMovementEnabled ||
            shouldWalkingOverwriteDashMomentum(state, command);
        if (command.movementDirectionPressed &&
            state.dash.frictionOverride >= 1.0f &&
            walkingMayOverwriteDash) {
            applyBasicWalk(state, command, walkConfig, dt);
        }
    }

    if (specialMovementEnabled)
        applySpecialMovementPostCollision(state, command, config, dt, events);
    if (!earlyJump)
        applyBasicJump(state, command, config, dt, &events);
    if (!sourceMode)
        applyBasicFrictionOverrideRecovery(state, command);
    applyBasicFriction(state, config, dt);
    applyBasicLandingTimers(
        state, config, previousStableOnGround, previousAirborneSeconds,
        collision.impactSpeed, dt, events);

    events.didGroundJump = state.jump.didGroundJump;
    events.didAirJump = state.jump.didAirJump;
    events.didLand = state.ground.didLand;
    events.didDash = state.dash.didDash;
    events.didDownDash = state.downDash.didDownDash;
    events.didFreeze = state.freeze.didFreeze;

    MovementStepResult result;
    result.state = state;
    result.events = events;
    return result;
}

MovementStepResult applyPostCollisionBasicMovement(MovementState& state,
                                                   const MovementCommand& command,
                                                   const MovementConfig& config,
                                                   const MovementCollisionFeedback& collision,
                                                   float fixedDt)
{
    MovementStepEvents events;
    return applyPostCollisionMovementInternal(
        state, command, config, collision, fixedDt, false, events);
}

MovementStepResult applyPostCollisionMovementWithSpecials(
    MovementState& state,
    const MovementCommand& command,
    const MovementConfig& config,
    const MovementCollisionFeedback& collision,
    float fixedDt,
    MovementStepEvents& preCollisionEvents)
{
    return applyPostCollisionMovementInternal(
        state, command, config, collision, fixedDt, true, preCollisionEvents);
}

MovementConfig applySprintToMovementConfig(MovementState& state,
                                                 const MovementCommand& command,
                                                 const MovementConfig& config,
                                                 float fixedDt)
{
    MovementConfig effective = config;
    MovementSprintState& sprint = state.sprint;
    sprint.inputDown = command.sprintHeld;
    if (!config.sprintEnabled) {
        sprint.active = false;
        sprint.exhausted = false;
        sprint.speedMultiplier = 1.0f;
        sprint.staminaMax = std::max(1.0f, config.staminaCapacity);
        sprint.stamina = sprint.staminaMax;
        sprint.recoveryDelaySeconds = 0.0f;
        sprint.targetSpeedMps = config.groundSpeed;
        return effective;
    }

    if (sprint.staminaMax != config.staminaCapacity &&
        sprint.stamina >= sprint.staminaMax) {
        sprint.stamina = config.staminaCapacity;
    }
    sprint.staminaMax = std::max(1.0f, config.staminaCapacity);
    sprint.stamina = std::clamp(sprint.stamina, 0.0f, sprint.staminaMax);

    const bool moving = glm::length(command.moveAxes) > 0.01f;
    const bool canSprint = command.sprintHeld && !sprint.exhausted;
    const float targetMultiplier = canSprint ? config.sprintSpeedMultiplier : 1.0f;
    const float tau = targetMultiplier > sprint.speedMultiplier
        ? config.sprintRampUpSeconds : config.sprintRampDownSeconds;
    const float alpha = 1.0f - std::exp(-std::max(0.0f, fixedDt) /
        std::clamp(tau, 0.01f, 5.0f));
    sprint.speedMultiplier += (targetMultiplier - sprint.speedMultiplier) * alpha;
    sprint.speedMultiplier = std::clamp(sprint.speedMultiplier, 1.0f,
        std::max(1.0f, config.sprintSpeedMultiplier));
    sprint.active = sprint.speedMultiplier > 1.001f && command.sprintHeld;

    const bool draining = canSprint && moving && state.ground.onGround;
    if (draining) {
        sprint.stamina = std::max(0.0f,
            sprint.stamina - config.staminaDrainPerSecond * std::max(0.0f, fixedDt));
        sprint.recoveryDelaySeconds = config.staminaRecoveryDelaySeconds;
        if (sprint.stamina <= 0.0f) {
            sprint.stamina = 0.0f;
            sprint.exhausted = true;
        }
    } else {
        if (sprint.recoveryDelaySeconds > 0.0f) {
            sprint.recoveryDelaySeconds = std::max(0.0f,
                sprint.recoveryDelaySeconds - std::max(0.0f, fixedDt));
        } else {
            sprint.stamina = std::min(sprint.staminaMax,
                sprint.stamina + config.staminaRecoveryPerSecond * std::max(0.0f, fixedDt));
        }
        if (sprint.exhausted &&
            sprint.stamina >= sprint.staminaMax * config.sprintExhaustedRecoverFraction) {
            sprint.exhausted = false;
        }
    }

    effective.groundSpeed *= sprint.speedMultiplier;
    if (effective.sourceMaxSpeed > 0.0f)
        effective.sourceMaxSpeed *= sprint.speedMultiplier;
    sprint.targetSpeedMps = effective.sourceMaxSpeed > 0.0f
        ? effective.sourceMaxSpeed : effective.groundSpeed;
    return effective;
}

MovementStepResult simulateBasicMovementStep(MovementState& state,
                                             const MovementCommand& command,
                                             const MovementConfig& config,
                                             const MovementCollisionFeedback& collision,
                                             float fixedDt)
{
    const MovementConfig effective = applySprintToMovementConfig(
        state, command, config, fixedDt);
    applyPreCollisionBasicMovement(state, command, effective, fixedDt);
    return applyPostCollisionBasicMovement(state, command, effective, collision, fixedDt);
}

MovementStepResult simulateMovementStepWithSpecials(MovementState& state,
                                                    const MovementCommand& command,
                                                    const MovementConfig& config,
                                                    const MovementCollisionFeedback& collision,
                                                    float fixedDt)
{
    const MovementConfig effective = applySprintToMovementConfig(
        state, command, config, fixedDt);
    applyPreCollisionBasicMovement(state, command, effective, fixedDt);
    MovementStepEvents preCollisionEvents;
    applySpecialMovementPreCollision(state, command, effective, fixedDt, preCollisionEvents);
    return applyPostCollisionMovementWithSpecials(
        state, command, effective, collision, fixedDt, preCollisionEvents);
}
