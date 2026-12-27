#include "physics/collision-primitives.h"
#include "physics/config.h"
#include "vehicles/rocketsim-backend.h"

#include "physics/physical-entity.h"
#include "rl_physics/rl_rocketgpu_simulation.h"
#include "vehicles/rl-input-controls.h"
#include "vehicles/rl-physics-owner.h"
#include "vehicles/vehicle-profile.h"
#include "vehicles/vehicle-system.h"
#include "vehicles/vehicle-types.h"
#include "debug/structured-log.h"
#include "gamemode/map-config.h"
#include "world/world.h"

#include "world/world-collision.h"
#include <RocketSim.h>
#include <rocketsim-build-identity.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <stdexcept>

namespace {

constexpr float kRocketSimUnitsPerMeter = 50.0f;

glm::mat3 basisSwap() {
    glm::mat3 k(1.0f);
    k[0] = glm::vec3(0.0f, 1.0f, 0.0f);
    k[1] = glm::vec3(1.0f, 0.0f, 0.0f);
    return k;
}

rl_physics::Vec3 positionToCore(const glm::vec3& v) {
    return rl_physics::Vec3{v.y * kRocketSimUnitsPerMeter,
                            v.x * kRocketSimUnitsPerMeter,
                            v.z * kRocketSimUnitsPerMeter};
}

glm::vec3 positionToMiMita(const rl_physics::Vec3& v) {
    return glm::vec3(v.y, v.x, v.z) / kRocketSimUnitsPerMeter;
}

rl_physics::Vec3 angularToCore(const glm::vec3& v) {
    return rl_physics::Vec3{-v.y, -v.x, -v.z};
}

glm::vec3 angularToMiMita(const rl_physics::Vec3& v) {
    return glm::vec3(-v.y, -v.x, -v.z);
}

rl_physics::Mat3 orientationToCore(const glm::quat& q) {
    const glm::mat3 k = basisSwap();
    const glm::mat3 m = k * glm::mat3_cast(glm::normalize(q)) * k;
    return rl_physics::Mat3{
        rl_physics::Vec3{m[0].x, m[0].y, m[0].z},
        rl_physics::Vec3{m[1].x, m[1].y, m[1].z},
        rl_physics::Vec3{m[2].x, m[2].y, m[2].z}};
}

glm::quat orientationToMiMita(const rl_physics::Mat3& r) {
    glm::mat3 rs;
    rs[0] = glm::vec3(r.forward.x, r.forward.y, r.forward.z);
    rs[1] = glm::vec3(r.right.x, r.right.y, r.right.z);
    rs[2] = glm::vec3(r.up.x, r.up.y, r.up.z);
    const glm::mat3 k = basisSwap();
    return glm::normalize(glm::quat_cast(k * rs * k));
}

rl_physics::Quat quatToSnapshot(const glm::quat& q) {
    const glm::quat normalized = glm::normalize(q);
    return rl_physics::Quat{normalized.x, normalized.y, normalized.z,
                            normalized.w};
}

glm::quat quatFromSnapshot(const rl_physics::Quat& q) {
    const glm::quat value(q.w, q.x, q.y, q.z);
    if (glm::dot(value, value) <= 1e-12f)
        return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    return glm::normalize(value);
}

void syncBodyFromMiMita(rl_physics::BodyState& to, const PhysicalEntity& from) {
    to.position = positionToCore(glm::vec3(from.transform[3]));
    to.rotation = orientationToCore(from.orientation);
    to.velocity = positionToCore(from.velocity);
    to.angularVelocity = angularToCore(from.angularVelocity);
}

void syncBodyToMiMita(PhysicalEntity& to, const rl_physics::BodyState& from) {
    to.previousTransform = to.transform;
    to.orientation = orientationToMiMita(from.rotation);
    to.transform = glm::mat4_cast(to.orientation);
    to.transform[3] = glm::vec4(positionToMiMita(from.position), 1.0f);
    to.velocity = positionToMiMita(from.velocity);
    to.angularVelocity = angularToMiMita(from.angularVelocity);
    to.sleeping = false;
}

void syncSnapshotBodyToMiMita(PhysicalEntity& to,
                              const rl_physics::Vec3& position,
                              const rl_physics::Quat& orientation,
                              const rl_physics::Vec3& velocity,
                              const rl_physics::Vec3& angularVelocity) {
    // Preserve the previous authoritative step for render interpolation. The
    // entity fixed-tick loop skips external-owned bodies, so this bridge must
    // advance previousTransform before publishing the new pose.
    to.previousTransform = to.transform;
    to.orientation = quatFromSnapshot(orientation);
    to.transform = glm::mat4_cast(to.orientation);
    to.transform[3] = glm::vec4(position.x, position.y, position.z, 1.0f);
    to.velocity = glm::vec3(velocity.x, velocity.y, velocity.z);
    to.angularVelocity =
        glm::vec3(angularVelocity.x, angularVelocity.y, angularVelocity.z);
    to.sleeping = false;
}

rl_physics::CarSnapshot captureCarSnapshot(const VehicleState& vehicle,
                                           const PhysicalEntity& entity) {
    rl_physics::CarSnapshot snapshot;
    snapshot.carId = vehicle.id;
    snapshot.entityId = entity.id;
    const glm::vec3 position(entity.transform[3]);
    snapshot.position = rl_physics::Vec3{position.x, position.y, position.z};
    snapshot.orientation = quatToSnapshot(entity.orientation);
    snapshot.velocity = rl_physics::Vec3{entity.velocity.x, entity.velocity.y,
                                         entity.velocity.z};
    snapshot.angularVelocity =
        rl_physics::Vec3{entity.angularVelocity.x, entity.angularVelocity.y,
                         entity.angularVelocity.z};
    snapshot.onGround = entity.vehicleWheelContacts >= 3;
    for (int wheel = 0; wheel < 4; ++wheel) {
        if (wheel < static_cast<int>(vehicle.wheels.size()))
            snapshot.wheelContact[wheel] = vehicle.wheels[wheel].grounded;
    }
    snapshot.dodgeAvailable = snapshot.onGround ||
        (!vehicle.hasFlipped && vehicle.jumpCount < 2 &&
         vehicle.airTimeSinceJump < 1.25f);
    snapshot.hasJumped = vehicle.hasJumped;
    snapshot.hasDoubleJumped = vehicle.jumpCount >= 2;
    snapshot.hasFlipped = vehicle.hasFlipped;
    snapshot.isFlipping = vehicle.isFlipping;
    snapshot.isJumping = vehicle.isJumping;
    snapshot.isBoosting = vehicle.boostActive;
    snapshot.boost = std::clamp(vehicle.boostCharge, 0.0f, 100.0f);
    snapshot.handbrake = vehicle.handbrakeVal;
    snapshot.jumpTime = vehicle.jumpTimer;
    snapshot.flipTime = vehicle.flipTimer;
    snapshot.airTimeSinceJump = vehicle.airTimeSinceJump;
    snapshot.isAutoFlipping = vehicle.isAutoFlipping;
    snapshot.autoFlipTimer = vehicle.autoFlipTimer;
    snapshot.autoFlipTorqueScale = vehicle.autoFlipTorqueScale;
    snapshot.flipRelTorque = rl_physics::Vec3{
        vehicle.flipTorqueLocal.x, vehicle.flipTorqueLocal.y,
        vehicle.flipTorqueLocal.z};
    snapshot.lastControls.throttle =
        std::clamp(vehicle.throttle - vehicle.brake, -1.0f, 1.0f);
    snapshot.lastControls.steer = -vehicle.steer;
    snapshot.lastControls.pitch = -vehicle.pitchInput;
    snapshot.lastControls.yaw = -vehicle.yawInput;
    snapshot.lastControls.roll = -vehicle.rollInput;
    snapshot.lastControls.jump = vehicle.jumpHeldPrev;
    snapshot.lastControls.boost = vehicle.boostInput > 0.5f;
    snapshot.lastControls.handbrake =
        vehicle.powerslide || vehicle.handbrake > 0.5f;
    return snapshot;
}

rl_physics::BallSnapshot captureBallSnapshot(const PhysicalEntity& entity) {
    rl_physics::BallSnapshot snapshot;
    snapshot.entityId = entity.id;
    const glm::vec3 position(entity.transform[3]);
    snapshot.position = rl_physics::Vec3{position.x, position.y, position.z};
    snapshot.orientation = quatToSnapshot(entity.orientation);
    snapshot.velocity = rl_physics::Vec3{entity.velocity.x, entity.velocity.y,
                                         entity.velocity.z};
    snapshot.angularVelocity =
        rl_physics::Vec3{entity.angularVelocity.x, entity.angularVelocity.y,
                         entity.angularVelocity.z};
    snapshot.sleeping = false;
    return snapshot;
}

rl_physics::CarState snapshotToCarState(
    const rl_physics::CarSnapshot& snapshot) {
    rl_physics::CarState out;
    out.body.position = positionToCore(
        glm::vec3(snapshot.position.x, snapshot.position.y, snapshot.position.z));
    out.body.rotation =
        orientationToCore(quatFromSnapshot(snapshot.orientation));
    out.body.velocity = positionToCore(
        glm::vec3(snapshot.velocity.x, snapshot.velocity.y, snapshot.velocity.z));
    out.body.angularVelocity = angularToCore(glm::vec3(
        snapshot.angularVelocity.x, snapshot.angularVelocity.y,
        snapshot.angularVelocity.z));
    out.isOnGround = snapshot.onGround;
    for (int i = 0; i < 4; ++i)
        out.wheelsWithContact[i] = snapshot.wheelContact[i];
    out.hasJumped = snapshot.hasJumped;
    out.hasDoubleJumped = snapshot.hasDoubleJumped;
    out.hasFlipped = snapshot.hasFlipped;
    out.dodgeAvailable = snapshot.dodgeAvailable;
    out.ballContact = snapshot.ballContact;
    out.carContact = snapshot.carContact;
    out.otherCarId = snapshot.otherCarId;
    out.contactPosition = {snapshot.contactPosition.x,
                           snapshot.contactPosition.y,
                           snapshot.contactPosition.z};
    out.contactNormal = {snapshot.contactNormal.x,
                         snapshot.contactNormal.y,
                         snapshot.contactNormal.z};
    out.flipRelTorque = rl_physics::Vec3{
        -snapshot.flipRelTorque.y, -snapshot.flipRelTorque.x,
        -snapshot.flipRelTorque.z};
    out.jumpTime = snapshot.jumpTime;
    out.flipTime = snapshot.flipTime;
    out.isFlipping = snapshot.isFlipping;
    out.isJumping = snapshot.isJumping;
    out.airTime = snapshot.airTime;
    out.airTimeSinceJump = snapshot.airTimeSinceJump;
    out.boost = snapshot.boost;
    out.handbrakeVal = snapshot.handbrake;
    out.isBoosting = snapshot.isBoosting;
    out.isSupersonic = snapshot.isSupersonic;
    out.isAutoFlipping = snapshot.isAutoFlipping;
    out.autoFlipTimer = snapshot.autoFlipTimer;
    out.autoFlipTorqueScale = snapshot.autoFlipTorqueScale;
    out.lastControls.jump = snapshot.lastControls.jump;
    out.lastControls.boost = snapshot.lastControls.boost;
    out.lastControls.handbrake = snapshot.lastControls.handbrake;
    out.lastControls.throttle = snapshot.lastControls.throttle;
    out.lastControls.steer = snapshot.lastControls.steer;
    out.lastControls.pitch = snapshot.lastControls.pitch;
    out.lastControls.yaw = snapshot.lastControls.yaw;
    out.lastControls.roll = snapshot.lastControls.roll;
    return out;
}

rl_physics::CarConfig makeCarConfig(const VehicleSpec& spec) {
    rl_physics::CarConfig config = rl_physics::Core::presetCarConfig(0);
    const glm::vec3 half = glm::length(spec.collisionHalfExtents) > 1e-4f
        ? spec.collisionHalfExtents : spec.halfExtents;
    const glm::vec3 size = glm::max(half * 2.0f, glm::vec3(0.1f));
    config.hitboxSize = rl_physics::Vec3{
        size.y * kRocketSimUnitsPerMeter,
        size.x * kRocketSimUnitsPerMeter,
        size.z * kRocketSimUnitsPerMeter};
    config.hitboxPosOffset = rl_physics::Vec3{
        spec.collisionCenter.y * kRocketSimUnitsPerMeter,
        spec.collisionCenter.x * kRocketSimUnitsPerMeter,
        spec.collisionCenter.z * kRocketSimUnitsPerMeter};
    if (spec.wheels.size() >= 4) {
        const VehicleWheelSpec& front = spec.wheels[0];
        const VehicleWheelSpec& rear = spec.wheels[2];
        config.frontWheels.connectionPointOffset = rl_physics::Vec3{
            front.hub.y * kRocketSimUnitsPerMeter,
            front.hub.x * kRocketSimUnitsPerMeter,
            front.hub.z * kRocketSimUnitsPerMeter};
        config.backWheels.connectionPointOffset = rl_physics::Vec3{
            rear.hub.y * kRocketSimUnitsPerMeter,
            rear.hub.x * kRocketSimUnitsPerMeter,
            rear.hub.z * kRocketSimUnitsPerMeter};
        config.frontWheels.wheelRadius =
            front.radius * kRocketSimUnitsPerMeter;
        config.backWheels.wheelRadius =
            rear.radius * kRocketSimUnitsPerMeter;
        config.frontWheels.suspensionRestLength =
            front.restLength * kRocketSimUnitsPerMeter;
        config.backWheels.suspensionRestLength =
            rear.restLength * kRocketSimUnitsPerMeter;
    }
    return config;
}

void syncCarFromMiMita(rl_physics::CarState& state,
                       const VehicleState& vehicle,
                       const PhysicalEntity& entity) {
    syncBodyFromMiMita(state.body, entity);
    state.boost = std::clamp(vehicle.boostCharge, 0.0f, 100.0f);
    state.hasJumped = vehicle.hasJumped;
    state.hasDoubleJumped = vehicle.jumpCount >= 2;
    state.hasFlipped = vehicle.hasFlipped;
    state.isFlipping = vehicle.isFlipping;
    state.isJumping = vehicle.isJumping;
    state.jumpTime = vehicle.jumpTimer;
    state.flipTime = vehicle.flipTimer;
    state.airTimeSinceJump = vehicle.airTimeSinceJump;
    state.flipRelTorque = angularToCore(vehicle.flipTorqueLocal);
    state.lastControls.jump = vehicle.jumpHeldPrev;
    state.isAutoFlipping = vehicle.isAutoFlipping;
    state.autoFlipTimer = vehicle.autoFlipTimer;
    state.autoFlipTorqueScale = vehicle.autoFlipTorqueScale;
    for (int wheel = 0; wheel < 4; ++wheel)
        state.wheelsWithContact[wheel] = vehicle.wheels[wheel].grounded;
    state.isOnGround = entity.vehicleWheelContacts >= 3;
}

} // namespace

