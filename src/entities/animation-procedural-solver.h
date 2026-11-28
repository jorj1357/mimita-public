// 2026-11-28
/* purpose
* Evaluate the M3 procedural corrections against the world:
* one-bone foot IK pitch deltas, tether budget verdicts, and muzzle clearance.
* Pure queries plus bounded per-actor smoothing state; the pose pipeline owns
* where the returned deltas are applied.
* Does NOT own the pose stack, config parsing, rendering, or firing.
*/
#pragma once

#include <glm/glm.hpp>

#include "animation-procedural.h"

class Player;
struct World;

namespace AnimationProc {

struct FootIkLegResult {
    bool valid = false;
    bool grounded = false;
    float deltaDeg = 0.0f;
    float groundZ = 0.0f;
    float footZ = 0.0f;
    float behindM = 0.0f;
};

struct FootIkResult {
    bool valid = false;
    FootIkLegResult left;
    FootIkLegResult right;
};

// Solve both legs from the actor's current world transforms and the world
// collision mesh. Returns per-leg pitch deltas to add to the pose before the
// tether clamp. Call once per fixed tick.
FootIkResult solveFootIk(const Player& player, const World& world,
                         const AnimationProceduralProfile& profile, float dt);

struct WeaponClearanceResult {
    bool checked = false;
    bool blocked = false;
    float clearanceM = 0.0f;
    glm::vec3 muzzle{0.0f};
    glm::vec3 direction{0.0f};
};

// Cast the final muzzle forward along the aim direction and report whether the
// first hit is closer than the configured minimum clearance.
WeaponClearanceResult checkWeaponClearance(
    const Player& player, const World& world,
    const AnimationProceduralProfile& profile, const glm::vec3& aimDirection);

// Clear per-actor smoothing state when a Player is destroyed or a run ends.
void forgetActor(const Player* player);
void clearActorState();

} // namespace AnimationProc
