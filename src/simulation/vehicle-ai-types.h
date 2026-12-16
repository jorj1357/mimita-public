// Vehicle AI frozen schema types (docs/specs/gamemodes/vehicle-ai.md).
// Changing this header requires notifying all stage owners.
#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

struct VehicleHandle {
    uint32_t id = 0;
    uint32_t generation = 0;
};

struct ControllerOwner {
    std::string kind = "none"; // human | bot | none
    uint64_t id = 0;
};

struct VehiclePose {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float pitch = 0.0f; // radians
    float yaw = 0.0f;   // radians
    float roll = 0.0f;  // radians
};

struct VehicleObservation {
    uint32_t tick = 0;
    VehicleHandle handle;
    std::string team = "blue";
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 angularVelocity{0.0f};
    glm::vec3 forward{1.0f, 0.0f, 0.0f};
    glm::vec3 up{0.0f, 0.0f, 1.0f};
    bool onGround = false;
    bool wheelContact[4] = {false, false, false, false};
    float boost = 0.0f;
    bool jumpAvailable = false;
    bool dodgeAvailable = false;
    // Additive model-observation state (encoded from the same VehicleState).
    bool hasJumped = false;
    bool hasDoubleJumped = false;
    bool hasFlipped = false;
    bool isJumping = false;
    bool isFlipping = false;
    bool isSupersonic = false;
    bool isDemoed = false;
    float dodgeTimeLeft = 0.0f;
    float demoTimeLeft = 0.0f;
    // Last applied input channels [0..1]/[-1..1], jump/boost/handbrake 0/1.
    float throttle = 0.0f;
    float brake = 0.0f;
    float steer = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    float jumpInput = 0.0f;
    float boostInput = 0.0f;
    float handbrake = 0.0f;
    ControllerOwner controller;
};

struct BallObservation {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 angularVelocity{0.0f};
};

struct BoostPadObservation {
    int index = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    bool active = true;
    float timeLeft = 0.0f;
    bool big = false;
};