struct RocketSimBackend::RocketGpuState {
    std::unique_ptr<rl_physics::Simulation> simulation;
    rl_physics::SimulationInitialState initial;
    std::unordered_map<uint32_t, rl_physics::Controls> pendingControls;
    std::unordered_map<uint32_t, rl_physics::CarSnapshot> latestCars;
    rl_physics::BallSnapshot latestBall;
    rl_physics::BackendIdentity identity;
    std::unordered_map<uint32_t, bool> infiniteBoost;
    // Fingerprint of the native CarConfig last applied per vehicle so live
    // template edits trigger a state-preserving simulation recreation.
    std::unordered_map<uint32_t, uint64_t> appliedCarConfig;
    std::unordered_map<uint32_t, uint64_t> appliedCarConfigRevision;
    uint64_t nextCarConfigRevision = 0;
    bool hasBall = false;
    bool recreatePending = false;
};

namespace {
uint64_t nativeCarConfigFingerprint(const VehicleSpec& spec,
                                    const rl_physics::NativeCarConfig& native)
{
    uint64_t h = 1469598103934665603ull;
    const auto mix = [&h](const void* data, size_t bytes) {
        const auto* p = static_cast<const unsigned char*>(data);
        for (size_t i = 0; i < bytes; ++i) {
            h ^= p[i];
            h *= 1099511628211ull;
        }
    };
    auto addf = [&mix](float v) { mix(&v, sizeof(v)); };
    auto addv = [&addf](const auto& v) { addf(v.x); addf(v.y); addf(v.z); };
    mix(&native.overrideReference, sizeof(native.overrideReference));
    addv(native.hitboxSizeM); addv(native.hitboxOffsetM);
    addv(native.frontWheelsOffsetM); addv(native.backWheelsOffsetM);
    addf(native.frontWheelRadiusM); addf(native.backWheelRadiusM);
    addf(native.frontSuspensionRestM); addf(native.backSuspensionRestM);
    for (float v : native.steerAngleCurveDeg) addf(v);
    for (float v : native.powerslideSteerCurveDeg) addf(v);
    addf(native.dodgeDeadzone);
    mix(&native.body, sizeof(native.body));
    addf(native.spawnZM);
    mix(&native.threeWheels, sizeof(native.threeWheels));
    (void)spec;
    return h;
}
} // namespace

RocketSimBackend& RocketSimBackend::instance() {
    static RocketSimBackend backend;
    return backend;
}

RocketSimBackend::~RocketSimBackend() {
    reset();
}

void RocketSimBackend::selectBackend(RLPhysicsBackendKind kind) {
    if (mKind != kind)
        reset();
    mKind = kind;
}

const char* RocketSimBackend::backendName() const {
    return mKind == RLPhysicsBackendKind::RocketGpu ? "rocketgpu" : "rocketsim";
}

const char* RocketSimBackend::stepOperation() const {
    return mKind == RLPhysicsBackendKind::RocketGpu
        ? "rocketgpu::compat::Arena::Step(1)"
        : "RocketSim::Arena::Step(1)";
}

rl_physics::BackendIdentity RocketSimBackend::backendIdentity() const {
    if (mKind == RLPhysicsBackendKind::RocketGpu) {
        if (mRocketGpu)
            return mRocketGpu->identity;
        rl_physics::BackendIdentity identity;
        identity.backend = rl_physics::BackendKind::RocketGpu;
        identity.name = "rocketgpu";
        identity.engineVersion = "1.4.1";
        identity.tickRateHz = 120;
        return identity;
    }
    rl_physics::BackendIdentity identity;
    identity.backend = rl_physics::BackendKind::RocketSim;
    identity.name = "rocketsim";
    identity.engineVersion = "pinned";
    identity.revision = MIMITA_ROCKETSIM_GIT_REVISION;
    identity.librarySha256 = MIMITA_ROCKETSIM_LIBRARY_SHA256;
    identity.cacheKey = MIMITA_ROCKETSIM_CACHE_KEY;
    identity.tickRateHz = 120;
    identity.geometryHash = mGeometryHash;
    identity.geometryTriangles = mGeometryTriangleCount;
    return identity;
}

