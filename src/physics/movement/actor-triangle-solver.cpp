// 2026-09-27
/* purpose
* One authoritative actor-triangle collision solver.
* Sweeps every actor collision mesh (body parts + weapon) from its safe previous
* pose to its desired pose, builds one contact manifold, applies one position
* correction, one velocity response per distinct surface, then a final
* penetration validation.
* First version; runs alongside the legacy pipeline, not yet called by
* doCollisions.
* Does NOT render, play effects, send packets, or own movement reset formulas.
* Does NOT delete or replace the legacy owners.
*/

#include "physics/movement/collision-movement-contact.h"
#include "physics/collision-tuning.h"
#include "combat/player-weapon-collision-state.h"
#include "entities/player-geometry.h"
#include "combat/weapon-collision-debug.h"
#include "physics/movement/actor-triangle-solver.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "config/collision-config.h"
#include "debug/structured-log.h"
#include "hot-reload/module-host.h"
#include "modules/api/actor-contact-policy-api.h"
#include "physics/movement/actor-collision-mesh.h"
#include "physics/movement/collision-aabb-tree.h"
#include "physics/movement/physics-collision-shared.h"
#include "physics/physical-entity.h"
#include "map/map-loader-collision.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "entities/player.h"
#include "entities/aimbody-config.h"
#include "effects/effect-part.h"

