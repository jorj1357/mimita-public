#include "vehicles/vehicle-input-trace.h"

#include "input/gamepad-input.h"
#include "debug/structured-log.h"
#include "vehicles/vehicle-types.h"

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

namespace {

constexpr const char* kChannelNames[kVehicleInputTraceChannels] = {
    "throttle", "brake", "steer", "pitch", "yaw", "roll", "clutch",
    "handbrake", "boost", "jump_held", "powerslide", "engine_toggle",
    "mode_toggle", "shift_up", "shift_down"};

float channelValue(const VehicleInputTraceValues& values, int channel)
{
    switch (channel) {
    case 0: return values.throttle;
    case 1: return values.brake;
    case 2: return values.steer;
    case 3: return values.pitch;
    case 4: return values.yaw;
    case 5: return values.roll;
    case 6: return values.clutch;
    case 7: return values.handbrake;
    case 8: return values.boost;
    case 9: return values.jumpHeld ? 1.0f : 0.0f;
    case 10: return values.powerslide ? 1.0f : 0.0f;
    case 11: return values.engineToggle ? 1.0f : 0.0f;
    case 12: return values.modeToggle ? 1.0f : 0.0f;
    case 13: return values.shiftUp ? 1.0f : 0.0f;
    case 14: return values.shiftDown ? 1.0f : 0.0f;
    default: return 0.0f;
    }
}

nlohmann::json traceJson(const VehicleInputTraceValues& values)
{
    return nlohmann::json{
        {"throttle", values.throttle}, {"brake", values.brake},
        {"steer", values.steer}, {"pitch", values.pitch},
        {"yaw", values.yaw}, {"roll", values.roll},
        {"clutch", values.clutch}, {"handbrake", values.handbrake},
        {"boost", values.boost}, {"jump_held", values.jumpHeld},
        {"powerslide", values.powerslide},
        {"engine_toggle", values.engineToggle},
        {"mode_toggle", values.modeToggle},
        {"shift_up", values.shiftUp}, {"shift_down", values.shiftDown}};
}

nlohmann::json physicalJson()
{
    const GamepadInput& pad = GamepadInput::instance();
    return nlohmann::json{
        {"connected", pad.connected()},
        {"virtual", pad.virtualActive()},
        {"raw_throttle", pad.rawValue("throttle")},
        {"raw_brake", pad.rawValue("brake")},
        {"raw_steer", pad.rawValue("steer")},
        {"raw_pitch", pad.rawValue("pitch")},
        {"raw_steer_axis", pad.rawAxis(0)},
        {"raw_pitch_axis", pad.rawAxis(1)},
        {"raw_brake_axis", pad.rawAxis(4)},
        {"raw_throttle_axis", pad.rawAxis(5)},
        {"jump", pad.held("jump")},
        {"boost", pad.held("boost")},
        {"powerslide", pad.held("powerslide")},
        {"air_roll_left", pad.held("airRollLeft")},
        {"air_roll_right", pad.held("airRollRight")}};
}

nlohmann::json vecJson(const glm::vec3& value)
{
    return nlohmann::json{value.x, value.y, value.z};
}

} // namespace

VehicleInputTraceValues vehicleInputTraceValues(const VehicleInput& input)
{
    VehicleInputTraceValues out;
    out.throttle = input.throttle;
    out.brake = input.brake;
    out.steer = input.steer;
    out.pitch = input.pitch;
    out.yaw = input.yaw;
    out.roll = input.roll;
    out.clutch = input.clutch;
    out.handbrake = input.handbrake;
    out.boost = input.boost;
    out.jumpHeld = input.jumpHeld;
    out.powerslide = input.powerslide;
    out.engineToggle = input.engineToggle;
    out.modeToggle = input.modeToggle;
    out.shiftUp = input.shiftUp;
    out.shiftDown = input.shiftDown;
    return out;
}

VehicleInputTraceDiff vehicleInputTraceDiff(
    const VehicleInputTraceValues& previous,
    const VehicleInputTraceValues& current)
{
    VehicleInputTraceDiff diff;
    for (int channel = 0; channel < kVehicleInputTraceChannels; ++channel) {
        const float before = channelValue(previous, channel);
        const float after = channelValue(current, channel);
        if (std::fabs(after - before) > 1e-4f)
            diff.changed.emplace_back(kChannelNames[channel]);
        if (before <= 1e-4f && after > 1e-4f)
            diff.pressed.emplace_back(kChannelNames[channel]);
        if (before > 1e-4f && after <= 1e-4f)
            diff.released.emplace_back(kChannelNames[channel]);
        if (std::fabs(after) > 0.01f)
            diff.allZero = false;
    }
    return diff;
}

