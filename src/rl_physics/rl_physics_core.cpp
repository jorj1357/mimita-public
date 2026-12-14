#include "rl_physics/rl_physics_core.h"

#include <RocketSim.h>
#include <Sim/Car/CarConfig/CarConfig.h>
#include <BulletCollision/CollisionShapes/btBvhTriangleMeshShape.h>
#include <BulletCollision/CollisionShapes/btStaticPlaneShape.h>
#include <BulletCollision/CollisionShapes/btTriangleMesh.h>
#include <BulletCollision/CollisionDispatch/btInternalEdgeUtility.h>

#include <cmath>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace rl_physics {
namespace {

RocketSim::Vec toRsVec(const Vec3& v) {
    return RocketSim::Vec(v.x, v.y, v.z);
}

Vec3 fromRsVec(const RocketSim::Vec& v) {
    return Vec3{v.x, v.y, v.z};
}

RocketSim::RotMat toRsRot(const Mat3& m) {
    return RocketSim::RotMat(toRsVec(m.forward), toRsVec(m.right),
                             toRsVec(m.up));
}

Mat3 fromRsRot(const RocketSim::RotMat& m) {
    return Mat3{fromRsVec(m.forward), fromRsVec(m.right), fromRsVec(m.up)};
}

RocketSim::CarControls toRsControls(const Controls& c) {
    RocketSim::CarControls out;
    out.throttle = c.throttle;
    out.steer = c.steer;
    out.pitch = c.pitch;
    out.yaw = c.yaw;
    out.roll = c.roll;
    out.jump = c.jump;
    out.boost = c.boost;
    out.handbrake = c.handbrake;
    return out;
}

Controls fromRsControls(const RocketSim::CarControls& c) {
    Controls out;
    out.throttle = c.throttle;
    out.steer = c.steer;
    out.pitch = c.pitch;
    out.yaw = c.yaw;
    out.roll = c.roll;
    out.jump = c.jump;
    out.boost = c.boost;
    out.handbrake = c.handbrake;
    return out;
}

RocketSim::CarConfig toRsConfig(const CarConfig& c) {
    RocketSim::CarConfig out;
    out.hitboxSize = toRsVec(c.hitboxSize);
    out.hitboxPosOffset = toRsVec(c.hitboxPosOffset);
    out.frontWheels.wheelRadius = c.frontWheels.wheelRadius;
    out.frontWheels.suspensionRestLength =
        c.frontWheels.suspensionRestLength;
    out.frontWheels.connectionPointOffset =
        toRsVec(c.frontWheels.connectionPointOffset);
    out.backWheels.wheelRadius = c.backWheels.wheelRadius;
    out.backWheels.suspensionRestLength = c.backWheels.suspensionRestLength;
    out.backWheels.connectionPointOffset =
        toRsVec(c.backWheels.connectionPointOffset);
    out.threeWheels = c.threeWheels;
    out.dodgeDeadzone = c.dodgeDeadzone;
    return out;
}

CarConfig fromRsConfig(const RocketSim::CarConfig& c) {
    CarConfig out;
    out.hitboxSize = fromRsVec(c.hitboxSize);
    out.hitboxPosOffset = fromRsVec(c.hitboxPosOffset);
    out.frontWheels.wheelRadius = c.frontWheels.wheelRadius;
    out.frontWheels.suspensionRestLength =
        c.frontWheels.suspensionRestLength;
    out.frontWheels.connectionPointOffset =
        fromRsVec(c.frontWheels.connectionPointOffset);
    out.backWheels.wheelRadius = c.backWheels.wheelRadius;
    out.backWheels.suspensionRestLength = c.backWheels.suspensionRestLength;
    out.backWheels.connectionPointOffset =
        fromRsVec(c.backWheels.connectionPointOffset);
    out.threeWheels = c.threeWheels;
    out.dodgeDeadzone = c.dodgeDeadzone;
    return out;
}

void applyCarState(RocketSim::CarState& out, const CarState& in) {
    out.pos = toRsVec(in.body.position);
    out.rotMat = toRsRot(in.body.rotation);
    out.vel = toRsVec(in.body.velocity);
    out.angVel = toRsVec(in.body.angularVelocity);
    out.isOnGround = in.isOnGround;
    for (int i = 0; i < 4; ++i)
        out.wheelsWithContact[i] = in.wheelsWithContact[i];
    out.hasJumped = in.hasJumped;
    out.hasDoubleJumped = in.hasDoubleJumped;
    out.hasFlipped = in.hasFlipped;
    out.flipRelTorque = toRsVec(in.flipRelTorque);
    out.jumpTime = in.jumpTime;
    out.flipTime = in.flipTime;
    out.isFlipping = in.isFlipping;
    out.isJumping = in.isJumping;
    out.airTime = in.airTime;
    out.airTimeSinceJump = in.airTimeSinceJump;
    out.boost = in.boost;
    out.timeSinceBoosted = in.timeSinceBoosted;
    out.boostingTime = in.boostingTime;
    out.isBoosting = in.isBoosting;
    out.isSupersonic = in.isSupersonic;
    out.supersonicTime = in.supersonicTime;
    out.handbrakeVal = in.handbrakeVal;
    out.isAutoFlipping = in.isAutoFlipping;
    out.autoFlipTimer = in.autoFlipTimer;
    out.autoFlipTorqueScale = in.autoFlipTorqueScale;
    out.worldContact.hasContact = in.worldContact;
    out.worldContact.contactNormal = toRsVec(in.worldContactNormal);
    out.carContact.otherCarID = in.carContactOtherId;
    out.carContact.cooldownTimer = in.carContactCooldown;
    out.isDemoed = in.isDemoed;
    out.demoRespawnTimer = in.demoRespawnTimer;
    out.lastControls = toRsControls(in.lastControls);
}

CarState exportCarState(const RocketSim::CarState& in) {
    CarState out;
    out.body.position = fromRsVec(in.pos);
    out.body.rotation = fromRsRot(in.rotMat);
    out.body.velocity = fromRsVec(in.vel);
    out.body.angularVelocity = fromRsVec(in.angVel);
    out.isOnGround = in.isOnGround;
    for (int i = 0; i < 4; ++i)
        out.wheelsWithContact[i] = in.wheelsWithContact[i];
    out.hasJumped = in.hasJumped;
    out.hasDoubleJumped = in.hasDoubleJumped;
    out.hasFlipped = in.hasFlipped;
    out.flipRelTorque = fromRsVec(in.flipRelTorque);
    out.jumpTime = in.jumpTime;
    out.flipTime = in.flipTime;
    out.isFlipping = in.isFlipping;
    out.isJumping = in.isJumping;
    out.airTime = in.airTime;
    out.airTimeSinceJump = in.airTimeSinceJump;
    out.boost = in.boost;
    out.timeSinceBoosted = in.timeSinceBoosted;
    out.boostingTime = in.boostingTime;
    out.isBoosting = in.isBoosting;
    out.isSupersonic = in.isSupersonic;
    out.supersonicTime = in.supersonicTime;
    out.handbrakeVal = in.handbrakeVal;
    out.isAutoFlipping = in.isAutoFlipping;
    out.autoFlipTimer = in.autoFlipTimer;
    out.autoFlipTorqueScale = in.autoFlipTorqueScale;
    out.worldContact = in.worldContact.hasContact;
    out.worldContactNormal = fromRsVec(in.worldContact.contactNormal);
    out.carContactOtherId = in.carContact.otherCarID;
    out.carContactCooldown = in.carContact.cooldownTimer;
    out.isDemoed = in.isDemoed;
    out.demoRespawnTimer = in.demoRespawnTimer;
    out.lastControls = fromRsControls(in.lastControls);
    return out;
}

void applyBallState(RocketSim::BallState& out, const BallState& in) {
    out.pos = toRsVec(in.body.position);
    out.rotMat = toRsRot(in.body.rotation);
    out.vel = toRsVec(in.body.velocity);
    out.angVel = toRsVec(in.body.angularVelocity);
}

BallState exportBallState(const RocketSim::BallState& in) {
    BallState out;
    out.body.position = fromRsVec(in.pos);
    out.body.rotation = fromRsRot(in.rotMat);
    out.body.velocity = fromRsVec(in.vel);
    out.body.angularVelocity = fromRsVec(in.angVel);
    return out;
}

void hashFloat(uint64_t& hash, float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    for (int byte = 0; byte < 4; ++byte) {
        hash ^= (bits >> (byte * 8)) & 0xffu;
        hash *= 1099511628211ull;
    }
}

} // namespace

