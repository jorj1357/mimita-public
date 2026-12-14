#pragma once

#include "rl_physics/rl_simulation.h"

#include <memory>
#include <string>

namespace rl_physics {

struct RocketGpuSimulationOptions {
    // Optional explicit arena root containing manifest.json and soccar/*.cmf.
    // Empty discovers the runtime asset path and environment override.
    std::string arenaRoot;
    // Production instances publish activeRlSimulation(); isolated verification
    // probes leave the live gameplay pointer untouched.
    bool bindAsActive = true;
    // Initial step-owner token; 0 means unowned and stepAs fails until set.
    uint64_t initialStepOwner = 0;
};

bool validateRocketGpuArena(const RocketGpuSimulationOptions& options,
                            std::string& error);
bool describeRocketGpu(const RocketGpuSimulationOptions& options,
                       BackendIdentity& identity, std::string& error);
std::string defaultRocketGpuArenaRoot();

std::unique_ptr<Simulation> createRocketGpuSimulation(
    const SimulationInitialState& initial,
    const RocketGpuSimulationOptions& options,
    std::string& error);

} // namespace rl_physics