bool RocketSimBackend::appliedNativeCarConfig(
    uint32_t vehicleId, rl_physics::NativeCarConfig& out,
    uint64_t& appliedRevision) const {
    out = rl_physics::NativeCarConfig{};
    appliedRevision = 0;
    if (mKind != RLPhysicsBackendKind::RocketGpu || !mRocketGpu ||
        !mRocketGpu->simulation)
        return false;
    rl_physics::SimulationDiagnostics diagnostics;
    std::string error;
    if (!mRocketGpu->simulation->getDiagnostics(diagnostics, error))
        return false;
    for (const rl_physics::CarDiagnostics& car : diagnostics.cars) {
        if (car.carId != vehicleId) continue;
        if (!car.nativeConfigAvailable) return false;
        out = car.nativeConfig;
        const auto revision =
            mRocketGpu->appliedCarConfigRevision.find(vehicleId);
        if (revision != mRocketGpu->appliedCarConfigRevision.end())
            appliedRevision = revision->second;
        return true;
    }
    return false;
}

bool RocketSimBackend::initialize(const World& world, std::string& error) {
    if (mKind == RLPhysicsBackendKind::RocketGpu) {
        if (mInitialized && mRocketGpu)
            return true;
        return initializeRocketGpu(error);
    }
    if (mInitialized && mWorld == &world && mCore && mCore->valid())
        return true;
    reset();
    try {
        std::vector<rl_physics::Triangle> triangles;
        triangles.reserve(world.collision().collisionMesh.triangles.size());
        for (size_t i = 0; i < world.collision().collisionMesh.triangles.size(); ++i) {
            if (i < world.collision().collisionMesh.hidden.size() &&
                world.collision().collisionMesh.hidden[i])
                continue;
            const CollisionTriangle& tri = world.collision().collisionMesh.triangles[i];
            // MiMITA right/forward axes -> RocketSim forward/right, with
            // reversed winding for the handedness change.
            triangles.push_back(rl_physics::Triangle{
                rl_physics::Vec3{tri.a.y, tri.a.x, tri.a.z},
                rl_physics::Vec3{tri.c.y, tri.c.x, tri.c.z},
                rl_physics::Vec3{tri.b.y, tri.b.x, tri.b.z}});
        }
        if (triangles.empty())
            throw std::runtime_error("MiMITA arena collision mesh is empty");
        auto core = std::make_unique<rl_physics::Core>();
        if (!core->create(120.0f, triangles, error)) {
            reset();
            return false;
        }
        mCore = std::move(core);
        mGeometryHash = mCore->geometryHash();
        mGeometryTriangleCount = mCore->triangleCount();
        mWorld = &world;
        mInitialized = true;
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        reset();
        return false;
    }
}

bool RocketSimBackend::initializeRocketGpu(std::string& error) {
    reset();
    auto state = std::make_unique<RocketGpuState>();
    rl_physics::RocketGpuSimulationOptions options;
    if (!rl_physics::describeRocketGpu(options, state->identity, error)) {
        reset();
        return false;
    }
    mRocketGpu = std::move(state);
    mGeometryHash = mRocketGpu->identity.geometryHash;
    mGeometryTriangleCount =
        static_cast<size_t>(mRocketGpu->identity.geometryTriangles);
    mInitialized = true;
    return true;
}

bool RocketSimBackend::ensureCar(const VehicleState& vehicle,
                                 const VehicleSpec& spec,
                                 const PhysicalEntity& entity,
                                 std::string& error) {
    if (mKind == RLPhysicsBackendKind::RocketGpu)
        return ensureRocketGpuCar(vehicle, spec, entity, error);
    if (!mCore || !mCore->valid() || vehicle.id == 0) {
        error = "RocketSim arena is not initialized or vehicle id is zero";
        return false;
    }
    if (mEntityByVehicle.find(vehicle.id) != mEntityByVehicle.end())
        return true;
    rl_physics::CarState state;
    syncCarFromMiMita(state, vehicle, entity);
    if (!mCore->addCar(vehicle.id, (vehicle.id & 1u) != 0,
                       makeCarConfig(spec), state, error))
        return false;
    mEntityByVehicle.emplace(vehicle.id, entity.id);
    return true;
}

static void buildNativeCarConfig(const VehicleSpec& spec,
                                 rl_physics::NativeCarConfig& native)
{
    native = rl_physics::NativeCarConfig{};
    if (!spec.nativePhysicsOverride) return;
    native.overrideReference = true;
    if (spec.nativeGeometry.authored) {
        const VehicleNativeGeometrySpec& ng = spec.nativeGeometry;
        native.hitboxSizeM = {ng.hitboxSizeM.x, ng.hitboxSizeM.y,
                              ng.hitboxSizeM.z};
        native.hitboxOffsetM = {ng.hitboxOffsetM.x, ng.hitboxOffsetM.y,
                                ng.hitboxOffsetM.z};
        native.frontWheelsOffsetM = {
            ng.frontAxleOffsetM.x, std::fabs(ng.frontAxleOffsetM.y),
            ng.frontAxleOffsetM.z};
        native.backWheelsOffsetM = {
            ng.rearAxleOffsetM.x, std::fabs(ng.rearAxleOffsetM.y),
            ng.rearAxleOffsetM.z};
        native.frontWheelRadiusM = ng.frontWheelRadiusM;
        native.backWheelRadiusM = ng.rearWheelRadiusM;
        native.frontSuspensionRestM = ng.frontSuspensionRestM;
        native.backSuspensionRestM = ng.rearSuspensionRestM;
        for (int i = 0; i < 6; ++i)
            native.steerAngleCurveDeg[i] = ng.steerAngleCurveDeg[i];
        for (int i = 0; i < 2; ++i)
            native.powerslideSteerCurveDeg[i] =
                ng.powerslideSteerCurveDeg[i];
        native.dodgeDeadzone = ng.dodgeDeadzone;
        native.body = ng.bodyId;
        native.spawnZM = ng.spawnZM;
        native.threeWheels = ng.threeWheels;
        return;
    }
    const glm::vec3 half =
        glm::length(spec.collisionHalfExtents) > 1e-4f
            ? spec.collisionHalfExtents : spec.halfExtents;
    native.hitboxSizeM = {std::max(half.x * 2.0f, 0.1f),
                          std::max(half.y * 2.0f, 0.1f),
                          std::max(half.z * 2.0f, 0.1f)};
    native.hitboxOffsetM = {spec.collisionCenter.x, spec.collisionCenter.y,
                            spec.collisionCenter.z};
    if (spec.wheels.size() >= 4) {
        const VehicleWheelSpec& front = spec.wheels[0];
        const VehicleWheelSpec& rear = spec.wheels[2];
        // RocketGPU's native CarConfig is pair-symmetric: axle y is the
        // half-track (right-hand magnitude), and the solver mirrors it to the
        // left side. MiMITA wheels are canonical FL/FR/RL/RR, so use |y|.
        native.frontWheelsOffsetM = {
            front.hub.x, std::fabs(front.hub.y), front.hub.z};
        native.backWheelsOffsetM = {
            rear.hub.x, std::fabs(rear.hub.y), rear.hub.z};
        native.frontWheelRadiusM = front.radius;
        native.backWheelRadiusM = rear.radius;
        native.frontSuspensionRestM = front.restLength;
        native.backSuspensionRestM = rear.restLength;
    }
    for (int i = 0; i < 6; ++i)
        native.steerAngleCurveDeg[i] = spec.steerAngleCurveDeg[i];
    for (int i = 0; i < 2; ++i)
        native.powerslideSteerCurveDeg[i] = spec.powerslideSteerCurveDeg[i];
    native.dodgeDeadzone = spec.dodgeDeadzone;
    native.body = spec.nativeBodyId;
    native.spawnZM = spec.nativeSpawnZM;
    native.threeWheels = spec.threeWheels;
}

