// 2026-11-24
/* purpose
* Load and hot-reload named vehicle control profiles from
* config/vehicle-profiles/*.json.
* A profile selects arcade behavior on the shared vehicle solver. It does not
* own a second car solver and does not replace vehicle templates.
* Does NOT spawn vehicles, simulate them, render, or send packets.
*/
#pragma once

#include <cstdint>
#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

struct VehicleBoostProfile {
    float max = 100.0f;
    float fullDrainTicks = 300.0f;
    float drainPerTick = 0.3333333f;
    // Acceleration style (SI). Rocket League applies force, not impulse.
    float groundAccelMps2 = 9.91666f;
    float airAccelMps2 = 10.58333f;
    float minBoostSeconds = 0.1f;
    float force = 0.0f;
    float airForce = 0.0f;
};

// Rocket League jump model: one instantaneous velocity change, then a sustained
// acceleration while the button is held, minus a short surface-adhesion term.
// Jump height is an output of gravity and these values, never a target.
struct VehicleJumpProfile {
    float immediateDeltaVelMps = 2.9167f;   // 291.667 uu/s
    // Creator-selected deterministic hold model, in 60 Hz client ticks.
    // 1..min is the minimum jump; min+1..max ramps linearly to the extra
    // delta-v; above max stays at the maximum. The old continuous
    // sustainedAccel fields remain for backwards-compatible profile reads.
    int minJumpHoldTicks = 5;
    int maxJumpHoldTicks = 15;
    float extraJumpDeltaVelMps = 2.9166f;
    float sustainedAccelMps2 = 14.5833f;    // 1460 uu/s^2
    float sustainedWindowSeconds = 0.2f;    // JUMP_MAX_TIME
    float minSustainSeconds = 0.025f;       // JUMP_MIN_TIME
    float preMinAccelScale = 0.62f;         // pre-minimum acceleration scale
    float stickyAccelMps2 = 3.25f;          // 325 uu/s^2
    int stickyTicks = 3;
    float doubleJumpDeltaVelMps = 2.9167f;  // 291.667 uu/s
    float doubleJumpWindowSeconds = 1.25f;  // DOUBLEJUMP_MAX_DELAY
    // Dodge activates from the magnitude of the rotational inputs.
    float dodgeDeadzone = 0.1f;
    // Test/dev only: allow more than one air jump. Default off; Rocket League
    // arms a flip only after all four wheels touch a surface again.
    bool infiniteJumps = false;
};

// Finite dodge program. Direction comes from (-pitch, yaw + roll). When the
// horizontal inputs cancel, direction and torque are zero but the dodge is
// still consumed, which is the Rocket League stall.
struct VehicleFlipProfile {
    float angularAccelPitch = 21.5f;
    float angularAccelRoll = 25.0f;
    float torqueSeconds = 0.65f;
    // A dodge is not air control. Without its own limit the shared air-control
    // clamp (5.5 rad/s) caps every flip at about 205 degrees.
    float maxAngularVelocity = 20.0f;
    float pitchLockSeconds = 1.0f;
    float initialDeltaVelMps = 5.0f;
    float forwardMaxSpeedScale = 1.0f;
    float sideMaxSpeedScale = 1.9f;
    float backwardMaxSpeedScale = 2.5f;
    float backwardScaleX = 16.0f / 15.0f;
    float zDampFactor = 0.35f;
    float zDampStartSeconds = 0.15f;
    float zDampEndSeconds = 0.21f;
    float directionCancelThreshold = 0.1f;
    // A deliberate opposite input at or above this cosine magnitude latches a
    // full cancel: dodge torque goes to zero and the flip-axis spin is damped.
    // Below it the cancel remains proportional.
    float cancelOppositeThreshold = 0.5f;
};

// Per-axis angular acceleration and damping. There is no shared budget: each
// axis obeys alpha = A*u - D*w, and only the combined |w| is clamped.
struct VehicleAirControlProfile {
    float pitchAccel = 12.46f;
    float yawAccel = 9.11f;
    float rollAccel = 38.34f;
    float pitchDamping = 2.88f;
    float yawDamping = 1.92f;
    float rollDamping = 4.80f;
    float maxAngularVelocity = 5.5f;
    bool inputScaledDamping = true;
    float throttleAirAccelMps2 = 0.6667f;
};

