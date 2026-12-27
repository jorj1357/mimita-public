// 2026-12-26
// Small render/procedural spring value shared by physics body parts and
// multiplayer interpolation. Kept separate so interpolation consumers do not
// include the full body-part vocabulary.
#pragma once

#include <glm/glm.hpp>

struct SpringState
{
    glm::vec3 value{0.0f};
    glm::vec3 velocity{0.0f};
};
