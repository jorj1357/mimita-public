#include "vehicles/rl-input-probe.h"

#include "rl_physics/rl_simulation.h"
#include "rl_physics/rl_rocketgpu_simulation.h"
#include "vehicles/rl-input-controls.h"
#include "vehicles/vehicle-types.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace {

rl_physics::SimulationInitialState probeInitialState()
{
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

float distance(const rl_physics::Vec3& a, const rl_physics::Vec3& b)
{
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool controlsZero(const rl_physics::Controls& controls)
{
    return std::fabs(controls.throttle) <= 1e-6f &&
           std::fabs(controls.steer) <= 1e-6f &&
           std::fabs(controls.pitch) <= 1e-6f &&
           std::fabs(controls.yaw) <= 1e-6f &&
           std::fabs(controls.roll) <= 1e-6f &&
           !controls.jump && !controls.boost && !controls.handbrake;
}

VehicleInput makeInput(const std::string& kind, float magnitude)
{
    VehicleInput input;
    if (kind == "throttle")
        input.throttle = magnitude;
    else if (kind == "brake")
        input.brake = magnitude;
    else if (kind == "air_roll_left")
        input.roll = -magnitude;
    else if (kind == "air_roll_right")
        input.roll = magnitude;
    return input;
}

} // namespace

RlInputTimingProbeResult runRlInputTimingProbe()
{
    RlInputTimingProbeResult result;
    rl_physics::RocketGpuSimulationOptions options;
    options.bindAsActive = false;
    options.initialStepOwner = rl_physics::kVerificationStepOwner;
    std::string error;

    // Independent production-path and reference instances for the ground
    // throttle/brake matrices.
    rl_physics::SimulationInitialState groundInitial = probeInitialState();
    std::unique_ptr<rl_physics::Simulation> groundProd =
        rl_physics::createRocketGpuSimulation(groundInitial, options, error);
    if (!groundProd) {
        result.error = "ground production simulation: " + error;
        return result;
    }
    std::unique_ptr<rl_physics::Simulation> groundRef =
        rl_physics::createRocketGpuSimulation(groundInitial, options, error);
    if (!groundRef) {
        result.error = "ground reference simulation: " + error;
        return result;
    }
    for (int i = 0; i < 120; ++i) {
        if (!groundProd->stepAs(rl_physics::kVerificationStepOwner, error) ||
            !groundRef->stepAs(rl_physics::kVerificationStepOwner, error)) {
            result.error = "ground settle: " + error;
            return result;
        }
    }
    rl_physics::Checkpoint groundProdBase;
    rl_physics::Checkpoint groundRefBase;
    if (!groundProd->saveCheckpoint(groundProdBase, error) ||
        !groundRef->saveCheckpoint(groundRefBase, error)) {
        result.error = "ground checkpoint: " + error;
        return result;
    }

    // Independent instances for aerial directional air-roll matrices.
    rl_physics::SimulationInitialState airInitial = probeInitialState();
    airInitial.cars[0].state.position = {-20.0f, 0.0f, 5.0f};
    std::unique_ptr<rl_physics::Simulation> airProd =
        rl_physics::createRocketGpuSimulation(airInitial, options, error);
    if (!airProd) {
        result.error = "air production simulation: " + error;
        return result;
    }
    std::unique_ptr<rl_physics::Simulation> airRef =
        rl_physics::createRocketGpuSimulation(airInitial, options, error);
    if (!airRef) {
        result.error = "air reference simulation: " + error;
        return result;
    }
    rl_physics::Checkpoint airProdBase;
    rl_physics::Checkpoint airRefBase;
    if (!airProd->saveCheckpoint(airProdBase, error) ||
        !airRef->saveCheckpoint(airRefBase, error)) {
        result.error = "air checkpoint: " + error;
        return result;
    }

    constexpr float kTrajectoryTolerance = 1e-4f;
    const int durations[] = {1, 2, 3, 6, 12};
    const float magnitudes[] = {0.01f, 0.05f, 0.10f, 0.25f, 0.50f, 1.0f};
    bool mappingOk = true;
    result.releaseZeroOk = true;
    result.trajectoryMatchOk = true;

    auto runCase = [&](const std::string& kind, float magnitude,
                       int durationTicks) {
        RlInputTimingCaseResult entry;
        entry.kind = kind;
        entry.magnitude = magnitude;
        entry.durationTicks = durationTicks;
        const bool aerial = kind.rfind("air_roll", 0) == 0;
        rl_physics::Simulation& prod = aerial ? *airProd : *groundProd;
        rl_physics::Simulation& ref = aerial ? *airRef : *groundRef;
        const rl_physics::Checkpoint& prodBase =
            aerial ? airProdBase : groundProdBase;
        const rl_physics::Checkpoint& refBase =
            aerial ? airRefBase : groundRefBase;
        if (!prod.restoreCheckpoint(prodBase, error) ||
            !ref.restoreCheckpoint(refBase, error)) {
            entry.detail = "restore failed: " + error;
            result.cases.push_back(std::move(entry));
            return;
        }
        const VehicleInput input = makeInput(kind, magnitude);
        const rl_physics::Controls produced = toSimulationControls(input);
        if (kind == "throttle" &&
            std::fabs(produced.throttle - magnitude) > 1e-5f)
            mappingOk = false;
        if (kind == "brake" &&
            std::fabs(produced.throttle - (-magnitude)) > 1e-5f)
            mappingOk = false;
        // MiMITA +roll is right; RocketGPU canonical roll negates it.
        if (kind == "air_roll_left" &&
            std::fabs(produced.roll - magnitude) > 1e-5f)
            mappingOk = false;
        if (kind == "air_roll_right" &&
            std::fabs(produced.roll - (-magnitude)) > 1e-5f)
            mappingOk = false;
        const int releaseTicks = 2;
        entry.releaseZeroOk = true;
        entry.trajectoryMatchOk = true;
        const rl_physics::Controls zero{};
        for (int tickIndex = 0; tickIndex < durationTicks + releaseTicks;
             ++tickIndex) {
            const rl_physics::Controls controls =
                tickIndex < durationTicks ? produced : zero;
            if (!prod.setControls(1, controls, error) ||
                !ref.setControls(1, controls, error)) {
                entry.detail = "setControls failed: " + error;
                entry.pass = false;
                result.cases.push_back(std::move(entry));
                return;
            }
            if (!prod.stepAs(rl_physics::kVerificationStepOwner, error) ||
                !ref.stepAs(rl_physics::kVerificationStepOwner, error)) {
                entry.detail = "step failed: " + error;
                entry.pass = false;
                result.cases.push_back(std::move(entry));
                return;
            }
            const rl_physics::StateSnapshot prodState = prod.getState();
            const rl_physics::StateSnapshot refState = ref.getState();
            if (prodState.cars.empty() || refState.cars.empty()) {
                entry.detail = "missing car snapshot";
                entry.pass = false;
                result.cases.push_back(std::move(entry));
                return;
            }
            const rl_physics::CarSnapshot& p = prodState.cars.front();
            const rl_physics::CarSnapshot& r = refState.cars.front();
            entry.maxPositionDeltaM = std::max(
                entry.maxPositionDeltaM, distance(p.position, r.position));
            entry.maxVelocityDeltaMps = std::max(
                entry.maxVelocityDeltaMps, distance(p.velocity, r.velocity));
            entry.maxAngularDeltaRadps = std::max(
                entry.maxAngularDeltaRadps,
                distance(p.angularVelocity, r.angularVelocity));
            if (tickIndex >= durationTicks) {
                if (!controlsZero(p.lastControls) ||
                    !controlsZero(r.lastControls))
                    entry.releaseZeroOk = false;
            }
            entry.finalPositionX = p.position.x;
            entry.finalVelocityX = p.velocity.x;
            entry.finalAngularX = p.angularVelocity.x;
        }
        entry.trajectoryMatchOk =
            entry.maxPositionDeltaM <= kTrajectoryTolerance &&
            entry.maxVelocityDeltaMps <= kTrajectoryTolerance &&
            entry.maxAngularDeltaRadps <= kTrajectoryTolerance;
        entry.pass = entry.releaseZeroOk && entry.trajectoryMatchOk;
        entry.detail = entry.pass ? "matched" : "delta or post-release control mismatch";
        result.maxPositionDeltaM =
            std::max(result.maxPositionDeltaM, entry.maxPositionDeltaM);
        result.maxVelocityDeltaMps =
            std::max(result.maxVelocityDeltaMps, entry.maxVelocityDeltaMps);
        result.maxAngularDeltaRadps =
            std::max(result.maxAngularDeltaRadps,
                     entry.maxAngularDeltaRadps);
        result.releaseZeroOk = result.releaseZeroOk && entry.releaseZeroOk;
        result.trajectoryMatchOk =
            result.trajectoryMatchOk && entry.trajectoryMatchOk;
        ++result.caseCount;
        if (entry.pass)
            ++result.passedCases;
        else
            ++result.failedCases;
        result.cases.push_back(std::move(entry));
    };

    for (const char* kind : {"throttle", "brake"}) {
        for (float magnitude : magnitudes)
            for (int duration : durations)
                runCase(kind, magnitude, duration);
    }
    for (const char* kind : {"air_roll_left", "air_roll_right"}) {
        for (int duration : durations)
            runCase(kind, 1.0f, duration);
    }
    result.mappingOk = mappingOk;
    result.ok = result.mappingOk && result.releaseZeroOk &&
                result.trajectoryMatchOk && result.failedCases == 0 &&
                result.caseCount ==
                    static_cast<int>(2 * 6 * 5 + 2 * 5);
    if (!result.ok && result.error.empty())
        result.error = "one or more input timing matrix cases failed or were omitted";
    return result;
}
