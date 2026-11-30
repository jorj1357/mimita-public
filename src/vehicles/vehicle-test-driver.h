#pragma once

#include <cstdint>

struct VehicleState;

// Test-only scripted driver. Kept out of vehicle-system.h so the pinned host
// EXE never sees a changed VehicleSystem class layout/API.
void setVehicleWallRun(uint32_t vehicleId, bool enabled, uint32_t seed = 1);
void tickVehicleWallRun(VehicleState& state, uint64_t tick);
// True while a scripted test driver owns the car. The server must not adopt a
// client pose for that vehicle: the idle client teleported the driven car back
// to the kickoff about once per second (gen 910/911 evidence).
bool isVehicleTestDriverActive(uint32_t vehicleId);
