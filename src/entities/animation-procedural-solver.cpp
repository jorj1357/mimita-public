#include "combat/player-weapon-collision-state.h"
#include "entities/player-geometry.h"
#include "animation-procedural-solver.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "animation-gait.h"
#include "animation-rotation.h"
#include "player.h"
#include "physics/movement/physics-raycast.h"
#include "world/world.h"

namespace AnimationProc {

namespace {

const PhysicalBodyPart* findPart(const Player& player, const char* name)
{
    for (const PhysicalBodyPart& part : player.geometry().physicalBody.parts)
        if (part.name == name)
            return &part;
    return nullptr;
}

glm::vec3 lowestColliderCorner(const PhysicalBodyPart& part)
{
    const glm::vec3& lo = part.collider.localMin;
    const glm::vec3& hi = part.collider.localMax;
    glm::vec3 best(0.0f);
    float bestZ = std::numeric_limits<float>::infinity();
    for (int i = 0; i < 8; ++i) {
        const glm::vec3 local((i & 1) ? hi.x : lo.x,
                              (i & 2) ? hi.y : lo.y,
                              (i & 4) ? hi.z : lo.z);
        const glm::vec3 world =
            glm::vec3(part.worldTransform * glm::vec4(local, 1.0f));
        if (world.z < bestZ) {
            bestZ = world.z;
            best = world;
        }
    }
    return best;
}

bool groundBelow(const World& world, const glm::vec3& point, float& groundZ,
                 glm::vec3* normal)
{
    const glm::vec3 from = point + glm::vec3(0.0f, 0.0f, 0.35f);
    float hitDistance = 0.0f;
    if (!rayTraverseGridCells(world, from, glm::vec3(0.0f, 0.0f, -1.0f),
                              1.5f, hitDistance, normal))
        return false;
    groundZ = from.z - hitDistance;
    return true;
}

} // namespace

FootIkResult solveFootIk(const Player& player, const World& world,
                         const AnimationProceduralProfile& profile, float dt)
{
    FootIkResult result;
    if (!profile.footIk.enabled) {
        result.skipReason = 1;
        return result;
    }
    if (!player.ground.onGround) {
        result.skipReason = 2;
        return result;
    }

    const PhysicalBodyPart* left = findPart(player, "leftLeg");
    const PhysicalBodyPart* right = findPart(player, "rightLeg");
    if (left == nullptr && right == nullptr) {
        result.skipReason = 3;
        return result;
    }

    // World Z is vertical; body yaw rotates around Z (see config/aimbody.json).
    const float yaw = glm::radians(player.yaw);
    const glm::vec3 forward(std::cos(yaw), std::sin(yaw), 0.0f);

    struct LegSample {
        bool valid = false;
        glm::vec3 foot{0.0f};
        glm::vec3 hip{0.0f};
        float groundZ = 0.0f;
        float reachM = 0.0f;
    };
    auto sampleLeg = [&](const PhysicalBodyPart* leg) {
        LegSample sample;
        if (leg == nullptr)
            return sample;
        sample.foot = lowestColliderCorner(*leg);
        sample.hip = glm::vec3(leg->worldTransform[3]);
        glm::vec3 normal(0.0f, 0.0f, 1.0f);
        const glm::vec3 probe = sample.foot + forward * profile.footIk.forwardBiasM;
        if (!groundBelow(world, probe, sample.groundZ, &normal))
            return sample;
        sample.reachM = glm::length(sample.foot - sample.hip);
        sample.valid = sample.reachM > 0.1f;
        return sample;
    };

    const LegSample leftSample = sampleLeg(left);
    const LegSample rightSample = sampleLeg(right);

    // Measure the rig's rest gap once so the render root can put the feet on
    // the floor without touching the movement capsule.
    if (leftSample.valid && rightSample.valid && player.ground.onGround) {
        const float gap = glm::max(leftSample.foot.z - leftSample.groundZ,
                                   rightSample.foot.z - rightSample.groundZ);
        if (std::isfinite(gap) && std::fabs(gap) < 0.6f)
            AnimGait::observeGrounding(player, player.avatarName().c_str(), gap,
                                       leftSample.reachM);
    }

    const float speed = glm::length(glm::vec2(player.vel.x, player.vel.y));
    const float reach = glm::max(leftSample.reachM, rightSample.reachM);
    const float bodyGroundZ = (leftSample.valid && rightSample.valid)
        ? (leftSample.groundZ + rightSample.groundZ) * 0.5f
        : (leftSample.valid ? leftSample.groundZ : rightSample.groundZ);
    const AnimGait::Output gait = AnimGait::update(
        player, forward,
        (leftSample.hip + rightSample.hip) * 0.5f,
        leftSample.valid ? leftSample.foot : glm::vec3(0.0f),
        rightSample.valid ? rightSample.foot : glm::vec3(0.0f),
        speed, reach, bodyGroundZ, profile.gait, dt,
        profile.footIk.maxBehindM);
    result.phase = gait.phase;
    result.moving = gait.moving;
    result.strideM = gait.strideM;
    result.maxHorizontalReachM = gait.maxHorizontalReachM;
    result.rigGapM = AnimGait::rigRestGapM(player);
    result.rootOffsetZ = gait.rootOffsetM;
    result.requiredLeadM = gait.requiredLeadM;
    result.leftLeadM = gait.leftLeadM;
    result.rightLeadM = gait.rightLeadM;
    result.leadSatisfied = gait.leadSatisfied;
    result.leadClamped = gait.leadClamped;

    auto solveLegFor = [&](const LegSample& sample,
                           const AnimGait::FootTarget& footTarget, int index) {
        FootIkLegResult leg;
        if (!sample.valid)
            return leg;
        leg.valid = true;
        leg.grounded = true;
        leg.planted = footTarget.planted;
        leg.liftM = footTarget.liftM;
        leg.slipM = footTarget.slipM;
        leg.foot = sample.foot;
        leg.hip = sample.hip;
        leg.footZ = sample.foot.z;
        leg.groundZ = sample.groundZ;
        leg.behindM = -glm::dot(sample.foot - sample.hip, forward);

        // Ground sample under the gait target, not under the current foot, so a
        // planted target follows the floor and a swing target follows it too.
        glm::vec3 target = footTarget.target;
        target.z = sample.foot.z;
        glm::vec3 normal(0.0f, 0.0f, 1.0f);
        float targetGroundZ = sample.groundZ;
        if (groundBelow(world, target, targetGroundZ, &normal))
            leg.groundZ = targetGroundZ;
        target.z = leg.groundZ + profile.footIk.groundOffsetM + footTarget.liftM;
        leg.target = target;
        leg.targetZ = target.z;

        float appliedDeg = 0.0f;
        float residualM = 0.0f;
        leg.correction = AnimGait::solveHipCorrection(
            player, index, sample.hip, sample.foot, target, forward,
            gait.rigidReachM, profile.footIk.maxHipAngleDeg,
            profile.footIk.responseSeconds, dt, appliedDeg, residualM);
        leg.deltaDeg = appliedDeg;
        leg.residualM = residualM;
        leg.reachLimited = residualM > 0.01f;
        return leg;
    };

    result.left = solveLegFor(leftSample, gait.left, 0);
    result.right = solveLegFor(rightSample, gait.right, 1);
    result.valid = result.left.valid || result.right.valid;
    if (!result.valid)
        result.skipReason = (!leftSample.valid && !rightSample.valid)
            ? 4 : 5;
    return result;
}

ScriptFootIkResult solveScriptFootIk(Player& player, const World& world,
                                     const ScriptFootIkParams& params,
                                     ScriptFootIkState& state, float dt)
{
    ScriptFootIkResult result;
    const PhysicalBodyPart* legs[2] = {
        findPart(player, "leftLeg"), findPart(player, "rightLeg")};
    if (!legs[0] && !legs[1])
    {
        result.ik.skipReason = 3;
        return result;
    }
    if (!player.ground.onGround)
    {
        state.airborneTime += std::max(0.0f, dt);
        // Brief capsule bounce/false frames must not discard planted anchors,
        // but no foot IK or root-height solve runs while the capsule is
        // airborne; otherwise a jump would pull the render root back down.
        if (state.airborneTime > 0.15f)
        {
            state.initialized = false;
            state.hasLastHip = false;
            state.legs[0] = ScriptFootIkLegState{};
            state.legs[1] = ScriptFootIkLegState{};
        }
        result.ik.skipReason = 2;
        return result;
    }
    state.airborneTime = 0.0f;

    // Refresh part world transforms from the current movement root while the
    // pose still holds the previous tick's pose. Some callers already refreshed
    // after movement and some (remote presentation) did not; doing it here
    // makes the solver sample current-root transforms exactly once without
    // double-shifting.
    player.updateModelWorldTransforms();

    // Scripted foot parameters are authored in metres; the avatar world uses
    // 2 units per metre (a 1.8 m avatar is 3.6 units tall). Convert once here
    // so thresholds, reach clamps and diagnostics use the same scale.
    constexpr float kUnitsPerMeter = 2.0f;
    const float stepDistanceUnits =
        std::max(0.0f, params.stepDistanceM) * kUnitsPerMeter;
    const float liftHeightUnits =
        std::max(0.0f, params.liftHeightM) * kUnitsPerMeter;
    const float maxReachUnits =
        std::max(0.0f, params.maxReachM) * kUnitsPerMeter;
    const float groundOffsetUnits = params.groundOffsetM * kUnitsPerMeter;
    const float maxStepHeightUnits =
        std::max(0.0f, params.maxStepHeightM) * kUnitsPerMeter;

    // Root offset change is applied after targets are chosen; keep the value
    // from before the update so sampled points can be shifted by the delta.
    const float oldRootOffset = AnimGait::renderRootOffsetZ(player);

    const float yaw = glm::radians(player.yaw);
    const glm::vec3 forward(std::cos(yaw), std::sin(yaw), 0.0f);
    const glm::vec3 right(forward.y, -forward.x, 0.0f);

    struct LegSample {
        bool valid = false;
        const PhysicalBodyPart* part = nullptr;
        glm::vec3 rawFoot{0.0f};
        glm::vec3 foot{0.0f};
        glm::vec3 hip{0.0f};
        float groundZ = 0.0f;
        glm::vec3 normal{0.0f, 0.0f, 1.0f};
    };
    auto sampleLeg = [&](const PhysicalBodyPart* part, int index) {
        LegSample s;
        s.part = part;
        if (!part) return s;
        if (state.legs[index].hasLocalFoot)
            s.rawFoot = glm::vec3(part->worldTransform *
                                  glm::vec4(state.legs[index].localFoot, 1.0f));
        else
            s.rawFoot = lowestColliderCorner(*part);
        s.foot = s.rawFoot;
        s.hip = glm::vec3(part->worldTransform[3]);
        glm::vec3 n(0.0f, 0.0f, 1.0f);
        const glm::vec3 probe = s.foot + forward * 0.06f;
        if (!groundBelow(world, probe, s.groundZ, &n)) return s;
        s.normal = n;
        s.valid = glm::length(s.foot - s.hip) > 0.1f;
        return s;
    };
    LegSample samples[2] = {
        sampleLeg(legs[0], 0), sampleLeg(legs[1], 1)};
    if (!samples[0].valid && !samples[1].valid)
    {
        result.ik.skipReason = 4;
        return result;
    }

    const glm::vec3 hipMid =
        (samples[0].valid && samples[1].valid)
            ? (samples[0].hip + samples[1].hip) * 0.5f
            : (samples[0].valid ? samples[0].hip : samples[1].hip);
    if (state.hasLastHip)
    {
        const float jump = glm::length(hipMid - state.lastHip);
        if (jump > std::max(2.0f, std::max(0.2f, state.reachM) * 2.0f))
        {
            state.initialized = false;
            state.legs[0] = ScriptFootIkLegState{};
            state.legs[1] = ScriptFootIkLegState{};
        }
    }
    state.lastHip = hipMid;
    state.hasLastHip = true;

    if (!state.initialized)
    {
        float measuredReach = 0.0f;
        for (int i = 0; i < 2; ++i)
        {
            if (!samples[i].valid) continue;
            measuredReach = std::max(
                measuredReach,
                glm::length(samples[i].foot - samples[i].hip));
        }
        if (measuredReach > 0.15f) state.reachM = measuredReach;
        if (state.reachM < 0.15f) state.reachM = 0.8f;
        state.initialized = true;
    }
    const float reach = std::max(0.15f, state.reachM);

    auto safeGroundAt = [&](const glm::vec2& xy, float referenceGroundZ,
                            float& outGroundZ, glm::vec3& outNormal,
                            int* reason = nullptr) {
        const glm::vec3 from(xy.x, xy.y, player.pos.z + 1.0f);
        float hit = 0.0f;
        glm::vec3 n(0.0f, 0.0f, 1.0f);
        if (!rayTraverseGridCells(world, from, glm::vec3(0.0f, 0.0f, -1.0f),
                                  3.0f, hit, &n))
        {
            if (reason) *reason = 1;
            return false;
        }
        const float z = from.z - hit;
        if (!std::isfinite(z) || n.z < 0.5f)
        {
            if (reason) *reason = 2;
            return false;
        }
        if (std::fabs(z - referenceGroundZ) > maxStepHeightUnits)
        {
            if (reason) *reason = 3;
            return false;
        }
        outGroundZ = z;
        outNormal = n;
        if (reason) *reason = 0;
        return true;
    };

    // Initialize world anchors at the current planted feet.
    for (int i = 0; i < 2; ++i)
    {
        result.sampleValid[i] = samples[i].valid;
        result.sampleFoot[i] = samples[i].foot;
        result.sampleHip[i] = samples[i].hip;
        result.sampleGroundZ[i] = samples[i].groundZ;
        if (!samples[i].valid)
        {
            result.anchorStatus[i] = 5;
            continue;
        }
        ScriptFootIkLegState& leg = state.legs[i];
        if (!leg.hasLocalFoot && samples[i].part) {
            leg.localFoot = glm::vec3(
                glm::inverse(samples[i].part->worldTransform) *
                glm::vec4(samples[i].rawFoot, 1.0f));
            leg.hasLocalFoot = true;
        }
        if (leg.hasAnchor)
        {
            result.safeGroundZ[i] = leg.groundZ;
            continue;
        }
        const glm::vec2 footXY(samples[i].foot.x, samples[i].foot.y);
        float groundZ = samples[i].groundZ;
        glm::vec3 n(0.0f, 0.0f, 1.0f);
        int reason = 0;
        if (safeGroundAt(footXY, samples[i].groundZ, groundZ, n, &reason))
        {
            leg.anchor = glm::vec3(footXY.x, footXY.y,
                                   groundZ + groundOffsetUnits);
            leg.groundZ = groundZ;
            leg.lateralM = glm::dot(samples[i].foot - samples[i].hip, right);
            leg.hasAnchor = true;
            result.safeGroundZ[i] = groundZ;
        }
        result.anchorStatus[i] = reason;
    }

    // Find whether either foot needs to move; only one foot steps at a time.
    // max_reach_m is a horizontal limit in metres, clamped to the measured
    // rigid leg's reachable fraction.
    const float maxHorizontalReach =
        std::min(maxReachUnits, reach * 0.65f);
    bool anyStepping = state.legs[0].stepping || state.legs[1].stepping;
    if (!anyStepping)
    {
        float needDistance[2] = {0.0f, 0.0f};
        bool needStep[2] = {false, false};
        for (int i = 0; i < 2; ++i)
        {
            if (!samples[i].valid || !state.legs[i].hasAnchor) continue;
            const glm::vec2 desiredXY(
                samples[i].hip.x + right.x * state.legs[i].lateralM,
                samples[i].hip.y + right.y * state.legs[i].lateralM);
            const glm::vec2 anchorXY(state.legs[i].anchor.x,
                                     state.legs[i].anchor.y);
            const float dist = glm::length(desiredXY - anchorXY);
            const float anchorHoriz = glm::length(glm::vec2(
                state.legs[i].anchor.x - samples[i].hip.x,
                state.legs[i].anchor.y - samples[i].hip.y));
            needDistance[i] = dist;
            needStep[i] = dist > stepDistanceUnits ||
                          anchorHoriz > maxHorizontalReach;
        }
        int chosen = -1;
        if (needStep[0] && needStep[1])
            chosen = needDistance[0] >= needDistance[1] ? 0 : 1;
        else if (needStep[0]) chosen = 0;
        else if (needStep[1]) chosen = 1;
        if (chosen >= 0)
        {
            const int i = chosen;
            const LegSample& s = samples[i];
            ScriptFootIkLegState& leg = state.legs[i];
            const glm::vec2 velXY(player.vel.x, player.vel.y);
            const float speed = glm::length(velXY);
            const glm::vec2 moveDir = speed > 0.05f
                ? velXY / speed : glm::vec2(forward.x, forward.y);
            const float lead = speed > 0.05f
                ? std::min(speed * std::max(0.05f, params.stepSeconds) +
                               stepDistanceUnits * 0.5f,
                           maxHorizontalReach * 0.60f)
                : 0.0f;
            glm::vec2 targetXY(
                s.hip.x + right.x * leg.lateralM + moveDir.x * lead,
                s.hip.y + right.y * leg.lateralM + moveDir.y * lead);
            // Clamp target inside the reachable horizontal radius.
            glm::vec2 fromHip = targetXY - glm::vec2(s.hip.x, s.hip.y);
            const float fromHipLen = glm::length(fromHip);
            if (fromHipLen > maxHorizontalReach && fromHipLen > 1e-4f)
                targetXY = glm::vec2(s.hip.x, s.hip.y) +
                           fromHip * (maxHorizontalReach / fromHipLen);

            bool found = false;
            float targetGroundZ = leg.groundZ;
            glm::vec3 targetNormal(0.0f, 0.0f, 1.0f);
            // Prefer the desired spot; if unsafe, try points closer to the hip
            // so the foot lands on the nearest safe reachable ground.
            for (float fraction : {1.0f, 0.75f, 0.5f, 0.25f})
            {
                const glm::vec2 candidate =
                    glm::vec2(s.hip.x, s.hip.y) +
                    (targetXY - glm::vec2(s.hip.x, s.hip.y)) * fraction;
                if (safeGroundAt(candidate, leg.groundZ, targetGroundZ,
                                 targetNormal))
                {
                    targetXY = candidate;
                    found = true;
                    break;
                }
            }
            if (found)
            {
                leg.stepping = true;
                leg.stepTime = 0.0f;
                leg.stepFrom = leg.anchor;
                leg.stepTo = glm::vec3(targetXY.x, targetXY.y,
                                       targetGroundZ + groundOffsetUnits);
                leg.stepFromZ = leg.groundZ;
                leg.stepToZ = targetGroundZ;
                anyStepping = true;
            }
        }
    }

    // Advance active steps and compute per-leg targets.
    glm::vec3 targets[2];
    bool plantedFlags[2] = {true, true};
    for (int i = 0; i < 2; ++i)
    {
        const LegSample& s = samples[i];
        ScriptFootIkLegState& leg = state.legs[i];
        result.stepping[i] = leg.stepping;
        result.stepProgress[i] = 0.0f;
        result.groundClearanceM[i] = 0.0f;
        result.slipM[i] = 0.0f;
        if (!s.valid || !leg.hasAnchor) continue;

        glm::vec3 target;
        bool planted = true;
        if (leg.stepping)
        {
            planted = false;
            leg.stepTime += std::max(0.0f, dt);
            const float t = glm::clamp(
                leg.stepTime / std::max(0.05f, params.stepSeconds), 0.0f, 1.0f);
            result.stepProgress[i] = t;
            const float ease = t * t * (3.0f - 2.0f * t);
            // Keep the swing landing point relative to the current hip while
            // the body moves, so the landing stays within the configured
            // horizontal reach instead of drifting behind the actor.
            {
                const glm::vec2 velXY(player.vel.x, player.vel.y);
                const float speed = glm::length(velXY);
                const glm::vec2 moveDir = speed > 0.05f
                    ? velXY / speed : glm::vec2(forward.x, forward.y);
                const float lead = speed > 0.05f
                    ? std::min(speed * std::max(0.05f, params.stepSeconds) +
                                   stepDistanceUnits * 0.5f,
                               maxHorizontalReach * 0.60f)
                    : 0.0f;
                glm::vec2 desiredXY(
                    s.hip.x + right.x * leg.lateralM + moveDir.x * lead,
                    s.hip.y + right.y * leg.lateralM + moveDir.y * lead);
                glm::vec2 fromHip = desiredXY - glm::vec2(s.hip.x, s.hip.y);
                const float fromHipLen = glm::length(fromHip);
                if (fromHipLen > maxHorizontalReach && fromHipLen > 1e-4f)
                    desiredXY = glm::vec2(s.hip.x, s.hip.y) +
                                fromHip * (maxHorizontalReach / fromHipLen);
                float newGroundZ = leg.stepToZ;
                glm::vec3 n(0.0f, 0.0f, 1.0f);
                if (safeGroundAt(desiredXY, leg.stepToZ, newGroundZ, n))
                {
                    leg.stepTo = glm::vec3(
                        desiredXY.x, desiredXY.y,
                        newGroundZ + groundOffsetUnits);
                    leg.stepToZ = newGroundZ;
                }
            }
            const glm::vec2 xy(
                glm::mix(leg.stepFrom.x, leg.stepTo.x, ease),
                glm::mix(leg.stepFrom.y, leg.stepTo.y, ease));
            float groundZ = glm::mix(leg.stepFromZ, leg.stepToZ, ease);
            glm::vec3 n(0.0f, 0.0f, 1.0f);
            if (safeGroundAt(xy, leg.stepToZ, groundZ, n))
                leg.groundZ = groundZ;
            const float liftUnits = std::sin(3.14159265358979323846f * t) *
                               std::max(0.0f, liftHeightUnits);
            target = glm::vec3(xy.x, xy.y,
                               groundZ + groundOffsetUnits + liftUnits);
            result.groundClearanceM[i] = liftUnits / kUnitsPerMeter;
            if (t >= 0.9999f)
            {
                // stepTo was refreshed against the current hip this tick and
                // is within maxHorizontalReach, so the root-offset solver can
                // place the body height that makes it exactly reachable.
                leg.anchor = leg.stepTo;
                leg.groundZ = leg.stepToZ;
                leg.stepping = false;
                ++state.stepCount;
                planted = true;
                target = leg.anchor;
                target.z = leg.groundZ + groundOffsetUnits;
                result.groundClearanceM[i] = 0.0f;
            }
        }
        else
        {
            target = leg.anchor;
            target.z = leg.groundZ + groundOffsetUnits;
            result.slipM[i] = glm::length(
                glm::vec2(s.foot.x - leg.anchor.x,
                          s.foot.y - leg.anchor.y)) / kUnitsPerMeter;
        }
        result.stepping[i] = leg.stepping;
        result.stepTime[i] = leg.stepTime;
        targets[i] = target;
        plantedFlags[i] = planted;
    }

    // If a step completed this tick and the other planted foot is already
    // beyond its step/reach threshold, begin that foot's step immediately so
    // the completion tick does not try to hold an unreachable anchor.
    if (!state.legs[0].stepping && !state.legs[1].stepping)
    {
        int chained = -1;
        float worst = 0.0f;
        for (int i = 0; i < 2; ++i)
        {
            if (!samples[i].valid || !state.legs[i].hasAnchor ||
                !plantedFlags[i]) continue;
            const ScriptFootIkLegState& leg = state.legs[i];
            const glm::vec2 anchorXY(leg.anchor.x, leg.anchor.y);
            const glm::vec2 desiredXY(
                samples[i].hip.x + right.x * leg.lateralM,
                samples[i].hip.y + right.y * leg.lateralM);
            const float dist = glm::length(desiredXY - anchorXY);
            const float anchorHoriz = glm::length(glm::vec2(
                leg.anchor.x - samples[i].hip.x,
                leg.anchor.y - samples[i].hip.y));
            if (dist > stepDistanceUnits ||
                anchorHoriz > maxHorizontalReach)
            {
                const float score = std::max(
                    dist / std::max(0.01f, stepDistanceUnits),
                    anchorHoriz / std::max(0.01f, maxHorizontalReach));
                if (score > worst)
                {
                    worst = score;
                    chained = i;
                }
            }
        }
        if (chained >= 0)
        {
            const int i = chained;
            const LegSample& s = samples[i];
            ScriptFootIkLegState& leg = state.legs[i];
            const glm::vec2 velXY(player.vel.x, player.vel.y);
            const float speed = glm::length(velXY);
            const glm::vec2 moveDir = speed > 0.05f
                ? velXY / speed : glm::vec2(forward.x, forward.y);
            const float lead = speed > 0.05f
                ? std::min(speed * std::max(0.05f, params.stepSeconds) +
                               stepDistanceUnits * 0.5f,
                           maxHorizontalReach * 0.60f)
                : 0.0f;
            glm::vec2 targetXY(
                s.hip.x + right.x * leg.lateralM + moveDir.x * lead,
                s.hip.y + right.y * leg.lateralM + moveDir.y * lead);
            const glm::vec2 fromHip =
                targetXY - glm::vec2(s.hip.x, s.hip.y);
            const float fromHipLen = glm::length(fromHip);
            if (fromHipLen > maxHorizontalReach && fromHipLen > 1e-4f)
                targetXY = glm::vec2(s.hip.x, s.hip.y) +
                           fromHip * (maxHorizontalReach / fromHipLen);
            float targetGroundZ = leg.groundZ;
            glm::vec3 targetNormal(0.0f, 0.0f, 1.0f);
            bool found = false;
            for (float fraction : {1.0f, 0.75f, 0.5f, 0.25f})
            {
                const glm::vec2 candidate =
                    glm::vec2(s.hip.x, s.hip.y) +
                    (targetXY - glm::vec2(s.hip.x, s.hip.y)) * fraction;
                if (safeGroundAt(candidate, leg.groundZ, targetGroundZ,
                                 targetNormal))
                {
                    targetXY = candidate;
                    found = true;
                    break;
                }
            }
            if (found)
            {
                leg.stepping = true;
                leg.stepTime = 0.0f;
                leg.stepFrom = leg.anchor;
                leg.stepTo = glm::vec3(targetXY.x, targetXY.y,
                                       targetGroundZ + groundOffsetUnits);
                leg.stepFromZ = leg.groundZ;
                leg.stepToZ = targetGroundZ;
                plantedFlags[i] = false;
                targets[i] = leg.anchor;
                targets[i].z = leg.groundZ + groundOffsetUnits;
                result.stepping[i] = true;
                result.stepProgress[i] = 0.0f;
                result.stepTime[i] = 0.0f;
                result.slipM[i] = 0.0f;
                result.groundClearanceM[i] = 0.0f;
            }
        }
    }

    // Dynamic body height: lower/raise the render root so the rigid legs can
    // reach their planted ground targets at the current stance width. Stepping
    // feet are aimed on the same leg sphere separately, so they must not lower
    // the body and pull a planted foot off its anchor.
    {
        const float currentOffset = oldRootOffset;
        result.rootOffsetBefore = currentOffset;
        float desiredOffset = currentOffset;
        bool haveOffset = false;
        const float safeReach = reach * 0.999f;
        float sumHorizontalSq = 0.0f;
        float minGroundZ = std::numeric_limits<float>::infinity();
        int plantedCount = 0;
        for (int i = 0; i < 2; ++i)
        {
            const LegSample& s = samples[i];
            if (!s.valid || !state.legs[i].hasAnchor || !plantedFlags[i])
                continue;
            const float dx = targets[i].x - s.hip.x;
            const float dy = targets[i].y - s.hip.y;
            sumHorizontalSq += dx * dx + dy * dy;
            minGroundZ = std::min(minGroundZ, state.legs[i].groundZ);
            ++plantedCount;
        }
        if (plantedCount > 0)
        {
            const float meanHorizontalSq = sumHorizontalSq / plantedCount;
            const float maxVertical = std::sqrt(std::max(
                0.01f, safeReach * safeReach - meanHorizontalSq));
            const float neededHipZ =
                minGroundZ + groundOffsetUnits + maxVertical;
            // Use the average hip height of the planted legs so both feet share
            // the residual equally when their horizontal stance widths differ.
            float hipZSum = 0.0f;
            int hipCount = 0;
            for (int i = 0; i < 2; ++i)
            {
                if (!samples[i].valid || !state.legs[i].hasAnchor ||
                    !plantedFlags[i]) continue;
                hipZSum += samples[i].hip.z;
                ++hipCount;
            }
            const float meanHipZ = hipCount > 0 ? hipZSum / hipCount : 0.0f;
            desiredOffset = currentOffset + (neededHipZ - meanHipZ);
            haveOffset = true;
        }
        if (!haveOffset)
        {
            for (int i = 0; i < 2; ++i)
            {
                const LegSample& s = samples[i];
                if (!s.valid || !state.legs[i].hasAnchor) continue;
                const float dx = targets[i].x - s.hip.x;
                const float dy = targets[i].y - s.hip.y;
                const float maxVertical = std::sqrt(std::max(
                    0.01f, safeReach * safeReach - (dx * dx + dy * dy)));
                const float neededHipZ = state.legs[i].groundZ +
                    groundOffsetUnits + maxVertical;
                const float candidate = currentOffset + (neededHipZ - s.hip.z);
                if (!haveOffset || candidate < desiredOffset)
                    desiredOffset = candidate;
                haveOffset = true;
            }
        }
        result.rootOffsetDesired = desiredOffset;
        if (haveOffset)
        {
            const float alpha = 1.0f - std::exp(-std::max(0.0f, dt) / 0.01f);
            const float next = currentOffset +
                (desiredOffset - currentOffset) * alpha;
            AnimGait::setScriptRenderRootOffset(player, next);
        }
    }
    // Apply the root-offset change made above to the sampled points so the
    // correction below solves against the body height that will render.
    {
        const float newRootOffset = AnimGait::renderRootOffsetZ(player);
        const float dz = newRootOffset - oldRootOffset;
        if (dz != 0.0f)
        {
            for (int i = 0; i < 2; ++i)
            {
                if (!samples[i].valid) continue;
                samples[i].foot.z += dz;
                samples[i].hip.z += dz;
            }
        }
        for (int i = 0; i < 2; ++i)
        {
            if (!samples[i].valid) continue;
            result.sampleFoot[i] = samples[i].foot;
            result.sampleHip[i] = samples[i].hip;
        }
    }

    // Solve both legs toward their targets.
    for (int i = 0; i < 2; ++i)
    {
        const LegSample& s = samples[i];
        ScriptFootIkLegState& leg = state.legs[i];
        FootIkLegResult& out = i == 0 ? result.ik.left : result.ik.right;
        if (!s.valid || !leg.hasAnchor) continue;
        out.valid = true;
        out.grounded = true;
        out.planted = plantedFlags[i];
        out.hip = s.hip;
        out.target = targets[i];
        out.groundZ = leg.groundZ;
        out.targetZ = targets[i].z;
        out.behindM = -glm::dot(s.foot - s.hip, forward) / kUnitsPerMeter;
        const glm::vec3 v = s.foot - s.hip;
        const float vLen = glm::length(v);
        // A rigid leg cannot shorten to a lifted swing target. Aim the swing
        // foot at the target height on the current leg sphere instead, keeping
        // the horizontal direction of the step target.
        glm::vec3 aimPoint = targets[i];
        if (leg.stepping && vLen > 1e-4f)
        {
            const float dzAim = aimPoint.z - s.hip.z;
            const float horizSq = vLen * vLen - dzAim * dzAim;
            glm::vec2 dirXY(aimPoint.x - s.hip.x, aimPoint.y - s.hip.y);
            float dirLen = glm::length(dirXY);
            if (dirLen < 0.05f)
            {
                dirXY = glm::vec2(leg.stepTo.x - s.hip.x,
                                  leg.stepTo.y - s.hip.y);
                dirLen = glm::length(dirXY);
            }
            if (horizSq > 0.0f && dirLen > 1e-4f)
            {
                const float horiz = std::sqrt(horizSq);
                aimPoint = glm::vec3(
                    s.hip.x + dirXY.x / dirLen * horiz,
                    s.hip.y + dirXY.y / dirLen * horiz,
                    aimPoint.z);
            }
        }
        const glm::vec3 desired = aimPoint - s.hip;
        const float desiredLen = glm::length(desired);
        const float residualUnits = glm::max(0.0f, desiredLen - reach);
        // The avatar rig has non-uniform rest scales, so a world-space
        // rotation cannot be conjugated with a pure quaternion. Solve the
        // incremental rotation directly in pose-local space instead: map both
        // the current foot vector and the desired target vector back through
        // the parent rest linear transform. The result is an absolute local
        // pose rotation, so it does not depend on any previous correction
        // state (which ragdoll compensation or a revision reset may replace).
        glm::quat delta(1.0f, 0.0f, 0.0f, 0.0f);
        float incrementalDeg = 0.0f;
        glm::quat poseQuat(1.0f, 0.0f, 0.0f, 0.0f);
        glm::vec3 partScale(1.0f, 1.0f, 1.0f);
        glm::mat3 parentLin(1.0f);
        bool haveParentLin = false;
        if (s.part != nullptr && desiredLen > 1e-4f && vLen > 1e-4f)
        {
            poseQuat = AnimRotation::eulerXyzDegreesToQuat(
                s.part->pose.rotationEuler);
            partScale = s.part->pose.scale;
            glm::mat3 scaleM(1.0f);
            scaleM[0][0] = partScale.x;
            scaleM[1][1] = partScale.y;
            scaleM[2][2] = partScale.z;
            const glm::mat3 poseLin = glm::mat3_cast(poseQuat) * scaleM;
            parentLin = glm::mat3(s.part->worldTransform) * glm::inverse(poseLin);
            const float det = glm::determinant(parentLin);
            if (std::isfinite(det) && std::fabs(det) > 1e-8f)
            {
                haveParentLin = true;
                const glm::mat3 invParent = glm::inverse(parentLin);
                const glm::vec3 u = invParent * v;
                const glm::vec3 q = invParent * desired;
                const float uLen = glm::length(u);
                const float qLen = glm::length(q);
                if (uLen > 1e-5f && qLen > 1e-5f)
                {
                    const glm::vec3 un = u / uLen;
                    const glm::vec3 qn = q / qLen;
                    const float d = glm::clamp(glm::dot(un, qn), -1.0f, 1.0f);
                    if (d < 0.99999f)
                    {
                        glm::vec3 axis = glm::cross(un, qn);
                        const float axisLen = glm::length(axis);
                        if (axisLen > 1e-5f)
                            delta = glm::angleAxis(std::acos(d), axis / axisLen);
                        else
                        {
                            glm::vec3 ortho = glm::cross(
                                un, glm::vec3(0.0f, 0.0f, 1.0f));
                            if (glm::length(ortho) < 1e-4f)
                                ortho = glm::cross(un, glm::vec3(1.0f, 0.0f, 0.0f));
                            if (glm::length(ortho) > 1e-5f)
                                delta = glm::angleAxis(
                                    3.14159265358979323846f,
                                    glm::normalize(ortho));
                        }
                        incrementalDeg = glm::degrees(2.0f * std::acos(
                            glm::clamp(std::fabs(delta.w), 0.0f, 1.0f)));
                    }
                }
            }
        }
        const glm::quat basePose = i == 0 ? params.basePoseLeft
                                          : params.basePoseRight;
        glm::quat desiredTotal = glm::normalize(delta * poseQuat);
        const float maxAngleRad = glm::radians(
            glm::max(0.0f, params.maxHipAngleDeg));
        const glm::quat totalRel = glm::normalize(
            desiredTotal * glm::inverse(basePose));
        const float totalAngle = 2.0f * std::acos(glm::clamp(
            std::fabs(totalRel.w), 0.0f, 1.0f));
        if (totalAngle > maxAngleRad && totalAngle > 1e-5f) {
            desiredTotal = glm::normalize(glm::slerp(
                glm::quat(1.0f, 0.0f, 0.0f, 0.0f), totalRel,
                maxAngleRad / totalAngle) * basePose);
        }
        const float alpha = params.responseSeconds <= 0.0001f
            ? 1.0f
            : 1.0f - std::exp(-std::max(0.0f, dt) / params.responseSeconds);
        leg.correction = glm::normalize(glm::slerp(
            poseQuat, desiredTotal, glm::clamp(alpha, 0.0f, 1.0f)));
        if (!std::isfinite(leg.correction.w) ||
            !std::isfinite(leg.correction.x) ||
            !std::isfinite(leg.correction.y) ||
            !std::isfinite(leg.correction.z))
            leg.correction = basePose;
        out.correction = leg.correction;
        out.correctionIsLocal = true;
        const glm::quat outRel = glm::normalize(
            leg.correction * glm::inverse(basePose));
        out.deltaDeg = glm::degrees(2.0f * std::acos(glm::clamp(
            std::fabs(outRel.w), 0.0f, 1.0f)));
        out.incrementalDeg = incrementalDeg;
        out.residualM = residualUnits / kUnitsPerMeter;
        out.reachLimited = out.residualM > 0.01f;

        // Predict the post-correction foot position from the absolute
        // pose-local rotation that will actually be applied this tick.
        glm::vec3 predictedFoot = s.foot;
        if (haveParentLin)
        {
            const glm::vec3 scaledLocal(
                partScale.x * leg.localFoot.x,
                partScale.y * leg.localFoot.y,
                partScale.z * leg.localFoot.z);
            predictedFoot = s.hip + parentLin *
                (glm::mat3_cast(leg.correction) * scaledLocal);
        }
        out.foot = predictedFoot;
        out.footZ = predictedFoot.z;
        const float groundTop = leg.groundZ + groundOffsetUnits;
        result.groundClearanceM[i] =
            (predictedFoot.z - groundTop) / kUnitsPerMeter;
        if (plantedFlags[i])
        {
            result.slipM[i] = glm::length(glm::vec2(
                predictedFoot.x - targets[i].x,
                predictedFoot.y - targets[i].y)) / kUnitsPerMeter;
        }
        else
        {
            result.slipM[i] = 0.0f;
        }
        out.liftM = result.groundClearanceM[i];
        out.slipM = result.slipM[i];
    }
    result.ik.valid = result.ik.left.valid || result.ik.right.valid;
    result.ik.moving = glm::length(glm::vec2(player.vel.x, player.vel.y)) > 0.05f;
    result.ik.maxHorizontalReachM = maxHorizontalReach / kUnitsPerMeter;
    result.ik.rootOffsetZ = AnimGait::renderRootOffsetZ(player);
    result.ik.skipReason = result.ik.valid ? 0 : 5;
    result.stepCount = state.stepCount;
    return result;
}

WeaponClearanceResult checkWeaponClearance(
    const Player& player, const World& world,
    const AnimationProceduralProfile& profile, const glm::vec3& aimDirection)
{
    WeaponClearanceResult result;
    if (!profile.clearance.enabled)
        return result;
    if (glm::length(player.weaponCollisionState().weaponMuzzleLocal) < 1e-4f)
        return result;
    // No live viewmodel transform yet (equip/load): do not guess a muzzle.
    if (glm::length(glm::vec3(player.weaponCollisionState().weaponModelTransform[3])) < 0.001f)
        return result;
    const glm::vec3 direction = glm::length(aimDirection) > 1e-5f
        ? glm::normalize(aimDirection) : glm::vec3(0.0f);
    if (glm::length(direction) < 0.5f)
        return result;

    result.checked = true;
    result.direction = direction;
    result.muzzle = glm::vec3(
        player.weaponCollisionState().weaponModelTransform * glm::vec4(player.weaponCollisionState().weaponMuzzleLocal, 1.0f));

    // Ground penetration: the forward ray alone misses a muzzle that starts
    // below the floor. Cast down from just above the muzzle; if the first hit
    // is above the muzzle, the muzzle is inside or below the ground.
    {
        float downHit = 0.0f;
        const float probeUp = profile.clearance.minMuzzleClearanceM + 0.05f;
        if (rayTraverseGridCells(
                world, result.muzzle + glm::vec3(0.0f, 0.0f, probeUp),
                glm::vec3(0.0f, 0.0f, -1.0f), probeUp * 2.0f, downHit,
                nullptr)) {
            const float groundZ =
                result.muzzle.z + probeUp - downHit;
            if (groundZ > result.muzzle.z) {
                result.blocked = true;
                result.clearanceM = 0.0f;
                return result;
            }
        }
    }

    float hitDistance = 0.0f;
    if (!rayTraverseGridCells(world, result.muzzle, direction,
                              profile.clearance.minMuzzleClearanceM,
                              hitDistance, nullptr)) {
        result.clearanceM = profile.clearance.minMuzzleClearanceM;
        return result;
    }
    result.blocked = true;
    result.clearanceM = hitDistance;
    return result;
}

void measureFootLead(const Player& player, const glm::vec3& forward,
                     FootLeadSample& left, FootLeadSample& right)
{
    left = FootLeadSample{};
    right = FootLeadSample{};

    glm::vec3 flat(forward.x, forward.y, 0.0f);
    if (glm::length(flat) < 1e-4f)
        return;
    flat = glm::normalize(flat);

    const PhysicalBodyPart* leftLeg = findPart(player, "leftLeg");
    const PhysicalBodyPart* rightLeg = findPart(player, "rightLeg");
    glm::vec3 bodyHip(0.0f);
    int hipCount = 0;
    if (leftLeg != nullptr) {
        bodyHip += glm::vec3(leftLeg->worldTransform[3]);
        ++hipCount;
    }
    if (rightLeg != nullptr) {
        bodyHip += glm::vec3(rightLeg->worldTransform[3]);
        ++hipCount;
    }
    if (hipCount == 0)
        return;
    bodyHip /= static_cast<float>(hipCount);

    auto sample = [&](const PhysicalBodyPart* leg, FootLeadSample& out) {
        if (leg == nullptr)
            return;
        const glm::vec3 foot = lowestColliderCorner(*leg);
        out.valid = true;
        out.aheadM = glm::dot(foot - bodyHip, flat);
        out.footZ = foot.z;
    };
    sample(leftLeg, left);
    sample(rightLeg, right);
}

void forgetActor(const Player* player)
{
    if (player != nullptr)
        AnimGait::forget(player);
}

void clearActorState()
{
    AnimGait::clear();
}

} // namespace AnimationProc
