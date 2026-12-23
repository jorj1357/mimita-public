// 2026-11-29
/* purpose
* Own the distance-phased gait and foot-placement policy for the procedural
* pose layer: phase from distance travelled (not wall time), per-foot
* plant/swing targets, the no-behind and reach constraints, the analytic
* two-axis hip Jacobian that moves a foot to its world target, and the
* per-avatar render-root ground offset that puts the rig's feet on the floor.
* Does NOT evaluate the whole pose, query the world, own collision, or own the
* movement capsule.
*/
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

struct Player;
struct ProceduralGaitConfig;

namespace AnimGait {

// Horizontal foot placement for one leg. `z` is filled by the caller from its
// ground query because this owner does not read the world.
struct FootTarget {
    bool valid = false;
    bool planted = false;
    glm::vec3 target{0.0f};
    glm::vec3 plant{0.0f};
    float groundZ = 0.0f;
    float liftM = 0.0f;
    float plantAheadM = 0.0f;
    float behindM = 0.0f;
    float slipM = 0.0f;
    bool reachLimited = false;
};

struct Output {
    bool moving = false;
    float phase = 0.0f;
    float strideM = 0.0f;
    float plantFraction = 0.0f;
    float maxHorizontalReachM = 0.0f;
    float rigidReachM = 0.0f;
    float rootOffsetM = 0.0f;
    // Grounded lead-foot invariant. At least one target is planted and at
    // least requiredLeadM ahead of the hip.
    float requiredLeadM = 0.0f;
    float leftLeadM = 0.0f;
    float rightLeadM = 0.0f;
    bool leadSatisfied = true;
    bool leadClamped = false;
    FootTarget left;
    FootTarget right;
};

// Report the rig's measured rest gap (lowest foot above the ground) once, so
// the render root can start grounded. Safe to call every tick; only the first
// grounded sample per avatar is stored.
void observeGrounding(const Player& player, const char* avatar, float rigGapM,
                      float reachM);

// Advance the gait and return world-space horizontal foot targets. The render
// root offset follows the planted foot so a rigid leg keeps it on the floor.
Output update(const Player& player, const glm::vec3& forward,
              const glm::vec3& hip, const glm::vec3& leftFoot,
              const glm::vec3& rightFoot, float speedMps, float reachM,
              float groundZ, const ProceduralGaitConfig& config, float dt,
              float maxBehindM);

// World rotation about `hip` that moves `foot` toward `target`, using a
// two-axis analytic Jacobian (lateral pitch + forward roll) and a rigid-leg
// sphere clamp. Returns identity for degenerate input.
glm::quat solveHipCorrection(const Player& player, int legIndex,
                             const glm::vec3& hip, const glm::vec3& foot,
                             const glm::vec3& target, const glm::vec3& forward,
                             float rigidReachM, float maxHipAngleDeg,
                             float responseSeconds, float dt, float& appliedDeg,
                             float& residualM);

// Vertical render-root offset that grounds this rig and leaves the configured
// stance drop for the stride. Zero until a grounded sample is observed.
float renderRootOffsetZ(const Player& player);
bool groundingReady(const Player& player);
float rigRestGapM(const Player& player);
// R-ANIM-LUA-02: scripted planted-foot stepping owns the body height offset
// so a rigid leg can reach its ground target at the current stance width.
void setScriptRenderRootOffset(Player& player, float offsetZ);

void forget(const Player* player);
void clear();

} // namespace AnimGait