struct VehicleGroundProfile {
    float maxSpeedMps = 23.0f;
    float supersonicMps = 22.0f;
    float maxUnboostedMps = 14.1f;
    float coastingDecelMps2 = 5.25f;
    float brakingDecelMps2 = 35.0f;
    float throttleDeadzone = 0.001f;
    float powerslideRisePerSecond = 5.0f;
    float powerslideFallPerSecond = 2.0f;
    float powerslideLatFrictionScale = 0.1f;
    float powerslideLongFrictionMin = 0.5f;
    float powerslideLongFrictionMax = 0.9f;
    // Rocket League cars are rigid on the ground: tyre and suspension forces
    // never pitch or roll the chassis, so accelerating or reversing cannot tip
    // the car. When true, a grounded car keeps only its yaw rate and follows
    // the averaged wheel contact normal.
    bool attitudeLock = false;
    bool alignToSurface = true;
    // Grounded steering owns the yaw rate. A car cannot rotate in place, so a
    // car stopped or barely rolling turns less; the rate is the steered
    // maximum scaled by min(1, speed / 6). Radians per second.
    float maxYawRateRadPerSecond = 3.4f;
    float yawAccelRadPerSecond2 = 14.0f;
    // Degrees per second the chassis may rotate to follow the surface normal.
    float alignRateDegPerSecond = 480.0f;
};

// The one deliberate Rocket League gameplay impulse: a non-conserving velocity
// kick added to the ball on the first tick of a car contact. Configurable and
// switchable so pure physical simulation remains available.
struct VehicleBallHitProfile {
    bool extraImpulseEnabled = true;
    float extraImpulseScale = 1.0f;
    float extraImpulseZScale = 0.35f;
    float extraImpulseForwardScale = 0.65f;
    float extraImpulseMaxDeltaVelMps = 46.0f;
    // Do not apply the car->ball intent impulse to a resting roof dribble.
    float extraImpulseMinRelativeSpeedMps = 3.0f;
    std::vector<glm::vec2> extraImpulseCurve{
        {0.0f, 0.65f}, {5.0f, 0.65f}, {23.0f, 0.55f}, {46.0f, 0.30f}};
    float carBallFriction = 2.0f;
    float carBallRestitution = 0.0f;
};

// Surface behaviour that keeps cars on their wheels without a scripted pose.
struct VehicleSettleProfile {
    // Non-RL fallback. Rocket League has no guaranteed no-input righting; this
    // remains available for experiments but is off in the RL profiles.
    bool manualRightingEnabled = false;
    float stickyForceGravityScale = 0.5f;
    // Additional wall/ceiling term. RocketSim uses 1.0; the stylish profile
    // can use 1.5 to restore the older 2.5 g wall adhesion.
    float stickyWallGravityScale = 1.0f;
    float autoFlipImpulseMps = 2.0f;
    float autoFlipAngularAccel = 4.8f;
    float autoFlipSeconds = 0.4f;
    float autoFlipNormalZThreshold = 0.7071f;
    float autoFlipRollThresholdRad = 2.8f;
    float autoRollForceMps2 = 1.0f;
    float autoRollAngularAccel = 7.68f;
};


struct VehicleSteeringProfile {
    float maxAngleDeg = 35.0f;
    float speedFalloff = 0.45f;
    float returnRate = 6.0f;
};

struct VehiclePowerslideProfile {
    float gripScale = 0.3333333f;
};

struct VehicleWallProfile {
    float adhesionForce = 18000.0f;
    float adhesionMaxNormalUpDot = 0.35f;
    float slideGravityScale = 1.0f;
    // Contact-loss climb assist. While the car is boosting/throttling on a
    // wall or curve and the wheel rays briefly lose the surface (a seam or a
    // fast floor-to-wall transition), cancel this fraction of the outward
    // normal velocity per tick so the car curves with the wall instead of
    // leaving it ballistically. 0 disables.
    float climbAssistScale = 0.45f;
    float climbAssistMinSpeedMps = 8.0f;
};

