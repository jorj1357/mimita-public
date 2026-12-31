// 08 15 2026, 20 52
/* purpose
* Defines neutral movement command, state, config, contact, and event data.
* Provides deterministic helpers needed by shared client/server movement.
* Keeps movement vocabulary independent from Player, server, rendering, audio, and transport.
* Does NOT send packets, decide network authority, or own collision sweeps.
* Does NOT apply damage, play effects, or mutate runtime Player state.
* Does NOT include presentation-only animation, audio, or network serial fields.
*/

#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "physics/movement/movement-contact-types.h"
#include "physics/movement/movement-lifecycle.h"

constexpr float MOVEMENT_INPUT_EPSILON = 0.0001f;

struct MovementDirectionTransition {
    bool previousPressed = false;
    bool currentPressed = false;
    bool freshPress = false;
    bool released = false;
    bool directionChanged = false;
    bool meaningfulChange = false;
};

inline glm::vec2 movementClampUnitOrZero(glm::vec2 axes,
                                         float epsilon = MOVEMENT_INPUT_EPSILON)
{
    const float lenSq = axes.x * axes.x + axes.y * axes.y;
    if (lenSq <= epsilon * epsilon)
        return glm::vec2(0.0f);
    if (lenSq > 1.0f)
        return axes / std::sqrt(lenSq);
    return axes;
}

inline glm::vec2 movementNormalizeDirectionOrZero(glm::vec2 axes,
                                                  float epsilon = MOVEMENT_INPUT_EPSILON)
{
    const float lenSq = axes.x * axes.x + axes.y * axes.y;
    if (lenSq <= epsilon * epsilon)
        return glm::vec2(0.0f);
    return axes / std::sqrt(lenSq);
}

inline MovementDirectionTransition movementDirectionTransition(glm::vec2 previousAxes,
                                                               glm::vec2 currentAxes,
                                                               float epsilon = MOVEMENT_INPUT_EPSILON)
{
    MovementDirectionTransition transition;
    const glm::vec2 previous = movementNormalizeDirectionOrZero(previousAxes, epsilon);
    const glm::vec2 current = movementNormalizeDirectionOrZero(currentAxes, epsilon);
    transition.previousPressed = previous.x != 0.0f || previous.y != 0.0f;
    transition.currentPressed = current.x != 0.0f || current.y != 0.0f;
    transition.freshPress = !transition.previousPressed && transition.currentPressed;
    transition.released = transition.previousPressed && !transition.currentPressed;
    if (transition.previousPressed && transition.currentPressed) {
        const glm::vec2 delta = current - previous;
        transition.directionChanged = (delta.x * delta.x + delta.y * delta.y) > epsilon * epsilon;
    }
    transition.meaningfulChange = transition.freshPress || transition.directionChanged;
    return transition;
}

struct MovementCommand {
    uint32_t sequence = 0;
    uint64_t clientSimulationTick = 0;
    MovementLifecycleIdentity lifecycle;

    glm::vec2 moveAxes{0.0f};
    glm::vec3 horizontalCameraForward{1.0f, 0.0f, 0.0f};
    float lookYaw = 0.0f;
    float lookPitch = 0.0f;

    bool jumpHeld = false;
    bool jumpPressed = false;
    bool dashPressed = false;
    bool downDashPressed = false;
    bool groundReturnPressed = false;
    bool freezeHeld = false;
    bool freezePressed = false;
    // Mode-owned sprint input. Applied by the shared movement kernel and
    // bounded by stamina; dash remains a separate edge-triggered action.
    bool sprintHeld = false;
    // Melee: held crouch/down input. Airborne it requests faster descent; on
    // the ground it selects the crouch pose without activating legacy down-dash.
    bool crouchHeld = false;

    bool movementDirectionPressed = false;
    bool movementDirectionFreshPressed = false;
    bool movementDirectionReleased = false;
    bool movementDirectionChanged = false;
    float movementHeldDurationSeconds = 0.0f;
};