namespace {

constexpr float kSlop = 0.01f;
constexpr float kLastValidRollbackPenetration = 0.1f;
// Limbs swing ahead of the root during a dash and can briefly overlap a wall
// that the root capsule never touches. Rolling the whole actor back for a
// shallow arm/leg overlap is the "invisible wall" snag; let the limb slide and
// keep the strict threshold for the head/torso.
constexpr float kLastValidLimbRollbackPenetration = 0.7f;
constexpr float kMaxCorrection = 2.0f;
constexpr int kMaxIterations = 4;
constexpr float kNearGroundVerticalSpeed = 0.05f;

float clampedPolicyFloat(float value, float fallback, float low, float high)
{
    if (!std::isfinite(value))
        return fallback;
    return std::clamp(value, low, high);
}

mimita_collision_policy::ContactPolicyV1 defaultContactPolicy()
{
    mimita_collision_policy::ContactPolicyV1 policy{};
    policy.version = mimita_collision_policy::ABI_VERSION;
    policy.structSize = sizeof(policy);
    policy.enabled = 1;
    policy.removeTouchingFaceSeams = 1;
    policy.collapseFeatureContacts = 1;
    policy.suppressLowFlushSeams = 1;
    policy.collapseSamePartFeatures = 1;
    policy.opposingFaceSeamDistance = MOVEMENT_FEATURE_SMOOTHNESS * 4.0f;
    policy.opposingFaceNormalDot = -0.98f;
    policy.featureCollapseDistance = MOVEMENT_FEATURE_SMOOTHNESS;
    policy.flushSeamHorizontalDistance = MOVEMENT_FEATURE_SMOOTHNESS * 2.0f;
    policy.flushWallTopHeight = 0.2f;
    policy.flushSupportZTolerance = 0.2f;
    policy.flushSupportHorizontalDistance =
        MOVEMENT_FEATURE_SMOOTHNESS * 12.0f;
    policy.result = 1;
    return policy;
}

mimita_collision_policy::ContactPolicyV1 loadContactPolicy()
{
    mimita_collision_policy::ContactPolicyV1 policy = defaultContactPolicy();
    if (!ModuleHost::instance().collisionContactPolicy(&policy) ||
        !policy.result || !policy.enabled)
        return defaultContactPolicy();
    policy.opposingFaceSeamDistance = clampedPolicyFloat(
        policy.opposingFaceSeamDistance, MOVEMENT_FEATURE_SMOOTHNESS * 4.0f,
        0.001f, 1.0f);
    policy.opposingFaceNormalDot = clampedPolicyFloat(
        policy.opposingFaceNormalDot, -0.98f, -0.9999f, -0.5f);
    policy.featureCollapseDistance = clampedPolicyFloat(
        policy.featureCollapseDistance, MOVEMENT_FEATURE_SMOOTHNESS,
        0.001f, 1.0f);
    policy.flushSeamHorizontalDistance = clampedPolicyFloat(
        policy.flushSeamHorizontalDistance, MOVEMENT_FEATURE_SMOOTHNESS * 2.0f,
        0.001f, 2.0f);
    policy.flushWallTopHeight = clampedPolicyFloat(
        policy.flushWallTopHeight, 0.2f, 0.0f, 1.0f);
    policy.flushSupportZTolerance = clampedPolicyFloat(
        policy.flushSupportZTolerance, 0.2f, 0.0f, 1.0f);
    policy.flushSupportHorizontalDistance = clampedPolicyFloat(
        policy.flushSupportHorizontalDistance,
        MOVEMENT_FEATURE_SMOOTHNESS * 12.0f, 0.001f, 5.0f);
    return policy;
}

bool finiteAabb(const AABB& a)
{
    return std::isfinite(a.min.x) && std::isfinite(a.min.y) && std::isfinite(a.min.z) &&
           std::isfinite(a.max.x) && std::isfinite(a.max.y) && std::isfinite(a.max.z) &&
           a.max.x >= a.min.x && a.max.y >= a.min.y && a.max.z >= a.min.z;
}

AABB transformedActorAabb(const AABB& local, const glm::mat4& transform)
{
    AABB out;
    out.min = glm::vec3(std::numeric_limits<float>::max());
    out.max = glm::vec3(std::numeric_limits<float>::lowest());
    for (int x = 0; x < 2; ++x)
        for (int y = 0; y < 2; ++y)
            for (int z = 0; z < 2; ++z)
            {
                const glm::vec3 p(x ? local.max.x : local.min.x,
                                  y ? local.max.y : local.min.y,
                                  z ? local.max.z : local.min.z);
                const glm::vec3 world = glm::vec3(transform * glm::vec4(p, 1.0f));
                out.min = glm::min(out.min, world);
                out.max = glm::max(out.max, world);
            }
    return out;
}

AABB mergedActorAabb(const AABB& a, const AABB& b)
{
    return AABB{glm::min(a.min, b.min), glm::max(a.max, b.max)};
}

nlohmann::json vec3Json(const glm::vec3& v)
{
    return {v.x, v.y, v.z};
}

struct LocalActorTriangleTree
{
    const std::vector<CollisionTriangle>* source = nullptr;
    const CollisionTriangle* data = nullptr;
    size_t triangleCount = 0;
    std::vector<AABB> localBounds;
    std::vector<int> triangleIds;
    AabbTree tree;
};

LocalActorTriangleTree& localActorTreeFor(
    const std::vector<CollisionTriangle>& triangles)
{
    static thread_local std::vector<LocalActorTriangleTree> cache;
    for (LocalActorTriangleTree& entry : cache)
    {
        if (entry.source == &triangles && entry.data == triangles.data() &&
            entry.triangleCount == triangles.size())
            return entry;
    }
    // Avatar reload creates new collider storage. Bound the idle cache so an
    // avatar carousel cannot retain every previously selected model forever.
    if (cache.size() >= 32)
        cache.clear();
    cache.push_back(LocalActorTriangleTree{});
    LocalActorTriangleTree& entry = cache.back();
    entry.source = &triangles;
    entry.data = triangles.data();
    entry.triangleCount = triangles.size();
    entry.localBounds.resize(triangles.size());
    entry.triangleIds.resize(triangles.size());
    for (size_t i = 0; i < triangles.size(); ++i)
    {
        const CollisionTriangle& tri = triangles[i];
        entry.localBounds[i] = AABB{
            glm::min(glm::min(tri.a, tri.b), tri.c),
            glm::max(glm::max(tri.a, tri.b), tri.c)};
        entry.triangleIds[i] = static_cast<int>(i);
    }
    entry.tree.build(entry.triangleIds, entry.localBounds, 4);
    return entry;
}

void appendLocalTreeTriangleCandidates(
    const LocalActorTriangleTree& localTree,
    const CollisionTriangleOBB& worldObb,
    const ActorCollisionMesh& mesh,
    float margin,
    std::vector<int>& out)
{
    out.clear();
    if (localTree.tree.empty())
        return;
    if (!worldObb.valid)
    {
        localTree.tree.query(localTree.tree.nodes.front().bounds, out);
        return;
    }
    int stack[128];
    int stackSize = 0;
    stack[stackSize++] = 0;
    while (stackSize > 0)
    {
        const AabbTree::Node& node = localTree.tree.nodes[stack[--stackSize]];
        const AABB nodeWorldBounds = mergedActorAabb(
            transformedActorAabb(node.bounds, mesh.previousTransform),
            transformedActorAabb(node.bounds, mesh.desiredTransform));
        if (!aabbOverlapsTriangleOBB(worldObb, nodeWorldBounds, margin))
            continue;
        if (node.left < 0)
        {
            for (int i = 0; i < node.count; ++i)
            {
                const int position = localTree.tree.order[node.start + i];
                const AABB primitiveWorldBounds = mergedActorAabb(
                    transformedActorAabb(localTree.tree.primAABBs[position],
                                         mesh.previousTransform),
                    transformedActorAabb(localTree.tree.primAABBs[position],
                                         mesh.desiredTransform));
                if (aabbOverlapsTriangleOBB(worldObb, primitiveWorldBounds,
                                             margin))
                    out.push_back(localTree.tree.ids[position]);
            }
        }
        else if (stackSize + 2 <= 128)
        {
            stack[stackSize++] = node.left;
            stack[stackSize++] = node.right;
        }
    }
}

// Combines contacts whose normals point the same way into one surface, keeping
// the deepest penetration and the strongest part impact. This is what makes the
// actor bounce once per surface instead of once per body part.
void mergeContactsByNormal(const std::vector<RecoveryContact>& contacts,
                           std::vector<RecoveryContact>& merged)
{
    merged.clear();
    for (const RecoveryContact& c : contacts)
    {
        bool found = false;
        for (RecoveryContact& existing : merged)
        {
            // Never merge two different support entities into one surface, or the
            // moving-support identity would be lost from the manifold.
            if (existing.entityId == c.entityId &&
                glm::dot(existing.normal, c.normal) >= 0.95f)
            {
                existing.normal = glm::normalize(existing.normal + c.normal);
                existing.point = (existing.point + c.point) * 0.5f;
                existing.penetration = std::max(existing.penetration, c.penetration);
                existing.timeOfImpact = std::min(existing.timeOfImpact, c.timeOfImpact);
                if (glm::dot(c.sweepDelta, c.sweepDelta) >
                    glm::dot(existing.sweepDelta, existing.sweepDelta))
                    existing.sweepDelta = c.sweepDelta;
                found = true;
                break;
            }
        }
        if (!found)
            merged.push_back(c);
    }
}

glm::vec3 manifoldResponseNormal(const RecoveryContact& contact)
{
    glm::vec3 response =
        isFiniteVec3(contact.responseNormal) &&
                glm::dot(contact.responseNormal, contact.responseNormal) > 0.5f
            ? glm::normalize(contact.responseNormal)
            : contact.normal;
    if (isFiniteVec3(contact.surfaceNormal) &&
        glm::dot(contact.surfaceNormal, contact.surfaceNormal) > 0.5f)
    {
        const glm::vec3 face = glm::normalize(contact.surfaceNormal);
        if (face.z > MAX_WALKABLE_SLOPE_DOT)
            response = face;
    }
    return response;
}

// Opposing contacts on one world face are two actor features straddling one
// surface, not two physical walls. Remove the non-blocking side (or the
// shallower side when both block) before recovery and velocity response.
int removeTouchingFaceSeams(
    std::vector<RecoveryContact>& contacts,
    const glm::vec3& intendedMove,
    const mimita_collision_policy::ContactPolicyV1& policy)
{
    if (!policy.enabled || !policy.removeTouchingFaceSeams)
        return 0;
    const size_t before = contacts.size();
    static thread_local std::vector<bool> removed;
    removed.assign(contacts.size(), false);
    for (size_t i = 0; i < contacts.size(); ++i)
    {
        if (removed[i] || contacts[i].entityId != 0)
            continue;
        for (size_t j = i + 1; j < contacts.size(); ++j)
        {
            if (removed[j] || contacts[j].entityId != 0)
                continue;
            // Thin authored walls and block seams are often two separate
            // triangles with opposing normals. They are one physical surface,
            // not two walls; keep the side that blocks the intended movement.
            // The separation is measured between the actor's two contact
            // features, so it is wider than the old same-triangle epsilon.
            if (glm::dot(contacts[i].normal, contacts[j].normal) >
                    policy.opposingFaceNormalDot ||
                glm::length(contacts[i].point - contacts[j].point) >
                    policy.opposingFaceSeamDistance)
                continue;

            const float moveI = glm::dot(intendedMove,
                                         manifoldResponseNormal(contacts[i]));
            const float moveJ = glm::dot(intendedMove,
                                         manifoldResponseNormal(contacts[j]));
            if ((moveI < 0.0f) != (moveJ < 0.0f))
                removed[moveI < 0.0f ? j : i] = true;
            else
                removed[contacts[i].penetration >= contacts[j].penetration ? j : i] = true;
        }
    }

    size_t kept = 0;
    for (size_t i = 0; i < contacts.size(); ++i)
        if (!removed[i])
            contacts[kept++] = std::move(contacts[i]);
    contacts.resize(kept);
    return static_cast<int>(before - kept);
}

// A slope and its connected wall can both be reported by the independent
// triangle feature queries. When they are really the same local edge on one
// actor part, retain the surface that blocks the current movement direction;
// otherwise the two normals form an artificial wedge and snag the actor.
int collapseCloseFeatureContacts(
    std::vector<RecoveryContact>& contacts,
    const glm::vec3& intendedMove,
    const World& world,
    float lowestActorZ,
    const mimita_collision_policy::ContactPolicyV1& policy)
{
    if (!policy.enabled || !policy.collapseFeatureContacts)
        return 0;
    const size_t before = contacts.size();
    const float maxDistance = policy.featureCollapseDistance;
    static thread_local std::vector<bool> removed;
    removed.assign(contacts.size(), false);

    // Snapped block seams and low block faces beside a walkable top are one
    // solid surface, not a wall. A vertical face within the seam tolerance of
    // a walkable support, and no higher than one step, must not block player
    // movement. This is the same intent as the legacy step-up/seam path.
    if (policy.suppressLowFlushSeams)
    for (size_t i = 0; i < contacts.size(); ++i)
    {
        if (contacts[i].entityId != 0)
            continue;
        const bool verticalI =
            std::fabs(contacts[i].surfaceNormal.z) < 0.3f;
        const bool walkableI =
            contacts[i].surfaceNormal.z > MAX_WALKABLE_SLOPE_DOT;
        if (!verticalI && !walkableI)
            continue;
        for (size_t j = 0; j < contacts.size(); ++j)
        {
            if (i == j || contacts[j].entityId != 0)
                continue;
            const bool verticalJ =
                std::fabs(contacts[j].surfaceNormal.z) < 0.3f;
            const bool walkableJ =
                contacts[j].surfaceNormal.z > MAX_WALKABLE_SLOPE_DOT;
            const glm::vec2 horizontal =
                glm::vec2(contacts[i].point - contacts[j].point);
            if (glm::length(horizontal) > policy.flushSeamHorizontalDistance)
                continue;
            if (verticalI && walkableJ &&
                contacts[i].point.z <=
                    contacts[j].point.z + maxDistance)
                removed[i] = true;
            if (walkableI && verticalJ &&
                contacts[j].point.z <=
                    contacts[i].point.z + maxDistance)
                removed[j] = true;
        }
    }

    // A flush block seam can expose a tiny vertical face whose top is at the
    // walkable support height. The face has a real wall normal, but it is not
    // a wall the actor must climb or stop against. Only suppress it when the
    // triangle itself is no taller than one step above the support; a real
    // wall keeps its full height and remains blocking.
    if (policy.suppressLowFlushSeams)
    for (size_t i = 0; i < contacts.size(); ++i)
    {
        if (removed[i] || contacts[i].entityId != 0)
            continue;
        RecoveryContact& wall = contacts[i];
        if (std::fabs(wall.surfaceNormal.z) >= 0.3f ||
            wall.point.z > lowestActorZ + policy.flushWallTopHeight ||
            wall.triangleIndex < 0 ||
            wall.triangleIndex >=
                static_cast<int>(world.collision().collisionMesh.triangles.size()))
            continue;
        if (glm::dot(intendedMove, manifoldResponseNormal(wall)) >= 0.0f)
            continue;

        bool hasSupport = false;
        float supportZ = -std::numeric_limits<float>::max();
        for (size_t j = 0; j < contacts.size(); ++j)
        {
            if (i == j || removed[j] || contacts[j].entityId != 0)
                continue;
            const RecoveryContact& support = contacts[j];
            if (support.surfaceNormal.z <= MAX_WALKABLE_SLOPE_DOT)
                continue;
            if (std::fabs(support.point.z - wall.point.z) >
                policy.flushSupportZTolerance)
                continue;
            if (glm::length(glm::vec2(wall.point - support.point)) >
                policy.flushSupportHorizontalDistance)
                continue;
            hasSupport = true;
            supportZ = std::max(supportZ, support.point.z);
        }
        const CollisionTriangle& triangle =
            world.collision().collisionMesh.triangles[(size_t)wall.triangleIndex];
        const float triangleTop =
            std::max({triangle.a.z, triangle.b.z, triangle.c.z});
        if (triangleTop <= std::max(lowestActorZ,
                                    hasSupport ? supportZ : lowestActorZ) +
                                MAX_STEP_HEIGHT + 0.02f)
            removed[i] = true;
    }

    if (policy.collapseSamePartFeatures)
    for (size_t i = 0; i < contacts.size(); ++i)
    {
        if (removed[i])
            continue;
        for (size_t j = i + 1; j < contacts.size(); ++j)
        {
            if (removed[j] || contacts[i].entityId != contacts[j].entityId ||
                !contacts[i].label || !contacts[j].label ||
                std::strcmp(contacts[i].label, contacts[j].label) != 0)
                continue;
            const float normalAlignment =
                glm::dot(manifoldResponseNormal(contacts[i]),
                         manifoldResponseNormal(contacts[j]));
            const float pointDistance =
                glm::length(contacts[i].point - contacts[j].point);
            const bool opposingConnectedEdge = normalAlignment <= -0.5f &&
                pointDistance <= maxDistance * 4.0f;
            float pairDistanceLimit = maxDistance;
            if (normalAlignment >= 0.98f)
                pairDistanceLimit = maxDistance * 2.0f;
            if (opposingConnectedEdge)
                pairDistanceLimit = maxDistance * 4.0f;
            if ((normalAlignment <= -0.5f && !opposingConnectedEdge) ||
                pointDistance > pairDistanceLimit)
                continue;

            const float blockingI = -glm::dot(
                intendedMove, manifoldResponseNormal(contacts[i]));
            const float blockingJ = -glm::dot(
                intendedMove, manifoldResponseNormal(contacts[j]));
            if (opposingConnectedEdge)
            {
                const bool iBlocks = blockingI > 0.001f;
                const bool jBlocks = blockingJ > 0.001f;
                if (iBlocks != jBlocks)
                {
                    removed[iBlocks ? j : i] = true;
                    if (!iBlocks)
                        break;
                }
                continue;
            }
            const bool removeJ = blockingI > blockingJ + 0.001f ||
                (std::fabs(blockingI - blockingJ) <= 0.001f &&
                 contacts[i].penetration >= contacts[j].penetration);
            removed[removeJ ? j : i] = true;
            if (!removeJ)
                break;
        }
    }

    size_t kept = 0;
    for (size_t i = 0; i < contacts.size(); ++i)
        if (!removed[i])
            contacts[kept++] = std::move(contacts[i]);
    contacts.resize(kept);
    return static_cast<int>(before - kept);
}

float desiredLowestZ(const std::vector<ActorCollisionMesh>& meshes);

float horizontalDistanceToAabb(const glm::vec3& point, const AABB& box)
{
    const float dx = std::max(std::max(box.min.x - point.x, 0.0f),
                              point.x - box.max.x);
    const float dy = std::max(std::max(box.min.y - point.y, 0.0f),
                              point.y - box.max.y);
    return std::sqrt(dx * dx + dy * dy);
}

// The triangle owner has no legacy step-up phase. When a grounded actor is
// blocked by a low walkable lip, lift the root over that lip and advance the
// same tick's horizontal move if the resulting root capsule is clear. This is
// a bounded clearance probe, not a second collision solver.
bool tryStepUpBlockedActor(Player& player, const World& world,
                           const glm::vec3& totalMove,
                           const glm::vec3& movementStart,
                           bool groundedBeforeSolve,
                           ActorTriangleCollisionResult& result)
{
    if (!groundedBeforeSolve)
        return false;
    const float desiredH = glm::length(glm::vec2(totalMove.x, totalMove.y));
    if (desiredH < 0.01f)
        return false;
    const float actualH = glm::length(glm::vec2(
        player.pos.x - movementStart.x, player.pos.y - movementStart.y));
    if (actualH > desiredH * 0.5f)
        return false;

    glm::vec3 forward(totalMove.x, totalMove.y, 0.0f);
    if (glm::length(forward) < 1e-4f)
        return false;
    forward = glm::normalize(forward) * desiredH;

    const Capsule baseCap = player.getCapsule();
    const std::vector<ActorCollisionMesh> meshes =
        collectActorBodyCollisionMeshes(player);
    const float feetZ = desiredLowestZ(meshes);
    const glm::vec3 probe = player.pos + forward;
    const AABB query = makeSweptCapsuleAABB(
        baseCap, forward + glm::vec3(0.0f, 0.0f, MAX_STEP_HEIGHT));
    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(world, query, MOVEMENT_FEATURE_SMOOTHNESS,
                                candidates, "actorStepUp");
    if (candidates.empty())
        return false;

    float targetTopZ = -std::numeric_limits<float>::max();
    int targetTriangle = -1;
    for (int triIndex : candidates)
    {
        if (triIndex < 0 ||
            triIndex >= static_cast<int>(world.collision().collisionMesh.triangles.size()))
            continue;
        const CollisionTriangle& tri =
            world.collision().collisionMesh.triangles[(size_t)triIndex];
        if (tri.normal.z < MAX_WALKABLE_SLOPE_DOT)
            continue;
        const AABB triBox = makeTriangleAABB(tri);
        if (horizontalDistanceToAabb(probe, triBox) >
            MOVEMENT_FEATURE_SMOOTHNESS * 3.0f)
            continue;
        const float topZ = triBox.max.z;
        if (topZ <= feetZ + 0.02f || topZ - feetZ > MAX_STEP_HEIGHT)
            continue;
        if (topZ > targetTopZ)
        {
            targetTopZ = topZ;
            targetTriangle = triIndex;
        }
    }
    if (targetTriangle < 0)
        return false;

    const glm::vec3 original = player.pos;
    const float lift = targetTopZ - feetZ + 0.03f;
    player.pos = original + forward + glm::vec3(0.0f, 0.0f, lift);
    player.updateModelWorldTransforms();

    const Capsule stepCap = player.getCapsule();
    std::vector<RecoveryContact> contacts =
        collectCapsuleRecoveryContacts(world, stepCap, candidates,
                                       "actorStepUpClearance");
    bool blocked = false;
    for (const RecoveryContact& contact : contacts)
    {
        if (contact.normal.z < MAX_WALKABLE_SLOPE_DOT)
        {
            blocked = true;
            break;
        }
    }
    if (blocked)
    {
        player.pos = original;
        player.updateModelWorldTransforms();
        return false;
    }
    if (player.vel.z < 0.0f)
        player.vel.z = 0.0f;
    result.stepUpApplied = true;
    result.grounded = true;
    appendPlayerMovementContact(player, MovementContactKind::Step,
                                glm::vec3(0.0f, 0.0f, 1.0f),
                                player.pos, lift, targetTriangle);
    return true;
}

// Lowest point of the actor's DESIRED pose (not the swept union), used to tell
// foot ground from a limb resting on a ledge.
float desiredLowestZ(const std::vector<ActorCollisionMesh>& meshes)
{
    float lowest = std::numeric_limits<float>::max();
    for (const ActorCollisionMesh& m : meshes)
    {
        if (!m.localTriangles)
            continue;
        for (const CollisionTriangle& t : *m.localTriangles)
            for (const glm::vec3& v : {t.a, t.b, t.c})
                lowest = std::min(lowest,
                    glm::vec3(m.desiredTransform * glm::vec4(v, 1.0f)).z);
    }
    return lowest;
}

} // namespace