bool RocketSimBackend::ensureRocketGpuCar(const VehicleState& vehicle,
                                          const VehicleSpec& spec,
                                          const PhysicalEntity& entity,
                                          std::string& error) {
    if (!mInitialized || !mRocketGpu || vehicle.id == 0) {
        error = "RocketGPU backend is not initialized or vehicle id is zero";
        return false;
    }
    rl_physics::NativeCarConfig desired;
    buildNativeCarConfig(spec, desired);
    const uint64_t fingerprint = nativeCarConfigFingerprint(spec, desired);
    for (rl_physics::SimulationCarInit& car : mRocketGpu->initial.cars) {
        if (car.carId != vehicle.id) continue;
        mEntityByVehicle[vehicle.id] = entity.id;
        const bool changed =
            mRocketGpu->appliedCarConfig[vehicle.id] != fingerprint;
        if (!changed) return true;
        // Apply a live native geometry change. Preserve the current pose and
        // motion by seeding the recreated simulation from the last snapshot.
        if (const auto latest = mRocketGpu->latestCars.find(vehicle.id);
            latest != mRocketGpu->latestCars.end())
            car.state = latest->second;
        car.nativeConfig = desired;
        mRocketGpu->appliedCarConfig[vehicle.id] = fingerprint;
        const uint64_t appliedRevision =
            ++mRocketGpu->nextCarConfigRevision;
        mRocketGpu->appliedCarConfigRevision[vehicle.id] = appliedRevision;
        if (mRocketGpu->simulation) mRocketGpu->recreatePending = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.native.config.applied", std::to_string(vehicle.id),
            "effective native CarConfig changed; solver recreation requested",
            0,
            {{"vehicle_id", vehicle.id},
             {"template", spec.id},
             {"applied_revision", appliedRevision},
             {"override_reference", desired.overrideReference},
             {"hitbox_size_m",
              {desired.hitboxSizeM.x, desired.hitboxSizeM.y,
               desired.hitboxSizeM.z}},
             {"hitbox_offset_m",
              {desired.hitboxOffsetM.x, desired.hitboxOffsetM.y,
               desired.hitboxOffsetM.z}},
             {"front_axle_m",
              {desired.frontWheelsOffsetM.x, desired.frontWheelsOffsetM.y,
               desired.frontWheelsOffsetM.z}},
             {"rear_axle_m",
              {desired.backWheelsOffsetM.x, desired.backWheelsOffsetM.y,
               desired.backWheelsOffsetM.z}},
             {"front_wheel_radius_m", desired.frontWheelRadiusM},
             {"rear_wheel_radius_m", desired.backWheelRadiusM},
             {"front_suspension_rest_m", desired.frontSuspensionRestM},
             {"rear_suspension_rest_m", desired.backSuspensionRestM},
             {"recreate_requested", mRocketGpu->simulation != nullptr}},
            __FILE__, __LINE__, __func__);
        return true;
    }
    if (mRocketGpu->simulation)
        mRocketGpu->recreatePending = true;
    rl_physics::SimulationCarInit init;
    init.carId = vehicle.id;
    init.entityId = entity.id;
    init.orange = (vehicle.id & 1u) != 0;
    init.state = captureCarSnapshot(vehicle, entity);
    init.nativeConfig = desired;
    mRocketGpu->initial.cars.push_back(init);
    mRocketGpu->appliedCarConfig[vehicle.id] = fingerprint;
    const uint64_t newAppliedRevision =
        ++mRocketGpu->nextCarConfigRevision;
    mRocketGpu->appliedCarConfigRevision[vehicle.id] = newAppliedRevision;
    mEntityByVehicle[vehicle.id] = entity.id;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.native.config.applied", std::to_string(vehicle.id),
        "initial effective native CarConfig queued for solver",
        0,
        {{"vehicle_id", vehicle.id},
         {"template", spec.id},
         {"applied_revision", newAppliedRevision},
         {"override_reference", desired.overrideReference},
         {"hitbox_size_m",
          {desired.hitboxSizeM.x, desired.hitboxSizeM.y,
           desired.hitboxSizeM.z}},
         {"hitbox_offset_m",
          {desired.hitboxOffsetM.x, desired.hitboxOffsetM.y,
           desired.hitboxOffsetM.z}},
         {"front_axle_m",
          {desired.frontWheelsOffsetM.x, desired.frontWheelsOffsetM.y,
           desired.frontWheelsOffsetM.z}},
         {"rear_axle_m",
          {desired.backWheelsOffsetM.x, desired.backWheelsOffsetM.y,
           desired.backWheelsOffsetM.z}},
         {"front_wheel_radius_m", desired.frontWheelRadiusM},
         {"rear_wheel_radius_m", desired.backWheelRadiusM},
         {"front_suspension_rest_m", desired.frontSuspensionRestM},
         {"rear_suspension_rest_m", desired.backSuspensionRestM}},
        __FILE__, __LINE__, __func__);
    return true;
}

void RocketSimBackend::resetCarState(const VehicleState& vehicle,
                                     const PhysicalEntity& entity) {
    if (mKind == RLPhysicsBackendKind::RocketGpu) {
        if (!mRocketGpu) return;
        for (rl_physics::SimulationCarInit& car : mRocketGpu->initial.cars) {
            if (car.carId != vehicle.id) continue;
            car.entityId = entity.id;
            car.state = captureCarSnapshot(vehicle, entity);
            mRocketGpu->pendingControls[vehicle.id] = rl_physics::Controls{};
            if (mRocketGpu->simulation) {
                std::string error;
                (void)mRocketGpu->simulation->setCarState(
                    vehicle.id, car.state.position, car.state.orientation,
                    car.state.velocity, car.state.angularVelocity, true,
                    error);
            }
            return;
        }
        return;
    }
    if (!mCore || mEntityByVehicle.find(vehicle.id) == mEntityByVehicle.end())
        return;
    rl_physics::CarState state;
    if (!mCore->getCarState(vehicle.id, state))
        return;
    syncCarFromMiMita(state, vehicle, entity);
    std::string error;
    if (!mCore->setCarState(vehicle.id, state, error))
        return;
}

void RocketSimBackend::setInput(uint32_t vehicleId, const VehicleInput& input) {
    if (mKind == RLPhysicsBackendKind::RocketGpu) {
        if (!mRocketGpu) return;
        const rl_physics::Controls controls = toSimulationControls(input);
        mRocketGpu->pendingControls[vehicleId] = controls;
        if (mRocketGpu->simulation) {
            std::string error;
            mRocketGpu->simulation->setControls(vehicleId, controls, error);
        }
        return;
    }
    if (!mCore || mEntityByVehicle.find(vehicleId) == mEntityByVehicle.end())
        return;
    std::string error;
    if (!mCore->setControls(vehicleId, toSimulationControls(input), error))
        return;
}

void RocketSimBackend::setInfiniteBoost(uint32_t vehicleId, bool enabled) {
    if (mKind != RLPhysicsBackendKind::RocketGpu || !mRocketGpu ||
        vehicleId == 0)
        return;
    mRocketGpu->infiniteBoost[vehicleId] = enabled;
    if (mRocketGpu->simulation) {
        std::string error;
        (void)mRocketGpu->simulation->setInfiniteBoost(vehicleId, enabled,
                                                       error);
    }
}

void RocketSimBackend::ensureBall(const PhysicalEntity& entity) {
    if (mKind == RLPhysicsBackendKind::RocketGpu) {
        if (!mRocketGpu) return;
        if (mRocketGpu->hasBall && mRocketGpu->initial.ball.entityId == entity.id)
            return;
        if (mRocketGpu->simulation && mRocketGpu->hasBall)
            mRocketGpu->recreatePending = true;
        mRocketGpu->initial.ball = captureBallSnapshot(entity);
        mRocketGpu->hasBall = true;
        mBallEntityId = entity.id;
        return;
    }
    if (!mCore || mBallEntityId == entity.id)
        return;
    rl_physics::BallState state;
    syncBodyFromMiMita(state.body, entity);
    std::string error;
    if (mCore->setBallState(state, error))
        mBallEntityId = entity.id;
}

void RocketSimBackend::resetBallState(const PhysicalEntity& entity) {
    if (mKind == RLPhysicsBackendKind::RocketGpu) {
        if (!mRocketGpu) return;
        const rl_physics::BallSnapshot snapshot = captureBallSnapshot(entity);
        mRocketGpu->initial.ball = snapshot;
        mRocketGpu->hasBall = true;
        mBallEntityId = entity.id;
        if (mRocketGpu->simulation) {
            std::string error;
            (void)mRocketGpu->simulation->setBallState(
                snapshot.position, snapshot.orientation, snapshot.velocity,
                snapshot.angularVelocity, error);
        }
        return;
    }
    if (!mCore || mBallEntityId != entity.id)
        return;
    rl_physics::BallState state;
    syncBodyFromMiMita(state.body, entity);
    std::string error;
    if (!mCore->setBallState(state, error))
        return;
}

bool RocketSimBackend::setBallTrainingState(
    PhysicalEntity& ball, const glm::vec3& position,
    const glm::quat& orientation, const glm::vec3& velocity,
    const glm::vec3& angularVelocity, std::string& error) {
    if (mKind != RLPhysicsBackendKind::RocketGpu || !mRocketGpu ||
        !mRocketGpu->simulation) {
        error = "RocketGPU simulation is not active";
        return false;
    }
    const rl_physics::Vec3 p{position.x, position.y, position.z};
    const rl_physics::Quat q{orientation.x, orientation.y, orientation.z,
                             orientation.w};
    const rl_physics::Vec3 v{velocity.x, velocity.y, velocity.z};
    const rl_physics::Vec3 w{angularVelocity.x, angularVelocity.y,
                             angularVelocity.z};
    if (!mRocketGpu->simulation->setBallState(p, q, v, w, error))
        return false;
    ball.previousTransform = ball.transform;
    ball.transform = glm::mat4_cast(orientation);
    ball.transform[3] = glm::vec4(position, 1.0f);
    ball.orientation = orientation;
    ball.velocity = velocity;
    ball.angularVelocity = angularVelocity;
    ball.sleeping = false;
    ball.sleepTicks = 0;
    ball.sleepAnchorValid = false;
    return true;
}

