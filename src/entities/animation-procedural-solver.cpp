#include "animation-procedural-solver.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

#include "player.h"
#include "physics/movement/physics-raycast.h"
#include "world/world.h"

namespace AnimationProc {

namespace {

struct FootIkState {
    float pitchDeg[2] = {0.0f, 0.0f};
};

std::unordered_map<const Player*, FootIkState>& footIkStates()
{
    static std::unordered_map<const Player*, FootIkState> states;
    return states;
}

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

FootIkLegResult solveLeg(const Player& player, const World& world,
                         const ProceduralFootIkConfig& config,
                         const PhysicalBodyPart& leg,
                         const glm::vec3& forward, float dt,
                         float& smoothedDeg)
{
    FootIkLegResult result;
    const glm::vec3 foot = lowestColliderCorner(leg);
    const glm::vec3 hip = glm::vec3(leg.worldTransform[3]);
    const glm::vec3 probe = foot + forward * config.forwardBiasM;

    float groundZ = 0.0f;
    glm::vec3 normal(0.0f, 0.0f, 1.0f);
    if (!groundBelow(world, probe, groundZ, &normal))
        return result;

    result.valid = true;
    result.grounded = true;
    result.groundZ = groundZ;
    result.footZ = foot.z;

    const glm::vec3 offset = foot - hip;
    const float forwardComponent = glm::dot(offset, forward);
    const float upComponent = offset.z;
    const float radius =
        std::sqrt(forwardComponent * forwardComponent +
                  upComponent * upComponent);
    if (radius < 0.05f)
        return result;

    const float targetZ = groundZ + config.groundOffsetM;
    const float phi = std::atan2(upComponent, forwardComponent);
    const float ratio = std::clamp((targetZ - hip.z) / radius, -1.0f, 1.0f);
    float delta = std::asin(ratio) - phi;

    // Hard no-behind constraint: the foot forward component must not fall
    // behind -maxBehindM. Prefer the candidate angle nearest the ground solve.
    const float resultingForward = radius * std::cos(phi + delta);
    result.behindM = -resultingForward;
    if (result.behindM > config.maxBehindM) {
        const float targetForward = -config.maxBehindM;
        const float cosine = std::clamp(targetForward / radius, -1.0f, 1.0f);
        const float base = std::acos(cosine);
        const float candidates[2] = {base, -base};
        float best = delta;
        float bestDistance = std::numeric_limits<float>::infinity();
        for (float candidate : candidates) {
            const float candidateDelta = candidate - phi;
            const float distance = std::fabs(candidateDelta - delta);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = candidateDelta;
            }
        }
        delta = best;
        result.behindM = config.maxBehindM;
    }

    delta = glm::degrees(delta);
    delta = std::clamp(delta, -config.maxHipAngleDeg,
                       config.maxHipAngleDeg);

    // The pose channel is the part's local pitch. Map the actor's lateral axis
    // into the part frame so a mirrored leg rig keeps the same world direction.
    const glm::vec3 actorRight(forward.y, -forward.x, 0.0f);
    const glm::mat3 rotation(leg.worldTransform);
    glm::vec3 localRight = actorRight;
    if (std::fabs(glm::determinant(rotation)) > 1e-8f)
        localRight = glm::inverse(rotation) * actorRight;
    if (localRight.x < 0.0f)
        delta = -delta;

    const float response = std::max(0.0f, config.responseSeconds);
    const float alpha = response <= 0.0001f
        ? 1.0f : 1.0f - std::exp(-std::max(0.0f, dt) / response);
    smoothedDeg += (delta - smoothedDeg) * alpha;
    result.deltaDeg = smoothedDeg;
    return result;
}

} // namespace

FootIkResult solveFootIk(const Player& player, const World& world,
                         const AnimationProceduralProfile& profile, float dt)
{
    FootIkResult result;
    if (!profile.footIk.enabled)
        return result;
    if (!player.ground.onGround)
        return result;

    const PhysicalBodyPart* left = findPart(player, "leftLeg");
    const PhysicalBodyPart* right = findPart(player, "rightLeg");
    if (left == nullptr && right == nullptr)
        return result;

    if (footIkStates().size() > 256)
        footIkStates().clear();
    FootIkState& state = footIkStates()[&player];

    // World Z is vertical; body yaw rotates around Z (see config/aimbody.json).
    const float yaw = glm::radians(player.yaw);
    const glm::vec3 forward(std::cos(yaw), std::sin(yaw), 0.0f);

    if (left != nullptr)
        result.left = solveLeg(player, world, profile.footIk, *left, forward,
                               dt, state.pitchDeg[0]);
    if (right != nullptr)
        result.right = solveLeg(player, world, profile.footIk, *right, forward,
                                dt, state.pitchDeg[1]);
    result.valid = result.left.valid || result.right.valid;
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

void forgetActor(const Player* player)
{
    if (player != nullptr)
        footIkStates().erase(player);
}

void clearActorState()
{
    footIkStates().clear();
}

} // namespace AnimationProc