bool solveActorTriangleCollision(
    Player& player,
    const World& world,
    const glm::vec3& desiredMovement,
    ActorTriangleCollisionResult& result,
    const std::vector<PhysicalEntity>* entities,
    float dt,
    bool slideOnly)
{
    result = ActorTriangleCollisionResult{};
    result.startPos = player.pos;
    result.correctedPos = player.pos;
    result.remainingMovement = desiredMovement;
    const mimita_collision_policy::ContactPolicyV1 contactPolicy =
        loadContactPolicy();
    const glm::vec3 velocityBeforeSolve = player.vel;
    const auto solveStart = std::chrono::steady_clock::now();
    gActorNarrowphase = ActorNarrowphaseStats{};

    const bool hasEntities = entities && !entities->empty();
    if (world.collision().collisionMesh.triangles.empty() && !hasEntities)
        return false;

    // Capture the safe pose ONCE. The safe previous transforms must not be
    // overwritten between correction iterations, or a depenetration that moves
    // the actor up across a floor would look like a fresh downward sweep and
    // flip the normal. Corrections accumulate and are applied once at the end.
    const CollisionConfig& collisionConfig = CollisionConfig::instance();
    const auto meshCollectStart = std::chrono::steady_clock::now();
    const std::vector<ActorCollisionMesh> baseMeshes =
        collectActorCollisionMeshes(player);
    result.meshCollectMs = std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - meshCollectStart).count();
    if (baseMeshes.empty())
        return false;
    int actorMeshTriangles = 0;
    for (const ActorCollisionMesh& mesh : baseMeshes)
    {
        if (mesh.localTriangles)
            actorMeshTriangles += static_cast<int>(mesh.localTriangles->size());
    }
    result.actorMeshCount = static_cast<int>(baseMeshes.size());
    result.actorMeshTriangles = actorMeshTriangles;

    // Weapon collision: a configured triangle hitbox (weaponcollisions.json
    // source "boxes"/triangle mode) is already part of `baseMeshes`, so the
    // legacy JSON sphere/capsule injection must be skipped to keep ONE owner.
    // The sphere path remains only for weapons without a triangle config.
    const bool weaponTriangleMode = player.weaponCollisionDebug->usesJsonMesh;
    const std::vector<BodyWeaponSphere> weaponSpheres =
        weaponTriangleMode ? std::vector<BodyWeaponSphere>{}
                           : collectBodyWeaponSpheres(player, false);

    // Reused per-thread scratch: this runs twice per actor per tick, so a
    // fresh vector here was one heap allocation per solve. appendChunkTrianglesForAABB
    // appends, so clear first.
    static thread_local std::vector<int> candidates;
    candidates.clear();
    AABB box = makeSweptActorMeshAABB(baseMeshes, desiredMovement);
    if (!finiteAabb(box))
        return false;
    const float queryMargin = std::max(
        collisionConfig.collisionSkin(), MOVEMENT_FEATURE_SMOOTHNESS);
    box.min -= glm::vec3(queryMargin);
    box.max += glm::vec3(queryMargin);
    appendChunkTrianglesForAABB(world, box, queryMargin,
                                candidates, "actorTriangleSolve");
    // Large visible triangles legitimately reach this point because their
    // axis-aligned boxes span many chunks. Before building the actor/world
    // BVH, reject the ones whose oriented triangle prism cannot reach the
    // actor's swept box. The final contact test still reads the original GLB
    // triangle, so this changes only index work, never collision geometry.
    if (world.collision().collisionMesh.triangleOBBs.size() ==
        world.collision().collisionMesh.triangles.size())
    {
        size_t kept = 0;
        for (int triangleIndex : candidates)
        {
            if (triangleIndex >= 0 &&
                triangleIndex < static_cast<int>(world.collision().collisionMesh.triangleOBBs.size()) &&
                !aabbOverlapsTriangleOBB(
                    world.collision().collisionMesh.triangleOBBs[triangleIndex], box, queryMargin))
            {
                ++gActorNarrowphase.worldObbRejected;
                continue;
            }
            candidates[kept++] = triangleIndex;
        }
        candidates.resize(kept);
    }
    result.candidates = (int)candidates.size();
    result.queryBoxSize = box.max - box.min;

    // Bounded diagnostic: how many returned candidates are the "large" class
    // (their own AABB would exceed kMaxChunksPerTriangle chunks). Replaces the
    // removed always-large list as the before/after comparison metric.
    if (world.collision().collisionMesh.triangleAABBs.size() ==
            world.collision().collisionMesh.triangles.size() &&
        world.collision().collisionChunkSize > 0.001f)
    {
        int large = 0;
        for (int ci : candidates)
        {
            if (ci < 0 || ci >= (int)world.collision().collisionMesh.triangleAABBs.size())
                continue;
            const AABB& b = world.collision().collisionMesh.triangleAABBs[ci];
            const glm::vec3 span = b.max - b.min;
            const float maxSpan = std::max({span.x, span.y, span.z});
            result.candidateMaxSpan = std::max(result.candidateMaxSpan, maxSpan);
            glm::ivec3 c0((int)std::floor(b.min.x / world.collision().collisionChunkSize),
                          (int)std::floor(b.min.y / world.collision().collisionChunkSize),
                          (int)std::floor(b.min.z / world.collision().collisionChunkSize));
            glm::ivec3 c1((int)std::floor(b.max.x / world.collision().collisionChunkSize),
                          (int)std::floor(b.max.y / world.collision().collisionChunkSize),
                          (int)std::floor(b.max.z / world.collision().collisionChunkSize));
            int64_t cells = (int64_t)(c1.x - c0.x + 1) *
                            (c1.y - c0.y + 1) * (c1.z - c0.z + 1);
            if (cells > kMaxChunksPerTriangle)
            {
                ++large;
                result.largeCandidateMaxSpan =
                    std::max(result.largeCandidateMaxSpan, maxSpan);
            }
        }
        result.largeTriangles = large;
    }

    // AABB tree over the gathered world candidates, built once per solve and
    // reused by every correction iteration. It only prunes pairs; the
    // narrowphase and response are unchanged.
    const bool accelerated = collisionConfig.actorCollisionAccelerated();
    static thread_local AabbTree s_worldTree;
    const AabbTree* worldTree = nullptr;
    const auto worldTreeStart = std::chrono::steady_clock::now();
    if (accelerated && !candidates.empty() &&
        world.collision().collisionMesh.triangleAABBs.size() ==
            world.collision().collisionMesh.triangles.size())
    {
        s_worldTree.build(candidates, world.collision().collisionMesh.triangleAABBs);
        worldTree = &s_worldTree;
    }
    result.worldTreeMs = std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - worldTreeStart).count();
    const bool comparison = collisionConfig.actorCollisionComparison();

    // Each body part is a rigid transform of immutable local GLB triangles.
    // Cache that local tree instead of rebuilding a world-space tree every
    // fixed tick. Each candidate map triangle is transformed into the part's
    // previous and desired local spaces and queries the cached tree there.
    // This retains original actor/world triangle IDs for the final contact.
    static thread_local std::vector<std::pair<int, int>> s_actorWorldPairs;
    static thread_local std::vector<int> s_actorPairCursors;
    static thread_local std::vector<int> s_localTriangleCandidates;
    static thread_local ActorTriangleBroadphase s_actorBroadphase;
    s_actorBroadphase.clear();

    const auto actorTreeStart = std::chrono::steady_clock::now();
    if (worldTree && !worldTree->empty())
    {
        s_actorBroadphase.meshTriangleOffsets.reserve(baseMeshes.size() + 1);
        s_actorBroadphase.meshTriangleOffsets.push_back(0);
        s_actorWorldPairs.clear();
        int flatTriangle = 0;
        const float actorBoundsMargin = queryMargin +
            std::max(MOVEMENT_FEATURE_SMOOTHNESS,
                     collisionConfig.collisionSkin());
        for (const ActorCollisionMesh& mesh : baseMeshes)
        {
            if (mesh.localTriangles && !mesh.localTriangles->empty())
            {
                LocalActorTriangleTree& localTree =
                    localActorTreeFor(*mesh.localTriangles);
                for (int worldTriangle : candidates)
                {
                    if (worldTriangle < 0 ||
                        worldTriangle >= static_cast<int>(world.collision().collisionMesh.triangleOBBs.size()))
                        continue;
                    appendLocalTreeTriangleCandidates(
                        localTree, world.collision().collisionMesh.triangleOBBs[worldTriangle],
                        mesh, actorBoundsMargin, s_localTriangleCandidates);
                    for (int localTriangle : s_localTriangleCandidates)
                        s_actorWorldPairs.emplace_back(
                            flatTriangle + localTriangle, worldTriangle);
                }
                flatTriangle += static_cast<int>(mesh.localTriangles->size());
            }
            s_actorBroadphase.meshTriangleOffsets.push_back(flatTriangle);
        }
        s_actorBroadphase.triangleCandidateOffsets.assign(
            static_cast<size_t>(flatTriangle) + 1, 0);
        for (const auto& pair : s_actorWorldPairs)
        {
            if (pair.first >= 0 &&
                pair.first < flatTriangle)
                ++s_actorBroadphase.triangleCandidateOffsets[pair.first + 1];
        }
        for (size_t i = 1;
             i < s_actorBroadphase.triangleCandidateOffsets.size(); ++i)
            s_actorBroadphase.triangleCandidateOffsets[i] +=
                s_actorBroadphase.triangleCandidateOffsets[i - 1];
        s_actorBroadphase.worldTriangleIds.resize(s_actorWorldPairs.size());
        s_actorPairCursors = s_actorBroadphase.triangleCandidateOffsets;
        for (const auto& pair : s_actorWorldPairs)
        {
            if (pair.first < 0 ||
                pair.first >= flatTriangle)
                continue;
            const int dst = s_actorPairCursors[pair.first]++;
            s_actorBroadphase.worldTriangleIds[dst] = pair.second;
        }
        gActorNarrowphase.bvhLeafPairs =
            static_cast<int>(s_actorWorldPairs.size());
    }
    result.actorTreeMs = std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - actorTreeStart).count();

    // Reused fixed-tick scratch. The correction loop no longer allocates a mesh
    // vector, a contact vector, or an accumulated-contact vector per iteration.
    static thread_local std::vector<ActorCollisionMesh> s_meshes;
    static thread_local std::vector<RecoveryContact> s_contacts;
    static thread_local std::vector<RecoveryContact> s_allContacts;
    static thread_local std::vector<RecoveryContact> s_manifold;
    s_allContacts.clear();

    glm::vec3 accumulated(0.0f);

    for (int iter = 0; iter <= kMaxIterations &&
                       (!candidates.empty() || hasEntities); ++iter)
    {
        // Shift the whole capture (safe + desired) by the accumulated
        // correction so the sweep direction stays the tick's real motion.
        s_meshes = baseMeshes;
        const glm::mat4 shift = glm::translate(glm::mat4(1.0f), accumulated);
        for (ActorCollisionMesh& m : s_meshes)
        {
            m.previousTransform = shift * m.previousTransform;
            m.desiredTransform = shift * m.desiredTransform;
        }

        const AABB poseBox = makeSweptActorMeshAABB(s_meshes, glm::vec3(0.0f));
        const glm::vec3 refPoint = (poseBox.min + poseBox.max) * 0.5f;

        const auto contactCollectStart = std::chrono::steady_clock::now();
        collectActorMeshContactsInto(world, s_meshes, candidates, refPoint, s_contacts,
                                     true, -1.0f, worldTree, comparison,
                                     MOVEMENT_FEATURE_SMOOTHNESS,
                                     &s_actorBroadphase);
        result.contactCollectMs += std::chrono::duration<float, std::milli>(
            std::chrono::steady_clock::now() - contactCollectStart).count();
        if (gActorNarrowphase.budgetExceeded)
        {
            result.budgetExceeded = true;
            break;
        }

        // The weapon sphere/capsule collector uses the same world-triangle
        // contact facts and response owner, but only needs to run once per
        // correction pass. Do not re-add identical weapon contacts after the
        // first positional correction.
        if (iter == 0 && !weaponSpheres.empty())
        {
            std::vector<RecoveryContact> weaponContacts =
                collectBodyWeaponContacts(player, world, weaponSpheres);
            s_contacts.insert(s_contacts.end(), weaponContacts.begin(), weaponContacts.end());
        }

        // Moving physical entities join the same manifold, carrying the support
        // entity id and surface velocity.
        if (hasEntities)
        {
            std::vector<EntityActorContact> entityHits =
                collectActorEntityContacts(s_meshes, *entities, refPoint,
                                           player.seatedVehicleId);
            for (EntityActorContact& eh : entityHits)
                s_contacts.push_back(eh.contact);
        }

        const float recoveryFeetZ = desiredLowestZ(s_meshes);
        const float recoveryRootZ = player.pos.z + accumulated.z;
        for (RecoveryContact& contact : s_contacts)
        {
            const bool nearFeet = contact.point.z <= recoveryFeetZ + 0.15f;
            const bool walkableFace =
                std::fabs(contact.surfaceNormal.z) > MAX_WALKABLE_SLOPE_DOT;
            if (contact.entityId == 0 && nearFeet && walkableFace)
            {
                glm::vec3 supportNormal = glm::normalize(contact.surfaceNormal);
                if (supportNormal.z < 0.0f)
                    supportNormal = -supportNormal;
                if (glm::dot(glm::vec3(player.pos.x, player.pos.y, recoveryRootZ) -
                                 contact.point,
                             supportNormal) < 0.0f)
                    supportNormal = -supportNormal;
                supportNormal = glm::vec3(0.0f, 0.0f,
                                          supportNormal.z < 0.0f ? -1.0f : 1.0f);
                if (glm::dot(contact.normal, supportNormal) < 0.999f)
                {
                    contact.normal = supportNormal;
                    contact.supportDepenetrationNormalReoriented = true;
                }
            }
        }

        // Remove conflicting opposite contacts from one shared floor face
        // before position recovery; the final response manifold applies the
        // same filter again after accumulated contacts are merged.
        result.seamContactsRemoved +=
            removeTouchingFaceSeams(s_contacts, desiredMovement,
                                    contactPolicy);
        result.featureContactsCollapsed +=
            collapseCloseFeatureContacts(s_contacts, desiredMovement, world,
                                         recoveryFeetZ, contactPolicy);

        if (s_contacts.empty())
        {
            result.maxPenetration = 0.0f;
            break;
        }

        result.iterations = iter + 1;
        result.anyImpact = true;

        float iterMaxPen = 0.0f;
        for (const RecoveryContact& c : s_contacts)
            iterMaxPen = std::max(iterMaxPen, c.penetration);
        // Report the residual of the latest iteration, not the peak: it is the
        // penetration the actor is left with after correction.
        result.maxPenetration = iterMaxPen;

        s_allContacts.insert(s_allContacts.end(), s_contacts.begin(), s_contacts.end());

        // The fifth pass (iter == kMaxIterations) verifies the final pose
        // after the four permitted corrections without applying another one.
        if (iterMaxPen <= kSlop || iter == kMaxIterations)
            break;

        glm::vec3 correction = solveActorWorldCorrection(
            s_contacts, kSlop,
            static_cast<std::uint32_t>(player.spawnGeneration),
            player.movementSimulationTick,
            nullptr, nullptr, desiredMovement);
        if (!isFiniteVec3(correction))
            break;

        const float len = glm::length(correction);
        if (len < 1e-5f)
            break;
        const float maxCorrection = std::max(
            kMaxCorrection,
            glm::length(desiredMovement) + MOVEMENT_FEATURE_SMOOTHNESS + kSlop);
        if (len > maxCorrection)
            correction *= maxCorrection / len;

        accumulated += correction;
    }

    if (result.budgetExceeded)
    {
        result.correctedPos = player.pos;
        result.remainingMovement = glm::vec3(0.0f);
        return false;
    }

    if (!s_allContacts.empty())
    {
        player.pos += accumulated;
        player.updateModelWorldTransforms();
    }

    if (s_allContacts.empty())
    {
        result.correctedPos = player.pos;
        return false;
    }

    // One manifold for the whole actor.
    s_manifold.clear();
    mergeContactsByNormal(s_allContacts, s_manifold);
    result.seamContactsRemoved +=
        removeTouchingFaceSeams(s_manifold, desiredMovement, contactPolicy);
    const std::vector<ActorCollisionMesh> finalMeshes =
        collectActorCollisionMeshes(player);
    const float lowestZ = desiredLowestZ(finalMeshes);
    result.featureContactsCollapsed +=
        collapseCloseFeatureContacts(s_manifold, desiredMovement, world,
                                     lowestZ, contactPolicy);
    std::vector<RecoveryContact>& manifold = s_manifold;

    // Strongest impact first, so the dominant surface owns the response and any
    // later rate limiting cannot mute it.
    std::sort(manifold.begin(), manifold.end(),
        [](const RecoveryContact& a, const RecoveryContact& b) {
            const float ia = a.penetration + glm::length(a.sweepDelta);
            const float ib = b.penetration + glm::length(b.sweepDelta);
            return ia > ib;
        });

    // Grounding comes from the actor's own geometry: the lowest point of the
    // desired pose. A walkable normal whose contact is near that lowest point is
    // ground; a walkable contact high on the body (a hand on a ledge) is not.
    for (const RecoveryContact& c : manifold)
    {
        ActorWorldContact wc;
        wc.normal = c.normal;
        wc.surfaceNormal = c.surfaceNormal;
        wc.point = c.point;
        wc.impactVelocity = c.sweepDelta;
        wc.penetration = c.penetration;
        wc.timeOfImpact = c.timeOfImpact;
        wc.worldTriangle = c.triangleIndex;
        wc.actorPart = c.label;
        wc.entityId = c.entityId;
        wc.surfaceVelocity = c.surfaceVelocity;
        result.contacts.push_back(wc);

        glm::vec3 responseNormal = manifoldResponseNormal(c);
        const bool nearFeet = c.point.z <= lowestZ + 0.15f;
        // Rounded edge features can produce a strongly sideways response even
        // when the supporting world face is a walkable floor. At the feet,
        // use that face normal for movement response so a block seam does not
        // kick the actor sideways or turn floor contact into a wall.
        // A flat map floor can be wound so its authored face normal points
        // down (surface_normal.z = -1) while the actual support contact points
        // up. Classify walkability from the magnitude of the face normal, but
        // require the contact normal to point up so a ceiling is not support.
        const bool walkableMapFace = c.entityId == 0 &&
            std::fabs(c.surfaceNormal.z) > MAX_WALKABLE_SLOPE_DOT &&
            c.normal.z > 0.0f;
        // At the feet, always use the oriented authored face normal. A rounded
        // floor seam can otherwise return a sideways response normal that
        // reflects a straight dash backward on flat ground.
        const bool walkableFaceResponseOverride = nearFeet && walkableMapFace;
        if (walkableFaceResponseOverride)
        {
            responseNormal = c.surfaceNormal;
            if (responseNormal.z < 0.0f)
                responseNormal = -responseNormal;
        }
        // A rounded edge normal can point upward even when its authored map
        // face is a vertical wall. Grounding must follow the actual map face,
        // or the wall edge becomes a false floor/support contact.
        const bool walkable = c.entityId == 0
            ? walkableMapFace
            : responseNormal.z > MAX_WALKABLE_SLOPE_DOT;
        const bool weaponContact =
            c.label && std::strcmp(c.label, "weapon") == 0;
        // Only numerically flat map floors canonicalize to world-up. Keep an
        // actual slope normal so its response preserves slope-relative momentum.
        const bool walkableGroundResponseFlattened = nearFeet && walkable &&
            responseNormal.z > 0.995f;
        if (walkableGroundResponseFlattened)
            responseNormal = glm::vec3(0.0f, 0.0f, 1.0f);

        // Build and write the per-contact diagnostic JSON ONLY when the
        // collision trace category is actually enabled. Constructing this
        // nlohmann::json unconditionally per contact per fixed tick was a large
        // hidden cost (and flooded events.jsonl with millions of records).
        const bool traceContact = StructuredLogger::instance().shouldLog(
            StructuredCategory::Collision, StructuredLevel::Trace);
        nlohmann::json contactFields;
        if (traceContact)
        {
            contactFields = {
                {"actor_position", vec3Json(player.pos)},
                {"actor_velocity_before", vec3Json(player.vel)},
                {"intended_movement", vec3Json(desiredMovement)},
                {"remaining_movement_before", vec3Json(result.remainingMovement)},
                {"contact_index", static_cast<int>(result.contacts.size() - 1)},
                {"triangle_index", c.triangleIndex},
                {"actor_part", c.label ? c.label : ""},
                {"entity_id", c.entityId},
                {"contact_point", vec3Json(c.point)},
                {"depenetration_normal", vec3Json(c.normal)},
                {"response_normal", vec3Json(responseNormal)},
                {"surface_normal", vec3Json(c.surfaceNormal)},
                {"support_depenetration_normal_reoriented",
                 c.supportDepenetrationNormalReoriented},
                {"sweep_velocity", vec3Json(actorSweepVelocity(c.sweepDelta, dt))},
                {"weapon_contact", c.label && std::strcmp(c.label, "weapon") == 0},
                {"weapon_bounce_mode", c.label && std::strcmp(c.label, "weapon") == 0
                    ? static_cast<int>(player.weaponCollisionDebug->bounceMode) : -1},
                {"weapon_bounce_scale", c.label && std::strcmp(c.label, "weapon") == 0
                    ? player.weaponCollisionDebug->playerBounce : 1.0f},
                {"equipped_weapon_id", player.equippedWeaponId},
                {"aimbody_mode", AimBodyConfig::instance().mode()},
                {"penetration", c.penetration},
                {"time_of_impact", c.timeOfImpact},
                {"walkable", walkable},
                {"near_feet", nearFeet},
                {"walkable_face_response_override", walkableFaceResponseOverride},
                {"walkable_ground_response_flattened",
                 walkableGroundResponseFlattened}
            };
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Trace,
                "collision.contact.before_response", "slope-edge-investigation",
                "fixed-tick actor-triangle contact before velocity response",
                static_cast<uint32_t>(player.movementSimulationTick), contactFields,
                __FILE__, __LINE__, __FUNCTION__);
        }

        player.ground.realWorldContactThisFrame = true;
        player.ground.hasWorldContact = true;
        player.ground.worldContactLostTimer = 0.033f;

        if (walkable && nearFeet)
        {
            result.grounded = true;
            appendPlayerMovementContactForNormal(
                player, true, false, responseNormal, c.point, c.penetration, c.triangleIndex);
        }
        else
        {
            appendPlayerMovementContactForNormal(
                player, false, false, responseNormal, c.point, c.penetration, c.triangleIndex);
        }

        // Triangle geometry is authoritative for contact detection and
        // depenetration. The shared collision config now owns the response:
        // bounce.enabled=false projects inward velocity only; true restores
        // the authoritative limb/weapon rebound and applies it to the root
        // player velocity. Moving-entity support carry is handled separately
        // below from surfaceVelocity; explosions and weapon forces remain
        // separate gameplay impulses.
        const bool dynamicEntity = c.entityId != 0 && c.surfaceMass > 0.0f;
        if (dynamicEntity)
            PhysicalEntitySystem::instance().applyPlayerContactPush(
                c.entityId, player, c.point, responseNormal);
        if (dynamicEntity && CollisionConfig::instance().bounceEnabled())
        {
            constexpr float kPlayerMass = 80.0f;
            const float objectMass = std::max(c.surfaceMass, 0.0001f);
            const glm::vec3 beforeVelocity = player.vel;
            const glm::vec3 beforeImpulse = player.externalImpulse;
            const glm::vec3 incoming = player.vel + player.externalImpulse;
            const float normalSpeed = glm::dot(incoming, responseNormal);
            if (normalSpeed < 0.0f)
            {
                const float restitution = glm::clamp(c.surfaceRestitution, 0.0f, 1.0f);
                const float impulse = -(1.0f + restitution) * normalSpeed /
                    (1.0f / kPlayerMass + 1.0f / objectMass);
                player.vel += responseNormal * (impulse / kPlayerMass);
                logCollisionBounceResponse(player, responseNormal, glm::vec3(0.0f),
                    true, c.penetration, c.label, c.triangleIndex,
                    restitution, beforeVelocity, beforeImpulse,
                    std::abs(normalSpeed), restitution, true);
            }
            else
            {
                projectVelocityAgainstNormal(player, responseNormal);
            }
        }
        else
        {
            float bounceScale = 1.0f;
            if (weaponContact) {
                switch (player.weaponCollisionDebug->bounceMode) {
                case WeaponBounceMode::Custom:
                    bounceScale = player.weaponCollisionDebug->playerBounce;
                    break;
                case WeaponBounceMode::None:
                    bounceScale = 0.0f;
                    break;
                case WeaponBounceMode::InheritActor:
                default:
                    bounceScale = 1.0f;
                    break;
                }
            }
            if (slideOnly)
                projectVelocityAgainstNormal(player, responseNormal);
            else
                respondVelocityAgainstNormal(player, responseNormal,
                                             actorSweepVelocity(c.sweepDelta, dt), true,
                                             c.penetration, c.label, c.triangleIndex,
                                             bounceScale);
        }

        // Sliding: strip the blocked component from the intended move.
        const float vn = glm::dot(result.remainingMovement, responseNormal);
        if (vn < 0.0f)
            result.remainingMovement -= responseNormal * vn;

        if (traceContact)
        {
            nlohmann::json afterFields = contactFields;
            afterFields["actor_position_after"] = vec3Json(player.pos);
            afterFields["actor_velocity_after"] = vec3Json(player.vel);
            afterFields["remaining_movement_after"] = vec3Json(result.remainingMovement);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Trace,
                "collision.contact.after_response", "slope-edge-investigation",
                "fixed-tick actor-triangle contact after velocity response",
                static_cast<uint32_t>(player.movementSimulationTick), afterFields,
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    result.correctedPos = player.pos;
    result.solveMs = std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - solveStart).count();
    // Emit every solve only during an explicit verbose investigation. Normal
    // live evidence gets one representative fixed-tick sample per second, so
    // events.jsonl can prove collision health without becoming collision work.
    const uint32_t collisionTick =
        static_cast<uint32_t>(player.movementSimulationTick);
    const bool verboseCollisionLog = StructuredLogger::instance().shouldLog(
        StructuredCategory::Collision, StructuredLevel::Verbose);
    static thread_local uint32_t sLastCollisionSampleTick = 0;
    const bool boundedCollisionSample =
        StructuredLogger::instance().shouldLog(
            StructuredCategory::Collision, StructuredLevel::Important) &&
        (sLastCollisionSampleTick == 0 ||
         collisionTick - sLastCollisionSampleTick >= 60);
    if (verboseCollisionLog || boundedCollisionSample)
    {
        if (boundedCollisionSample)
            sLastCollisionSampleTick = collisionTick;
        nlohmann::json leadingContacts = nlohmann::json::array();
        constexpr size_t kMaxLoggedContacts = 3;
        for (size_t i = 0; i < manifold.size() && i < kMaxLoggedContacts; ++i)
        {
            const RecoveryContact& contact = manifold[i];
            const glm::vec3 responseNormal = manifoldResponseNormal(contact);
            leadingContacts.push_back({
                {"actor_part", contact.label ? contact.label : ""},
                {"world_triangle", contact.triangleIndex},
                {"entity_id", contact.entityId},
                {"contact_point", vec3Json(contact.point)},
                {"distance_from_player_origin_m",
                 glm::distance(player.pos, contact.point)},
                {"normal", vec3Json(contact.normal)},
                {"surface_normal", vec3Json(contact.surfaceNormal)},
                {"response_normal", vec3Json(responseNormal)},
                {"support_depenetration_normal_reoriented",
                 contact.supportDepenetrationNormalReoriented},
                {"penetration_m", contact.penetration},
                {"time_of_impact", contact.timeOfImpact}
            });
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Collision,
            verboseCollisionLog ? StructuredLevel::Verbose
                                : StructuredLevel::Important,
            "collision.solve.summary", "slope-edge-investigation",
            "actor-triangle solve completed",
            collisionTick,
            {{"position_before", vec3Json(result.startPos)},
             {"position_after", vec3Json(player.pos)},
             {"position_correction", vec3Json(player.pos - result.startPos)},
             {"player_position", vec3Json(player.pos)},
             {"velocity_before", vec3Json(velocityBeforeSolve)},
             {"velocity_after", vec3Json(player.vel)},
             {"desired_movement", vec3Json(desiredMovement)},
             {"remaining_movement", vec3Json(result.remainingMovement)},
             {"contact_count", result.contacts.size()},
             {"leading_contacts", std::move(leadingContacts)},
             {"iterations", result.iterations},
             {"max_penetration", result.maxPenetration},
             {"grounded", result.grounded},
             {"candidates", result.candidates},
             {"large_triangles", result.largeTriangles},
             {"candidate_max_span", result.candidateMaxSpan},
             {"large_candidate_max_span", result.largeCandidateMaxSpan},
             {"query_box", vec3Json(result.queryBoxSize)},
             {"candidate_pairs", gActorNarrowphase.candidatePairs},
             {"triangle_tests", gActorNarrowphase.triangleTests},
             {"rounded_feature_calls", gActorNarrowphase.roundedFeatureCalls},
             {"bvh_leaf_pairs", gActorNarrowphase.bvhLeafPairs},
             {"world_obb_rejected", gActorNarrowphase.worldObbRejected},
             {"oriented_box_rejected", gActorNarrowphase.orientedBoxRejected},
             {"actor_avatar", player.avatarName()},
             {"actor_mesh_count", result.actorMeshCount},
             {"actor_mesh_triangles", result.actorMeshTriangles},
             {"mesh_collect_ms", result.meshCollectMs},
             {"world_tree_ms", result.worldTreeMs},
             {"actor_tree_ms", result.actorTreeMs},
             {"contact_collect_ms", result.contactCollectMs},
             {"triangle_test_budget", 200000},
             {"triangle_test_budget_hit", gActorNarrowphase.triangleTests >= 200000},
             {"solve_ms", result.solveMs}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    commitActorCollisionMeshes(player);
    return true;
}

bool runActorTriangleCollisionStep(
    Player& player,
    const World& world,
    bool& groundedThisFrame,
    float dt,
    bool includeEntities,
    bool slideOnly)
{
    const bool hasEntities = includeEntities &&
        !PhysicalEntitySystem::instance().entities().empty();
    // An empty base mesh is valid when moving/static entities or a streamed
    // collision surface provide the contacts. Only refuse when there is no
    // collision source at all.
    if (world.collision().collisionMesh.triangles.empty() && !hasEntities)
        return false;
    // Without body triangles the solver has no geometry; let the legacy path
    // handle this actor instead of freezing it. A rig-only avatar (e.g. the
    // griever's spike ball) has its geometry in extraParts.
    if (player.geometry().physicalBody.parts.empty() && player.geometry().physicalBody.extraParts.empty())
        return false;
    bool hasBodyTriangles = false;
    for (const PhysicalBodyPart& part : player.geometry().physicalBody.parts)
        if (!part.collider.triangles.empty()) { hasBodyTriangles = true; break; }
    if (!hasBodyTriangles)
        for (const PhysicalBodyPart& part : player.geometry().physicalBody.extraParts)
            if (!part.collider.triangles.empty()) { hasBodyTriangles = true; break; }
    if (!hasBodyTriangles)
        return false;

    const auto stepStart = std::chrono::steady_clock::now();
    const GroundState groundBeforeSolve = player.ground;
    const bool groundedBeforeSolve = groundedThisFrame;
    const glm::vec3 velocityBeforeSolve = player.vel + player.externalImpulse;
    const float speedBeforeSolve = glm::length(velocityBeforeSolve);
    const float horizontalSpeedBeforeSolve =
        glm::length(glm::vec2(velocityBeforeSolve.x, velocityBeforeSolve.y));
    glm::vec3 totalMove = velocityBeforeSolve * dt;
    const glm::vec3 movementStartPosition = player.pos;

    // Initialize the JSON weapon collider before collecting actor meshes.
    // Without this call, weaponCollisionDebug.valid remains false for the
    // first active tick and the render-mesh triangle fallback is mistakenly
    // added to the authoritative actor query, causing large FPS spikes.
    recomputeWeaponCapsule(player);

    // Keep the fallback weapon mesh in sync with the equipped weapon. When the
    // JSON collider is valid, collectActorCollisionMeshes excludes this mesh.
    ensureActorWeaponColliderMeshFromEquipped(player);

    // Apply the desired pose: previous = safe, world = desired.
    player.pos += totalMove;
    player.updateModelWorldTransforms();
    // Rebuild the weapon collider after the pose update. Otherwise the box/
    // triangle path can consume the previous viewmodel transform while the
    // visible weapon is already at the new pose.
    recomputeWeaponCapsule(player);

    ActorTriangleCollisionResult result;
    const std::vector<PhysicalEntity>& entities =
        PhysicalEntitySystem::instance().entities();
    if (!includeEntities)
    {
        player.collision.supportEntityId = 0;
        player.collision.supportVelocity = glm::vec3(0.0f);
    }
    solveActorTriangleCollision(player, world, totalMove, result,
                                includeEntities ? &entities : nullptr, dt,
                                slideOnly);

    if (result.budgetExceeded)
    {
        player.pos = movementStartPosition;
        player.vel = glm::vec3(0.0f);
        player.updateModelWorldTransforms();
        player.ground = groundBeforeSolve;
        groundedThisFrame = groundedBeforeSolve;
        player.collision.supportEntityId = 0;
        player.collision.supportVelocity = glm::vec3(0.0f);

        static auto lastBudgetStopLog = std::chrono::steady_clock::time_point{};
        const auto budgetNow = std::chrono::steady_clock::now();
        if (budgetNow - lastBudgetStopLog >= std::chrono::seconds(1))
        {
            lastBudgetStopLog = budgetNow;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "collision.sweep.budget-stop", "actor-triangle-solver",
                "stopped at the tick start because the complete world sweep exceeded its narrowphase budget",
                static_cast<uint32_t>(player.movementSimulationTick),
                {{"start_position", vec3Json(movementStartPosition)},
                 {"requested_movement", vec3Json(totalMove)},
                 {"triangle_tests", gActorNarrowphase.triangleTests},
                 {"triangle_test_budget", 200000}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return true;
    }

    // The swept solve normally stops at the first contact and preserves
    // tangential movement. If its bounded correction iterations still leave a
    // deep overlap, restore the most recent pose that this same world solver
    // verified clear. The fallback does not zero sideways velocity; contact
    // response above already removes only the component directed into a wall.
    float corePenetration = 0.0f;
    for (const ActorWorldContact& contact : result.contacts)
    {
        if (!contact.actorPart)
        {
            corePenetration = std::max(corePenetration, contact.penetration);
            continue;
        }
        if (std::strcmp(contact.actorPart, "head") == 0 ||
            std::strcmp(contact.actorPart, "torso") == 0)
            corePenetration = std::max(corePenetration, contact.penetration);
    }
    const float rollbackThreshold =
        corePenetration > kLastValidRollbackPenetration
            ? kLastValidRollbackPenetration
            : kLastValidLimbRollbackPenetration;

    if (result.maxPenetration <= kSlop)
    {
        player.lastValidWorldCollisionPosition = player.pos;
        player.hasLastValidWorldCollisionPosition = true;
    }
    else if (result.maxPenetration > rollbackThreshold &&
             player.hasLastValidWorldCollisionPosition)
    {
        const glm::vec3 rejectedPosition = player.pos;
        player.pos = player.lastValidWorldCollisionPosition;
        player.updateModelWorldTransforms();

        static auto lastRollbackLog = std::chrono::steady_clock::time_point{};
        const auto rollbackNow = std::chrono::steady_clock::now();
        if (rollbackNow - lastRollbackLog >= std::chrono::milliseconds(250))
        {
            lastRollbackLog = rollbackNow;
            nlohmann::json contactEvidence = nlohmann::json::array();
            const size_t evidenceCount = std::min<size_t>(4, result.contacts.size());
            for (size_t i = 0; i < evidenceCount; ++i)
            {
                const ActorWorldContact& contact = result.contacts[i];
                contactEvidence.push_back({
                    {"actor_part", contact.actorPart ? contact.actorPart : ""},
                    {"world_triangle", contact.worldTriangle},
                    {"entity_id", contact.entityId},
                    {"contact_point", vec3Json(contact.point)},
                    {"distance_from_player_origin_m",
                     glm::distance(rejectedPosition, contact.point)},
                    {"normal", vec3Json(contact.normal)},
                    {"surface_normal", vec3Json(contact.surfaceNormal)},
                    {"penetration_m", contact.penetration},
                    {"time_of_impact", contact.timeOfImpact},
                    {"part_sweep_delta", vec3Json(contact.impactVelocity)}
                });
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "collision.last_valid.rollback", "actor-triangle-solver",
                "restored last collision-validated position after unresolved overlap",
                static_cast<uint32_t>(player.movementSimulationTick),
                {{"rejected_position", vec3Json(rejectedPosition)},
                 {"restored_position", vec3Json(player.pos)},
                 {"residual_penetration_m", result.maxPenetration},
                 {"core_penetration_m", corePenetration},
                 {"fallback_threshold_m", rollbackThreshold},
                 {"preserved_velocity", vec3Json(player.vel)},
                 {"contact_count", result.contacts.size()},
                 {"leading_contacts", std::move(contactEvidence)}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        // Discard contact-derived state from the rejected pose so it cannot
        // ground the restored actor, carry it on a false support, or push an
        // entity from a collision that did not survive rollback.
        player.ground = groundBeforeSolve;
        groundedThisFrame = groundedBeforeSolve;
        result.grounded = false;
        result.contacts.clear();
        result.anyImpact = false;
    }

    // A grounded actor blocked by a low walkable lip gets one bounded step-up
    // attempt. Full walls remain blocked because the forward clearance probe
    // still sees a non-walkable contact.
    if (!result.stepUpApplied &&
        tryStepUpBlockedActor(player, world, totalMove,
                              movementStartPosition, groundedBeforeSolve,
                              result))
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Collision, StructuredLevel::Important,
            "collision.step_up", "actor-triangle-solver",
            "actor stepped over a blocked low walkable lip",
            static_cast<uint32_t>(player.movementSimulationTick),
            {{"actor", player.username},
             {"equipped_weapon", player.equippedWeaponId},
             {"start_position", vec3Json(movementStartPosition)},
             {"position", vec3Json(player.pos)},
             {"requested_movement", vec3Json(totalMove)},
             {"velocity", vec3Json(player.vel)},
             {"seam_contacts_removed", result.seamContactsRemoved},
             {"feature_contacts_collapsed", result.featureContactsCollapsed}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    if (result.grounded)
        groundedThisFrame = true;
    else if (player.ground.hasWorldContact &&
             std::fabs(totalMove.z) <= kNearGroundVerticalSpeed &&
             std::fabs(player.vel.z) <= kNearGroundVerticalSpeed)
    {
        // Preserve grounded state across tiny rounded-feature/manifold gaps.
        // A jump or down-dash has a larger vertical velocity and will not use
        // this tolerance.
        player.vel.z = 0.0f;
        groundedThisFrame = true;
        player.ground.hasWorldContact = true;
        player.ground.worldContactLostTimer = 0.033f;
    }

    {
        CollisionState& stall = player.collision;
        const uint64_t tick = player.movementSimulationTick;
        const float requestedH =
            glm::length(glm::vec2(totalMove.x, totalMove.y));
        const float achievedH = glm::length(glm::vec2(
            player.pos.x - movementStartPosition.x,
            player.pos.y - movementStartPosition.y));
        const float horizontalSpeed =
            glm::length(glm::vec2(player.vel.x, player.vel.y));
        const bool wantsMove = glm::length(player.inputWishMove) > 0.1f;
        const bool supported = groundedThisFrame || player.ground.onGround;
        if (tick != stall.progressStallLastTick)
        {
            stall.progressStallLastTick = tick;
            if (wantsMove && supported && horizontalSpeed < 0.5f &&
                requestedH > 0.01f && achievedH < 0.002f)
            {
                if (stall.progressStallTicks == 0)
                {
                    stall.progressStallStartTick = tick;
                    stall.progressStallAnchor = movementStartPosition;
                }
                ++stall.progressStallTicks;
            }
            else if (stall.progressStallTicks > 0 &&
                     (achievedH >= 0.002f || !wantsMove || !supported))
            {
                if (stall.progressStallTicks >= 10)
                {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Collision, StructuredLevel::Important,
                        "collision.progress.stall.end", "actor-triangle-solver",
                        "actor resumed horizontal progress after a collision stall",
                        static_cast<uint32_t>(tick),
                        {{"actor", player.username},
                         {"stalled_ticks", stall.progressStallTicks},
                         {"stall_start_tick", stall.progressStallStartTick},
                         {"stall_anchor", vec3Json(stall.progressStallAnchor)},
                         {"position", vec3Json(player.pos)},
                         {"velocity", vec3Json(player.vel)}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                stall.progressStallTicks = 0;
            }
        }

        if (stall.progressStallTicks >= 10 &&
            (stall.progressStallTicks == 10 ||
             tick - stall.progressStallLastLogTick >= 60))
        {
            stall.progressStallLastLogTick = tick;
            nlohmann::json contacts = nlohmann::json::array();
            const size_t contactCount = std::min<size_t>(4, result.contacts.size());
            for (size_t i = 0; i < contactCount; ++i)
            {
                const ActorWorldContact& c = result.contacts[i];
                contacts.push_back({
                    {"actor_part", c.actorPart ? c.actorPart : ""},
                    {"world_triangle", c.worldTriangle},
                    {"entity_id", c.entityId},
                    {"contact_point", vec3Json(c.point)},
                    {"depenetration_normal", vec3Json(c.normal)},
                    {"surface_normal", vec3Json(c.surfaceNormal)},
                    {"impact_velocity", vec3Json(c.impactVelocity)},
                    {"penetration_m", c.penetration},
                    {"time_of_impact", c.timeOfImpact}});
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "collision.progress.stall", "actor-triangle-solver",
                "input held but actor made no horizontal progress",
                static_cast<uint32_t>(tick),
                {{"actor", player.username},
                 {"equipped_weapon", player.equippedWeaponId},
                 {"stalled_ticks", stall.progressStallTicks},
                 {"stall_start_tick", stall.progressStallStartTick},
                 {"stall_anchor", vec3Json(stall.progressStallAnchor)},
                 {"position", vec3Json(player.pos)},
                 {"velocity", vec3Json(player.vel)},
                 {"wish", {player.inputWishMove.x, player.inputWishMove.y}},
                 {"requested_horizontal_m", requestedH},
                 {"achieved_horizontal_m", achievedH},
                 {"grounded", groundedThisFrame},
                 {"contact_count", result.contacts.size()},
                 {"seam_contacts_removed", result.seamContactsRemoved},
                 {"feature_contacts_collapsed", result.featureContactsCollapsed},
                 {"step_up_applied", result.stepUpApplied},
                 {"contacts", std::move(contacts)}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // ── Moving-support carry ──────────────────────────────
    // When the actor is grounded on a moving physical entity, carry it with the
    // entity this tick. When support ends, hand the entity's velocity to the
    // actor so jumping off preserves it instead of silently dropping it.
    uint32_t supportId = 0;
    glm::vec3 supportVelocity(0.0f);
    if (result.grounded)
    {
        for (const ActorWorldContact& c : result.contacts)
        {
            if (c.entityId != 0 && c.normal.z > MAX_WALKABLE_SLOPE_DOT)
            {
                supportId = c.entityId;
                supportVelocity = c.surfaceVelocity;
                break;
            }
        }
    }

    CollisionState& collisionState = player.collision;
    if (hasEntities && collisionState.supportEntityId != 0 && supportId == 0)
        player.vel += collisionState.supportVelocity;

    if (supportId != 0 && glm::dot(supportVelocity, supportVelocity) > 0.0f)
    {
        player.pos += supportVelocity * dt;
        player.updateModelWorldTransforms();
    }

    collisionState.supportEntityId = supportId;
    collisionState.supportVelocity = supportVelocity;

    // Dynamic physical entities receive the actor's horizontal contact impulse
    // after the actor manifold has been solved. This preserves one collision
    // owner while allowing a player to push a crate on the next fixed tick.
    if (hasEntities)
        PhysicalEntitySystem::instance().applyPlayerPush(player, dt);

    // Body-contact spark: same boundary as the legacy body phase, fed by the
    // solver's final contact point. The weapon label does not spawn a body spark.
    if (player.bodySparkTick != player.movementSimulationTick)
    {
        for (const ActorWorldContact& c : result.contacts)
        {
            if (c.actorPart && std::strcmp(c.actorPart, "weapon") == 0)
                continue;
            EffectPart* spawned = EffectPartSystem::instance()
                .spawnBodyContactSpark(player.pos, c.point, player.vel, 0.1f);
            if (spawned)
            {
                player.bodySparkTick = player.movementSimulationTick;
                break;
            }
        }
    }

    // Total collision-frame time for the active actor path: broadphase query +
    // narrowphase/solve + support carry + entity push + spark. Structured only,
    // matching the solve summary, so it is a bounded diagnostic record.
    result.totalMs = std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - stepStart).count();
    if (StructuredLogger::instance().shouldLog(StructuredCategory::Collision,
                                               StructuredLevel::Verbose))
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Collision, StructuredLevel::Verbose,
            "collision.solve.frame", "cylinder-static-broadphase",
            "actor collision frame total (query + solve + post)",
            static_cast<uint32_t>(player.movementSimulationTick),
            {{"query_box", vec3Json(result.queryBoxSize)},
             {"candidates", result.candidates},
             {"large_triangles", result.largeTriangles},
             {"candidate_max_span", result.candidateMaxSpan},
             {"large_candidate_max_span", result.largeCandidateMaxSpan},
             {"triangle_tests", gActorNarrowphase.triangleTests},
             {"actor_mesh_count", result.actorMeshCount},
             {"actor_mesh_triangles", result.actorMeshTriangles},
             {"triangle_test_budget_hit", gActorNarrowphase.triangleTests >= 200000},
             {"solve_ms", result.solveMs},
             {"total_ms", result.totalMs},
             {"grounded", result.grounded},
             {"iterations", result.iterations}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    {
        const float speedAfterSolve =
            glm::length(player.vel + player.externalImpulse);
        const float horizontalSpeedAfterSolve =
            glm::length(glm::vec2(player.vel.x, player.vel.y));
        const bool collapsed = horizontalSpeedBeforeSolve > 1.0f &&
            horizontalSpeedAfterSolve <
                horizontalSpeedBeforeSolve * 0.1f;
        CollisionState& collisionState = player.collision;
        const uint64_t tick = player.movementSimulationTick;
        if (!collapsed)
        {
            collisionState.speedCollapseEpisodeActive = false;
        }
        else if (!collisionState.speedCollapseEpisodeActive ||
                 tick - collisionState.speedCollapseLastLogTick >= 30)
        {
            collisionState.speedCollapseEpisodeActive = true;
            collisionState.speedCollapseLastLogTick = tick;
            nlohmann::json contactEvidence = nlohmann::json::array();
            const size_t evidenceCount =
                std::min<size_t>(4, result.contacts.size());
            for (size_t i = 0; i < evidenceCount; ++i)
            {
                const ActorWorldContact& contact = result.contacts[i];
                contactEvidence.push_back({
                    {"actor_part", contact.actorPart ? contact.actorPart : ""},
                    {"world_triangle", contact.worldTriangle},
                    {"entity_id", contact.entityId},
                    {"contact_point", vec3Json(contact.point)},
                    {"normal", vec3Json(contact.normal)},
                    {"surface_normal", vec3Json(contact.surfaceNormal)},
                    {"penetration_m", contact.penetration},
                    {"impact_velocity", vec3Json(contact.impactVelocity)}});
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "collision.speed_collapse", "actor-triangle-solver",
                "actor speed dropped by more than 90 percent in one fixed tick",
                static_cast<uint32_t>(tick),
                {{"actor", player.username},
                 {"position", vec3Json(player.pos)},
                 {"velocity_before", vec3Json(velocityBeforeSolve)},
                 {"velocity_after", vec3Json(player.vel)},
                 {"speed_before", speedBeforeSolve},
                 {"speed_after", speedAfterSolve},
                 {"horizontal_speed_before", horizontalSpeedBeforeSolve},
                 {"horizontal_speed_after", horizontalSpeedAfterSolve},
                 {"wish", {player.inputWishMove.x, player.inputWishMove.y}},
                 {"grounded_before", groundedBeforeSolve},
                 {"grounded_after", groundedThisFrame},
                 {"freeze", player.freeze.freezeActive},
                 {"seam_contacts_removed", result.seamContactsRemoved},
                 {"feature_contacts_collapsed",
                  result.featureContactsCollapsed},
                 {"step_up_applied", result.stepUpApplied},
                 {"contact_count", result.contacts.size()},
                 {"contacts", std::move(contactEvidence)}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    return true;
}

// ── Deterministic self-test ────────────────────────────────────────

namespace {

void addQuad(World& world, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d)
{
    auto add = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2) {
        glm::vec3 n = glm::cross(p1 - p0, p2 - p0);
        const float len = glm::length(n);
        if (len < 1e-6f)
            return;
        CollisionTriangle t;
        t.a = p0; t.b = p1; t.c = p2; t.normal = n / len;
        world.collision().collisionMesh.triangles.push_back(t);
    };
    add(a, b, c);
    add(a, c, d);
}

World makeFloorWorld()
{
    World w;
    addQuad(w, {-8,-8,0}, {8,-8,0}, {8,8,0}, {-8,8,0});
    buildCollisionChunks(w, nullptr);
    return w;
}

World makeWallWorld()
{
    World w;
    // Plane x = 0.5, normal (-1,0,0).
    addQuad(w, {0.5f,-2,0}, {0.5f,-2,4}, {0.5f,2,4}, {0.5f,2,0});
    buildCollisionChunks(w, nullptr);
    return w;
}

World makeCornerWorld()
{
    World w = makeFloorWorld();
    addQuad(w, {0.5f,-2,0}, {0.5f,-2,4}, {0.5f,2,4}, {0.5f,2,0});
    buildCollisionChunks(w, nullptr);
    return w;
}

void buildBoxTriangles(std::vector<CollisionTriangle>& out,
                       glm::vec3 center, glm::vec3 half);

World makeGiantWallWorld(float x)
{
    World w;
    addQuad(w, {x,-40,0}, {x,-40,80}, {x,40,80}, {x,40,0});  // normal (-1,0,0)
    buildCollisionChunks(w, nullptr);
    return w;
}

World makeCrateWorld()
{
    World w = makeFloorWorld();
    std::vector<CollisionTriangle> box;
    buildBoxTriangles(box, glm::vec3(1.0f, 0.0f, 0.5f), glm::vec3(0.5f, 0.5f, 0.5f));
    w.collision().collisionMesh.triangles.insert(w.collision().collisionMesh.triangles.end(),
                                     box.begin(), box.end());
    buildCollisionChunks(w, nullptr);
    return w;
}

// One rigid box body part attached to the root. Its node-local triangles form a
// box centered at (0,0,halfZ) so the bottom face sits at root z = 0.
void buildBoxTriangles(std::vector<CollisionTriangle>& out,
                       glm::vec3 center, glm::vec3 half)
{
    const glm::vec3 mn = center - half;
    const glm::vec3 mx = center + half;
    const glm::vec3 v[8] = {
        mn,
        {mx.x, mn.y, mn.z},
        {mx.x, mx.y, mn.z},
        {mn.x, mx.y, mn.z},
        {mn.x, mn.y, mx.z},
        {mx.x, mn.y, mx.z},
        {mx.x, mx.y, mx.z},
        {mn.x, mx.y, mx.z},
    };
    const int quads[6][4] = {
        {0,1,2,3}, {4,5,6,7}, {0,1,5,4}, {2,3,7,6}, {1,2,6,5}, {3,0,4,7}
    };
    for (int q = 0; q < 6; ++q) {
        const int* ix = quads[q];
        auto push = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
            glm::vec3 n = glm::cross(b - a, c - a);
            const float len = glm::length(n);
            if (len < 1e-6f) return;
            CollisionTriangle t; t.a=a; t.b=b; t.c=c; t.normal=n/len;
            out.push_back(t);
        };
        push(v[ix[0]], v[ix[1]], v[ix[2]]);
        push(v[ix[0]], v[ix[2]], v[ix[3]]);
    }
}

void setupBoxActor(Player& p, glm::vec3 pos, float halfXY, float halfZ)
{
    p.pos = pos;
    p.yaw = 0.0f;

    PhysicalBodyPart part;
    part.name = "torso";
    part.nodeIndex = 0;
    Collider& col = part.collider;
    col.name = "torso";
    col.localMin = glm::vec3(0.0f, 0.0f, halfZ) - glm::vec3(halfXY, halfXY, halfZ);
    col.localMax = glm::vec3(0.0f, 0.0f, halfZ) + glm::vec3(halfXY, halfXY, halfZ);
    buildBoxTriangles(col.triangles, glm::vec3(0.0f, 0.0f, halfZ),
                      glm::vec3(halfXY, halfXY, halfZ));

    p.geometry().physicalBody.parts.clear();
    p.geometry().physicalBody.parts.push_back(part);
    p.geometry().nodes.resize(1);
    p.geometry().restLocalTransforms.assign(1, glm::mat4(1.0f));
    p.geometry().perfectPoseSkeleton.nodes.resize(1);
    p.geometry().perfectPoseSkeleton.nodes[0].name = "root";
    p.geometry().perfectPoseSkeleton.nodes[0].parent = -1;
    p.geometry().perfectPoseSkeleton.nodes[0].localTransform = glm::mat4(1.0f);
    p.geometry().perfectPoseSkeleton.restLocalTransforms.assign(1, glm::mat4(1.0f));
    p.updateModelWorldTransforms();
}

void setupCenteredBoxActor(Player& p, glm::vec3 center, float halfXY, float halfZ)
{
    setupBoxActor(p, center, halfXY, halfZ);
    PhysicalBodyPart& part = p.geometry().physicalBody.parts[0];
    part.collider.localMin.z -= halfZ;
    part.collider.localMax.z -= halfZ;
    for (CollisionTriangle& tri : part.collider.triangles)
    {
        tri.a.z -= halfZ;
        tri.b.z -= halfZ;
        tri.c.z -= halfZ;
    }
    p.geometry().movementCapsule.radius = halfXY;
    p.geometry().movementCapsule.height = halfZ * 2.0f;
    p.updateModelWorldTransforms();
}

} // namespace

bool actorTriangleSolverSelfTest(std::string* outSummary)
{
    std::string report;
    bool ok = true;
    auto check = [&](bool cond, const char* name) {
        report += cond ? "  PASS: " : "  FAIL: ";
        report += name;
        report += "\n";
        if (!cond) ok = false;
    };

    // 1. Floor rest: the body bottom is pushed out of the floor and grounded.
    {
        World world = makeFloorWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(0.0f, 0.0f, 0.01f), 0.4f, 0.5f);
        const glm::vec3 move(0.0f, 0.0f, -0.05f);
        p.pos += move;
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        const bool hit = solveActorTriangleCollision(p, world, move, r);
        check(hit, "actor triangle solver handles no overlap");
        check(r.grounded, "floor rest is grounded");
        check(r.correctedPos.z > -0.02f, "actor is not left inside the floor");
        check(r.maxPenetration <= MOVEMENT_FEATURE_SMOOTHNESS + 0.01f,
              "floor penetration is within rounded-feature tolerance");
    }

    // 2. High-speed wall: swept contact stops before the wall and preserves
    // tangential momentum (and bounces when configured).
    {
        World world = makeWallWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(-0.5f, 0.0f, -0.5f), 0.4f, 0.5f);
        p.collision.bounceCooldown = 0.0f;
        p.vel = glm::vec3(5.0f, 3.0f, 0.0f);
        const glm::vec3 move(0.8f, 0.0f, 0.0f);
        p.pos += move;
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        const bool hit = solveActorTriangleCollision(p, world, move, r);
        check(hit, "high-speed wall produces a contact");
        check(r.correctedPos.x <= 0.12f, "actor is stopped before the wall");
        check(std::fabs(p.vel.y - 3.0f) < 0.05f, "tangential momentum is preserved");
        check(p.vel.x <= 0.05f, "wall contact removes inward velocity without bounce launch");
        check(glm::length(p.vel) > 0.01f, "collision does not zero velocity");
    }

    // 3. Leaving an old contact: the previous pose only touched the wall, the
    // current pose moved away, so there must be no wall contact.
    {
        World world = makeWallWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(0.1f, 0.0f, -0.5f), 0.4f, 0.5f);   // right face exactly 0.5
        const glm::vec3 move(-0.5f, 0.0f, 0.0f);
        p.pos += move;                                                 // right face -0.1
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, move, r);
        bool wallContact = false;
        for (const ActorWorldContact& c : r.contacts)
            if (std::fabs(c.normal.x) > 0.5f) wallContact = true;
        check(!wallContact, "actor is not glued to an old wall contact");
    }

    // 4. Corner: floor and wall produce two distinct surface normals.
    {
        World world = makeCornerWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(-0.5f, 0.0f, 0.01f), 0.4f, 0.5f);
        const glm::vec3 move(0.8f, 0.0f, -0.05f);
        p.pos += move;
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, move, r);
        bool up = false, side = false;
        for (const ActorWorldContact& c : r.contacts) {
            if (c.normal.z > 0.5f) up = true;
            if (c.normal.x < -0.5f) side = true;
        }
        check(up && side, "corner produces floor and wall contacts at once");
    }

    // 5. Giant wall 30 m away: no contact, no false positive.
    {
        World world = makeGiantWallWorld(30.0f);
        Player p(false);
        setupBoxActor(p, glm::vec3(-0.5f, 0.0f, -0.5f), 0.4f, 0.5f);
        const glm::vec3 move(0.5f, 0.0f, 0.0f);
        p.pos += move;
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, move, r);
        check(r.contacts.empty(), "giant wall 30m away produces no contact");
    }

    // 5b. Long wall hit near its middle: the persistent world tree returns the
    // long triangle only because its own AABB overlaps the actor query, and the
    // exact triangle contact is unchanged.
    {
        World world = makeGiantWallWorld(0.5f);
        Player p(false);
        setupBoxActor(p, glm::vec3(-0.5f, 0.0f, -0.5f), 0.4f, 0.5f);
        const glm::vec3 move(0.8f, 0.0f, 0.0f);
        p.pos += move;
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, move, r);
        bool wallHit = false;
        for (const ActorWorldContact& c : r.contacts)
            if (c.normal.x < -0.5f) wallHit = true;
        check(wallHit, "long wall middle produces a blocking contact");
        check(r.correctedPos.x <= 0.12f, "long wall middle stops the actor");
    }

    // 6. Deeply embedded actor is depenetrated and grounded.
    {
        World world = makeFloorWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(0.0f, 0.0f, -0.5f), 0.4f, 0.5f);  // bottom 0.5 in floor
        const glm::vec3 move(0.0f, 0.0f, 0.0f);
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, move, r);
        check(r.grounded, "deeply embedded actor grounds");
        check(r.correctedPos.z > -0.05f, "deeply embedded actor is depenetrated");
        check(r.correctedPos.z >= -0.05f,
              "embedded penetration is resolved");
    }

    // 7. Crate blocks the actor.
    {
        World world = makeCrateWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(-0.5f, 0.0f, 0.01f), 0.4f, 0.5f);  // right face -0.1
        const glm::vec3 move(1.2f, 0.0f, 0.0f);
        p.pos += move;
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, move, r);
        bool crateHit = false;
        for (const ActorWorldContact& c : r.contacts)
            if (c.normal.x < -0.5f) crateHit = true;
        check(crateHit, "crate produces a blocking contact");
        check(r.correctedPos.x <= 0.15f, "actor stops at the crate");
    }

    // 8. Thin-wall crossing at high speed must not tunnel.
    {
        World world = makeWallWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(-1.0f, 0.0f, -0.5f), 0.4f, 0.5f);
        const glm::vec3 move(3.0f, 0.0f, 0.0f);   // desired pose fully past the wall
        p.pos += move;
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, move, r);
        bool wallHit = false;
        for (const ActorWorldContact& c : r.contacts)
            if (c.normal.x < -0.5f) wallHit = true;
        check(wallHit, "high-speed actor detects a thin wall crossing");
        check(r.correctedPos.x <= 0.15f, "high-speed actor does not tunnel through");
    }

    // 9. Weapon render-mesh triangles collide through the same solver.
    {
        World world = makeWallWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(-3.0f, 0.0f, 2.0f), 0.2f, 0.2f);  // body clear of wall
        p.weaponCollisionState().weaponColliderMesh.clear();
        buildBoxTriangles(p.weaponCollisionState().weaponColliderMesh, glm::vec3(0.0f), glm::vec3(0.1f));
        p.weaponCollisionState().weaponColliderMeshPath = "test-weapon";
        const glm::mat4 wSafe = glm::translate(glm::mat4(1.0f), glm::vec3(0.2f, 0.0f, 0.5f));
        p.weaponCollisionState().weaponModelTransform = wSafe;
        p.weaponCollisionState().previousWeaponModelTransform = wSafe;

        p.pos += glm::vec3(1.0f, 0.0f, 0.0f);
        p.updateModelWorldTransforms();
        p.weaponCollisionState().weaponModelTransform = glm::translate(glm::mat4(1.0f), glm::vec3(1.2f, 0.0f, 0.5f));

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, glm::vec3(1.0f, 0.0f, 0.0f), r);
        bool weaponHit = false;
        for (const ActorWorldContact& c : r.contacts)
            if (c.actorPart && std::strcmp(c.actorPart, "weapon") == 0) weaponHit = true;
        check(weaponHit, "weapon render-mesh triangles produce a contact");
        // Weapon contacts block but must not launch the player (player_bounce 0):
        // the weapon's own sweep velocity is not player velocity.
        check(std::fabs(p.vel.x) < 0.05f,
              "weapon contact does not launch the player");
    }

    // 10. 200 m/s impact: tangential momentum is preserved, but the normal
    // component is projected away instead of reflecting the actor outward.
    {
        World world = makeWallWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(-0.5f, 0.0f, -0.5f), 0.4f, 0.5f);
        p.collision.bounceCooldown = 0.0f;
        p.vel = glm::vec3(200.0f, 120.0f, 0.0f);
        const glm::vec3 move(0.8f, 0.0f, 0.0f);
        p.pos += move;
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, move, r);
        const bool bounceEnabled = CollisionConfig::instance().bounceEnabled();
        check(bounceEnabled ? p.vel.x < -0.05f : std::fabs(p.vel.x) < 0.05f,
              bounceEnabled ? "200 m/s normal momentum rebounds when bounce is enabled"
                            : "200 m/s normal momentum is removed when bounce is disabled");
        check(std::fabs(p.vel.y - 120.0f) < 0.5f, "200 m/s tangential momentum is preserved");
        check(glm::length(p.vel) > 1.0f, "200 m/s impact does not zero velocity");
    }

    // 10a. Flush block seam: a vertical face whose top is at the supported
    // feet height is not a wall. The actor keeps its intended forward motion.
    {
        World world = makeFloorWorld();
        addQuad(world, {0.5f, -2.0f, -1.0f}, {0.5f, -2.0f, 0.0f},
                {0.5f, 2.0f, 0.0f}, {0.5f, 2.0f, -1.0f});
        buildCollisionChunks(world, nullptr);

        Player p(false);
        setupCenteredBoxActor(p, glm::vec3(0.0f, 0.0f, 1.8f), 0.7f, 1.8f);
        const glm::vec3 move(0.3f, 0.0f, 0.0f);
        p.pos += move;
        p.updateModelWorldTransforms();

        ActorTriangleCollisionResult r;
        solveActorTriangleCollision(p, world, move, r);
        bool wallContact = false;
        for (const ActorWorldContact& c : r.contacts)
            if (c.normal.x < -0.5f) wallContact = true;
        check(!wallContact, "flush block seam does not produce a wall contact");
        check(p.pos.x > 0.2f, "flush block seam preserves intended forward motion");
    }

    // 10b. Low step: a centered actor blocked by a 0.2 m walkable lip is
    // lifted over it by the bounded step-up probe.
    {
        World world = makeFloorWorld();
        std::vector<CollisionTriangle> step;
        buildBoxTriangles(step, glm::vec3(0.8f, 0.0f, 0.1f),
                          glm::vec3(0.2f, 2.0f, 0.1f));
        world.collision().collisionMesh.triangles.insert(world.collision().collisionMesh.triangles.end(),
                                             step.begin(), step.end());
        buildCollisionChunks(world, nullptr);

        Player p(false);
        setupCenteredBoxActor(p, glm::vec3(0.55f, 0.0f, 1.8f), 0.7f, 1.8f);
        const glm::vec3 start = p.pos;
        const glm::vec3 move(1.0f / 30.0f, 0.0f, 0.0f);

        ActorTriangleCollisionResult r;
        const bool stepped = tryStepUpBlockedActor(p, world, move, start, true, r);
        check(stepped, "grounded actor steps over a low walkable lip");
        check(r.stepUpApplied, "low walkable lip records a step-up contact");
        check(p.pos.z > 1.95f, "step-up raises the actor above the lip");
        check(p.pos.x > start.x, "step-up preserves forward progress");
    }

    // 11. Active-path wrapper: a falling actor lands and grounds through
    // runActorTriangleCollisionStep, the function the opt-in pipeline calls.
    {
        World world = makeFloorWorld();
        Player p(false);
        setupBoxActor(p, glm::vec3(0.0f, 0.0f, 2.0f), 0.4f, 0.5f);
        p.dash.dashAvailable = true;

        bool grounded = false;
        constexpr float dt = 1.0f / 60.0f;
        for (int i = 0; i < 240 && !grounded; ++i)
        {
            p.vel.z -= 58.0f * dt;   // gravity
            grounded = false;
            runActorTriangleCollisionStep(p, world, grounded, dt);
        }
        check(grounded, "active-path wrapper lands and grounds");
        check(p.pos.z > -0.05f, "active-path wrapper does not sink through the floor");
    }

    if (outSummary)
        *outSummary = report;
    return ok;
}
