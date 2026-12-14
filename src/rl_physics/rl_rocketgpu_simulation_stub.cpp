#include "rl_physics/rl_rocketgpu_simulation.h"

namespace rl_physics {

bool validateRocketGpuArena(const RocketGpuSimulationOptions&,
                            std::string& error) {
    error = "RocketGPU simulation was not compiled into this build";
    return false;
}

bool describeRocketGpu(const RocketGpuSimulationOptions&,
                       BackendIdentity&, std::string& error) {
    error = "RocketGPU simulation was not compiled into this build";
    return false;
}

std::string defaultRocketGpuArenaRoot() {
    return {};
}

std::unique_ptr<Simulation> createRocketGpuSimulation(
    const SimulationInitialState&,
    const RocketGpuSimulationOptions&,
    std::string& error) {
    error = "RocketGPU simulation was not compiled into this build";
    return nullptr;
}

} // namespace rl_physics
