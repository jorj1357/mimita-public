#pragma once

// R-RL-PHYSICS-ISOLATION-01: engine-neutral production RL physics core.
// No MiMITA engine, render, network, config, logging, or glm headers allowed.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "rl_physics/rl_simulation.h"

namespace rl_physics {

// Columns: forward, right, up. Units are Rocket League unreal units (uu).
struct Mat3 {
    Vec3 forward;
    Vec3 right;
    Vec3 up;
};

struct BodyState {
    Vec3 position;
    Vec3 velocity;
    Vec3 angularVelocity;
    Mat3 rotation;
};

struct WheelPairConfig {
    float wheelRadius = 0.0f;
    float suspensionRestLength = 0.0f;
    Vec3 connectionPointOffset;
};

struct CarConfig {
    Vec3 hitboxSize;
    Vec3 hitboxPosOffset;
    WheelPairConfig frontWheels;
    WheelPairConfig backWheels;
    bool threeWheels = false;
    float dodgeDeadzone = 0.5f;
};

struct CarState {
    BodyState body;
    bool isOnGround = true;
    bool wheelsWithContact[4] = {false, false, false, false};
    bool hasJumped = false;
    bool hasDoubleJumped = false;
    bool hasFlipped = false;
    // Authoritative availability as exposed by the selected backend snapshot.
    bool dodgeAvailable = false;
    bool ballContact = false;
    bool carContact = false;
    uint32_t otherCarId = 0;
    Vec3 contactPosition;
    Vec3 contactNormal;
    Vec3 flipRelTorque;
    float jumpTime = 0.0f;
    float flipTime = 0.0f;
    bool isFlipping = false;
    bool isJumping = false;
    float airTime = 0.0f;
    float airTimeSinceJump = 0.0f;
    float boost = 0.0f;
    float timeSinceBoosted = 0.0f;
    float boostingTime = 0.0f;
    bool isBoosting = false;
    bool isSupersonic = false;
    float supersonicTime = 0.0f;
    float handbrakeVal = 0.0f;
    bool isAutoFlipping = false;
    float autoFlipTimer = 0.0f;
    float autoFlipTorqueScale = 0.0f;
    bool worldContact = false;
    Vec3 worldContactNormal;
    uint32_t carContactOtherId = 0;
    float carContactCooldown = 0.0f;
    bool isDemoed = false;
    float demoRespawnTimer = 0.0f;
    Controls lastControls;

    bool hasFlipOrJump() const {
        return isOnGround || (!hasFlipped && !hasDoubleJumped &&
                               airTimeSinceJump < 1.25f);
    }
};

struct BallState {
    BodyState body;
    bool sleeping = false;
};

// RocketSim Bullet space: meters, X forward, Y right, Z up.
struct Triangle {
    Vec3 a;
    Vec3 b;
    Vec3 c;
};

class Core {
public:
    Core();
    ~Core();
    Core(const Core&) = delete;
    Core& operator=(const Core&) = delete;

    bool create(float tickRate, const std::vector<Triangle>& triangles,
                std::string& error);
    bool addCar(uint32_t id, bool orange, const CarConfig& config,
                const CarState& initial, std::string& error);
    bool setCarState(uint32_t id, const CarState& state, std::string& error);
    bool getCarState(uint32_t id, CarState& state) const;
    bool setControls(uint32_t id, const Controls& controls, std::string& error);
    bool setBallState(const BallState& state, std::string& error);
    bool getBallState(BallState& state) const;
    bool addPlane(const Vec3& point, const Vec3& normal, std::string& error);
    bool step(std::string& error);
    std::vector<uint32_t> carIds() const;

    const std::string& geometryHash() const;
    size_t triangleCount() const;
    bool valid() const;
    void reset();

    static size_t presetCount();
    static CarConfig presetCarConfig(size_t index);

private:
    struct Impl;
    std::unique_ptr<Impl> mImpl;
};

} // namespace rl_physics
