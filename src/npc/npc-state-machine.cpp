#include "npc-state-machine.h"
#include "npc.h"
#include "npc-navigation.h"

#include <algorithm>
#include <glm/gtc/constants.hpp>

#include "config.h"
#include "debug/debug-log.h"
#include "npc/npc-internal.h"
#include "npc/npc-movement-policy.h"
#include "hot-reload/module-host.h"
#include "combat/weapon-registry.h"

// Search and cover constants. Target-memory expiry is owned by
// NpcDifficultyConfig::perceptionMemoryTicks; do not duplicate that timer here.
static constexpr float COVER_CHECK_DIST = 4.0f;

namespace {

float scoreState(NpcState s, const Npc& npc, float d01)
{
    const auto& sensors = npc.sensors;
    float dist = sensors.targetDistance;
    float close01 = 1.0f - clamp01((dist - 2.0f) / 16.0f);
    float far01 = clamp01((dist - 4.0f) / 146.0f);
    float mid01 = 1.0f - std::fabs(dist - 8.0f) / 12.0f;
    float longRange01 = clamp01((dist - 20.0f) / 130.0f);
    float hasTarget = sensors.hasTarget ? 1.0f : 0.0f;
    float agg = npc.tuning.aggression;

    // Weapon range awareness: prefer distances matching weapon effective range.
    // A role behavior preferred_range overrides the weapon-derived distance.
    float wepRange = weaponEffectiveRange(npc);
    float idealDist = (npc.behavior.active && npc.behavior.preferredRange > 0.0f)
        ? npc.behavior.preferredRange
        : std::clamp(wepRange * 0.6f, 5.0f, wepRange);
    float rangeMatch = 1.0f - std::fabs(dist - idealDist) / std::max(wepRange, 20.0f);
    rangeMatch = clamp01(rangeMatch);

    // Close-combat profiles should approach and attack rather than orbit or
    // retreat like ranged fighters. The profile selects this with a short
    // preferred range; other NPC profiles keep the normal state scoring.
    const bool closeCombatProfile = npc.behavior.active &&
        npc.behavior.preferredRange > 0.0f && npc.behavior.preferredRange <= 2.0f;
    if (closeCombatProfile &&
        (s == NpcState::Circle || s == NpcState::Strafe || s == NpcState::Retreat))
        return 0.0f;

    switch (s)
    {
        case NpcState::Idle:
            return (1.0f - hasTarget) * 0.8f;

        case NpcState::RandomWalk:
            return (1.0f - hasTarget) * 0.6f + 0.2f;

        case NpcState::Chase:
            return hasTarget * (0.3f + far01 * 0.6f + (1.0f - close01) * 0.3f * agg)
                 * (0.8f + 0.2f * (1.0f - rangeMatch));

        case NpcState::Circle:
            return hasTarget * (close01 * 0.5f + mid01 * 0.4f * agg)
                 * (0.7f + 0.3f * rangeMatch);

        case NpcState::Strafe:
            return hasTarget * (0.15f + mid01 * 0.5f + (1.0f - longRange01) * 0.3f)
                 * (0.7f + 0.3f * rangeMatch);

        case NpcState::Retreat:
            return hasTarget * (close01 * 0.3f + (1.0f - agg) * 0.2f);

        case NpcState::Attack:
            if (npc.attackCooldown > 0.0f) return 0.0f;
            return hasTarget * (close01 * 0.8f + mid01 * 0.4f + far01 * 0.15f)
                 * (0.5f + 0.5f * rangeMatch);

        case NpcState::Recover:
            return 0.0f;

        case NpcState::Advance:
            return hasTarget * (longRange01 * 0.6f * agg + far01 * 0.3f)
                 * (0.6f + 0.4f * (1.0f - rangeMatch));

        case NpcState::HoldPosition:
            return hasTarget * (mid01 * 0.3f + (1.0f - agg) * 0.15f)
                 * (0.6f + 0.4f * rangeMatch);

        case NpcState::Peek:
            return hasTarget * (mid01 * 0.25f + close01 * 0.15f)
                 * (0.7f + 0.3f * rangeMatch);

        case NpcState::Aim:
            if (npc.attackCooldown > 0.0f) return 0.0f;
            return hasTarget * (mid01 * 0.3f + far01 * 0.2f + close01 * 0.1f)
                 * (0.5f + 0.5f * rangeMatch);

        case NpcState::ZigZag:
            return hasTarget * (mid01 * 0.35f * agg + far01 * 0.2f)
                 * (0.7f + 0.3f * (1.0f - rangeMatch));

        case NpcState::Patrol:
            // Patrol is a no-target state; it is chosen directly in the
            // no-target branch of pickNextState, not scored against combat.
            return 0.0f;
    }
    return 0.0f;
}

} // anonymous namespace

