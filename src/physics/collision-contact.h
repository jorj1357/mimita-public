// 2026-12-27
// Triangle contact result shared by collision narrowphase queries.
// Kept separate from core collision shapes so only contact producers and
// consumers include this result record.
#pragma once

#include <glm/glm.hpp>

struct Contact
{
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    float penetration = 0.0f;
    int triangleIndex = -1;
};
