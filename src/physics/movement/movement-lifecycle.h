// 2026-12-27
// Lifecycle identity shared by movement state, movement reports, and network
// validation. Kept tiny so validation types do not pull the full movement state
// and contact vocabulary into transport and server headers.
#pragma once

#include <cstdint>

struct MovementLifecycleIdentity {
    uint32_t spawnGeneration = 0;
    uint32_t transformEpoch = 0;
};

inline bool sameMovementLifecycle(const MovementLifecycleIdentity& a,
                                  const MovementLifecycleIdentity& b)
{
    return a.spawnGeneration == b.spawnGeneration &&
           a.transformEpoch == b.transformEpoch;
}