float stateMinTime(NpcState s, float d01)
{
    (void)d01;
    switch (s)
    {
        case NpcState::Idle:        return 0.3f;
        case NpcState::RandomWalk:  return 0.5f;
        case NpcState::Chase:       return 0.3f;
        case NpcState::Circle:      return 0.3f;
        case NpcState::Strafe:      return 0.3f;
        case NpcState::Retreat:     return 0.2f;
        case NpcState::Attack:      return 0.08f;
        case NpcState::Recover:     return 0.1f;
        case NpcState::Advance:     return 0.3f;
        case NpcState::HoldPosition: return 0.3f;
        case NpcState::Peek:        return 0.3f;
        case NpcState::Aim:         return 0.15f;
        case NpcState::ZigZag:      return 0.4f;
        case NpcState::Patrol:      return 0.5f;
    }
    return 0.2f;
}

float stateMaxTime(NpcState s, float d01)
{
    float base = 1.0f - d01 * 0.5f;
    switch (s)
    {
        case NpcState::Idle:        return 3.0f * base;
        case NpcState::RandomWalk:  return 4.0f * base;
        case NpcState::Chase:       return 2.0f * base;
        case NpcState::Circle:      return 3.0f * base;
        case NpcState::Strafe:      return 2.5f * base;
        case NpcState::Retreat:     return 1.5f * base;
        case NpcState::Attack:      return 0.3f;
        case NpcState::Recover:     return 0.5f * base;
        case NpcState::Advance:     return 2.0f * base;
        case NpcState::HoldPosition: return 2.5f * base;
        case NpcState::Peek:        return 2.0f * base;
        case NpcState::Aim:         return 1.5f * base;
        case NpcState::ZigZag:      return 2.5f * base;
        case NpcState::Patrol:      return 3.0f * base;
    }
    return 1.5f * base;
}

std::string npcStateName(NpcState s)
{
    switch (s)
    {
        case NpcState::Idle:        return "IDLE";
        case NpcState::RandomWalk:  return "RANDOMWALK";
        case NpcState::Chase:       return "CHASE";
        case NpcState::Circle:      return "CIRCLE";
        case NpcState::Strafe:      return "STRAFE";
        case NpcState::Retreat:     return "RETREAT";
        case NpcState::Attack:      return "ATTACK";
        case NpcState::Recover:     return "RECOVER";
        case NpcState::Advance:     return "ADVANCE";
        case NpcState::HoldPosition: return "HOLD";
        case NpcState::Peek:        return "PEEK";
        case NpcState::Aim:         return "AIM";
        case NpcState::ZigZag:      return "ZIGZAG";
        case NpcState::Patrol:      return "PATROL";
    }
    return "UNKNOWN";
}

