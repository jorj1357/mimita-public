#include "rl_physics/rl_simulation.h"
#include "rl_physics/rl_simulation_internal.h"

namespace rl_physics {
namespace {
Simulation* gActiveSimulation = nullptr;
}

Simulation* activeRlSimulation() {
    return gActiveSimulation;
}

namespace detail {
void setActiveRlSimulation(Simulation* simulation) {
    gActiveSimulation = simulation;
}
} // namespace detail

} // namespace rl_physics
