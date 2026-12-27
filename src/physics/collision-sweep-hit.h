// 2026-12-27
// Swept collision result metadata shared by collision queries and tests.
// Kept separate from core collision shapes so only sweep consumers include
// the string-bearing hit record.
#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>

struct SweepHit
{
    bool hit = false;
    float time = 1.0f;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    int triangleIndex = -1;
    uint32_t entityId = 0;
    glm::vec3 surfaceVelocity{0.0f};
    std::string colliderName;
};
