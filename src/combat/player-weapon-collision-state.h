// 2026-12-26
// Per-player weapon collision geometry state. Kept out of player.h so
// collision primitives are included only by weapon/physics/render consumers.
#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/mat4x4.hpp>

#include "physics/collision-primitives.h"

struct PlayerWeaponCollisionState {
    // Full weapon local-to-arm transform including viewmodel config and animations.
    // Set during viewmodel update, used by physics to recompute colliders at the
    // correct position matching the rendered weapon.
    glm::mat4 weaponLocalToArm{1.0f};
    glm::mat4 weaponCollisionWorld{1.0f};  // Full weapon world transform for configurable colliders
    glm::vec3 weaponGripLocal{0.0f};
    glm::vec3 weaponMuzzleLocal{0.0f};
    float weaponRadiusLocal = 0.0f;

    // Weapon collision mesh: the weapon render mesh's triangles in the same
    // model-local space as the rendered mesh, so the collider and the renderer
    // share geometry. previousWeaponModelTransform is the sweep start for the
    // actor-triangle solver (committed once per tick by the collision owner).
    std::vector<CollisionTriangle> weaponColliderMesh;
    std::string weaponColliderMeshPath;
    glm::mat4 previousWeaponModelTransform{1.0f};
    Capsule weaponCollisionCapsule{};
    std::vector<Capsule> weaponCollisionCapsules;
    Capsule prevWeaponCollisionCapsule{}; // previous frame for sweep delta computation
    std::string weaponCollisionName;
    glm::mat4 weaponModelTransform{1.0f}; // full world-space weapon model transform (3 axes)
};
