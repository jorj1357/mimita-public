#pragma once

#include "rl_physics/rl_simulation.h"

struct VehicleInput;

// MiMITA -> canonical RocketGPU/RocketSim control mapping. Single owner shared
// by the production backend and R-RL-INPUT-REFERENCE-01 probe.
rl_physics::Controls toSimulationControls(const VehicleInput& input);
