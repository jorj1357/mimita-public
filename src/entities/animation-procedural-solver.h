// 2026-11-29
/* purpose
* Evaluate the M3/M4 procedural corrections against the world:
* ground-sampled foot IK targets, tether budget verdicts, and muzzle clearance.
* Pure queries plus bounded per-actor state; the pose pipeline owns where the
* returned corrections are applied.
* Does NOT own the pose stack, config parsing, rendering, or firing.
*/
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "animation-procedural.h"

class Player;
struct World;

namespace AnimationProc {

struct FootIkLegResult {
    bool valid = false;
    bool grounded = false;
    bool planted = false;
    bool reachLimited = false;
    float deltaDeg = 0.0f;
    // World-space rotation about the hip that moves the foot toward target.
    // Conjugated into the leg's rest frame and pre-multiplied by the caller.
    glm::quat correction{1.0f, 0.0f, 0.0f, 0.0f};
    float groundZ = 0.0f;
    float footZ = 0.0f;
    float targetZ = 0.0f;
    float behindM = 0.0f;
    float slipM = 0.0f;
    float liftM = 0.0f;
    float residualM = 0.0f;
    glm::vec3 foot{0.0f};
    glm::vec3 hip{0.0f};
    glm::vec3 target{0.0f};
};

struct FootIkResult {
    bool valid = false;
    // Diagnostic reason when invalid: 1 disabled, 2 airborne, 3 no legs,
    // 4 no ground sample, 5 degenerate leg frame.
    int skipReason = 0;
    // Gait policy for this tick (diagnostics and the render-root offset).
    bool moving = false;
    float phase = 0.0f;
    float strideM = 0.0f;
    float maxHorizontalReachM = 0.0f;
    float rigGapM = 0.0f;
    float rootOffsetZ = 0.0f;
    float requiredLeadM = 0.0f;
    float leftLeadM = 0.0f;
    float rightLeadM = 0.0f;
    bool leadSatisfied = true;
    bool leadClamped = false;
    FootIkLegResult left;
    FootIkLegResult right;
};

// Solve both legs from the actor's current world transforms and the world
// collision mesh. Returns per-leg pitch deltas to add to the pose before the
// tether clamp. Call once per fixed tick.
FootIkResult solveFootIk(const Player& player, const World& world,
                         const AnimationProceduralProfile& profile, float dt);

// Post-pose lead measurement. Call after updateModelWorldTransforms so the
// sample is the pose that will be rendered and hit-tested.
struct FootLeadSample {
    bool valid = false;
    float aheadM = 0.0f;
    float footZ = 0.0f;
};

void measureFootLead(const Player& player, const glm::vec3& forward,
                     FootLeadSample& left, FootLeadSample& right);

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
