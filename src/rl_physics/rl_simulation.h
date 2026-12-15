#pragma once

// R-RL-ROCKETGPU-OWNER-01 / R-RL-ROCKETGPU-TICK-01:
// Stable engine-neutral contract for one production Rocket League simulation.
// Only standard-library and value types are visible here. No RocketGPU,
// RocketSim, Bullet, glm, render, network, config, or logging headers.

#include <cstdint>
#include <string>
#include <vector>

namespace rl_physics {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

// Quaternion in xyzw order, MiMITA world axes (x right, y forward, z up).
struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};

// Canonical semantic RL controls: throttle/steer/pitch/yaw/roll in [-1, 1].
struct Controls {
    float throttle = 0.0f;
    float steer = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    bool jump = false;
    bool boost = false;
    bool handbrake = false;
};

enum class BackendKind : uint8_t {
    Mimita = 0,
    RocketSim = 1,
    RocketGpu = 2,
};

inline const char* backendName(BackendKind backend) {
    switch (backend) {
    case BackendKind::Mimita: return "mimita";
    case BackendKind::RocketSim: return "rocketsim";
    case BackendKind::RocketGpu: return "rocketgpu";
    default: return "unknown";
    }
}

// MiMITA world units: metres, metres/second, radians/second.
struct CarSnapshot {
    uint32_t entityId = 0;
    uint32_t carId = 0;
    Vec3 position;
    Quat orientation;
    Vec3 velocity;
    Vec3 angularVelocity;
    // Backend-native values for trace/verification only; units are owned by
    // the selected backend (RocketGPU compat uses Unreal units for position).
    Vec3 nativePosition;
    Quat nativeOrientation;
    Vec3 nativeVelocity;
    bool onGround = false;
    bool wheelContact[4] = {false, false, false, false};
    // Authoritative solver dodge/jump availability. Never recomputed by UI.
    bool dodgeAvailable = false;
    bool hasJumped = false;
    bool hasDoubleJumped = false;
    bool hasFlipped = false;
    bool isFlipping = false;
    bool isJumping = false;
    bool isBoosting = false;
    bool isSupersonic = false;
    bool isAutoFlipping = false;
    // Authoritative presentation transition inputs.
    bool ballContact = false;
    bool carContact = false;
    uint32_t otherCarId = 0;
    Vec3 contactPosition;
    Vec3 contactNormal;
    float boost = 0.0f;
    // Authoritative handbrake solver value (smoothed 0..1), not raw input.
    float handbrake = 0.0f;
    float jumpTime = 0.0f;
    float flipTime = 0.0f;
    float airTime = 0.0f;
    float airTimeSinceJump = 0.0f;
    float autoFlipTimer = 0.0f;
    float autoFlipTorqueScale = 0.0f;
    Vec3 flipRelTorque;
    Controls lastControls;
};

struct BallSnapshot {
    uint32_t entityId = 0;
    Vec3 position;
    Quat orientation;
    Vec3 velocity;
    Vec3 angularVelocity;
    bool sleeping = false;
};

struct StateSnapshot {
    uint64_t tick = 0;
    uint32_t tickRateHz = 120;
    std::vector<CarSnapshot> cars;
    BallSnapshot ball;
};

struct BackendIdentity {
    BackendKind backend = BackendKind::Mimita;
    std::string name;
    std::string engineVersion;
    std::string revision;
    std::string librarySha256;
    std::string cacheKey;
    uint32_t tickRateHz = 120;
    std::string arenaManifestSha256;
    std::string geometryHash;
    uint64_t geometryTriangles = 0;
};

// Complete native simulation state. nativeState is opaque backend bytes and
// must never be converted through JSON or float formatting.
struct Checkpoint {
    uint64_t tick = 0;
    BackendIdentity identity;
    uint32_t schemaVersion = 1;
    std::string architecture;
    std::vector<uint8_t> nativeState;
};

// Optional native RocketGPU car geometry in MiMITA SI axes (X forward,
// Y right, Z up, metres/degrees). Absent keeps the backend's reference config.
struct NativeCarConfig {
    bool overrideReference = false;
    Vec3 hitboxSizeM;
    Vec3 hitboxOffsetM;
    Vec3 frontWheelsOffsetM;
    Vec3 backWheelsOffsetM;
    float frontWheelRadiusM = 0.125f;
    float backWheelRadiusM = 0.15f;
    float frontSuspensionRestM = 0.3875499f;
    float backSuspensionRestM = 0.3705499f;
    float steerAngleCurveDeg[6] = {
        30.570510864257812f, 18.294261932373047f, 10.429570198059082f,
        6.0558881759643555f, 4.874049186706543f, 1.9791786670684814f};
    float powerslideSteerCurveDeg[2] = {
        22.478458404541016f, 7.224311351776123f};
    float dodgeDeadzone = 0.5f;
    int body = 147;
    float spawnZM = 0.3602f;
    bool threeWheels = false;
};

struct SimulationCarInit {
    uint32_t carId = 0;
    uint32_t entityId = 0;
    bool orange = false;
    CarSnapshot state;
    NativeCarConfig nativeConfig;
};

struct SimulationInitialState {
    BallSnapshot ball;
    std::vector<SimulationCarInit> cars;
};

// Step ownership: only the current owner may advance the solver. Switching is
// an explicit atomic handoff; 0 releases ownership.
inline constexpr uint64_t kFreeplayStepOwner = 1;
inline constexpr uint64_t kLabStepOwner = 2;
inline constexpr uint64_t kVerificationStepOwner = 3;

