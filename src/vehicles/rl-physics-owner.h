#pragma once

// R-RL-BACKEND-OWNER-01: narrow, stable ownership query for network layers.
// No physics or engine headers are exposed here.

#include <cstdint>
#include <string>

bool rocketGpuOwnsPhysicsEntity(uint32_t entityId);
// Explicit MIMITA_RL_PHYSICS_BACKEND wins for debugging; otherwise Rocket
// League vehicle profiles select RocketGPU by default.
std::string requestedRlPhysicsBackend(bool rocketLeagueProfile);
bool rocketGpuBackendRequested();