struct MovementGroundState {
    bool onGround = false;
    bool stableOnGround = false;
    bool wasOnGround = false;
    bool hasWorldContact = false;
    bool realWorldContactThisFrame = false;
    bool didLand = false;
    glm::vec3 groundNormal{0.0f, 0.0f, 1.0f};
    float groundLostTimerSeconds = 0.0f;
    float airborneTimerSeconds = 0.0f;
    float landingAirborneDurationSeconds = 0.0f;
    float landingImpactSpeed = 0.0f;
    float landingCooldownSeconds = 0.0f;
    float worldContactLostTimerSeconds = 0.0f;
};

struct MovementJumpState {
    int airJumpsLeft = 0;
    bool jumpHeldPreviously = false;
    bool airJumpLocked = false;
    bool airJumpArmed = false;
    float jumpIntentTimerSeconds = 0.0f;
    float coyoteTimerSeconds = 0.0f;
    bool didGroundJump = false;
    bool didAirJump = false;
    // Hold-scaled jump input mode (Melee). While active the jump starts at the
    // configured minimum and gains upward velocity for up to `holdJumpChargeTicks`
    // server ticks while the button stays held; release or reaching the cap
    // stops further boost.
    bool holdJumpActive = false;
    int holdJumpTicksHeld = 0;
    float holdJumpBaseVelocity = 0.0f;
};

struct MovementDashState {
    bool dashAvailable = true;
    bool dashHeldPreviously = false;
    bool moveHeldPreviously = false;
    int dashMovementTicks = 0;
    int lastDashQuality = 0;
    bool didDash = false;
    float frictionOverride = 1.0f;
    bool tickPerfectDash = false;
    // Source mode: while > 0 the dash boost is protected from the ground
    // controller's maxspeed clamp and from friction (scaled by dashFrictionMultiplier).
    float dashGraceTimerSeconds = 0.0f;
};

struct MovementDownDashState {
    bool available = true;
    bool didDownDash = false;
};

struct MovementFreezeState {
    bool available = true;
    bool heldPreviously = false;
    bool active = false;
    float timerSeconds = 0.0f;
    bool didFreeze = false;
};

struct MovementGroundReturnState {
    bool available = true;
    int charges = 0;
    float rechargeTimerSeconds = 0.0f;
};

// Per-tick air-strafe projection values for the debug overlay / console.
// Filled by the Source movement dispatcher so the player can SEE which branch
// ran and why air speed was gained or not, instead of guessing.
struct MovementAirDebug {
    enum class Branch : uint8_t {
        None,
        Ground,
        Air
    };

    bool hasInput = false;
    bool applied = false;
    bool grounded = false;
    Branch branch = Branch::None;
    bool sourceBugCompatible = true;
    float horizontalSpeed = 0.0f;
    float finalHorizontalSpeed = 0.0f;
    float forwardMove = 0.0f;
    float sideMove = 0.0f;
    float wishSpeed = 0.0f;
    float cappedWishSpeed = 0.0f;
    float currentSpeed = 0.0f;   // dot(velocity, wishDir)
    float addSpeed = 0.0f;
    float accelSpeed = 0.0f;
    glm::vec2 wishVelocity{0.0f};
    glm::vec2 wishDir{0.0f};
    glm::vec2 horizontalVelocity{0.0f};
    float sourceWeight = 1.0f;
    float mouseFactor = 0.0f;
};

struct MovementDashMomentumProtectionState {
    bool active = false;
    glm::vec2 protectedMoveAxes{0.0f};
    bool usedCameraForwardFallback = false;
    uint32_t movementInputGeneration = 0;
};
struct MovementSprintState {
    bool inputDown = false;
    bool active = false;
    bool exhausted = false;
    float speedMultiplier = 1.0f;
    float stamina = 100.0f;
    float staminaMax = 100.0f;
    float recoveryDelaySeconds = 0.0f;
    float targetSpeedMps = 0.0f;
};