NpcState pickNextState(Npc& npc)
{
    float d01 = difficulty01(npc.difficulty);
    const auto& sensors = npc.sensors;
    float dist = sensors.targetDistance;

    // Actor-preset policy (null = legacy brain). A "forward" policy decides the
    // travel state deterministically so random special movement is never picked.
    const NpcMovementPolicy* policy = activeMovementPolicy(npc);
    const bool forwardPolicy = policy && policy->travelStyle == "forward";

    // R-NPC-IDLE-ANIM-01: a zero-aggression behavior profile (the authored
    // "idle" profile) holds the Idle state with zero movement input so the
    // shared animation owner selects the idle clip instead of Patrol/Walk.
    if (npc.behavior.active && npc.behavior.aggression == 0.0f)
        return NpcState::Idle;

    if (NpcNavigation::isStuck(npc))
    {
        npc.stateMachine.stuckTimer = std::min(npc.stateMachine.stuckTimer + 0.016f, 1.0f);
        if (npc.stateMachine.stuckTimer > 0.3f)
        {
            const bool retainedHostile = sensors.hasTarget || npc.belief.hasTarget ||
                npc.targetMemory.hasMemory;
            if (retainedHostile &&
                ModuleHost::instance().npcBehaviorHoldPursuit(
                    npc.id, static_cast<std::uint32_t>(npc.sensors.time * 60.0f)))
                return NpcState::Chase;
            if (forwardPolicy)
                return NpcState::Advance;  // local turn/repath runs in npc.cpp
            const bool randomWalkAllowed = !policy ||
                npcPolicyAllowsMovement(*policy, NpcPolicyMovement::RandomWalk);
            if (random01(npc.rngState) < 0.5f || !randomWalkAllowed)
                return NpcState::Chase;
            return NpcState::RandomWalk;
        }
    }
    else
    {
        npc.stateMachine.stuckTimer = 0.0f;
    }

    if (npc.hitReactionTimer > 0.0f && random01(npc.rngState) < 0.6f)
        return NpcState::Recover;

    if (!sensors.hasTarget)
    {
        // Search phase: the perception memory record is the only timer. It is
        // configured by npc-difficulty.json and expires there, so this state
        // machine never invents a second hard-coded timeout.
        const bool modeAllowsMemory = npc.behavior.pursuitMode != "forget_when_hidden";
        const bool profileAllowsMemory = !npc.behavior.active ||
            (npc.behavior.continueThroughCover &&
             npc.behavior.pursueLastKnownPosition && modeAllowsMemory);
        if (!npc.behavior.active ||
            npc.behavior.afterReachingLastKnown != "continue_pursuit")
            npc.stateMachine.pursuitSearchActive = false;
        const bool memoryReady = npc.belief.hasTarget ||
            npc.stateMachine.lastKnownAge > 0.5f;
        if (profileAllowsMemory && npc.targetMemory.hasMemory && memoryReady)
        {
            float distToLastKnown = glm::length(npc.targetMemory.lastKnownPosition - npc.body.pos);
            if (distToLastKnown > 2.0f)
            {
                npc.stateMachine.pursuitSearchActive = false;
                return NpcState::Chase; // Chase toward last known position (acts as "search")
            }

            // Continue-pursuit is deliberately different from Patrol: reaching
            // the remembered point does not release the target. Keep the NPC
            // in Chase while it searches locally, then let memory expiry or the
            // JSON search duration return it to forward patrol.
            if (npc.behavior.active &&
                npc.behavior.afterReachingLastKnown == "continue_pursuit")
            {
                if (!npc.stateMachine.pursuitSearchActive)
                {
                    npc.stateMachine.pursuitSearchActive = true;
                    npc.stateMachine.pursuitSearchTimer =
                        std::max(0, npc.behavior.pursuitSearchTicks) / 60.0f;
                    glm::vec3 searchDir = npc.targetMemory.lastKnownVelocity;
                    searchDir.z = 0.0f;
                    if (glm::length(searchDir) < 0.001f)
                        searchDir = glm::vec3(npc.currentFacing.x, npc.currentFacing.y, 0.0f);
                    if (glm::length(searchDir) < 0.001f)
                        searchDir = glm::vec3(1.0f, 0.0f, 0.0f);
                    npc.stateMachine.pursuitSearchDir = glm::normalize(searchDir);
                }
                if (npc.stateMachine.pursuitSearchTimer > 0.0f)
                    return NpcState::Chase;
                npc.stateMachine.pursuitSearchActive = false;
                return NpcState::Patrol;
            }

            // If close to last known, circle around looking. A policy that does
            // not allow circle keeps patrolling forward instead. The profile
            // can explicitly choose to stop instead of looking around.
            if (npc.behavior.active && npc.behavior.afterReachingLastKnown == "stop")
                return NpcState::Patrol;
            if (policy && !npcPolicyAllowsMovement(*policy, NpcPolicyMovement::Circle))
                return NpcState::Patrol;
            if (npc.behavior.active && npc.behavior.afterReachingLastKnown == "patrol")
                return NpcState::Patrol;
            return NpcState::Circle;
        }
        // No target and nothing to search for: patrol forward. Never idle or
        // random-walk in place — the squad must keep advancing until contact.
        return NpcState::Patrol;
    }

    if (forwardPolicy)
    {
        // Retreat is emergent: the chance rises as health drops, dominating
        // below ~60% of the configured threshold. Otherwise keep advancing.
        if (npcRetreatChance(npc.body.currentHp, npc.body.maxHp, *policy) >
            random01(npc.rngState))
            return NpcState::Retreat;
        return NpcState::Advance;
    }

    if (npc.stateMachine.currentState == NpcState::Retreat)
    {
        float maxRetreat = 0.5f + (1.0f - d01) * 2.5f;
        if (npc.stateMachine.retreatTimer > maxRetreat)
        {
            if (dist < 8.0f)
                return NpcState::Circle;
            return NpcState::Chase;
        }
    }

    struct Candidate {
        NpcState state;
        float score;
    };
    Candidate candidates[10];
    int candidateCount = 0;

    // A preset policy forbids the states it does not explicitly allow, even on
    // the legacy scored path (used by non-"forward" travel styles).
    auto allowedByPolicy = [&](NpcState s) {
        if (!policy) return true;
        switch (s) {
            case NpcState::Circle:
                return npcPolicyAllowsMovement(*policy, NpcPolicyMovement::Circle);
            case NpcState::Strafe:
                return npcPolicyAllowsMovement(*policy, NpcPolicyMovement::Strafe);
            case NpcState::ZigZag:
                return npcPolicyAllowsMovement(*policy, NpcPolicyMovement::ZigZag);
            case NpcState::RandomWalk:
                return npcPolicyAllowsMovement(*policy, NpcPolicyMovement::RandomWalk);
            case NpcState::HoldPosition:
                return npcPolicyAllowsMovement(*policy, NpcPolicyMovement::HoldPosition);
            default:
                return true;
        }
    };

    auto add = [&](NpcState s) {
        if (!allowedByPolicy(s)) return;
        float score = scoreState(s, npc, d01);
        if (score > 0.01f && candidateCount < 10)
            candidates[candidateCount++] = {s, score};
    };

    add(NpcState::Chase);
    add(NpcState::Circle);
    add(NpcState::Strafe);
    add(NpcState::Retreat);
    add(NpcState::Attack);
    add(NpcState::Advance);
    add(NpcState::HoldPosition);
    add(NpcState::Peek);
    add(NpcState::Aim);
    add(NpcState::ZigZag);

    float randomness = 0.15f + d01 * 0.20f;
    for (int i = 0; i < candidateCount; ++i)
        candidates[i].score *= (1.0f - randomness * random01(npc.rngState));

    if (npc.tuning.aggression > 0.6f && dist > 4.0f)
    {
        for (int i = 0; i < candidateCount; ++i)
            if (candidates[i].state == NpcState::Retreat)
                candidates[i].score *= 0.1f;
    }

    for (int i = 0; i < candidateCount; ++i)
    {
        if (candidates[i].state == npc.stateMachine.currentState)
            candidates[i].score *= 0.7f;
    }

    if (candidateCount == 0)
        return NpcState::Chase;

    int bestIdx = 0;
    for (int i = 1; i < candidateCount; ++i)
        if (candidates[i].score > candidates[bestIdx].score)
            bestIdx = i;

    return candidates[bestIdx].state;
}