bool RocketSimBackend::setCarTrainingState(
    VehicleState& vehicle, PhysicalEntity& entity, const glm::vec3& position,
    const glm::quat& orientation, const glm::vec3& velocity,
    const glm::vec3& angularVelocity, bool resetState, std::string& error) {
    if (mKind != RLPhysicsBackendKind::RocketGpu || !mRocketGpu ||
        !mRocketGpu->simulation) {
        error = "RocketGPU simulation is not active";
        return false;
    }
    const rl_physics::Vec3 p{position.x, position.y, position.z};
    const rl_physics::Quat q{orientation.x, orientation.y, orientation.z,
                             orientation.w};
    const rl_physics::Vec3 v{velocity.x, velocity.y, velocity.z};
    const rl_physics::Vec3 w{angularVelocity.x, angularVelocity.y,
                             angularVelocity.z};
    if (!mRocketGpu->simulation->setCarState(vehicle.id, p, q, v, w,
                                             resetState, error))
        return false;
    entity.previousTransform = entity.transform;
    entity.transform = glm::mat4_cast(orientation);
    entity.transform[3] = glm::vec4(position, 1.0f);
    entity.orientation = orientation;
    entity.velocity = velocity;
    entity.angularVelocity = angularVelocity;
    entity.sleeping = false;
    entity.sleepTicks = 0;
    entity.sleepAnchorValid = false;
    vehicle.origin = position;
    vehicle.orientation = orientation;
    vehicle.originVelocity = velocity;
    vehicle.originAngularVelocity = angularVelocity;
    if (resetState) {
        vehicle.hasJumped = false;
        vehicle.hasFlipped = false;
        vehicle.isFlipping = false;
        vehicle.isJumping = false;
        vehicle.jumpCount = 0;
        vehicle.jumpTimer = 0.0f;
        vehicle.flipTimer = 0.0f;
        vehicle.airTimeSinceJump = 0.0f;
        vehicle.wheelMask = 0;
        for (auto& wheel : vehicle.wheels) {
            wheel.grounded = false;
            wheel.rayHit = false;
        }
    }
    return true;
}

bool RocketSimBackend::stepAndSync(
    const std::vector<std::pair<uint32_t, PhysicalEntity*>>& cars,
    PhysicalEntity* ball, std::string& error) {
    if (mKind == RLPhysicsBackendKind::RocketGpu)
        return stepAndSyncRocketGpu(cars, ball, error);
    if (!mCore || !mCore->valid()) {
        error = "RocketSim arena is unavailable";
        return false;
    }
    if (!mCore->step(error))
        return false;
    for (const auto& entry : cars) {
        if (mEntityByVehicle.find(entry.first) == mEntityByVehicle.end() ||
            !entry.second)
            continue;
        rl_physics::CarState state;
        if (!mCore->getCarState(entry.first, state))
            continue;
        syncBodyToMiMita(*entry.second, state.body);
        entry.second->vehicleWheelContacts = 0;
        for (bool contact : state.wheelsWithContact)
            entry.second->vehicleWheelContacts += contact ? 1 : 0;
    }
    if (ball && mBallEntityId == ball->id) {
        rl_physics::BallState state;
        if (mCore->getBallState(state))
            syncBodyToMiMita(*ball, state.body);
    }
    return true;
}

bool RocketSimBackend::createRocketGpuSimulation(std::string& error) {
    if (!mRocketGpu) {
        error = "RocketGPU backend state is missing";
        return false;
    }
    if (!mRocketGpu->hasBall) {
        error = "RocketGPU backend has no ball state";
        return false;
    }
    rl_physics::RocketGpuSimulationOptions options;
    options.initialStepOwner = rl_physics::kFreeplayStepOwner;
    std::unique_ptr<rl_physics::Simulation> simulation =
        rl_physics::createRocketGpuSimulation(mRocketGpu->initial, options,
                                              error);
    if (!simulation)
        return false;
    for (const auto& entry : mRocketGpu->pendingControls) {
        if (!simulation->setControls(entry.first, entry.second, error))
            return false;
    }
    for (const auto& entry : mRocketGpu->infiniteBoost) {
        if (!simulation->setInfiniteBoost(entry.first, entry.second, error))
            return false;
    }
    mRocketGpu->simulation = std::move(simulation);
    mRocketGpu->recreatePending = false;
    return true;
}

bool RocketSimBackend::stepAndSyncRocketGpu(
    const std::vector<std::pair<uint32_t, PhysicalEntity*>>& cars,
    PhysicalEntity* ball, std::string& error) {
    if (!mInitialized || !mRocketGpu) {
        error = "RocketGPU arena is not initialized";
        return false;
    }
    // A client can run its first vehicle tick before the networked ball entity
    // has spawned. Wait for the ball instead of failing ownership or freezing
    // the local car; ensureBall() will seed the arena once it arrives.
    if (!mRocketGpu->hasBall)
        return true;
    if (!mRocketGpu->simulation || mRocketGpu->recreatePending) {
        if (mRocketGpu->recreatePending && mRocketGpu->simulation) {
            // Native geometry edits recreate the solver. Seed the new
            // simulation with the current authoritative state so editing a
            // hitbox or wheel does not reset the match.
            const rl_physics::StateSnapshot current =
                mRocketGpu->simulation->getState();
            for (const rl_physics::CarSnapshot& snapshotCar : current.cars) {
                for (rl_physics::SimulationCarInit& init :
                     mRocketGpu->initial.cars) {
                    if (init.carId == snapshotCar.carId) {
                        init.state = snapshotCar;
                        break;
                    }
                }
            }
            if (mRocketGpu->hasBall)
                mRocketGpu->initial.ball = current.ball;
        }
        if (!createRocketGpuSimulation(error))
            return false;
    }
    for (const auto& entry : cars) {
        if (!entry.second) continue;
        if (mEntityByVehicle.find(entry.first) == mEntityByVehicle.end()) {
            error = "RocketGPU entity mapping is missing for vehicle";
            return false;
        }
    }
    if (mRocketGpu->simulation->stepOwner() == 0) {
        if (!mRocketGpu->simulation->setStepOwner(
                rl_physics::kFreeplayStepOwner, error))
            return false;
    }
    // Another owner (Physics Lab timeline) is driving the solver; do not
    // advance or mirror from the freeplay fixed tick.
    if (mRocketGpu->simulation->stepOwner() !=
        rl_physics::kFreeplayStepOwner)
        return true;
    if (!mRocketGpu->simulation->stepAs(rl_physics::kFreeplayStepOwner,
                                        error))
        return false;
    const rl_physics::StateSnapshot snapshot =
        mRocketGpu->simulation->getState();
    mRocketGpu->latestCars.clear();
    for (const rl_physics::CarSnapshot& car : snapshot.cars)
        mRocketGpu->latestCars[car.carId] = car;
    mRocketGpu->latestBall = snapshot.ball;
    for (const auto& entry : cars) {
        if (!entry.second) continue;
        const auto found = mRocketGpu->latestCars.find(entry.first);
        if (found == mRocketGpu->latestCars.end())
            continue;
        const rl_physics::CarSnapshot& car = found->second;
        syncSnapshotBodyToMiMita(*entry.second, car.position,
                                 car.orientation, car.velocity,
                                 car.angularVelocity);
        entry.second->vehicleWheelContacts = 0;
        for (bool contact : car.wheelContact)
            entry.second->vehicleWheelContacts += contact ? 1 : 0;
    }
    if (ball && mBallEntityId == ball->id) {
        const rl_physics::BallSnapshot& ballState = mRocketGpu->latestBall;
        syncSnapshotBodyToMiMita(*ball, ballState.position,
                                 ballState.orientation, ballState.velocity,
                                 ballState.angularVelocity);
        // RocketGPU owns car/ball collision inside the solver, so the MiMITA
        // collision pass that records PhysicalEntity ball touches does not
        // run for these bodies. Propagate the solver contact attribution here
        // so touch observations, goal scorer/own-goal attribution and save
        // detection use the same authoritative contact as the physics step.
        const uint64_t touchTick =
            PhysicalEntitySystem::instance().simulationTick();
        if (touchTick != 0) {
            for (const auto& entry : cars) {
                if (!entry.second) continue;
                const auto found = mRocketGpu->latestCars.find(entry.first);
                if (found == mRocketGpu->latestCars.end() ||
                    !found->second.ballContact) {
                    continue;
                }
                ball->lastTouchedVehicleNetworkId = entry.second->networkId;
                ball->lastTouchedHeightM = ball->transform[3].z;
                ball->lastTouchedTick = touchTick;
            }
        }
    }
    return true;
}

bool RocketSimBackend::carState(uint32_t vehicleId,
                                rl_physics::CarState& out) const {
    if (mKind == RLPhysicsBackendKind::RocketGpu) {
        if (!mRocketGpu ||
            mEntityByVehicle.find(vehicleId) == mEntityByVehicle.end())
            return false;
        const auto found = mRocketGpu->latestCars.find(vehicleId);
        if (found == mRocketGpu->latestCars.end())
            return false;
        out = snapshotToCarState(found->second);
        return true;
    }
    if (!mCore || mEntityByVehicle.find(vehicleId) == mEntityByVehicle.end())
        return false;
    return mCore->getCarState(vehicleId, out);
}

bool RocketSimBackend::ownsEntity(uint32_t entityId) const {
    if (mBallEntityId == entityId && entityId != 0)
        return true;
    for (const auto& entry : mEntityByVehicle)
        if (entry.second == entityId)
            return true;
    return false;
}

