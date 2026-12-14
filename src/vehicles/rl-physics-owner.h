#pragma once

// R-RL-BACKEND-OWNER-01: narrow, stable ownership query for network layers.
// No physics or engine headers are exposed here.

#include <cstdint>

bool rocketGpuOwnsPhysicsEntity(uint32_t entityId);
