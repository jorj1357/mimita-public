#pragma once

#include <cstdint>

struct VehicleState;

// Test-only scripted driver. Kept out of vehicle-system.h so the pinned host
// EXE never sees a changed VehicleSystem class layout/API.
void setVehicleWallRun(uint32_t vehicleId, bool enabled, uint32_t seed = 1);
void tickVehicleWallRun(VehicleState& state, uint64_t tick);
