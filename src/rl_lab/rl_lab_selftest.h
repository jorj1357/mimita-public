#pragma once

// R-RL-LAB-05/07/08/10/12/19/20 focused lab-core self-test.
// Uses a deterministic test fixture, not a physics engine. Production proof is
// still required against Atlas's RocketGPU session and Newton's verifier.

#include <string>

namespace rl_lab {

// Runs focused lab time/branch/checkpoint checks and returns true on success.
// `out_report` receives one line per assertion and a final summary.
bool run_lab_selftest(std::string* out_report);

} // namespace rl_lab