struct Core::Impl {
    bool initialized = false;
    std::unique_ptr<RocketSim::Arena> arena;
    std::vector<std::unique_ptr<btTriangleMesh>> meshes;
    std::vector<std::unique_ptr<btTriangleInfoMap>> infoMaps;
    std::vector<std::unique_ptr<btBvhTriangleMeshShape>> shapes;
    std::unordered_map<uint32_t, RocketSim::Car*> cars;
    std::string geometryHash;
    size_t triangleCount = 0;
};

Core::Core() : mImpl(std::make_unique<Impl>()) {}
Core::~Core() {
    // Arena must release its rigid bodies while mesh shapes are still alive.
    reset();
}

size_t Core::presetCount() {
    return 7;
}

CarConfig Core::presetCarConfig(size_t index) {
    static const RocketSim::CarConfig presets[] = {
        RocketSim::CAR_CONFIG_OCTANE, RocketSim::CAR_CONFIG_DOMINUS,
        RocketSim::CAR_CONFIG_PLANK, RocketSim::CAR_CONFIG_BREAKOUT,
        RocketSim::CAR_CONFIG_HYBRID, RocketSim::CAR_CONFIG_MERC,
        RocketSim::CAR_CONFIG_PSYCLOPS};
    if (index >= 7)
        index = 0;
    return fromRsConfig(presets[index]);
}