void RocketSimBackend::reset() {
    mEntityByVehicle.clear();
    mBallEntityId = 0;
    if (mCore) {
        mCore->reset();
        mCore.reset();
    }
    mRocketGpu.reset();
    mWorld = nullptr;
    mInitialized = false;
    mGeometryHash.clear();
    mGeometryTriangleCount = 0;
}

namespace {

uint64_t probeHash(const std::vector<uint8_t>& bytes) {
    uint64_t hash = 1469598103934665603ull;
    for (uint8_t byte : bytes) {
        hash ^= byte;
        hash *= 1099511628211ull;
    }
    return hash;
}

rl_physics::SimulationInitialState probeInitialState() {
    rl_physics::SimulationInitialState initial;
    initial.ball.entityId = 2;
    initial.ball.position = {0.0f, 0.0f, 0.9525f};
    initial.ball.orientation = {0.0f, 0.0f, 0.0f, 1.0f};
    rl_physics::SimulationCarInit car;
    car.carId = 1;
    car.entityId = 1;
    car.orange = false;
    car.state.carId = 1;
    car.state.entityId = 1;
    car.state.position = {-40.0f, 0.0f, 0.2f};
    car.state.orientation = {0.0f, 0.0f, 0.0f, 1.0f};
    car.state.boost = 33.3f;
    initial.cars.push_back(car);
    return initial;
}

} // namespace

RocketGpuCheckpointProbeResult runRocketGpuCheckpointProbe() {
    RocketGpuCheckpointProbeResult result;
    std::string error;
    rl_physics::RocketGpuSimulationOptions options;
    options.bindAsActive = false;
    options.initialStepOwner = rl_physics::kVerificationStepOwner;
    const rl_physics::SimulationInitialState initial = probeInitialState();
    std::unique_ptr<rl_physics::Simulation> simulation =
        rl_physics::createRocketGpuSimulation(initial, options, error);
    if (!simulation) {
        result.error = error;
        return result;
    }
    std::string ownershipError;
    result.stepOwnershipEnforced =
        !simulation->stepAs(rl_physics::kLabStepOwner, ownershipError);
    rl_physics::Checkpoint base;
    if (!simulation->saveCheckpoint(base, error)) {
        result.error = error;
        return result;
    }
    rl_physics::Controls drive;
    drive.throttle = 1.0f;
    drive.steer = 0.15f;
    drive.boost = true;
    if (!simulation->setControls(1, drive, error)) {
        result.error = error;
        return result;
    }
    for (int i = 0; i < 10; ++i) {
        if (!simulation->stepAs(rl_physics::kVerificationStepOwner, error)) {
            result.error = error;
            return result;
        }
    }
    result.initialZ = initial.cars[0].state.position.z;
    const rl_physics::StateSnapshot moved = simulation->getState();
    if (!moved.cars.empty()) {
        result.finalX = moved.cars[0].position.x;
        result.finalY = moved.cars[0].position.y;
        result.finalZ = moved.cars[0].position.z;
    }
    rl_physics::Checkpoint checkpointA;
    if (!simulation->saveCheckpoint(checkpointA, error)) {
        result.error = error;
        return result;
    }
    for (int i = 0; i < 100; ++i)
        (void)simulation->getState();
    rl_physics::Checkpoint afterReads;
    if (!simulation->saveCheckpoint(afterReads, error)) {
        result.error = error;
        return result;
    }
    result.snapshotReadOnly = afterReads.tick == checkpointA.tick &&
        afterReads.nativeState == checkpointA.nativeState;
    rl_physics::StateDigest digestA;
    digestA = simulation->getStateDigest(error);
    std::vector<uint8_t> fullStateA;
    if (!simulation->saveFullState(fullStateA, error)) {
        result.error = error;
        return result;
    }
    result.stateDigestExact = digestA.tick == checkpointA.tick &&
        digestA.bytes == fullStateA.size() &&
        digestA.hash == probeHash(fullStateA);
    result.digestHash = digestA.hash;
    result.digestBytes = digestA.bytes;

    if (!simulation->restoreCheckpoint(base, error)) {
        result.error = error;
        return result;
    }
    if (!simulation->setControls(1, drive, error)) {
        result.error = error;
        return result;
    }
    for (int i = 0; i < 10; ++i) {
        if (!simulation->stepAs(rl_physics::kVerificationStepOwner, error)) {
            result.error = error;
            return result;
        }
    }
    rl_physics::Checkpoint checkpointB;
    if (!simulation->saveCheckpoint(checkpointB, error)) {
        result.error = error;
        return result;
    }
    result.checkpointBitExact =
        checkpointA.tick == checkpointB.tick &&
        checkpointA.nativeState == checkpointB.nativeState;

    rl_physics::Controls turn;
    turn.throttle = 0.4f;
    turn.steer = -0.5f;
    turn.jump = true;
    for (int i = 0; i < 20; ++i) {
        if (!simulation->setControls(1, turn, error) ||
            !simulation->stepAs(rl_physics::kVerificationStepOwner, error)) {
            result.error = error;
            return result;
        }
    }
    rl_physics::Checkpoint forward;
    if (!simulation->saveCheckpoint(forward, error)) {
        result.error = error;
        return result;
    }
    if (!simulation->restoreCheckpoint(checkpointA, error)) {
        result.error = error;
        return result;
    }
    for (int i = 0; i < 20; ++i) {
        if (!simulation->setControls(1, turn, error) ||
            !simulation->stepAs(rl_physics::kVerificationStepOwner, error)) {
            result.error = error;
            return result;
        }
    }
    rl_physics::Checkpoint rewound;
    if (!simulation->saveCheckpoint(rewound, error)) {
        result.error = error;
        return result;
    }
    result.freshRestoreBitExact =
        forward.tick == rewound.tick &&
        forward.nativeState == rewound.nativeState;

    std::unique_ptr<rl_physics::Simulation> fresh =
        rl_physics::createRocketGpuSimulation(initial, options, error);
    if (!fresh || !fresh->restoreCheckpoint(checkpointA, error)) {
        result.error = error;
        return result;
    }
    std::vector<uint8_t> fullStateLoaded;
    if (fresh->saveFullState(fullStateLoaded, error)) {
        result.fullStateLoadExact = fullStateLoaded == fullStateA;
        rl_physics::StateDigest loadedDigest =
            fresh->getStateDigest(error);
        result.fullStateLoadExact = result.fullStateLoadExact &&
            loadedDigest.hash == digestA.hash &&
            loadedDigest.tick == digestA.tick;
    }
    rl_physics::SimulationDiagnostics diagnostics;
    if (fresh->getDiagnostics(diagnostics, error)) {
        result.diagnosticsAvailable =
            diagnostics.tick == digestA.tick &&
            diagnostics.capabilities.contacts &&
            diagnostics.capabilities.wheelContacts &&
            diagnostics.cars.size() == 1;
    }
    for (int i = 0; i < 20; ++i) {
        if (!fresh->setControls(1, turn, error) || !fresh->stepAs(rl_physics::kVerificationStepOwner, error)) {
            result.error = error;
            return result;
        }
    }
    rl_physics::Checkpoint freshForward;
    if (!fresh->saveCheckpoint(freshForward, error)) {
        result.error = error;
        return result;
    }
    result.freshRestoreBitExact = result.freshRestoreBitExact &&
        freshForward.tick == forward.tick &&
        freshForward.nativeState == forward.nativeState;

    result.resetOk = simulation->reset(error) && simulation->getTick() == 0;
    if (result.resetOk) {
        rl_physics::Checkpoint resetCheckpoint;
        result.resetOk = simulation->saveCheckpoint(resetCheckpoint, error) &&
            resetCheckpoint.nativeState == base.nativeState;
        std::string idleError;
        for (int i = 0; i < 120 && result.resetOk; ++i) {
            (void)simulation->setControls(1, rl_physics::Controls{}, idleError);
            result.resetOk = simulation->stepAs(rl_physics::kVerificationStepOwner, idleError);
        }
        const rl_physics::StateSnapshot settled = simulation->getState();
        if (!settled.cars.empty()) {
            const rl_physics::CarSnapshot& c = settled.cars[0];
            result.settleX = c.position.x;
            result.settleY = c.position.y;
            result.settleZ = c.position.z;
            result.settleSpeed = std::sqrt(
                c.velocity.x * c.velocity.x + c.velocity.y * c.velocity.y +
                c.velocity.z * c.velocity.z);
            result.settleOnGround = c.onGround;
        }
    }

    rl_physics::RocketGpuSimulationOptions badOptions;
    badOptions.arenaRoot = "Z:/mimita-invalid-rocketgpu-arena";
    std::string badError;
    auto bad = rl_physics::createRocketGpuSimulation(initial, badOptions,
                                                     badError);
    result.fallbackBlocked = !bad && !badError.empty();

    result.ticks = 10;
    result.hashA = probeHash(checkpointA.nativeState);
    result.hashB = probeHash(checkpointB.nativeState);
    result.ok = result.checkpointBitExact && result.freshRestoreBitExact &&
        result.resetOk && result.snapshotReadOnly && result.fallbackBlocked &&
        result.stepOwnershipEnforced && result.stateDigestExact &&
        result.fullStateLoadExact && result.diagnosticsAvailable;
    return result;
}

