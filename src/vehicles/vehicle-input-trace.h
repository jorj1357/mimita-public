// R-RL-INPUT-DELIVERY-01: one owner for tick-indexed vehicle input traces.
// Client send, server receipt, and solver application rows share one channel
// vocabulary and transition detector so press/release evidence is consistent.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>

struct VehicleInput;

constexpr int kVehicleInputTraceChannels = 15;

struct VehicleInputTraceValues {
    float throttle = 0.0f;
    float brake = 0.0f;
    float steer = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    float clutch = 0.0f;
    float handbrake = 0.0f;
    float boost = 0.0f;
    bool jumpHeld = false;
    bool powerslide = false;
    bool engineToggle = false;
    bool modeToggle = false;
    bool shiftUp = false;
    bool shiftDown = false;
};

struct VehicleInputTraceDiff {
    std::vector<std::string> changed;
    std::vector<std::string> pressed;
    std::vector<std::string> released;
    bool allZero = true;
};

VehicleInputTraceValues vehicleInputTraceValues(const VehicleInput& input);
VehicleInputTraceDiff vehicleInputTraceDiff(
    const VehicleInputTraceValues& previous,
    const VehicleInputTraceValues& current);

struct VehicleInputTraceTracker {
    bool hasPrevious = false;
    VehicleInputTraceValues previous;
    std::array<double, kVehicleInputTraceChannels> pressStartMs{};
    std::array<uint32_t, kVehicleInputTraceChannels> pressStartTick{};
};

void logVehicleInputClientSend(VehicleInputTraceTracker& tracker,
                               uint32_t vehicleId, uint32_t clientTick,
                               uint32_t sequence, double nowMs,
                               const VehicleInput& input);

void logVehicleInputServerReceive(VehicleInputTraceTracker& tracker,
                                  uint32_t vehicleId, uint32_t playerId,
                                  uint32_t serverTick, uint32_t clientTick,
                                  uint32_t sequence, double nowMs,
                                  const VehicleInput& input);

struct VehicleNativeControlSnapshot {
    float throttle = 0.0f;
    float steer = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    bool jump = false;
    bool boost = false;
    bool handbrake = false;
};

void logVehicleInputSolverApply(
    VehicleInputTraceTracker& tracker, uint32_t vehicleId, uint32_t solverTick,
    uint32_t physicsTick, const VehicleInput& input,
    const glm::vec3& velocity, const glm::vec3& angularVelocity,
    const VehicleNativeControlSnapshot& nativeControls);
