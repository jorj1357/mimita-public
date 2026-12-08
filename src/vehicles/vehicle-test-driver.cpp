#include "vehicles/vehicle-test-driver.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <random>
#include <string>
#include <unordered_map>

#include <glm/glm.hpp>

#include "debug/structured-log.h"
#include "vehicles/vehicle-system.h"

namespace {

struct WallRunState
{
    bool active = false;
    std::mt19937 rng{1u};
    uint64_t startTick = 0;
    uint64_t nextTurnTick = 0;
    uint64_t burstEndTick = 0;
    float burstSteer = 0.0f;
    uint64_t stallTicks = 0;
    uint64_t recoverUntilTick = 0;
};
std::unordered_map<uint32_t, WallRunState> gWallRuns;

} // namespace

void setVehicleWallRun(uint32_t vehicleId, bool enabled, uint32_t seed)
{
    if (!VehicleSystem::instance().find(vehicleId))
        return;
    WallRunState& run = gWallRuns[vehicleId];
    run.active = enabled;
    run.startTick = 0;
    run.nextTurnTick = 0;
    run.burstEndTick = 0;
    run.burstSteer = 0.0f;
    if (seed != 0)
        run.rng.seed(seed);
    if (!enabled)
    {
        if (VehicleState* state = VehicleSystem::instance().find(vehicleId))
        {
            state->inputOverride = false;
            state->inputOverrideTicks = 0;
            state->pendingInput = VehicleInput{};
        }
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Physics, StructuredLevel::Important,
        "vehicle.wallrun", std::to_string(vehicleId),
        enabled ? "scripted wall/ceiling run enabled"
                : "scripted wall/ceiling run disabled",
        0,
        {{"vehicle_id", vehicleId},
         {"enabled", enabled},
         {"seed", seed}});
}

bool isVehicleTestDriverActive(uint32_t vehicleId)
{
    // The seeded settling probe is an authoritative scripted driver. Its
    // client must not feed stale predicted poses or human input back into the
    // server while the controlled drop is being measured.
    if (vehicleId == 1 && std::getenv("MIMITA_VEHICLE_FUZZ") != nullptr)
        return true;
    const auto it = gWallRuns.find(vehicleId);
    return it != gWallRuns.end() && it->second.active;
}

namespace {
// Player-style righting for the test driver: rotate the chassis up vector
// toward world up using the axis that needs the smaller correction. Sign
// convention is the measured one from vehicle-system: positive pitch is a
// positive rate about local right, positive roll about local forward.
void rightCar(const VehicleState& state, VehicleInput& in)
{
    const glm::vec3 up = state.orientation * glm::vec3(0.0f, 0.0f, 1.0f);
    const glm::vec3 worldUp(0.0f, 0.0f, 1.0f);
    const glm::vec3 axis = glm::cross(up, worldUp);
    if (glm::dot(axis, axis) < 1e-4f)
        return;
    const glm::vec3 right = state.orientation * glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 forward =
        state.orientation * glm::vec3(1.0f, 0.0f, 0.0f);
    if (std::fabs(glm::dot(axis, right)) >=
        std::fabs(glm::dot(axis, forward)))
        in.pitch = glm::dot(axis, right) > 0.0f ? 1.0f : -1.0f;
    else
        in.roll = glm::dot(axis, forward) > 0.0f ? 1.0f : -1.0f;
}
} // namespace