bool Core::create(float tickRate, const std::vector<Triangle>& triangles,
                  std::string& error) {
    reset();
    try {
        if (RocketSim::GetStage() == RocketSim::RocketSimStage::UNINITIALIZED)
            RocketSim::InitFromMem({}, true);
        if (RocketSim::GetStage() != RocketSim::RocketSimStage::INITIALIZED)
            throw std::runtime_error(
                "RocketSim initialization did not complete");
        mImpl->arena.reset(
            RocketSim::Arena::Create(RocketSim::GameMode::THE_VOID, {},
                                     tickRate));
        if (!mImpl->arena)
            throw std::runtime_error("RocketSim::Arena::Create returned null");
        if (!triangles.empty()) {
            auto mesh = std::make_unique<btTriangleMesh>();
            uint64_t geometryHash = 1469598103934665603ull;
            for (const Triangle& tri : triangles) {
                const btVector3 a(tri.a.x, tri.a.y, tri.a.z);
                const btVector3 b(tri.b.x, tri.b.y, tri.b.z);
                const btVector3 c(tri.c.x, tri.c.y, tri.c.z);
                mesh->addTriangle(a, b, c, true);
                hashFloat(geometryHash, tri.a.x);
                hashFloat(geometryHash, tri.a.y);
                hashFloat(geometryHash, tri.a.z);
                hashFloat(geometryHash, tri.b.x);
                hashFloat(geometryHash, tri.b.y);
                hashFloat(geometryHash, tri.b.z);
                hashFloat(geometryHash, tri.c.x);
                hashFloat(geometryHash, tri.c.y);
                hashFloat(geometryHash, tri.c.z);
            }
            auto shape = std::make_unique<btBvhTriangleMeshShape>(
                mesh.get(), true, true);
            auto infoMap = std::make_unique<btTriangleInfoMap>();
            btGenerateInternalEdgeInfo(shape.get(), infoMap.get());
            shape->setTriangleInfoMap(infoMap.get());
            mImpl->arena->_AddStaticCollisionShape(shape.get());
            std::ostringstream text;
            text << std::hex << std::setw(16) << std::setfill('0')
                 << geometryHash;
            mImpl->geometryHash = text.str();
            mImpl->triangleCount = triangles.size();
            mImpl->infoMaps.push_back(std::move(infoMap));
            mImpl->shapes.push_back(std::move(shape));
            mImpl->meshes.push_back(std::move(mesh));
        }
        mImpl->initialized = true;
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        reset();
        return false;
    }
}

