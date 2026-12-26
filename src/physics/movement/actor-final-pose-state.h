// 2026-12-26
// Hot fallback state embedded by Player/NPC for actor final-pose containment.
#pragma once

#include <cstdint>

#include <glm/glm.hpp>

struct ActorFinalPoseState
{
    bool hasClearPose = false;
    glm::vec3 clearPosition{0.0f};
    float clearYaw = 0.0f;
    bool clearOnGround = false;
    std::uint64_t clearTick = 0;
};