// Stable FNV-1a hash of an authored ladder id. Shared by the movement kernel
// and snapshot replication so a joining client can resolve the ladder block.
inline uint32_t movementLadderIdHash(const char* id)
{
    if (!id)
        return 0;
    uint32_t hash = 2166136261u;
    for (const unsigned char* p =
             reinterpret_cast<const unsigned char*>(id); *p; ++p) {
        hash ^= *p;
        hash *= 16777619u;
    }
    return hash;
}

// R-LADDER-01: persistent authored-ladder attachment state shared by the
// client prediction and server simulation kernels.
struct MovementLadderState {
    bool attached = false;
    std::array<char, 64> ladderId{};
    uint32_t ladderSerial = 0;
    // Per-actor attachment generation, incremented on each new attach. Carried
    // over snapshots so observers reject stale/duplicate attach state.
    uint16_t attachSerial = 0;
    glm::vec3 center{0.0f};
    float yawDegrees = 0.0f;
    float width = 1.2f;
    float thickness = 0.3f;
    float bottomZ = 0.0f;
    float topZ = 0.0f;
    glm::vec3 outward{0.0f, -1.0f, 0.0f};
    float localX = 0.0f;
    float sideSign = -1.0f;
    float climbSpeed = 4.0f;
    float climbVelocityZ = 0.0f;
    uint32_t detachReason = 0;
};

struct MovementState {
    MovementLifecycleIdentity lifecycle;
    bool movementEnabled = true;

    glm::vec3 position{0.0f};
    glm::vec3 baseVelocity{0.0f};
    glm::vec3 externalImpulse{0.0f};
    // Source-mode impulse shaping (persisted through Player conversion).
    float externalImpulseCarryTimerSeconds = 0.0f;
    float externalImpulseMagnitude = 0.0f;
    glm::vec2 lastInputMoveAxes{0.0f};
    glm::vec2 previousMoveAxes{0.0f};
    float yaw = 0.0f;
    float previousYaw = 0.0f;
    float sizeScale = 1.0f;

    MovementGroundState ground;
    MovementJumpState jump;
    MovementSprintState sprint;
    MovementDashState dash;
    MovementDownDashState downDash;
    MovementFreezeState freeze;
    MovementGroundReturnState groundReturn;
    MovementDashMomentumProtectionState dashMomentumProtection;
    MovementContactHistory contactHistory;
    MovementAirDebug airDebug;
    MovementLadderState ladder;
};

enum class MovementExternalEventType : uint8_t {
    AddImpulse,
    SetVelocity,
    Teleport,
    ContactReset,
    AttachToMovingSurface,
    DetachFromMovingSurface
};

struct MovementExternalEvent {
    MovementExternalEventType type = MovementExternalEventType::AddImpulse;
    MovementLifecycleIdentity targetLifecycle;
    uint32_t eventId = 0;
    uint32_t sourceEntityId = 0;
    glm::vec3 vector{0.0f};
    glm::vec3 point{0.0f};
    float scalar = 0.0f;
    float durationSeconds = 0.0f;
    bool authoritative = false;
};

inline bool movementEventMatchesLifecycle(const MovementExternalEvent& event,
                                          const MovementLifecycleIdentity& lifecycle)
{
    return sameMovementLifecycle(event.targetLifecycle, lifecycle);
}