void logVehicleInputClientSend(VehicleInputTraceTracker& tracker,
                               uint32_t vehicleId, uint32_t clientTick,
                               uint32_t sequence, double nowMs,
                               const VehicleInput& input)
{
    const VehicleInputTraceValues current = vehicleInputTraceValues(input);
    const VehicleInputTraceValues previous =
        tracker.hasPrevious ? tracker.previous : VehicleInputTraceValues{};
    const VehicleInputTraceDiff diff =
        vehicleInputTraceDiff(previous, current);
    const bool hasTransition = !diff.pressed.empty() || !diff.released.empty();
    const bool shouldLog = tracker.hasPrevious
        ? hasTransition
        : (!diff.changed.empty() && !diff.allZero);
    if (shouldLog) {
        nlohmann::json durationMs = nlohmann::json::object();
        nlohmann::json durationTicks = nlohmann::json::object();
        for (int channel = 0; channel < kVehicleInputTraceChannels; ++channel) {
            const float before = channelValue(previous, channel);
            const float after = channelValue(current, channel);
            const char* name = kChannelNames[channel];
            if (before <= 1e-4f && after > 1e-4f) {
                tracker.pressStartMs[channel] = nowMs;
                tracker.pressStartTick[channel] = clientTick;
            } else if (before > 1e-4f && after <= 1e-4f) {
                const double startMs = tracker.pressStartMs[channel];
                const uint32_t startTick = tracker.pressStartTick[channel];
                durationMs[name] =
                    startMs > 0.0 ? std::max(0.0, nowMs - startMs) : 0.0;
                durationTicks[name] = clientTick >= startTick
                    ? clientTick - startTick : 0u;
                tracker.pressStartMs[channel] = 0.0;
                tracker.pressStartTick[channel] = 0;
            }
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "vehicle.input.send", std::to_string(vehicleId),
            "local driver vehicle input transition sampled and transmitted",
            clientTick,
            {{"vehicle_id", vehicleId},
             {"client_tick", clientTick},
             {"client_time_ms", nowMs},
             {"sequence", sequence},
             {"current", traceJson(current)},
             {"previous", traceJson(previous)},
             {"last_transmitted", traceJson(previous)},
             {"changed", diff.changed},
             {"pressed", diff.pressed},
             {"released", diff.released},
             {"all_zero", diff.allZero},
             {"physical", physicalJson()},
             {"press_duration_ms", durationMs},
             {"press_duration_ticks", durationTicks}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    tracker.hasPrevious = true;
    tracker.previous = current;
}

void logVehicleInputServerReceive(VehicleInputTraceTracker& tracker,
                                  uint32_t vehicleId, uint32_t playerId,
                                  uint32_t serverTick, uint32_t clientTick,
                                  uint32_t sequence, double nowMs,
                                  const VehicleInput& input)
{
    const VehicleInputTraceValues current = vehicleInputTraceValues(input);
    const VehicleInputTraceValues previous =
        tracker.hasPrevious ? tracker.previous : VehicleInputTraceValues{};
    const VehicleInputTraceDiff diff =
        vehicleInputTraceDiff(previous, current);
    const bool shouldLog = tracker.hasPrevious
        ? (!diff.pressed.empty() || !diff.released.empty())
        : (!diff.changed.empty() && !diff.allZero);
    if (shouldLog) {
        nlohmann::json durationMs = nlohmann::json::object();
        nlohmann::json durationTicks = nlohmann::json::object();
        for (int channel = 0; channel < kVehicleInputTraceChannels; ++channel) {
            const float before = channelValue(previous, channel);
            const float after = channelValue(current, channel);
            const char* name = kChannelNames[channel];
            if (before <= 1e-4f && after > 1e-4f) {
                tracker.pressStartMs[channel] = nowMs;
                tracker.pressStartTick[channel] = serverTick;
            } else if (before > 1e-4f && after <= 1e-4f) {
                const double startMs = tracker.pressStartMs[channel];
                const uint32_t startTick = tracker.pressStartTick[channel];
                durationMs[name] =
                    startMs > 0.0 ? std::max(0.0, nowMs - startMs) : 0.0;
                durationTicks[name] = serverTick >= startTick
                    ? serverTick - startTick : 0u;
                tracker.pressStartMs[channel] = 0.0;
                tracker.pressStartTick[channel] = 0;
            }
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "vehicle.input.receive", std::to_string(vehicleId),
            "server received a player vehicle input transition",
            serverTick,
            {{"vehicle_id", vehicleId},
             {"player_id", playerId},
             {"server_tick", serverTick},
             {"server_time_ms", nowMs},
             {"client_tick", clientTick},
             {"sequence", sequence},
             {"current", traceJson(current)},
             {"previous", traceJson(previous)},
             {"last_transmitted", traceJson(previous)},
             {"changed", diff.changed},
             {"pressed", diff.pressed},
             {"released", diff.released},
             {"all_zero", diff.allZero},
             {"jump_held", current.jumpHeld},
             {"powerslide", current.powerslide},
             {"press_duration_ms", durationMs},
             {"press_duration_ticks", durationTicks}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    tracker.hasPrevious = true;
    tracker.previous = current;
}

void logVehicleInputSolverApply(
    VehicleInputTraceTracker& tracker, uint32_t vehicleId, uint32_t solverTick,
    uint32_t physicsTick, const VehicleInput& input,
    const glm::vec3& velocity, const glm::vec3& angularVelocity,
    const VehicleNativeControlSnapshot& nativeControls)
{
    const VehicleInputTraceValues current = vehicleInputTraceValues(input);
    const VehicleInputTraceValues previous =
        tracker.hasPrevious ? tracker.previous : VehicleInputTraceValues{};
    const VehicleInputTraceDiff diff =
        vehicleInputTraceDiff(previous, current);
    const bool hasTransition = !diff.pressed.empty() || !diff.released.empty();
    const bool shouldLog = tracker.hasPrevious
        ? hasTransition
        : (!diff.changed.empty() && !diff.allZero);
    if (shouldLog) {
        nlohmann::json firstTicks = nlohmann::json::object();
        nlohmann::json lastTicks = nlohmann::json::object();
        nlohmann::json releaseTicks = nlohmann::json::object();
        nlohmann::json durations = nlohmann::json::object();
        for (int channel = 0; channel < kVehicleInputTraceChannels; ++channel) {
            const float before = channelValue(previous, channel);
            const float after = channelValue(current, channel);
            const char* name = kChannelNames[channel];
            if (before <= 1e-4f && after > 1e-4f) {
                tracker.pressStartTick[channel] = solverTick;
                firstTicks[name] = solverTick;
                lastTicks[name] = solverTick;
            } else if (before > 1e-4f && after <= 1e-4f) {
                const uint32_t startTick = tracker.pressStartTick[channel];
                firstTicks[name] = startTick;
                lastTicks[name] = solverTick > 0u ? solverTick - 1u : 0u;
                releaseTicks[name] = solverTick;
                durations[name] = solverTick >= startTick
                    ? solverTick - startTick : 0u;
            } else if (std::fabs(after) > 0.01f) {
                if (!firstTicks.contains(name))
                    firstTicks[name] = tracker.pressStartTick[channel] != 0
                        ? tracker.pressStartTick[channel] : solverTick;
                lastTicks[name] = solverTick;
            }
        }
        const char* phase = !diff.released.empty() ? "release"
            : (!diff.pressed.empty() ? "press" : "change");
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.input.solver", std::to_string(vehicleId),
            "authoritative solver applied a vehicle input transition",
            solverTick,
            {{"vehicle_id", vehicleId},
             {"solver_tick", solverTick},
             {"physics_tick", physicsTick},
             {"phase", phase},
             {"current", traceJson(current)},
             {"previous", traceJson(previous)},
             {"changed", diff.changed},
             {"pressed", diff.pressed},
             {"released", diff.released},
             {"first_input_tick", firstTicks},
             {"last_input_tick", lastTicks},
             {"first_release_tick", releaseTicks},
             {"press_duration_ticks", durations},
             {"velocity", vecJson(velocity)},
             {"angular_velocity", vecJson(angularVelocity)},
             {"speed_mps", glm::length(velocity)},
             {"angular_speed_radps", glm::length(angularVelocity)},
             {"native_controls",
              {{"throttle", nativeControls.throttle},
               {"steer", nativeControls.steer},
               {"pitch", nativeControls.pitch},
               {"yaw", nativeControls.yaw},
               {"roll", nativeControls.roll},
               {"jump", nativeControls.jump},
               {"boost", nativeControls.boost},
               {"handbrake", nativeControls.handbrake}}}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    tracker.hasPrevious = true;
    tracker.previous = current;
}
