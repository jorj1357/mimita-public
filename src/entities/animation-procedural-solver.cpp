#include "animation-procedural-solver.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "animation-gait.h"
#include "player.h"
#include "physics/movement/physics-raycast.h"
#include "world/world.h"

namespace AnimationProc {

namespace {

const PhysicalBodyPart* findPart(const Player& player, const char* name)
{
    for (const PhysicalBodyPart& part : player.physicalBody.parts)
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

WeaponClearanceResult checkWeaponClearance(
    const Player& player, const World& world,
    const AnimationProceduralProfile& profile, const glm::vec3& aimDirection)
{
    WeaponClearanceResult result;
    if (!profile.clearance.enabled)
        return result;
    if (glm::length(player.weaponMuzzleLocal) < 1e-4f)
        return result;
    // No live viewmodel transform yet (equip/load): do not guess a muzzle.
    if (glm::length(glm::vec3(player.weaponModelTransform[3])) < 0.001f)
        return result;
    const glm::vec3 direction = glm::length(aimDirection) > 1e-5f
        ? glm::normalize(aimDirection) : glm::vec3(0.0f);
    if (glm::length(direction) < 0.5f)
        return result;

    result.checked = true;
    result.direction = direction;
    result.muzzle = glm::vec3(
        player.weaponModelTransform * glm::vec4(player.weaponMuzzleLocal, 1.0f));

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