// Hot-path movement event data. Keep this stack-only; do not add std::vector/std::string here.
struct MovementStepEvents {
    bool didGroundJump = false;
    bool didAirJump = false;
    bool leftGround = false;
    bool didDash = false;
    bool didDownDash = false;
    bool didLand = false;
    bool didFreeze = false;
    bool freezeStarted = false;
    bool freezeEnded = false;
    bool dashRejectedByFreeze = false;
    bool touchedGround = false;
    bool touchedWall = false;
    bool touchedCeiling = false;
    bool resetAirControlAbilities = false;
    bool abilitiesReset = false;
    bool airJumpRestored = false;
    bool dashRestored = false;
    bool downDashRestored = false;
    bool freezeRestored = false;
    bool groundReturnRestored = false;
    // R-LADDER-01 transitions for caller-owned event emission.
    bool ladderAttached = false;
    bool ladderDetached = false;
    bool ladderJumpedOff = false;
    bool ladderClimbing = false;
    bool ladderAttachRejected = false;
    int ladderRejectReason = 0; // 1 wrong_side, 2 out_of_bounds, 3 lateral
    int ladderDetachReason = 0; // 1 removed, 2 top, 3 bottom, 4 jump, 5 strafe
    std::array<char, 64> ladderId{};
    float ladderHeight = 0.0f;
    float ladderSpeed = 0.0f;
    uint8_t qualifyingContactCount = 0;
    uint8_t dedupedContactCount = 0;
    uint16_t contactOverflowCount = 0;
    MovementContactSet contacts;
};

struct MovementStepResult {
    MovementState state;
    MovementStepEvents events;
};

struct MovementVelocityView {
    glm::vec3 effectiveBaseVelocity{0.0f};
    glm::vec3 effectiveExternalImpulse{0.0f};
    float horizontalPassThrough = 1.0f;
};

inline float movementFreezeHorizontalPassThrough(float elapsedSeconds,
                                                 float durationSeconds = 5.0f,
                                                 float exponent = 4.0f)
{
    if (elapsedSeconds <= 0.0f)
        return 0.0f;
    if (durationSeconds <= 0.0f)
        return 1.0f;

    float t = elapsedSeconds / durationSeconds;
    if (t <= 0.0f)
        return 0.0f;
    if (t >= 1.0f)
        return 1.0f;
    return std::pow(t, exponent);
}

inline bool movementIsFinite(float value)
{
    return std::isfinite(value);
}

inline bool movementIsFinite(glm::vec2 value)
{
    return movementIsFinite(value.x) && movementIsFinite(value.y);
}

inline bool movementIsFinite(glm::vec3 value)
{
    return movementIsFinite(value.x) && movementIsFinite(value.y) &&
           movementIsFinite(value.z);
}

inline bool movementIsFinite(const MovementCommand& command)
{
    return movementIsFinite(command.moveAxes) &&
           movementIsFinite(command.horizontalCameraForward) &&
           movementIsFinite(command.lookYaw) &&
           movementIsFinite(command.lookPitch) &&
           movementIsFinite(command.movementHeldDurationSeconds);
}

inline bool movementIsFinite(const MovementState& state)
{
    return movementIsFinite(state.position) &&
           movementIsFinite(state.baseVelocity) &&
           movementIsFinite(state.externalImpulse) &&
           movementIsFinite(state.lastInputMoveAxes) &&
           movementIsFinite(state.previousMoveAxes) &&
           movementIsFinite(state.yaw) &&
           movementIsFinite(state.previousYaw) &&
           movementIsFinite(state.sizeScale) &&
           movementIsFinite(state.ground.groundNormal) &&
           movementIsFinite(state.ground.groundLostTimerSeconds) &&
           movementIsFinite(state.ground.airborneTimerSeconds) &&
           movementIsFinite(state.ground.landingCooldownSeconds) &&
           movementIsFinite(state.ground.worldContactLostTimerSeconds) &&
           movementIsFinite(state.jump.jumpIntentTimerSeconds) &&
           movementIsFinite(state.jump.coyoteTimerSeconds) &&
           movementIsFinite(state.dash.frictionOverride) &&
           movementIsFinite(state.freeze.timerSeconds) &&
           movementIsFinite(state.groundReturn.rechargeTimerSeconds) &&
           movementIsFinite(state.dashMomentumProtection.protectedMoveAxes);
}