struct VehicleBallContactProfile {
    float wheelImpulseScale = 0.18f;
    float chassisImpulseScale = 1.0f;
};

// Wheel contact envelope. The visual wheel has width; three rays across that
// width make the collider match it. The scales are live-tunable without
// changing the RocketSim radius/rest reference numbers. Defaults are 1.0.
struct VehicleWheelContactProfile {
    float widthScale = 1.0f;
    float radiusScale = 1.0f;
    float reachScale = 1.0f;
};

// Native physics experiment selectors (2026-12-13). Three localised
// source-difference treatments from the RocketSim/Bullet reference fork. Each
// one changes exactly one named operation, defaults to false, and keeps the
// baseline path byte-for-byte when false. This is a measurement surface, not a
// tuning surface: see docs/specs/vehicles/rl-freeplay-1to1.md §8a.
struct VehiclePhysicsExperimentProfile {
    // RocketSim sets the suspension relative velocity to zero when
    // dot(contactNormal, carUp) <= 0.1 instead of scaling it by the 10x
    // fallback reciprocal.
    bool alignSuspensionRelativeVelocityThreshold = false;
    // Sample the friction-curve input from the wheel-hardpoint velocity
    // (v + w x (hardpoint - COM)) instead of the contact-point velocity.
    bool sampleFrictionCurveAtWheelHardpoint = false;
    // Build the bilateral friction denominator from the actual contact lever
    // arm instead of the COM-height projected point. The impulse is still
    // applied at the projected point.
    bool calculateFrictionEffectiveMassAtContact = false;
};

// Live-tunable native physics constants (2026-12-14). Every field defaults to
// the value in vehicles/rl-constants.h, so an absent block or an absent key
// keeps the compile-time baseline exactly. Optional curve arrays replace the
// corresponding rl-constants.h curve when present; an empty array keeps the
// reference curve. This is the creator feel-tuning surface: edit the profile,
// it hot reloads, no rebuild.
struct VehiclePhysicsTuningProfile {
    float suspensionStiffness = 500.0f;
    float suspensionDampingCompression = 25.0f;
    float suspensionDampingRelaxation = 40.0f;
    float suspensionMaxTravelM = 0.12f;
    float suspensionSubtractionM = 0.05f;
    float suspensionForceScaleFront = 35.75f;
    float suspensionForceScaleBack = 54.265f;
    // Contact-normal denominator: above this the reciprocal is used, at or
    // below it the fallback reciprocal applies. On walls the denominator is
    // near zero, so these two numbers set wall suspension stiffness.
    float normalDotThreshold = 0.1f;
    float normalFallbackClipInv = 10.0f;
    // Wall/ceiling ray envelope beyond the suspension reach, evidence-only
    // unless a fore/aft probe finds a real in-reach hit.
    float wallExtraReachM = 0.20f;
    // Per-wheel normal impulse ceiling in newton-seconds per second.
    float impulseCapPerSecond = 12000.0f;
    // RocketSim resolveSingleBilateral scale and the mass/divisor term.
    float bilateralScale = 0.2f;
    float frictionMassDivisor = 3.0f;
    // Curve selection threshold for the side-speed ratio.
    float curveSideThresholdMps = 0.05f;
    // Per-wheel drive acceleration and the reduced scale below three contacts.
    float wheelDriveAccelMps2 = 4.0f;
    float wheelDriveReducedScale = 0.25f;
    // Creator-approved wall hold (R-RL-WALL-HOLD-01, 2026-12-14): once a wheel
    // has touched a wall, press the car into that surface so the rays keep
    // finding real contact. It invents no grounded state and adds no force on
    // the floor. Default off; the RL freeplay profile enables it.
    bool wallHoldEnable = false;
    float wallHoldAccelMps2 = 40.0f;
    int wallHoldGraceTicks = 240;
    // Optional curve overrides, (input, output). Empty keeps rl-constants.h.
    std::vector<glm::vec2> lateralFriction;
    std::vector<glm::vec2> handbrakeLatFrictionFactor;
    std::vector<glm::vec2> handbrakeLongFrictionFactor;
    std::vector<glm::vec2> steerAngleFromSpeed;
    std::vector<glm::vec2> powerslideSteerAngleFromSpeed;
};