RocketGpuRegressionProbeResult runRocketGpuRegressionProbe() {
    RocketGpuRegressionProbeResult result;
    auto fail = [&](const std::string& message) {
        result.error = message;
        result.ok = false;
        return result;
    };
    auto addCase = [](std::vector<RocketGpuProbeCase>& cases,
                      const std::string& name, bool pass, float a = 0.0f,
                      float b = 0.0f, const std::string& detail = {}) {
        RocketGpuProbeCase entry;
        entry.name = name;
        entry.pass = pass;
        entry.metricA = a;
        entry.metricB = b;
        entry.detail = detail;
        cases.push_back(std::move(entry));
    };
    auto mappingCase = [&](const std::string& name, bool pass, float value) {
        addCase(result.inputCases, "map_" + name, pass, value);
    };

    // 1. VehicleInput -> canonical RocketGPU control mapping.
    VehicleInput input;
    input.throttle = 1.0f;
    auto mapped = toSimulationControls(input);
    mappingCase("throttle_forward", mapped.throttle == 1.0f, mapped.throttle);
    input = VehicleInput{};
    input.brake = 1.0f;
    mapped = toSimulationControls(input);
    mappingCase("brake_reverse", mapped.throttle == -1.0f, mapped.throttle);
    input = VehicleInput{};
    input.steer = 1.0f;
    mapped = toSimulationControls(input);
    mappingCase("steer_right", mapped.steer == -1.0f, mapped.steer);
    input.steer = -1.0f;
    mapped = toSimulationControls(input);
    mappingCase("steer_left", mapped.steer == 1.0f, mapped.steer);
    input = VehicleInput{};
    input.pitch = 1.0f;
    mapped = toSimulationControls(input);
    mappingCase("pitch_down_w", mapped.pitch == -1.0f, mapped.pitch);
    input.pitch = -1.0f;
    mapped = toSimulationControls(input);
    mappingCase("pitch_up_s", mapped.pitch == 1.0f, mapped.pitch);
    input = VehicleInput{};
    input.yaw = 1.0f;
    mapped = toSimulationControls(input);
    mappingCase("yaw_right", mapped.yaw == -1.0f, mapped.yaw);
    input.yaw = -1.0f;
    mapped = toSimulationControls(input);
    mappingCase("yaw_left", mapped.yaw == 1.0f, mapped.yaw);
    input = VehicleInput{};
    input.roll = 1.0f;
    mapped = toSimulationControls(input);
    mappingCase("roll_right", mapped.roll == -1.0f, mapped.roll);
    input.roll = -1.0f;
    mapped = toSimulationControls(input);
    mappingCase("roll_left", mapped.roll == 1.0f, mapped.roll);
    input = VehicleInput{};
    input.boost = 1.0f;
    input.jumpHeld = true;
    input.powerslide = true;
    mapped = toSimulationControls(input);
    mappingCase("jump", mapped.jump, mapped.jump ? 1.0f : 0.0f);
    mappingCase("boost", mapped.boost, mapped.boost ? 1.0f : 0.0f);
    mappingCase("handbrake", mapped.handbrake, mapped.handbrake ? 1.0f : 0.0f);
    result.mappingOk = true;
    for (const RocketGpuProbeCase& entry : result.inputCases) {
        if (entry.name.rfind("map_", 0) == 0 && !entry.pass)
            result.mappingOk = false;
    }

    // 2. Real RocketGPU solver response to each semantic input direction.
    rl_physics::RocketGpuSimulationOptions options;
    options.bindAsActive = false;
    options.initialStepOwner = rl_physics::kVerificationStepOwner;
    std::string error;
    struct GroundSim {
        std::unique_ptr<rl_physics::Simulation> sim;
        rl_physics::Checkpoint base;
        rl_physics::CarSnapshot baseCar;
    };
    GroundSim ground;
    ground.sim = rl_physics::createRocketGpuSimulation(
        probeInitialState(), options, error);
    if (!ground.sim)
        return fail(error);
    for (int i = 0; i < 120; ++i) {
        if (!ground.sim->stepAs(rl_physics::kVerificationStepOwner, error))
            return fail(error);
    }
    if (!ground.sim->saveCheckpoint(ground.base, error))
        return fail(error);
    rl_physics::StateSnapshot settled = ground.sim->getState();
    if (settled.cars.empty())
        return fail("input probe ground simulation has no car");
    ground.baseCar = settled.cars.front();

    auto runGroundCase = [&](const std::string& name,
                             const VehicleInput& caseInput, int ticks,
                             const std::function<bool(
                                 const rl_physics::CarSnapshot&,
                                 const rl_physics::CarSnapshot&)>& check,
                             const std::function<float(
                                 const rl_physics::CarSnapshot&,
                                 const rl_physics::CarSnapshot&)>& metricA,
                             const std::function<float(
                                 const rl_physics::CarSnapshot&,
                                 const rl_physics::CarSnapshot&)>& metricB) {
        if (!ground.sim->restoreCheckpoint(ground.base, error)) {
            addCase(result.inputCases, name, false, 0.0f, 0.0f, error);
            return;
        }
        if (!ground.sim->setControls(1, toSimulationControls(caseInput),
                                     error)) {
            addCase(result.inputCases, name, false, 0.0f, 0.0f, error);
            return;
        }
        for (int i = 0; i < ticks; ++i) {
            if (!ground.sim->stepAs(rl_physics::kVerificationStepOwner,
                                    error)) {
                addCase(result.inputCases, name, false, 0.0f, 0.0f, error);
                return;
            }
        }
        const rl_physics::StateSnapshot state = ground.sim->getState();
        if (state.cars.empty()) {
            addCase(result.inputCases, name, false, 0.0f, 0.0f,
                    "no car in snapshot");
            return;
        }
        const rl_physics::CarSnapshot& car = state.cars.front();
        addCase(result.inputCases, name, check(car, ground.baseCar),
                metricA(car, ground.baseCar), metricB(car, ground.baseCar));
    };
    auto positionDeltaX = [](const rl_physics::CarSnapshot& car,
                             const rl_physics::CarSnapshot& base) {
        return car.position.x - base.position.x;
    };
    auto positionDeltaZ = [](const rl_physics::CarSnapshot& car,
                             const rl_physics::CarSnapshot& base) {
        return car.position.z - base.position.z;
    };
    auto boostDelta = [](const rl_physics::CarSnapshot& car,
                         const rl_physics::CarSnapshot& base) {
        return car.boost - base.boost;
    };
    auto forward = [](const rl_physics::CarSnapshot& car) {
        const glm::quat q(car.orientation.w, car.orientation.x,
                          car.orientation.y, car.orientation.z);
        return glm::normalize(q * glm::vec3(1.0f, 0.0f, 0.0f));
    };
    auto up = [](const rl_physics::CarSnapshot& car) {
        const glm::quat q(car.orientation.w, car.orientation.x,
                          car.orientation.y, car.orientation.z);
        return glm::normalize(q * glm::vec3(0.0f, 0.0f, 1.0f));
    };
    auto zeroB = [](const rl_physics::CarSnapshot&,
                    const rl_physics::CarSnapshot&) { return 0.0f; };

    input = VehicleInput{};
    input.throttle = 1.0f;
    runGroundCase("throttle_forward", input, 60,
                  [&](const rl_physics::CarSnapshot& car,
                      const rl_physics::CarSnapshot& base) {
                      return positionDeltaX(car, base) > 0.1f;
                  },
                  positionDeltaX, zeroB);
    input = VehicleInput{};
    input.brake = 1.0f;
    runGroundCase("reverse", input, 60,
                  [&](const rl_physics::CarSnapshot& car,
                      const rl_physics::CarSnapshot& base) {
                      return positionDeltaX(car, base) < -0.05f;
                  },
                  positionDeltaX, zeroB);
    input = VehicleInput{};
    input.throttle = 1.0f;
    input.steer = 1.0f;
    runGroundCase("steer_right", input, 90,
                  [&](const rl_physics::CarSnapshot& car,
                      const rl_physics::CarSnapshot&) {
                      return forward(car).y < -0.05f;
                  },
                  [&](const rl_physics::CarSnapshot& car,
                      const rl_physics::CarSnapshot&) {
                      return forward(car).y;
                  },
                  zeroB);
    input.steer = -1.0f;
    runGroundCase("steer_left", input, 90,
                  [&](const rl_physics::CarSnapshot& car,
                      const rl_physics::CarSnapshot&) {
                      return forward(car).y > 0.05f;
                  },
                  [&](const rl_physics::CarSnapshot& car,
                      const rl_physics::CarSnapshot&) {
                      return forward(car).y;
                  },
                  zeroB);
    input = VehicleInput{};
    input.handbrake = 1.0f;
    input.powerslide = true;
    runGroundCase("handbrake", input, 24,
                  [](const rl_physics::CarSnapshot& car,
                     const rl_physics::CarSnapshot&) {
                      return car.handbrake > 0.5f;
                  },
                  [](const rl_physics::CarSnapshot& car,
                     const rl_physics::CarSnapshot&) {
                      return car.handbrake;
                  },
                  zeroB);
    input = VehicleInput{};
    input.jumpHeld = true;
    runGroundCase("jump", input, 12,
                  [&](const rl_physics::CarSnapshot& car,
                      const rl_physics::CarSnapshot& base) {
                      return positionDeltaZ(car, base) > 0.05f;
                  },
                  positionDeltaZ, zeroB);
    input = VehicleInput{};
    input.throttle = 1.0f;
    input.boost = 1.0f;
    runGroundCase("boost_normal", input, 60,
                  [&](const rl_physics::CarSnapshot& car,
                      const rl_physics::CarSnapshot& base) {
                      return positionDeltaX(car, base) > 0.1f &&
                             boostDelta(car, base) < -5.0f;
                  },
                  positionDeltaX, boostDelta);

    // 3. Air control response: pitch/yaw/roll and explicit air roll signs.
    rl_physics::SimulationInitialState airInitial = probeInitialState();
    airInitial.cars[0].state.position = {-20.0f, 0.0f, 5.0f};
    std::unique_ptr<rl_physics::Simulation> airSim =
        rl_physics::createRocketGpuSimulation(airInitial, options, error);
    if (!airSim)
        return fail(error);
    rl_physics::Checkpoint airBase;
    if (!airSim->saveCheckpoint(airBase, error))
        return fail(error);
    rl_physics::StateSnapshot airBaseState = airSim->getState();
    if (airBaseState.cars.empty())
        return fail("input probe air simulation has no car");
    const rl_physics::CarSnapshot airBaseCar = airBaseState.cars.front();
    auto runAirCase = [&](const std::string& name,
                          const VehicleInput& caseInput, int ticks,
                          const std::function<bool(
                              const rl_physics::CarSnapshot&)>& check,
                          const std::function<float(
                              const rl_physics::CarSnapshot&)>& metric) {
        if (!airSim->restoreCheckpoint(airBase, error)) {
            addCase(result.inputCases, name, false, 0.0f, 0.0f, error);
            return;
        }
        if (!airSim->setControls(1, toSimulationControls(caseInput), error)) {
            addCase(result.inputCases, name, false, 0.0f, 0.0f, error);
            return;
        }
        for (int i = 0; i < ticks; ++i) {
            if (!airSim->stepAs(rl_physics::kVerificationStepOwner, error)) {
                addCase(result.inputCases, name, false, 0.0f, 0.0f, error);
                return;
            }
        }
        const rl_physics::StateSnapshot state = airSim->getState();
        if (state.cars.empty()) {
            addCase(result.inputCases, name, false, 0.0f, 0.0f,
                    "no car in snapshot");
            return;
        }
        const rl_physics::CarSnapshot& car = state.cars.front();
        addCase(result.inputCases, name, check(car), metric(car), 0.0f);
    };
    (void)airBaseCar;
    input = VehicleInput{};
    input.pitch = 1.0f;
    runAirCase("pitch_down_w", input, 20,
               [&](const rl_physics::CarSnapshot& car) {
                   return forward(car).z < -0.03f;
               },
               [&](const rl_physics::CarSnapshot& car) {
                   return forward(car).z;
               });
    input.pitch = -1.0f;
    runAirCase("pitch_up_s", input, 20,
               [&](const rl_physics::CarSnapshot& car) {
                   return forward(car).z > 0.03f;
               },
               [&](const rl_physics::CarSnapshot& car) {
                   return forward(car).z;
               });
    input = VehicleInput{};
    input.yaw = 1.0f;
    runAirCase("yaw_right", input, 20,
               [&](const rl_physics::CarSnapshot& car) {
                   return forward(car).y < -0.03f;
               },
               [&](const rl_physics::CarSnapshot& car) {
                   return forward(car).y;
               });
    input.yaw = -1.0f;
    runAirCase("yaw_left", input, 20,
               [&](const rl_physics::CarSnapshot& car) {
                   return forward(car).y > 0.03f;
               },
               [&](const rl_physics::CarSnapshot& car) {
                   return forward(car).y;
               });
    input = VehicleInput{};
    input.roll = 1.0f;
    runAirCase("roll_right", input, 20,
               [&](const rl_physics::CarSnapshot& car) {
                   return up(car).y < -0.03f;
               },
               [&](const rl_physics::CarSnapshot& car) {
                   return up(car).y;
               });
    input.roll = -1.0f;
    runAirCase("roll_left", input, 20,
               [&](const rl_physics::CarSnapshot& car) {
                   return up(car).y > 0.03f;
               },
               [&](const rl_physics::CarSnapshot& car) {
                   return up(car).y;
               });
    // Directional air roll is decoded by readLocalInput into the same signed
    // roll channel; cover both directions explicitly.
    input = VehicleInput{};
    input.roll = 1.0f;
    input.airRollModifier = true;
    runAirCase("air_roll_right", input, 20,
               [&](const rl_physics::CarSnapshot& car) {
                   return up(car).y < -0.03f;
               },
               [&](const rl_physics::CarSnapshot& car) {
                   return up(car).y;
               });
    input.roll = -1.0f;
    runAirCase("air_roll_left", input, 20,
               [&](const rl_physics::CarSnapshot& car) {
                   return up(car).y > 0.03f;
               },
               [&](const rl_physics::CarSnapshot& car) {
                   return up(car).y;
               });

    result.inputDirectionsOk = result.mappingOk;
    for (const RocketGpuProbeCase& entry : result.inputCases) {
        if (!entry.pass)
            result.inputDirectionsOk = false;
    }

    // 4. Infinite boost: enabled keeps the authoritative RocketGPU boost
    // maximum; disabled resumes normal consumption.
    if (!ground.sim->restoreCheckpoint(ground.base, error))
        return fail(error);
    if (!ground.sim->setInfiniteBoost(1, true, error))
        return fail(error);
    input = VehicleInput{};
    input.boost = 1.0f;
    if (!ground.sim->setControls(1, toSimulationControls(input), error))
        return fail(error);
    float minWhileInfinite = 1.0e9f;
    float maxObserved = 0.0f;
    for (int i = 0; i < 120; ++i) {
        if (!ground.sim->stepAs(rl_physics::kVerificationStepOwner, error))
            return fail(error);
        const rl_physics::StateSnapshot state = ground.sim->getState();
        if (state.cars.empty())
            return fail("boost probe has no car");
        const float boost = state.cars.front().boost;
        minWhileInfinite = std::min(minWhileInfinite, boost);
        maxObserved = std::max(maxObserved, boost);
    }
    const rl_physics::StateSnapshot afterEnable = ground.sim->getState();
    if (afterEnable.cars.empty())
        return fail("boost probe has no car after enable hold");
    const float boostAfterEnable = afterEnable.cars.front().boost;
    addCase(result.boostCases, "infinite_boost_no_depletion",
            minWhileInfinite >= 99.5f, minWhileInfinite, boostAfterEnable);
    if (!ground.sim->setInfiniteBoost(1, false, error))
        return fail(error);
    for (int i = 0; i < 60; ++i) {
        if (!ground.sim->stepAs(rl_physics::kVerificationStepOwner, error))
            return fail(error);
    }
    const rl_physics::StateSnapshot afterDisable = ground.sim->getState();
    if (afterDisable.cars.empty())
        return fail("boost probe has no car after disable hold");
    const float boostAfterDisable = afterDisable.cars.front().boost;
    const float consumed = boostAfterEnable - boostAfterDisable;
    const bool resumed = consumed > 10.0f && consumed < 25.0f &&
                         boostAfterDisable < boostAfterEnable - 10.0f;
    addCase(result.boostCases, "infinite_boost_disabled_resumes",
            resumed, consumed, boostAfterDisable);
    result.boostMaxObserved = maxObserved;
    result.boostMinWhileInfinite = minWhileInfinite;
    result.boostAfterEnableHold = boostAfterEnable;
    result.boostAfterDisableHold = boostAfterDisable;
    result.boostConsumedAfterDisable = consumed;
    result.infiniteBoostOk = true;
    for (const RocketGpuProbeCase& entry : result.boostCases) {
        if (!entry.pass)
            result.infiniteBoostOk = false;
    }

    result.ok = result.mappingOk && result.inputDirectionsOk &&
                result.infiniteBoostOk;
    return result;
}

