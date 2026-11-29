#include "vehicles/vehicle-test-driver.h"

#include <algorithm>
#include <cmath>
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

    // Phase 1 (0-3 s): damped heading alignment to +Y. Phase 2 (3-8 s):
    // straight approach into the long wall so the wheels climb it. Phase 3:
    // ~10 degree heading bursts every 5-15 s. Randomizing during the approach
    // left the car circling on the floor in earlier runs.
    const glm::vec3 forward =
        state.orientation * glm::vec3(1.0f, 0.0f, 0.0f);
    const float yaw = std::atan2(forward.y, forward.x);
    float steer = 0.0f;
    const uint64_t elapsed = tick - run.startTick;
    if (elapsed < 180u)
    {
        const float error =
            std::remainder(1.57079632679f - yaw, 6.2831853f);
        const float yawRate = state.originAngularVelocity.z;
        steer = std::clamp(error * 1.5f - yawRate * 0.25f, -1.0f, 1.0f);
    }
    else
    {
        if (tick >= run.nextTurnTick)
        {
            run.burstSteer = (run.rng() & 1u) ? 0.175f : -0.175f;
            run.burstEndTick = tick + 18u;
            run.nextTurnTick = tick + 300u + (run.rng() % 600u);
        }
        if (tick < run.burstEndTick)
        {
            const float error =
                std::remainder(1.57079632679f + run.burstSteer - yaw,
                               6.2831853f);
            steer = std::clamp(error * 1.0f, -1.0f, 1.0f);
        }
    }

    VehicleInput input;
    input.throttle = 1.0f;
    input.clutch = 0.0f;
    input.steer = steer;
    input.boost = 1.0f;
    state.pendingInput = input;
    state.inputOverride = true;
    state.inputOverrideTicks = std::numeric_limits<uint32_t>::max();
    state.infiniteBoost = true;
    if (auto profile = VehicleSystem::instance().profileFor(state))
        state.boostCharge = profile->boost.max;
}