struct VehicleProfile {
    std::string id;
    std::string description;
    // Provenance for the whole profile: which reference the numbers came from.
    std::string source = "rocketsim";
    // FNV-1a of the profile file bytes. A client and a server that load the
    // same file publish the same value, so a physics trial can reject a run
    // whose two processes disagree without comparing load order or clocks.
    uint64_t revision = 0;
    bool automatic = true;
    bool engineAutoStart = true;
    bool arcade = true;
    // Use the RocketSim car model (raycast suspension, friction at COM height,
    // no attitude lock, no wall assist). Enabled by the RL profiles only.
    bool rocketsimModel = false;
    // Show the enter/exit vehicle prompt by default for this profile. The
    // console vehicle_exit_prompt toggle still overrides it for the session.
    bool exitPrompt = false;
    // Allow the local player to enter a car with the F key. Rocket League
    // freeplay spawns the player already seated and a stray F press must not
    // take them out of the car, so the RL profiles disable manual entry.
    // Exiting an occupied car stays allowed.
    bool manualSeatEnter = true;
    // SI world constants used by the profile's derived values.
    float gravityMps2 = 6.5f;
    VehicleBoostProfile boost;
    VehicleJumpProfile jump;
    VehicleFlipProfile flip;
    VehicleAirControlProfile airControl;
    VehicleGroundProfile ground;
    VehicleSteeringProfile steering;
    VehiclePowerslideProfile powerslide;
    VehicleWallProfile wall;
    VehicleBallContactProfile ballContact;
    VehicleWheelContactProfile wheelContact;
    VehicleBallHitProfile ballHit;
    VehicleSettleProfile settle;
    VehiclePhysicsExperimentProfile physicsExperiment;
    VehiclePhysicsTuningProfile physicsTuning;
    // Logical action -> input action name (for example "boost" -> "mouse_left").
    std::unordered_map<std::string, std::string> bindings;
};

// Sample a profile piecewise-linear curve (input -> output), clamped at the
// ends. Used for the Rocket League extra-impulse scale.
float vehicleProfileCurveSample(const std::vector<glm::vec2>& curve, float input,
                                float fallback);

class VehicleProfileRegistry {
public:
    // A profile snapshot. Reloads publish a new snapshot instead of mutating the
    // live one, so a pointer handed to a caller can never be destroyed under it
    // by a concurrent reload. This is the fix for the launch crash where the
    // server tick rebuilt the registry while another thread read it.
    using ProfilePtr = std::shared_ptr<const VehicleProfile>;

    static VehicleProfileRegistry& instance();

    bool loadDirectory(const std::string& directory = "config/vehicle-profiles");
    bool pollReload();
    ProfilePtr find(const std::string& id) const;
    // Fallback when nothing named a profile (a client can miss the gamemode's
    // id and then has no key bindings at all). Deterministic: "rl_soccar" when
    // it exists, otherwise the first id in sorted order.
    ProfilePtr defaultProfile() const;
    std::vector<std::string> ids() const;

    uint64_t revision() const { return mRevision; }
    const std::string& directory() const { return mDirectory; }

private:
    VehicleProfileRegistry() = default;

    bool loadFile(const std::string& path, VehicleProfile& out) const;

    mutable std::shared_mutex mProfilesMutex;
    std::unordered_map<std::string, ProfilePtr> mProfiles;
    std::unordered_map<std::string, std::string> mProfilePaths;
    std::unordered_map<std::string, int64_t> mFileTimes;
    std::string mDirectory = "config/vehicle-profiles";
    uint64_t mRevision = 0;
};