void tickVehicleWallRun(VehicleState& state, uint64_t tick)
{
    const auto it = gWallRuns.find(state.id);
    if (it == gWallRuns.end() || !it->second.active)
        return;
    WallRunState& run = it->second;
    if (run.startTick == 0)
    {
        run.startTick = tick;
        run.nextTurnTick = tick + 300u + (run.rng() % 600u);
    }

    // Measured on gen 914: with the RL template, steer -1 yaws the car toward
    // +Y (a left turn). A heading correction must therefore negate the error;
    // the previous +error term was positive feedback and drove the test car
    // into the +Y wall instead of the -Y target.
    // Shallow angle AND a long run-up. The -X wall is only 11 m from the
    // kickoff, so a -X-ward aim arrives at ~14 m/s and bounces off (measured
    // gen 917: 13 m/s wall contact, no climb). Aiming across the field at the
    // +Y wall gives ~47 m to reach 23 m/s before a ~29 degree incidence.
    constexpr float kTargetYaw = 1.57079632679f - 0.5f;
    const glm::vec3 forward =
        state.orientation * glm::vec3(1.0f, 0.0f, 0.0f);
    const float yaw = std::atan2(forward.y, forward.x);
    // On a wall or ceiling the forward axis is mostly vertical and the yaw
    // target is meaningless; holding lock there turned the climb into a tumble.
    const bool headingMeaningful = state.upDotWorldUp > 0.5f;
    float steer = 0.0f;
    const uint64_t elapsed = tick - run.startTick;
    const bool aligning = elapsed < 180u;
    if (aligning)
    {
        const float error =
            std::remainder(kTargetYaw - yaw, 6.2831853f);
        const float yawRate = state.originAngularVelocity.z;
        steer = std::clamp(-error * 1.5f - yawRate * 0.25f, -1.0f, 1.0f);
    }
    else if (headingMeaningful)
    {
        if (tick >= run.nextTurnTick)
        {
            run.burstSteer = (run.rng() & 1u) ? 0.175f : -0.175f;
            run.burstEndTick = tick + 18u;
            run.nextTurnTick = tick + 300u + (run.rng() % 600u);
        }
        // Continuous heading hold with the +/-10 degree burst folded in, not
        // bursts only. Bursts alone left the car pointing away from any wall
        // after a landing, so a "loop" could take 40+ s (measured gen 939/941:
        // one ceiling contact per run). Re-aiming after every landing is what
        // makes the loop repeat inside 20 s.
        const float bias =
            (tick < run.burstEndTick) ? run.burstSteer : 0.0f;
        const float error =
            std::remainder(kTargetYaw + bias - yaw, 6.2831853f);
        steer = std::clamp(-error * 2.0f, -1.0f, 1.0f);
    }

    VehicleInput input;
    // Align on wheel drive first, then hold boost. On a wall/ceiling the
    // creator's case is throttle + boost up the surface, not boost-only: the
    // wheels must stay loaded so the suspension can keep contact. Keep the
    // boost-only behavior on the floor where the loop acceptance expects it.
    const bool onWallSurface = state.upDotWorldUp < 0.5f;
    input.throttle = (aligning || onWallSurface) ? 1.0f : 0.0f;
    input.clutch = 0.0f;
    input.steer = steer;
    input.boost = aligning ? 0.0f : 1.0f;

    // Bounded recovery, in two stages: level the car with air control, then
    // back away steering toward the field centre. The old version reversed
    // unconditionally, which does nothing when the car has no wheel contact
    // (measured gen 926: parked in the goal at 0.4 m/s for 547 ticks).
    const bool stalled = !aligning && state.speed < 1.2f;
    if (stalled)
    {
        if (++run.stallTicks > 20u)
            run.recoverUntilTick = tick + 90u;
    }
    else
    {
        run.stallTicks = 0;
    }
    if (run.recoverUntilTick != 0 && tick < run.recoverUntilTick)
    {
        input.boost = 0.0f;
        input.throttle = 0.0f;
        input.steer = 0.0f;
        rightCar(state, input);
        if (state.upDotWorldUp > 0.6f && state.wheelMask != 0)
        {
            input.pitch = 0.0f;
            input.roll = 0.0f;
            // Boost toward the field centre. Reverse is not available in this
            // model: state.throttle and state.brake are clamped to [0,1] in
            // updateDrivetrain and octane_rl sets brakes.maxTorque 0, so
            // "reverse" decoded to no input at all (gen 936, run
            // 20261130_064531: 318 ticks at 0.04 m/s with brake=1). Boost is
            // the one force that works in every attitude, and the loop is
            // defined as boost-only.
            input.boost = 1.0f;
            const float targetYaw =
                std::atan2(-state.origin.y, -state.origin.x);
            const float error =
                std::remainder(targetYaw - yaw, 6.2831853f);
            input.steer = std::clamp(-error * 1.5f, -1.0f, 1.0f);
            // Tap jump once a second. A boost-only car pinned at a wall base
            // has no wheel contact to steer with, and reverse does not exist in
            // this model; a player hops out. Test-only unstick, not a physics
            // rule.
            if ((tick % 30u) == 0u)
                input.jumpHeld = true;
        }
        else if (state.upDotWorldUp > 0.6f)
        {
            // Upright but no wheel contact: the car is embedded or balanced on
            // geometry, so boosting only presses it deeper (gen 945, t=30-33:
            // six 0.34-0.47 m penetration samples at 0.2-1.5 m/s with
            // wheel_mask 0). Hop instead of driving in.
            if ((tick % 30u) == 0u)
                input.jumpHeld = true;
        }
    }
    else if (run.recoverUntilTick != 0)
    {
        run.recoverUntilTick = 0;
        run.stallTicks = 0;
    }

    state.pendingInput = input;
    state.inputOverride = true;
    state.inputOverrideTicks = std::numeric_limits<uint32_t>::max();
    state.infiniteBoost = true;
    if (auto profile = VehicleSystem::instance().profileFor(state))
        state.boostCharge = profile->boost.max;
}
