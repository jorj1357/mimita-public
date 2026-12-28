// Quick-hit client/server state.
// Kept separate from the QuickHit update API so server state headers do not pull
// the full weapon algorithm interface.
#pragma once

#include <cstdint>
#include <unordered_map>

#include <glm/glm.hpp>

#include "physics/collision-primitives.h"

struct QuickHitState {
    bool active = false;
    uint32_t startupTicksRemaining = 0;
    uint32_t activeTicksRemaining = 0;
    uint32_t visualReturnTicksRemaining = 0;
    uint32_t attackSequenceId = 0;

    glm::vec3 attackForward{0.0f, 1.0f, 0.0f};

    Capsule previousArmCapsule;
    Capsule currentArmCapsule;
    bool hasPreviousCapsule = false;

    std::unordered_map<uint32_t, float> hitCooldowns;
};