struct StateDigest {
    uint64_t tick = 0;
    uint64_t hash = 0;
    uint64_t bytes = 0;
    std::string algorithm = "fnv1a64-native-full-state-v1";
};

struct WheelDiagnostics {
    bool contact = false;
    bool contactNormalValid = false;
    Vec3 contactNormal;
    bool suspensionAvailable = false;
    float suspensionCompression = 0.0f;
    float suspensionLength = 0.0f;
};

struct CarDiagnostics {
    uint32_t carId = 0;
    uint32_t entityId = 0;
    // Native geometry actually passed to the solver for this car. This is
    // captured from the applied solver configuration, not re-read from a
    // template, so presentation/debug overlays can distinguish template data
    // from effective native truth. Unsupported fields remain unavailable.
    bool nativeConfigAvailable = false;
    NativeCarConfig nativeConfig;
    bool onGround = false;
    bool worldContact = false;
    Vec3 worldContactNormal;
    bool ballContact = false;
    Vec3 ballContactPosition;
    Vec3 ballContactNormal;
    bool suspensionAvailable = false;
    WheelDiagnostics wheels[4];
};

struct DiagnosticsCapabilities {
    bool contacts = false;
    bool wheelContacts = false;
    bool contactNormals = false;
    bool suspension = false;
    bool collisionShapes = false;
};

struct SimulationDiagnostics {
    uint64_t tick = 0;
    DiagnosticsCapabilities capabilities;
    std::vector<CarDiagnostics> cars;
};

class Simulation {
public:
    virtual ~Simulation() = default;

    // Advance exactly one authoritative tick as the current owner. Returns
    // only after the solver has stepped and the state is readable.
    virtual bool step(std::string& error) = 0;
    // Explicit owner-checked step; fails if ownerId is not the current owner.
    virtual bool stepAs(uint64_t ownerId, std::string& error) = 0;
    // Atomically set or release (0) step ownership. A different owner must not
    // advance; callers hand off at a tick boundary.
    virtual bool setStepOwner(uint64_t ownerId, std::string& error) = 0;
    virtual uint64_t stepOwner() const = 0;
    // Immutable value copy. Render/UI may retain or alter it without touching
    // authoritative solver state.
    virtual StateSnapshot getState() const = 0;
    // Stage controls for the next step; latched until replaced or reset.
    virtual bool setControls(uint32_t carId, const Controls& controls,
                             std::string& error) = 0;
    // Replace one authoritative ball body at the current tick without
    // rebuilding the arena or disturbing any car. Backends that cannot do
    // this atomically report failure.
    virtual bool setBallState(const Vec3& position, const Quat& orientation,
                              const Vec3& velocity,
                              const Vec3& angularVelocity,
                              std::string& error) {
        (void)position; (void)orientation; (void)velocity;
        (void)angularVelocity; (void)error;
        error = "backend does not support authoritative ball state mutation";
        return false;
    }
    // Replace one car's pose/velocity, optionally clearing jump, dodge and
    // contact history so the next tick treats it as a fresh placement.
    virtual bool setCarState(uint32_t carId, const Vec3& position,
                             const Quat& orientation, const Vec3& velocity,
                             const Vec3& angularVelocity, bool resetState,
                             std::string& error) {
        (void)carId; (void)position; (void)orientation; (void)velocity;
        (void)angularVelocity; (void)resetState; (void)error;
        error = "backend does not support authoritative car state mutation";
        return false;
    }
    // Sandbox/debug boost override. When enabled the authoritative backend
    // keeps that car's boost at its configured maximum without changing the
    // normal consumption rate while disabled. Backends without an override
    // report failure rather than silently ignoring it.
    virtual bool setInfiniteBoost(uint32_t carId, bool enabled,
                                  std::string& error) {
        (void)carId;
        (void)enabled;
        error = "backend does not support infinite boost";
        return false;
    }
    // Must not alter solver state or tick.
    virtual bool saveCheckpoint(Checkpoint& out,
                                std::string& error) const = 0;
    // Validate and decode into fresh state before atomically replacing the
    // live state. Failure leaves the live simulation unchanged.
    virtual bool restoreCheckpoint(const Checkpoint& checkpoint,
                                   std::string& error) = 0;
    // Return to the construction initial state at tick 0.
    virtual bool reset(std::string& error) = 0;
    virtual uint64_t getTick() const = 0;
    virtual BackendIdentity getBackendIdentity() const = 0;

    // Direct native full-state transfer (wrapper config + all solver arrays,
    // including hidden contact/wheel/scratch state). Bytes are opaque and are
    // only valid for the same backend/arena identity and build.
    virtual bool saveFullState(std::vector<uint8_t>& nativeState,
                               std::string& error) const = 0;
    virtual bool loadFullState(const std::vector<uint8_t>& nativeState,
                               std::string& error) = 0;
    // Stable digest of the full native state at the current tick.
    virtual StateDigest getStateDigest(std::string& error) const = 0;
    // Read-only solver diagnostics for lab overlays. Unsupported quantities
    // are reported through capabilities instead of fabricated values.
    virtual bool getDiagnostics(SimulationDiagnostics& out,
                                std::string& error) const = 0;
};

// Active production simulation, or null when no RL simulation is active.
// Owned by Atlas; valid until backend switch/world reset.
Simulation* activeRlSimulation();

} // namespace rl_physics
