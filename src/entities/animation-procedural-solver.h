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
    float incrementalDeg = 0.0f;
    // World-space rotation about the hip that moves the foot toward target.
    // Legacy procedural gait path; conjugated into the leg's rest frame and
    // pre-multiplied by the caller. Scripted foot IK sets correctionIsLocal
    // and supplies a pose-local total correction instead.
    glm::quat correction{1.0f, 0.0f, 0.0f, 0.0f};
    bool correctionIsLocal = false;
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
    // 4 no ground sample, 5 degenerate leg frame, 6 awaiting neutral-pose
    // re-anchor after a script revision.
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

// Scripted planted-foot stepping (R-ANIM-LUA-02 / R-LUA-MOTION-05). Luau owns
// the thresholds; C++ owns raycasts, safe-ground checks and the rigid-leg IK
// solve. State is per actor and supplied by the pose owner.
struct ScriptFootIkParams {
    float stepDistanceM = 0.45f;
    float liftHeightM = 0.16f;
    float stepSeconds = 0.22f;
    float maxReachM = 0.75f;
    float groundOffsetM = 0.0f;
    float maxStepHeightM = 0.35f;
    float responseSeconds = 0.08f;
    float maxHipAngleDeg = 55.0f;
    // Authored neutral local pose rotations for left/right legs. Scripted foot
    // IK returns an absolute local pose rotation clamped relative to these.
    glm::quat basePoseLeft{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat basePoseRight{1.0f, 0.0f, 0.0f, 0.0f};
};

struct ScriptFootIkLegState {
    bool hasAnchor = false;
    bool hasLocalFoot = false;
    glm::vec3 localFoot{0.0f};
    glm::vec3 anchor{0.0f};
    float groundZ = 0.0f;
    float lateralM = 0.0f;
    bool stepping = false;
    float stepTime = 0.0f;
    glm::vec3 stepFrom{0.0f};
    glm::vec3 stepTo{0.0f};
    float stepFromZ = 0.0f;
    float stepToZ = 0.0f;
    glm::quat correction{1.0f, 0.0f, 0.0f, 0.0f};
};

struct ScriptFootIkState {
    bool initialized = false;
    bool hasLastHip = false;
    glm::vec3 lastHip{0.0f};
    float reachM = 0.0f;
    float airborneTime = 0.0f;
    int stepCount = 0;
    ScriptFootIkLegState legs[2];
};

struct ScriptFootIkResult {
    FootIkResult ik;
    bool stepping[2] = {false, false};
    float stepProgress[2] = {0.0f, 0.0f};
    float groundClearanceM[2] = {0.0f, 0.0f};
    float slipM[2] = {0.0f, 0.0f};
    float stepTime[2] = {0.0f, 0.0f};
    int stepCount = 0;
    // Per-leg anchor diagnostics: 0 ok, 1 ray miss, 2 bad normal,
    // 3 step-height mismatch, 5 no valid sample.
    bool sampleValid[2] = {false, false};
    int anchorStatus[2] = {0, 0};
    glm::vec3 sampleFoot[2]{};
    glm::vec3 sampleHip[2]{};
    float sampleGroundZ[2] = {0.0f, 0.0f};
    float safeGroundZ[2] = {0.0f, 0.0f};
    float rootOffsetBefore = 0.0f;
    float rootOffsetDesired = 0.0f;
};

ScriptFootIkResult solveScriptFootIk(Player& player, const World& world,
                                     const ScriptFootIkParams& params,
                                     ScriptFootIkState& state, float dt);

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
