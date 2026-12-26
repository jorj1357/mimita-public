#pragma once

// Owner spec: docs/specs/movement/movement.md#R-MOVE-CROUCH-ANCHOR-01
// Shared vertical capsule anchoring for player movement, actor pairs, and hits.

#include "physics/collision-primitives.h"
#include <algorithm>


inline float crouchCapsuleCenterOffset(float standingHeight,
                                      float crouchedHeight,
                                      int anchorMode)
{
    const float delta = std::max(0.0f, standingHeight - crouchedHeight);
    if (anchorMode == 2)
        return 0.0f;
    if (anchorMode == 3)
        return delta * 0.5f;
    return -delta * 0.5f;
}

inline Capsule makeCrouchAnchoredCapsule(const glm::vec3& standingCenter,
                                         float standingHeight,
                                         float radius,
                                         float heightScale,
                                         int anchorMode)
{
    Capsule capsule{};
    capsule.r = std::max(radius, 0.001f);
    const float stand = std::max(standingHeight, capsule.r * 2.0f);
    const float height = std::max(
        stand * std::clamp(heightScale, 0.1f, 1.0f), capsule.r * 2.0f);
    glm::vec3 center = standingCenter;
    center.z += crouchCapsuleCenterOffset(stand, height, anchorMode);
    const float halfAxis = std::max(0.0f, height * 0.5f - capsule.r);
    capsule.a = center - glm::vec3(0.0f, 0.0f, halfAxis);
    capsule.b = center + glm::vec3(0.0f, 0.0f, halfAxis);
    return capsule;
}