bool Core::addCar(uint32_t id, bool orange, const CarConfig& config,
                  const CarState& initial, std::string& error) {
    if (!mImpl->initialized || id == 0) {
        error = "RL physics core is not initialized or car id is zero";
        return false;
    }
    if (mImpl->cars.find(id) != mImpl->cars.end())
        return true;
    try {
        RocketSim::Car* car = mImpl->arena->AddCar(
            orange ? RocketSim::Team::ORANGE : RocketSim::Team::BLUE,
            toRsConfig(config));
        RocketSim::CarState state = car->GetState();
        applyCarState(state, initial);
        car->SetState(state);
        mImpl->cars.emplace(id, car);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool Core::setCarState(uint32_t id, const CarState& state,
                       std::string& error) {
    auto found = mImpl->cars.find(id);
    if (found == mImpl->cars.end()) {
        error = "RL physics core car not found";
        return false;
    }
    RocketSim::CarState rs = found->second->GetState();
    applyCarState(rs, state);
    found->second->SetState(rs);
    return true;
}

bool Core::getCarState(uint32_t id, CarState& state) const {
    auto found = mImpl->cars.find(id);
    if (found == mImpl->cars.end())
        return false;
    state = exportCarState(found->second->GetState());
    return true;
}

bool Core::setControls(uint32_t id, const Controls& controls,
                       std::string& error) {
    auto found = mImpl->cars.find(id);
    if (found == mImpl->cars.end()) {
        error = "RL physics core car not found";
        return false;
    }
    found->second->controls = toRsControls(controls);
    return true;
}

bool Core::setBallState(const BallState& state, std::string& error) {
    if (!mImpl->initialized || !mImpl->arena->ball) {
        error = "RL physics core ball is not available";
        return false;
    }
    RocketSim::BallState rs = mImpl->arena->ball->GetState();
    applyBallState(rs, state);
    mImpl->arena->ball->SetState(rs);
    return true;
}

bool Core::getBallState(BallState& state) const {
    if (!mImpl->initialized || !mImpl->arena->ball)
        return false;
    state = exportBallState(mImpl->arena->ball->GetState());
    return true;
}

bool Core::addPlane(const Vec3& point, const Vec3& normal,
                    std::string& error) {
    if (!mImpl->initialized || !mImpl->arena) {
        error = "RL physics core is not initialized";
        return false;
    }
    const float length = std::sqrt(normal.x * normal.x + normal.y * normal.y +
                                   normal.z * normal.z);
    if (!(length > 1e-12f) || !std::isfinite(length)) {
        error = "RL physics plane normal must be nonzero and finite";
        return false;
    }
    try {
        auto* shape = new btStaticPlaneShape(
            btVector3(normal.x / length, normal.y / length,
                      normal.z / length),
            0.0f);
        // RocketSim's static plane path uses planeConstant 0 and places the
        // plane through the rigid body origin; Arena owns non-Bvh shapes.
        mImpl->arena->_AddStaticCollisionShape(
            shape, btVector3(point.x, point.y, point.z));
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool Core::step(std::string& error) {
    if (!mImpl->initialized || !mImpl->arena) {
        error = "RL physics core is not initialized";
        return false;
    }
    if (std::fabs(mImpl->arena->GetTickRate() - 120.0f) > 1e-4f) {
        error = "RL physics core arena is not 120 Hz";
        return false;
    }
    try {
        mImpl->arena->Step(1);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

std::vector<uint32_t> Core::carIds() const {
    std::vector<uint32_t> ids;
    ids.reserve(mImpl->cars.size());
    for (const auto& entry : mImpl->cars)
        ids.push_back(entry.first);
    return ids;
}

const std::string& Core::geometryHash() const {
    return mImpl->geometryHash;
}

size_t Core::triangleCount() const {
    return mImpl->triangleCount;
}

bool Core::valid() const {
    return mImpl->initialized && mImpl->arena;
}

void Core::reset() {
    mImpl->cars.clear();
    mImpl->arena.reset();
    mImpl->shapes.clear();
    mImpl->infoMaps.clear();
    mImpl->meshes.clear();
    mImpl->geometryHash.clear();
    mImpl->triangleCount = 0;
    mImpl->initialized = false;
}

} // namespace rl_physics
