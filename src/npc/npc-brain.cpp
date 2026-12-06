// 2026-12-06
// Shared NPC brain decision boundary. Owns the intent + facing transition from
// the tactical wish. See docs/specs/npc-behavior/npc-brain.md.
#include "npc/npc-brain.h"

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>

#include "npc/npc-difficulty-config.h"
#include "npc/npc-internal.h"

namespace {

glm::vec3 safePlanarNormal(glm::vec3 v, glm::vec3 fallback)
{
    v.z = 0.0f;
    const float lengthSq = glm::dot(v, v);
    if (lengthSq <= 1.0e-8f)
    {
        fallback.z = 0.0f;
        const float fallbackSq = glm::dot(fallback, fallback);
        return fallbackSq > 1.0e-8f ? glm::normalize(fallback)
                                    : glm::vec3(1.0f, 0.0f, 0.0f);
    }
    return glm::normalize(v);
}

} // namespace

namespace NpcBrain {

ActorIntent decide(NpcBrainState& state, const ActorView& self,
                   const Perception& perception, const Objective& objective,
                   WorldQuery& world, float dt)
{
    (void)objective;  // Policy phase consumes it; intent phase does not yet.
    (void)world;      // Reserved for the tactical slice of the decision.

    const float safeDt = std::max(dt, 0.0001f);
    const bool targetVisible = perception.hasTarget && !perception.losBlocked;
    const bool movementPressed = glm::length(state.wishMoveDir) > 0.001f;

    // Facing-mode timing: switch between "aim at target" (dominant, long
    // stretches) and "face movement" (brief). Being airborne or grounded is
    // irrelevant: a jumping/dashing actor aims exactly like a standing one.
    const auto& facingCfg = NpcDifficultyConfig::instance().settings();
    glm::vec3 desiredFwd;
    if (facingCfg.aimAtTargetMax <= 0.0f)
    {
        state.facingTargetMode = true;
    }
    else if (state.facingModeTimer <= 0.0f)
    {
        state.facingTargetMode = !state.facingTargetMode;
        if (state.facingTargetMode)
        {
            const float minT = facingCfg.aimAtTargetMin;
            const float maxT = std::max(minT, facingCfg.aimAtTargetMax);
            state.facingModeTimer =
                minT + random01(state.rngState) * (maxT - minT);
        }
        else
        {
            const float minT = facingCfg.faceMovementMin;
            const float maxT = std::max(minT, facingCfg.faceMovementMax);
            state.facingModeTimer =
                minT + random01(state.rngState) * (maxT - minT);
        }
    }
    else
    {
        state.facingModeTimer -= safeDt;
    }

    if (state.facingTargetMode && targetVisible)
    {
        const glm::vec3 eye = self.pos + glm::vec3(0.0f, 0.0f, 0.8f);
        const glm::vec3 toTarget =
            perception.targetPos + glm::vec3(0.0f, 0.0f, 0.8f) - eye;
        const glm::vec3 aimDir = glm::length(toTarget) > 0.001f
            ? glm::normalize(toTarget)
            : glm::vec3(1.0f, 0.0f, 0.0f);
        desiredFwd = safePlanarNormal(aimDir, {1.0f, 0.0f, 0.0f});
    }
    else if (movementPressed)
    {
        desiredFwd = safePlanarNormal(state.wishMoveDir, {1.0f, 0.0f, 0.0f});
    }
    else if (targetVisible)
    {
        const glm::vec3 eye = self.pos + glm::vec3(0.0f, 0.0f, 0.8f);
        const glm::vec3 toTarget =
            perception.targetPos + glm::vec3(0.0f, 0.0f, 0.8f) - eye;
        const glm::vec3 aimDir = glm::length(toTarget) > 0.001f
            ? glm::normalize(toTarget)
            : glm::vec3(1.0f, 0.0f, 0.0f);
        desiredFwd = safePlanarNormal(aimDir, {1.0f, 0.0f, 0.0f});
    }
    else
    {
        desiredFwd = state.currentFacing;
    }

    // Turn speed precedence: behavior profile > live difficulty config > the
    // actor's own base tuning.
    float turnSpeed = facingCfg.turnSpeed > 0.0f
        ? facingCfg.turnSpeed
        : state.baseTurnSpeedDegPerSec;
    if (state.behaviorTurnSpeedDegPerSec > 0.0f)
        turnSpeed = state.behaviorTurnSpeedDegPerSec;
    const float maxTurnAngle = turnSpeed * safeDt;
    const float angleDiff = glm::degrees(std::acos(
        std::clamp(glm::dot(state.currentFacing, desiredFwd), -1.0f, 1.0f)));
    if (angleDiff > maxTurnAngle && maxTurnAngle > 0.0f)
    {
        const float t = maxTurnAngle / angleDiff;
        state.currentFacing = glm::normalize(
            glm::mix(state.currentFacing, desiredFwd, t));
    }
    else
    {
        state.currentFacing = desiredFwd;
    }

    ActorIntent intent;
    intent.move = glm::vec2(state.wishMoveDir.x, state.wishMoveDir.y);
    intent.lookDirection = state.currentFacing;
    intent.aimPoint = perception.hasTarget
        ? perception.targetPos
        : self.pos + state.currentFacing;
    intent.jump = state.wishJump;
    intent.dash = state.wishDash;
    intent.attack = state.wishAttack;
    intent.targetActorId = perception.hasTarget ? perception.targetActorId : 0;
    return intent;
}

} // namespace NpcBrain
