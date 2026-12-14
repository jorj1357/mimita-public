#pragma once

// R-RL-LAB-01/02/08/12/19: adapter seam from the lab core to the production
// RocketGPU Simulation owned by Atlas. This public header deliberately avoids
// RocketGPU, Bullet and MiMITA engine headers.

#include "rl_lab/rl_lab.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace rl_lab {

// Creates an independent production RocketGPU simulation through the
// one-production-solver factory, currently from a freeplay spawn state. It
// does not assume ownership of the live freeplay pointer.
std::unique_ptr<SimulationSession> createProductionRocketGpuSession(
    std::string* error);

// Same production solver, initialized from an Atlas/RocketGPU native full-state
// blob (for example a verified recording segment initial state). Bytes are
// opaque and validated by Atlas; no UI-side state conversion is performed.
std::unique_ptr<SimulationSession> createProductionRocketGpuSessionFromFullState(
    const std::vector<uint8_t>& nativeState, std::string* error);

// Focused mechanics checks against the real production RocketGPU solver:
// native checkpoint rewind/resimulation, fresh-session checkpoint restore,
// single stepping, takeover state preservation/branch replay, and playback
// speed/frame-rate independence. Not a physics-exactness proof against
// recorded truth and never uses the trace double.
bool run_production_lab_selftest(std::string* out_report);

} // namespace rl_lab
