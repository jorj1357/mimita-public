#include "vehicles/rocketsim-backend.h"

#include "physics/physical-entity.h"
#include "physics/physics-types.h"
#include "vehicles/vehicle-profile.h"
#include "vehicles/vehicle-types.h"
#include "world/world.h"

#include <RocketSim.h>
#include <rocketsim-build-identity.h>
#include <Sim/Car/CarConfig/CarConfig.h>
#include <BulletCollision/CollisionShapes/btBvhTriangleMeshShape.h>
#include <BulletCollision/CollisionShapes/btTriangleMesh.h>
#include <BulletCollision/CollisionDispatch/btInternalEdgeUtility.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
constexpr float kRocketSimUnitsPerMeter = 50.0f;

// MiMITA world axes are right, forward, up. RocketSim axes are forward, right,
// up. This is an improper basis transform (determinant -1), so orientation is
// conjugated and angular velocity uses the corresponding pseudovector map.
glm::vec3 positionToRocketSim(const glm::vec3& v)
{
    return glm::vec3(v.y, v.x, v.z) * kRocketSimUnitsPerMeter;
}
glm::vec3 positionToMiMita(const RocketSim::Vec& v)
{
    return glm::vec3(v.y, v.x, v.z) / kRocketSimUnitsPerMeter;
}
glm::vec3 velocityToRocketSim(const glm::vec3& v)
{
    return positionToRocketSim(v);
}
glm::vec3 velocityToMiMita(const RocketSim::Vec& v)
{
    return positionToMiMita(v);
}
glm::vec3 angularToRocketSim(const glm::vec3& v)
{
    return glm::vec3(-v.y, -v.x, -v.z);
}
glm::vec3 angularToMiMita(const RocketSim::Vec& v)
{
    return glm::vec3(-v.y, -v.x, -v.z);
}
RocketSim::Vec toRsVec(const glm::vec3& v)
{
    return RocketSim::Vec(v.x, v.y, v.z);
}

glm::mat3 basisSwap()
{
    glm::mat3 k(1.0f);
    k[0] = glm::vec3(0.0f, 1.0f, 0.0f);
    k[1] = glm::vec3(1.0f, 0.0f, 0.0f);
    return k;
}
RocketSim::RotMat orientationToRocketSim(const glm::quat& q)
{
    const glm::mat3 k = basisSwap();
    const glm::mat3 m = k * glm::mat3_cast(glm::normalize(q)) * k;
    return RocketSim::RotMat(toRsVec(m[0]), toRsVec(m[1]), toRsVec(m[2]));
}
glm::quat orientationToMiMita(const RocketSim::RotMat& r)
{
    glm::mat3 rs;
    rs[0] = glm::vec3(r[0].x, r[0].y, r[0].z);
    rs[1] = glm::vec3(r[1].x, r[1].y, r[1].z);
    rs[2] = glm::vec3(r[2].x, r[2].y, r[2].z);
    const glm::mat3 k = basisSwap();
    return glm::normalize(glm::quat_cast(k * rs * k));
}

void syncFromMiMita(RocketSim::PhysState& to, const PhysicalEntity& from)
{
    to.pos = toRsVec(positionToRocketSim(glm::vec3(from.transform[3])));
    to.rotMat = orientationToRocketSim(from.orientation);
    to.vel = toRsVec(velocityToRocketSim(from.velocity));
    to.angVel = toRsVec(angularToRocketSim(from.angularVelocity));
}
void syncToMiMita(PhysicalEntity& to, const RocketSim::PhysState& from)
{
    const glm::vec3 position = positionToMiMita(from.pos);
    to.orientation = orientationToMiMita(from.rotMat);
    to.transform = glm::mat4_cast(to.orientation);
    to.transform[3] = glm::vec4(position, 1.0f);
    to.velocity = velocityToMiMita(from.vel);
    to.angularVelocity = angularToMiMita(from.angVel);
    to.sleeping = false;
}

