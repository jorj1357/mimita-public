#pragma once
// Rocket League / RocketSim reference constants in SI units.
//
// This is the single source of truth for the Rocket League profile port. Every
// value is copied from RocketSim (MIT), commit
// c2baacb8f4b441dd8505e63c2aeb5a1679b60b02, and converted from Unreal Units
// (cm) to metres where 1 uu = 0.01 m and 1 uu/s^2 = 0.01 m/s^2.
//
// Provenance tags:
//   [RLConst]   -> RocketSim src/RLConst.h
//   [CarConfig] -> RocketSim src/Sim/Car/CarConfig/CarConfig.cpp
//   [Car]       -> RocketSim src/Sim/Car/Car.cpp
//   [Vehicle]   -> RocketSim src/Sim/btVehicleRL/btVehicleRL.cpp
//   [Ball]      -> RocketSim src/Sim/Ball/Ball.cpp
// Do not edit a value here without citing the source or a measured run.
//
// The JSON vehicle profile remains the runtime surface; this header is the
// compile-time contract the port and the parity harness read.

#include <array>
#include <cmath>
#include <cstdint>

namespace mimita::rl {

constexpr float kUnrealUnitMeters = 0.01f;
constexpr float uu(float value) { return value * kUnrealUnitMeters; }

// ── World / bodies ──────────────────────────────────────────────────────
constexpr float kGravityMps2 = -6.5f;              // [RLConst] GRAVITY_Z -650 uu
constexpr float kCarMassKg = 180.0f;               // [RLConst] CAR_MASS_BT
constexpr float kBallMassKg = 30.0f;               // [RLConst] CAR_MASS_BT / 6
constexpr float kCarMaxSpeedMps = 23.0f;           // [RLConst] CAR_MAX_SPEED 2300 uu
constexpr float kBallMaxSpeedMps = 60.0f;          // [RLConst] BALL_MAX_SPEED 6000 uu
constexpr float kCarMaxAngularRad = 5.5f;          // [RLConst] CAR_MAX_ANG_SPEED
constexpr float kBallMaxAngularRad = 6.0f;         // [RLConst] BALL_MAX_ANG_SPEED (verify, see plan §11)
constexpr float kSupersonicStartMps = 22.0f;       // [RLConst] 2200 uu
constexpr float kSupersonicMaintainMps = 21.0f;    // [RLConst] 2100 uu
constexpr float kSupersonicMaintainSeconds = 1.0f; // [RLConst]

// ── Boost ───────────────────────────────────────────────────────────────
constexpr float kBoostMax = 100.0f;                          // [RLConst]
constexpr float kBoostUsedPerSecond = kBoostMax / 3.0f;      // [RLConst]
constexpr float kBoostMinSeconds = 0.1f;                     // [RLConst]
constexpr float kBoostGroundAccelMps2 = 9.9166667f;          // [RLConst] 2975/3 uu
constexpr float kBoostAirAccelMps2 = 10.5833333f;            // [RLConst] 3175/3 uu
constexpr float kBoostSpawnAmount = kBoostMax / 3.0f;        // [RLConst]

// ── Jump / dodge / air control ──────────────────────────────────────────
constexpr float kJumpImmediateMps = 2.9166667f;       // [RLConst] 875/3 uu
constexpr float kJumpAccelMps2 = 14.5833333f;         // [RLConst] 4375/3 uu
constexpr float kJumpMinSeconds = 0.025f;             // [RLConst]
constexpr float kJumpMaxSeconds = 0.2f;               // [RLConst]
constexpr float kJumpPreMinAccelScale = 0.62f;        // [Car]
constexpr float kJumpResetPadSeconds = 0.025f;        // 1/40 [RLConst]
constexpr float kDoubleJumpMaxDelaySeconds = 1.25f;   // [RLConst]
constexpr float kAirThrottleAccelMps2 = 0.6666667f;   // [RLConst] 200/3 uu

constexpr float kFlipTorqueSeconds = 0.65f;           // [RLConst]
constexpr float kFlipTorqueMinSeconds = 0.41f;        // [RLConst]
constexpr float kFlipPitchLockSeconds = 1.0f;         // [RLConst]
constexpr float kFlipPitchLockExtraSeconds = 0.3f;    // [RLConst]
constexpr float kFlipInitialVelMps = 5.0f;            // [RLConst] 500 uu
constexpr float kFlipForwardScale = 1.0f;             // [RLConst]
constexpr float kFlipSideScale = 1.9f;                // [RLConst]
constexpr float kFlipBackwardScale = 2.5f;            // [RLConst]
constexpr float kFlipBackwardScaleX = 16.0f / 15.0f;  // [RLConst]
constexpr float kFlipZDamp = 0.35f;                   // [RLConst]
constexpr float kFlipZDampStartSeconds = 0.15f;       // [RLConst]
constexpr float kFlipZDampEndSeconds = 0.21f;         // [RLConst]
constexpr float kFlipTorqueX = 260.0f;                // [RLConst]
constexpr float kFlipTorqueY = 224.0f;                // [RLConst]
constexpr float kDodgeDeadzone = 0.5f;                // [CarConfig] dodgeDeadzone

// Air control torque/damping in RocketSim torque units, scaled by
// CAR_TORQUE_SCALE. The port must apply them through the body inertia, not as
// raw angular acceleration.
constexpr float kCarTorqueScale = 0.0959931f;         // [RLConst] 2*pi/2^16*1000
constexpr float kAirTorquePitch = 130.0f;             // [RLConst]
constexpr float kAirTorqueYaw = 95.0f;                // [RLConst]
constexpr float kAirTorqueRoll = 400.0f;              // [RLConst]
constexpr float kAirDampingPitch = 30.0f;             // [RLConst]
constexpr float kAirDampingYaw = 20.0f;               // [RLConst]
constexpr float kAirDampingRoll = 50.0f;              // [RLConst]

// ── Settling assists ────────────────────────────────────────────────────
constexpr float kStickyForceGravityScale = 0.5f;      // [Car] _UpdateWheels
constexpr float kAutoRollForceMps2 = 1.0f;            // [RLConst] CAR_AUTOROLL_FORCE 100 uu
constexpr float kAutoRollTorque = 80.0f;              // [RLConst]
constexpr float kAutoFlipImpulseMps = 2.0f;           // [RLConst] 200 uu
constexpr float kAutoFlipTorque = 50.0f;              // [RLConst]
constexpr float kAutoFlipSeconds = 0.4f;              // [RLConst]
constexpr float kAutoFlipNormalZ = 0.7071068f;        // sqrt(1/2)
constexpr float kAutoFlipRollRad = 2.8f;              // [RLConst]

// ── Collision matrix ────────────────────────────────────────────────────
struct SurfacePair { float friction; float restitution; };
constexpr SurfacePair kCarWorld{0.3f, 0.3f};          // CARWORLD_COLLISION_*
constexpr SurfacePair kCarBall{2.0f, 0.0f};           // CARBALL_COLLISION_*
constexpr SurfacePair kBallWorld{0.35f, 0.6f};        // BALL_FRICTION / BALL_RESTITUTION
constexpr SurfacePair kCarCar{0.09f, 0.1f};           // CARCAR_COLLISION_*
constexpr SurfacePair kArena{0.6f, 0.3f};             // ARENA_COLLISION_*
constexpr float kCarBodyFriction = 0.3f;              // CAR_COLLISION_FRICTION
constexpr float kCarBodyRestitution = 0.1f;           // CAR_COLLISION_RESTITUTION
constexpr float kBallRadiusMeters = 0.9125f;          // BALL_COLLISION_RADIUS_SOCCAR 91.25 uu
constexpr float kBallRestHeightMeters = 0.9315f;      // BALL_REST_Z 93.15 uu
constexpr float kBallDragPerSecond = 0.03f;           // BALL_DRAG
constexpr float kBallCarExtraZScale = 0.35f;          // BALL_CAR_EXTRA_IMPULSE_Z_SCALE
constexpr float kBallCarExtraForwardScale = 0.65f;    // BALL_CAR_EXTRA_IMPULSE_FORWARD_SCALE
constexpr float kBallCarExtraMaxDeltaMps = 46.0f;     // 4600 uu

// ── Octane ──────────────────────────────────────────────────────────────
// [CarConfig] HITBOX_SIZES[0] etc. Public hitbox tables are larger than the
// simulated hitbox; these reproduce the real inertia matrix.
struct WheelPair {
    float radiusM;
    float suspensionRestM;
    float offsetX;
    float offsetY;   // mirrored for the second wheel
    float offsetZ;
};
struct CarConfig {
    float hitboxLengthM;
    float hitboxWidthM;
    float hitboxHeightM;
    float hitboxOffsetX;
    float hitboxOffsetZ;
    WheelPair front;
    WheelPair back;
    float dodgeDeadzone;
};
constexpr CarConfig kOctane{
    1.20507f, 0.866994f, 0.386591f,
    0.138757f, 0.20755f,
    {0.125f, 0.38755f, 0.5125f, 0.2590f, 0.20755f},
    {0.15f, 0.37055f, -0.3375f, 0.2950f, 0.20755f},
    kDodgeDeadzone,
};

// ── BTVehicle suspension ────────────────────────────────────────────────
// [RLConst] BTVehicle + [Vehicle] usage. Bullet's suspension stiffness is in
// per-metre force terms; the port must use the same formula:
//   force = (rest - length) * stiffness * clippedInvDot
//           - damping * relativeVelocity
//   force *= front/back force scale, clamped >= 0
// and apply it at the contact point. Friction is applied at the contact point
// projected to the centre-of-mass height (btVehicleRL::applyFrictionImpulses).
constexpr float kSuspensionStiffness = 500.0f;
constexpr float kSuspensionDampingCompression = 25.0f;
constexpr float kSuspensionDampingRelaxation = 40.0f;
constexpr float kSuspensionMaxTravelM = 0.12f;
constexpr float kSuspensionSubtractionM = 0.05f;
constexpr float kSuspensionForceScaleFront = 35.75f;
constexpr float kSuspensionForceScaleBack = 54.265f;
// [Vehicle] btVehicleRL::rayCast: when the ray is shorter than
// rest + radius - SUSPENSION_SUBTRACTION, resolveSingleCollision pushes the
// chassis out and stores m_extraPushback. The port applies that as a bounded
// normal impulse shared across the four wheels.
constexpr float kSuspensionPushbackMaxSpeedMps = 4.0f;
constexpr float kSuspensionPushbackWheelShare = 0.25f;

// ── Curves (piecewise linear, input/output as noted) ────────────────────
struct LinearPoint { float in; float out; };
template <std::size_t N>
constexpr float curve(const std::array<LinearPoint, N>& points, float in)
{
    if (in <= points.front().in)
        return points.front().out;
    for (std::size_t i = 1; i < N; ++i)
    {
        if (in <= points[i].in)
        {
            const float span = points[i].in - points[i - 1].in;
            if (span <= 0.0f)
                return points[i].out;
            const float t = (in - points[i - 1].in) / span;
            return points[i - 1].out + (points[i].out - points[i - 1].out) * t;
        }
    }
    return points.back().out;
}

// Input: forward speed in m/s. Output: drive torque factor.
constexpr std::array<LinearPoint, 3> kDriveSpeedTorque{{
    {0.0f, 1.0f}, {14.0f, 0.1f}, {14.1f, 0.0f}}};

// Input: forward speed in m/s. Output: max steering angle in radians.
constexpr std::array<LinearPoint, 6> kSteerAngleFromSpeed{{
    {0.0f, 0.53356f}, {5.0f, 0.31930f}, {10.0f, 0.18203f},
    {15.0f, 0.10570f}, {17.5f, 0.08507f}, {30.0f, 0.03454f}}};

// RocketSim POWERSLIDE_STEER_ANGLE_FROM_SPEED_CURVE (2500 uu/s = 25 m/s).
// RocketSim blends this with the normal curve by handbrakeVal; at medium speed
// it is larger, which is what makes a powerslide U-turn tight.
constexpr std::array<LinearPoint, 2> kPowerslideSteerAngleFromSpeed{{
    {0.0f, 0.39235f}, {25.0f, 0.12610f}}};

// RocketSim HANDBRAKE_LAT/LONG_FRICTION_FACTOR_CURVE. Lateral is a constant
// 0.1; longitudinal fades 0.5 -> 0.9 as the slip curve rises.
constexpr std::array<LinearPoint, 1> kHandbrakeLatFrictionFactor{{
    {0.0f, 0.1f}}};
constexpr std::array<LinearPoint, 2> kHandbrakeLongFrictionFactor{{
    {0.0f, 0.5f}, {1.0f, 0.9f}}};

// Input: sideSpeed / (sideSpeed + forwardSpeed). Output: lateral friction.
constexpr std::array<LinearPoint, 2> kLateralFriction{{
    {0.0f, 1.0f}, {1.0f, 0.2f}}};

// Input: contact normal z. Output: non-sticky friction scale.
constexpr std::array<LinearPoint, 3> kNonStickyFriction{{
    {0.0f, 0.1f}, {0.7075f, 0.5f}, {1.0f, 1.0f}}};

// Input: relative speed in m/s. Output: ball extra-impulse factor.
constexpr std::array<LinearPoint, 4> kBallExtraImpulse{{
    {0.0f, 0.65f}, {5.0f, 0.65f}, {23.0f, 0.55f}, {46.0f, 0.30f}}};

} // namespace mimita::rl