bool rocketGpuOwnsPhysicsEntity(uint32_t entityId) {
    const RocketSimBackend& backend = RocketSimBackend::instance();
    return backend.selectedBackend() == RLPhysicsBackendKind::RocketGpu &&
           backend.ownsEntity(entityId);
}

namespace {
const char* explicitRlPhysicsBackendOverride() {
    const char* env = std::getenv("MIMITA_RL_PHYSICS_BACKEND");
    return (env && *env) ? env : nullptr;
}

bool activeProfileIsRocketLeague() {
    const std::string& profile =
        VehicleSystem::instance().activeProfileId();
    if (profile == "rl_soccar_freeplay" || profile == "rl_soccar")
        return true;
    if (!profile.empty())
        return false;
    // Seat/spawn events can arrive before the gamemode packet applies the
    // vehicle profile on a client; the RL arena map already identifies the
    // Rocket League mode in that window.
    return MapConfigRegistry::instance().mapId() == "rl_arena";
}
} // namespace

std::string requestedRlPhysicsBackend(bool rocketLeagueProfile) {
    if (const char* env = explicitRlPhysicsBackendOverride())
        return std::string(env);
    return rocketLeagueProfile ? "rocketgpu" : "";
}

bool rocketGpuBackendRequested() {
    if (const char* env = explicitRlPhysicsBackendOverride())
        return std::string(env) == "rocketgpu";
    return activeProfileIsRocketLeague();
}