RocketSim::CarConfig makeCarConfig(const VehicleSpec& spec)
{
    RocketSim::CarConfig config = RocketSim::CAR_CONFIG_OCTANE;
    const glm::vec3 half = glm::length(spec.collisionHalfExtents) > 1e-4f
        ? spec.collisionHalfExtents : spec.halfExtents;
    const glm::vec3 size = glm::max(half * 2.0f, glm::vec3(0.1f));
    config.hitboxSize = RocketSim::Vec(
        size.y * kRocketSimUnitsPerMeter,
        size.x * kRocketSimUnitsPerMeter,
        size.z * kRocketSimUnitsPerMeter);
    config.hitboxPosOffset = RocketSim::Vec(
        spec.collisionCenter.y * kRocketSimUnitsPerMeter,
        spec.collisionCenter.x * kRocketSimUnitsPerMeter,
        spec.collisionCenter.z * kRocketSimUnitsPerMeter);
    if (spec.wheels.size() >= 4)
    {
        const VehicleWheelSpec& front = spec.wheels[0];
        const VehicleWheelSpec& rear = spec.wheels[2];
        config.frontWheels.connectionPointOffset = RocketSim::Vec(
            front.hub.y * kRocketSimUnitsPerMeter,
            front.hub.x * kRocketSimUnitsPerMeter,
            front.hub.z * kRocketSimUnitsPerMeter);
        config.backWheels.connectionPointOffset = RocketSim::Vec(
            rear.hub.y * kRocketSimUnitsPerMeter,
            rear.hub.x * kRocketSimUnitsPerMeter,
            rear.hub.z * kRocketSimUnitsPerMeter);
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
} // namespace

RocketSimBackend& RocketSimBackend::instance()
{
    static RocketSimBackend backend;
    return backend;
}

RocketSimBackend::~RocketSimBackend()
{
    reset();
}

bool RocketSimBackend::initialize(const World& world, std::string& error)
{
    if (mInitialized && mWorld == &world && mArena)
        return true;
    reset();
    try
    {
        if (RocketSim::GetStage() == RocketSim::RocketSimStage::UNINITIALIZED)
            RocketSim::InitFromMem({}, true);
        if (RocketSim::GetStage() != RocketSim::RocketSimStage::INITIALIZED)
            throw std::runtime_error("RocketSim initialization did not complete");

        mArena.reset(RocketSim::Arena::Create(RocketSim::GameMode::THE_VOID,
                                               {}, 120.0f));
        if (!mArena)
            throw std::runtime_error("RocketSim::Arena::Create returned null");
        auto mesh = std::make_unique<btTriangleMesh>(true, false);
        size_t triangleCount = 0;
        uint64_t geometryHash = 1469598103934665603ull;
        auto hashFloat = [&geometryHash](float value) {
            uint32_t bits = 0;
            std::memcpy(&bits, &value, sizeof(bits));
            for (int byte = 0; byte < 4; ++byte)
            {
                geometryHash ^= (bits >> (byte * 8)) & 0xffu;
                geometryHash *= 1099511628211ull;
            }
        };
        for (size_t i = 0; i < world.collisionMesh.triangles.size(); ++i)
        {
            if (i < world.collisionMesh.hidden.size() &&
                world.collisionMesh.hidden[i])
                continue;
            const CollisionTriangle& tri = world.collisionMesh.triangles[i];
            auto mesh = std::make_unique<btTriangleMesh>(true, false);
            // Bullet's RocketSim collision space is in meters. Swap X/Y to
            // bridge MiMITA right/forward into RocketSim forward/right and
            // reverse winding because the axis swap changes handedness.
            const btVector3 a(tri.a.y, tri.a.x, tri.a.z);
            const btVector3 b(tri.c.y, tri.c.x, tri.c.z);
            const btVector3 c(tri.b.y, tri.b.x, tri.b.z);
            mesh->addTriangle(a, b, c, true);
            hashFloat(tri.a.y); hashFloat(tri.a.x); hashFloat(tri.a.z);
            hashFloat(tri.c.y); hashFloat(tri.c.x); hashFloat(tri.c.z);
            hashFloat(tri.b.y); hashFloat(tri.b.x); hashFloat(tri.b.z);
            ++triangleCount;
        }
        if (triangleCount == 0)
            throw std::runtime_error("MiMITA arena collision mesh is empty");
        auto shape = std::make_unique<btBvhTriangleMeshShape>(
            mesh.get(), true, true);
        auto infoMap = std::make_unique<btTriangleInfoMap>();
        btGenerateInternalEdgeInfo(shape.get(), infoMap.get());
        shape->setTriangleInfoMap(infoMap.get());
        mArena->_AddStaticCollisionShape(shape.get());
        mTriangleMeshes.push_back(std::move(mesh));
        mTriangleInfoMaps.push_back(std::move(infoMap));
        mTriangleShapes.push_back(std::move(shape));
        std::ostringstream hashText;
        hashText << std::hex << std::setw(16) << std::setfill('0')
                 << geometryHash;
        mGeometryHash = hashText.str();
        mGeometryTriangleCount = triangleCount;
        mWorld = &world;
        mInitialized = true;
        return true;
    }
    catch (const std::exception& e)
    {
        error = e.what();
        reset();
        return false;
    }
}

bool RocketSimBackend::ensureCar(const VehicleState& vehicle,
                                 const VehicleSpec& spec,
                                 const PhysicalEntity& entity,
                                 std::string& error)
{
    if (!mArena || vehicle.id == 0)
    {
        error = "RocketSim arena is not initialized or vehicle id is zero";
        return false;
    }
    if (mCars.find(vehicle.id) != mCars.end())
        return true;
    try
    {
        RocketSim::Car* car = mArena->AddCar(
            (vehicle.id & 1u) ? RocketSim::Team::BLUE : RocketSim::Team::ORANGE,
            makeCarConfig(spec));
        RocketSim::CarState state = car->GetState();
        syncFromMiMita(state, entity);
        state.boost = std::clamp(vehicle.boostCharge, 0.0f, 100.0f);
        state.hasJumped = vehicle.hasJumped;
        state.hasDoubleJumped = vehicle.jumpCount >= 2;
        state.hasFlipped = vehicle.hasFlipped;
        state.isFlipping = vehicle.isFlipping;
        state.isJumping = vehicle.isJumping;
        state.jumpTime = vehicle.jumpTimer;
        state.flipTime = vehicle.flipTimer;
        state.airTimeSinceJump = vehicle.airTimeSinceJump;
        state.flipRelTorque = toRsVec(angularToRocketSim(vehicle.flipTorqueLocal));
        state.lastControls.jump = vehicle.jumpHeldPrev;
        state.isAutoFlipping = vehicle.isAutoFlipping;
        state.autoFlipTimer = vehicle.autoFlipTimer;
        state.autoFlipTorqueScale = vehicle.autoFlipTorqueScale;
        for (int wheel = 0; wheel < 4; ++wheel)
            state.wheelsWithContact[wheel] = vehicle.wheels[wheel].grounded;
        state.isOnGround = entity.vehicleWheelContacts >= 3;
        car->SetState(state);
        mCars.emplace(vehicle.id, car);
        mEntityByVehicle.emplace(vehicle.id, entity.id);
        return true;
    }
    catch (const std::exception& e)
    {
        error = e.what();
        return false;
    }
}

void RocketSimBackend::resetCarState(const VehicleState& vehicle,
                                     const PhysicalEntity& entity)
{
    const auto found = mCars.find(vehicle.id);
    if (found == mCars.end())
        return;
    RocketSim::CarState state = found->second->GetState();
    syncFromMiMita(state, entity);
    state.boost = std::clamp(vehicle.boostCharge, 0.0f, 100.0f);
    state.hasJumped = vehicle.hasJumped;
    state.hasDoubleJumped = vehicle.jumpCount >= 2;
    state.hasFlipped = vehicle.hasFlipped;
    state.isFlipping = vehicle.isFlipping;
    state.isJumping = vehicle.isJumping;
    state.jumpTime = vehicle.jumpTimer;
    state.flipTime = vehicle.flipTimer;
    state.airTimeSinceJump = vehicle.airTimeSinceJump;
    state.flipRelTorque = toRsVec(angularToRocketSim(vehicle.flipTorqueLocal));
    state.lastControls.jump = vehicle.jumpHeldPrev;
    state.isAutoFlipping = vehicle.isAutoFlipping;
    state.autoFlipTimer = vehicle.autoFlipTimer;
    state.autoFlipTorqueScale = vehicle.autoFlipTorqueScale;
    found->second->SetState(state);
}

void RocketSimBackend::setInput(uint32_t vehicleId, const VehicleInput& input)
{
    const auto found = mCars.find(vehicleId);
    if (found == mCars.end())
        return;
    RocketSim::CarControls controls;
    controls.throttle = std::clamp(input.throttle - input.brake, -1.0f, 1.0f);
    controls.steer = std::clamp(input.steer, -1.0f, 1.0f);
    controls.pitch = std::clamp(input.pitch, -1.0f, 1.0f);
    controls.yaw = std::clamp(input.yaw, -1.0f, 1.0f);
    controls.roll = std::clamp(input.roll, -1.0f, 1.0f);
    controls.jump = input.jumpHeld;
    controls.boost = input.boost > 0.5f;
    controls.handbrake = input.powerslide || input.handbrake > 0.5f;
    found->second->controls = controls;
}

void RocketSimBackend::ensureBall(const PhysicalEntity& entity)
{
    if (!mArena || mBallEntityId == entity.id)
        return;
    RocketSim::BallState state = mArena->ball->GetState();
    syncFromMiMita(state, entity);
    mArena->ball->SetState(state);
    mBallEntityId = entity.id;
}

void RocketSimBackend::resetBallState(const PhysicalEntity& entity)
{
    if (!mArena || mBallEntityId != entity.id)
        return;
    RocketSim::BallState state = mArena->ball->GetState();
    syncFromMiMita(state, entity);
    mArena->ball->SetState(state);
}

bool RocketSimBackend::stepAndSync(
    const std::vector<std::pair<uint32_t, PhysicalEntity*>>& cars,
    PhysicalEntity* ball, std::string& error)
{
    if (!mArena || std::fabs(mArena->GetTickRate() - 120.0f) > 1e-4f)
    {
        error = "RocketSim arena is unavailable or not 120 Hz";
        return false;
    }
    mArena->Step(1);
    for (const auto& entry : cars)
    {
        const auto car = mCars.find(entry.first);
        if (car == mCars.end() || !entry.second)
            continue;
        const RocketSim::CarState state = car->second->GetState();
        syncToMiMita(*entry.second, state);
        entry.second->vehicleWheelContacts = 0;
        for (bool contact : state.wheelsWithContact)
            entry.second->vehicleWheelContacts += contact ? 1 : 0;
    }
    if (ball && mBallEntityId == ball->id)
        syncToMiMita(*ball, mArena->ball->GetState());
    return true;
}

bool RocketSimBackend::carState(uint32_t vehicleId,
                                RocketSim::CarState& out) const
{
    const auto found = mCars.find(vehicleId);
    if (found == mCars.end())
        return false;
    out = found->second->GetState();
    return true;
}

bool RocketSimBackend::ownsEntity(uint32_t entityId) const
{
    if (mBallEntityId == entityId && entityId != 0)
        return true;
    for (const auto& entry : mEntityByVehicle)
        if (entry.second == entityId)
            return true;
    return false;
}

void RocketSimBackend::reset()
{
    mCars.clear();
    mEntityByVehicle.clear();
    mBallEntityId = 0;
    mArena.reset();
    mTriangleShapes.clear();
    mTriangleInfoMaps.clear();
    mTriangleMeshes.clear();
    mWorld = nullptr;
    mInitialized = false;
    mGeometryHash.clear();
    mGeometryTriangleCount = 0;
}

