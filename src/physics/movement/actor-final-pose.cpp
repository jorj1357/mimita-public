#include "combat/player-weapon-collision-state.h"
#include "entities/player-geometry.h"
#include "physics/collision-constants.h"
#include "physics/movement/actor-final-pose.h"
#include "config/collision-config.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "entities/player.h"
#include "game/spawn-utils.h"
#include "map/map-loader-collision.h"
#include "physics/movement/actor-collision-mesh.h"
#include "physics/movement/physics-collision-shared.h"
#include "physics/movement/physics-collision.h"
#include "physics/ray-utils.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "debug/structured-log.h"
#include "hot-reload/module-host.h"
#include "modules/api/actor-contact-policy-api.h"

#include <nlohmann/json.hpp>

namespace {

mimita_collision_policy::FinalPosePolicyV1 finalPosePolicy()
{
    static thread_local std::uint32_t cachedGeneration = 0;
    static thread_local mimita_collision_policy::FinalPosePolicyV1 cached{};
    const std::uint32_t generation =
        ModuleHost::instance().activeGeneration("chunk-collision");
    if (generation != 0 && generation == cachedGeneration && cached.outGeneration != 0)
        return cached;

    mimita_collision_policy::FinalPosePolicyV1 request{};
    request.version = mimita_collision_policy::ABI_VERSION;
    request.structSize = sizeof(request);
    if (!ModuleHost::instance().collisionFinalPosePolicy(&request) ||
        request.outGeneration == 0) {
        request.maxSolidPushOut = 2.0f;
        request.pushSkin = 0.02f;
        request.contactEpsilon = 0.001f;
        request.clearanceEpsilon = 0.0005f;
        request.maxContainmentIterations = 6;
        request.maxCorrectionPerIteration = 1.0f;
        request.maxTotalCorrection = 3.0f;
        request.outGeneration = 0;
    }
    cached = request;
    cachedGeneration = generation;
    return cached;
}

} // namespace

bool pointInsideSolidId(const World& world, const glm::vec3& point,
                        std::uint32_t solidId)
{
    if (solidId == 0 || solidId == kRemovedCollisionSolidId)
        return false;
    const auto& mesh = world.collision().collisionMesh;
    auto interior = mesh.solidInteriorSolid.find(solidId);
    if (interior != mesh.solidInteriorSolid.end() && !interior->second)
        return false;
    const glm::vec3 direction =
        glm::normalize(glm::vec3(1.0f, 0.3713907f, 0.193f));
    int hits = 0;
    // Querying the solid's AABB through the persistent collision tree avoids a
    // full-mesh scan for every containment test (the dominant NPC recovery
    // stall). Candidates are still filtered to the requested solid id.
    auto boundsIt = mesh.solidBounds.find(solidId);
    if (boundsIt != mesh.solidBounds.end()) {
        static thread_local std::vector<int> candidates;
        candidates.clear();
        appendChunkTrianglesForAABB(world, boundsIt->second, 0.0f, candidates,
                                    "pointInsideSolidId");
        for (int candidate : candidates) {
            const std::size_t i = static_cast<std::size_t>(candidate);
            if (i >= mesh.triangles.size() || mesh.solidIds[i] != solidId)
                continue;
            float distance = 0.0f;
            if (rayTriangle(point, direction, mesh.triangles[i], distance) &&
                distance > 1.0e-4f)
                ++hits;
        }
    } else {
        for (std::size_t i = 0; i < mesh.triangles.size(); ++i) {
            if (mesh.solidIds[i] != solidId)
                continue;
            float distance = 0.0f;
            if (rayTriangle(point, direction, mesh.triangles[i], distance) &&
                distance > 1.0e-4f)
                ++hits;
        }
    }
    return (hits % 2) != 0;
}

namespace {

void collectContainingSolidCandidates(const World& world,
                                      const glm::vec3& point,
                                      std::vector<std::uint32_t>& out)
{
    const auto& mesh = world.collision().collisionMesh;
    out.clear();
    if (!mesh.solidBounds.empty()) {
        for (const auto& entry : mesh.solidBounds) {
            if (entry.first == 0 || entry.first == kRemovedCollisionSolidId)
                continue;
            auto interior = mesh.solidInteriorSolid.find(entry.first);
            if (interior != mesh.solidInteriorSolid.end() && !interior->second)
                continue;
            const AABB& bounds = entry.second;
            if (glm::any(glm::lessThan(point, bounds.min)) ||
                glm::any(glm::greaterThan(point, bounds.max)))
                continue;
            out.push_back(entry.first);
        }
        return;
    }
    for (std::size_t i = 0; i < mesh.triangles.size(); ++i) {
        const std::uint32_t id = mesh.solidIds[i];
        if (id == 0 || id == kRemovedCollisionSolidId)
            continue;
        const CollisionTriangle& tri = mesh.triangles[i];
        const glm::vec3 mn = glm::min(glm::min(tri.a, tri.b), tri.c);
        const glm::vec3 mx = glm::max(glm::max(tri.a, tri.b), tri.c);
        if (glm::any(glm::lessThan(point, mn)) ||
            glm::any(glm::greaterThan(point, mx)))
            continue;
        if (std::find(out.begin(), out.end(), id) == out.end())
            out.push_back(id);
    }
}

} // namespace

bool actorRootInsideClosedSolid(const World& world, const glm::vec3& point)
{
    const auto& mesh = world.collision().collisionMesh;
    if (mesh.triangles.empty() || mesh.solidIds.size() != mesh.triangles.size())
        return false;
    static thread_local std::vector<std::uint32_t> candidates;
    collectContainingSolidCandidates(world, point, candidates);
    std::sort(candidates.begin(), candidates.end(),
        [&mesh](std::uint32_t a, std::uint32_t b) {
            const auto ia = mesh.solidBounds.find(a);
            const auto ib = mesh.solidBounds.find(b);
            const glm::vec3 sa = ia != mesh.solidBounds.end()
                ? ia->second.max - ia->second.min : glm::vec3(0.0f);
            const glm::vec3 sb = ib != mesh.solidBounds.end()
                ? ib->second.max - ib->second.min : glm::vec3(0.0f);
            return sa.x * sa.y * sa.z < sb.x * sb.y * sb.z;
        });
    for (std::uint32_t id : candidates)
        if (pointInsideSolidId(world, point, id))
            return true;
    return false;
}

bool findSolidPushOut(const World& world, const glm::vec3& point,
                      float standoff, glm::vec3& outDelta,
                      std::uint32_t& outSolidId)
{
    const auto& mesh = world.collision().collisionMesh;
    if (mesh.triangles.empty() || mesh.solidIds.size() != mesh.triangles.size())
        return false;
    static thread_local std::vector<std::uint32_t> candidates;
    collectContainingSolidCandidates(world, point, candidates);

    const mimita_collision_policy::FinalPosePolicyV1 limits = finalPosePolicy();
    float bestPush = limits.maxSolidPushOut;
    glm::vec3 bestDelta(0.0f);
    std::uint32_t bestSolid = 0;
    for (std::uint32_t id : candidates) {
        if (!pointInsideSolidId(world, point, id))
            continue;
        glm::vec3 center(0.0f);
        auto boundsIt = mesh.solidBounds.find(id);
        if (boundsIt != mesh.solidBounds.end())
            center = (boundsIt->second.min + boundsIt->second.max) * 0.5f;
        for (std::size_t i = 0; i < mesh.triangles.size(); ++i) {
            if (mesh.solidIds[i] != id)
                continue;
            const CollisionTriangle& tri = mesh.triangles[i];
            glm::vec3 normal = tri.normal;
            const float length = glm::length(normal);
            if (length < 1.0e-5f)
                continue;
            normal /= length;
            if (boundsIt != mesh.solidBounds.end() &&
                glm::dot(normal, tri.a - center) < 0.0f)
                normal = -normal;
            const float signedDistance = glm::dot(point - tri.a, normal);
            if (signedDistance >= 0.0f)
                continue;
            const float push = -signedDistance + std::max(standoff, limits.pushSkin);
            if (push < bestPush) {
                bestPush = push;
                bestDelta = normal * push;
                bestSolid = id;
            }
        }
    }
    if (bestSolid == 0)
        return false;
    outDelta = bestDelta;
    outSolidId = bestSolid;
    return true;
}

namespace {

struct PoseSample
{
    std::vector<RecoveryContact> contacts;
    float maxPenetration = 0.0f;
    bool budgetExceeded = false;
};

PoseSample sampleFinalPose(Player& actor, const World& world, float standoff)
{
    PoseSample sample;
    if (world.collision().collisionMesh.triangles.empty())
        return sample;

    std::vector<ActorCollisionMesh> meshes = collectActorCollisionMeshes(actor);
    if (meshes.empty())
        return sample;
    for (ActorCollisionMesh& mesh : meshes)
        mesh.previousTransform = mesh.desiredTransform;

    const AABB bounds = makeSweptActorMeshAABB(meshes, glm::vec3(0.0f));
    if (bounds.min.x > bounds.max.x)
        return sample;

    static thread_local std::vector<int> candidates;
    candidates.clear();
    appendChunkTrianglesForAABB(world, bounds,
                                standoff + MOVEMENT_FEATURE_SMOOTHNESS,
                                candidates, "actorFinalPose");
    if (candidates.empty())
        return sample;

    gActorNarrowphase = ActorNarrowphaseStats{};
    collectActorMeshContactsInto(world, meshes, candidates, actor.pos,
                                 sample.contacts, true, standoff,
                                 nullptr, false, MOVEMENT_FEATURE_SMOOTHNESS);
    sample.budgetExceeded = gActorNarrowphase.budgetExceeded;

    const std::vector<BodyWeaponSphere> weaponSpheres =
        collectBodyWeaponSpheres(actor, false);
    if (!weaponSpheres.empty())
    {
        std::vector<RecoveryContact> weaponContacts =
            collectBodyWeaponContacts(actor, world, weaponSpheres);
        sample.contacts.insert(sample.contacts.end(), weaponContacts.begin(),
                               weaponContacts.end());
    }

    for (const RecoveryContact& contact : sample.contacts)
    {
        if (contact.entityId != 0)
            continue;
        sample.maxPenetration = std::max(sample.maxPenetration,
                                         contact.penetration);
    }
    return sample;
}

void copyContacts(const std::vector<RecoveryContact>& source,
                  ActorFinalPoseResult& result,
                  const World& world)
{
    result.contacts.clear();
    result.contacts.reserve(4);
    for (const RecoveryContact& contact : source)
    {
        if (contact.entityId != 0)
            continue;
        ActorFinalPoseContact copy;
        copy.actorPart = contact.label ? contact.label : "";
        copy.point = contact.point;
        copy.normal = contact.normal;
        copy.surfaceNormal = contact.surfaceNormal;
        copy.penetration = contact.penetration;
        copy.worldTriangle = contact.triangleIndex;
        copy.solidId = contact.triangleIndex >= 0 &&
            static_cast<size_t>(contact.triangleIndex) < world.collision().collisionMesh.solidIds.size()
                ? world.collision().collisionMesh.solidIds[static_cast<size_t>(contact.triangleIndex)]
                : 0u;
        if (contact.triangleIndex >= 0)
        {
            const CollisionTriangleOwnerInfo owner =
                world.collision().collisionMesh.ownerInfoForTriangle(
                    static_cast<size_t>(contact.triangleIndex));
            copy.ownerKind = owner.kind;
            copy.ownerStableId = owner.stableId;
            copy.ownerName = owner.name;
            copy.ownerSource = owner.source;
        }
        result.contacts.push_back(copy);
        if (result.contacts.size() >= 4)
            break;
    }
}

glm::vec3 deepestNormal(const PoseSample& sample)
{
    const RecoveryContact* deepest = nullptr;
    for (const RecoveryContact& contact : sample.contacts)
    {
        if (contact.entityId != 0)
            continue;
        if (!deepest || contact.penetration > deepest->penetration)
            deepest = &contact;
    }
    if (!deepest)
        return glm::vec3(0.0f);
    glm::vec3 normal = deepest->normal;
    if (glm::dot(normal, normal) < 0.5f)
        normal = deepest->surfaceNormal;
    const float length = glm::length(normal);
    if (length < 1e-5f)
        return glm::vec3(0.0f);
    return normal / length;
}

void translateRoot(Player& actor, const glm::vec3& delta)
{
    actor.pos += delta;
    if (!actor.weaponCollisionState().weaponColliderMesh.empty())
        actor.weaponCollisionState().weaponModelTransform =
            glm::translate(glm::mat4(1.0f), delta) * actor.weaponCollisionState().weaponModelTransform;
    actor.updateModelWorldTransforms();
}

void acceptClearPose(Player& actor, ActorFinalPoseState& state)
{
    state.hasClearPose = true;
    state.clearPosition = actor.pos;
    state.clearYaw = actor.yaw;
    state.clearOnGround = actor.ground.hasWorldContact ||
                          actor.ground.realWorldContactThisFrame;
    state.clearTick = actor.movementSimulationTick;
}

bool validateAt(Player& actor, const World& world, const glm::vec3& position,
                float standoff, PoseSample& sample)
{
    const glm::vec3 before = actor.pos;
    translateRoot(actor, position - before);
    sample = sampleFinalPose(actor, world, standoff);
    const bool clear = !actorRootInsideClosedSolid(world, position) &&
        !sample.budgetExceeded &&
        sample.maxPenetration <=
            std::max(standoff, finalPosePolicy().clearanceEpsilon) + 0.01f;
    if (!clear)
        translateRoot(actor, before - actor.pos);
    return clear;
}

void restoreRoot(Player& actor, const glm::vec3& position, float yaw,
                 bool onGround)
{
    translateRoot(actor, position - actor.pos);
    actor.yaw = yaw;
    actor.vel = glm::vec3(0.0f);
    actor.externalImpulse = glm::vec3(0.0f);
    actor.ground.onGround = onGround;
    actor.ground.wasOnGround = onGround;
    actor.ground.hasWorldContact = onGround;
    actor.ground.realWorldContactThisFrame = onGround;
    actor.updateModelWorldTransforms();
}

bool findBoundedSafePoint(Player& actor, const World& world,
                          const ActorFinalPoseState& state, float standoff,
                          glm::vec3& outPosition, PoseSample& outSample)
{
    const glm::vec3 base = state.hasClearPose ? state.clearPosition : actor.pos;
    constexpr float kRings[] = {0.0f, 0.5f, 1.0f, 2.0f};
    // A safe point is a nearby standing correction, not a ladder to a roof.
    // Larger lifts made wall overlaps teleport actors 8-12 m upward and then
    // reset repeatedly. If the nearby search fails, use last-clear/respawn.
    constexpr float kLifts[] = {0.0f, 0.25f, 0.5f, 1.0f, 2.0f};
    constexpr int kMaxSafePointCandidates = 24;
    constexpr auto kMaxSafePointTime = std::chrono::milliseconds(2);
    const auto safePointStarted = std::chrono::steady_clock::now();
    int testedCandidates = 0;
    for (float ring : kRings)
    {
        for (int direction = 0; direction < 8; ++direction)
        {
            if (ring <= 0.0f && direction > 0)
                break;
            const float angle = static_cast<float>(direction) *
                glm::two_pi<float>() / 8.0f;
            const glm::vec3 horizontal(std::cos(angle) * ring,
                                       std::sin(angle) * ring, 0.0f);
            for (float lift : kLifts)
            {
                if (testedCandidates >= kMaxSafePointCandidates ||
                    std::chrono::steady_clock::now() - safePointStarted >
                        kMaxSafePointTime)
                    return false;
                ++testedCandidates;
                const glm::vec3 candidate = base + horizontal +
                    glm::vec3(0.0f, 0.0f, lift);
                if (actorRootInsideClosedSolid(world, candidate))
                    continue;
                if (!validateAt(actor, world, candidate, standoff, outSample))
                {
                    if (outSample.budgetExceeded)
                        return false;
                    continue;
                }
                bool hasSupport = false;
                for (const RecoveryContact& contact : outSample.contacts)
                {
                    if (contact.entityId == 0 && contact.surfaceNormal.z > 0.8f)
                    {
                        hasSupport = true;
                        break;
                    }
                }
                // A clear point floating in the air is not a safe standing
                // point. Without this, a wall overlap could repeatedly lift an
                // NPC 2 m upward instead of resolving or respawning it.
                if (hasSupport)
                {
                    outPosition = candidate;
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace

bool pushActorRootOutOfSolid(Player& actor, const World& world,
                             float standoff, glm::vec3* outCorrection,
                             uint32_t* outSolidId)
{
    glm::vec3 pushDelta(0.0f);
    uint32_t solidId = 0;
    if (!findSolidPushOut(world, actor.pos, standoff, pushDelta, solidId))
        return false;
    translateRoot(actor, pushDelta);
    if (outCorrection) *outCorrection = pushDelta;
    if (outSolidId) *outSolidId = solidId;
    return true;
}

bool containActorFinalPose(Player& actor,
                           const World& world,
                           ActorFinalPoseState& state,
                           ActorFinalPoseResult& result,
                           float standoff,
                           const char* stage)
{
    result = ActorFinalPoseResult{};
    result.stage = stage ? stage : "final";
    result.partCount = static_cast<int>(actor.geometry().physicalBody.parts.size());
    result.extraPartCount =
        static_cast<int>(actor.geometry().physicalBody.extraParts.size());

    // Arcade mode's collision contract is root capsule versus static world.
    // Letting animated body/weapon meshes translate the root here reintroduces
    // pose-driven snapping after the capsule movement solve has completed.
    if (CollisionConfig::instance().arcadeCollision())
    {
        result.skipReason = "arcade_capsule_world_owner";
        acceptClearPose(actor, state);
        static thread_local auto sLastArcadePoseSkip =
            std::chrono::steady_clock::time_point{};
        const auto now = std::chrono::steady_clock::now();
        if (now - sLastArcadePoseSkip >= std::chrono::seconds(1))
        {
            sLastArcadePoseSkip = now;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "collision.arcade_pose_skipped", actor.username,
                "animated body and weapon pose cannot translate Arcade actor root",
                static_cast<uint32_t>(actor.movementSimulationTick),
                nlohmann::json{
                    {"stage", result.stage},
                    {"skip_reason", result.skipReason},
                    {"world_shape", "root_capsule"},
                    {"root_translation", false},
                    {"position", {actor.pos.x, actor.pos.y, actor.pos.z}},
                    {"body_part_count", result.partCount},
                    {"extra_part_count", result.extraPartCount}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return true;
    }

    const mimita_collision_policy::FinalPosePolicyV1 limits = finalPosePolicy();
    standoff = std::max(standoff, 0.0f);
    if (world.collision().collisionMesh.triangles.empty())
    {
        result.skipReason = "no_world";
        acceptClearPose(actor, state);
        return true;
    }
    if (actor.geometry().physicalBody.parts.empty() &&
        actor.geometry().physicalBody.extraParts.empty())
    {
        result.skipReason = "no_parts";
        acceptClearPose(actor, state);
        return true;
    }

    PoseSample sample = sampleFinalPose(actor, world, standoff);
    const bool rootInsideClosedSolid =
        actorRootInsideClosedSolid(world, actor.pos);
    result.rootInsideClosedSolid = rootInsideClosedSolid;
    const float clearTolerance =
        std::max(standoff, limits.clearanceEpsilon) + 0.01f;
    result.initialPenetration = sample.maxPenetration;
    result.finalPenetration = sample.maxPenetration;
    result.budgetExceeded = sample.budgetExceeded;
    copyContacts(sample.contacts, result, world);
    if (!rootInsideClosedSolid && !sample.budgetExceeded &&
        sample.maxPenetration <= clearTolerance)
    {
        acceptClearPose(actor, state);
        return true;
    }

    // A root fully inside a closed solid may have no surface contact at all.
    // Push it out through the nearest enclosing face first; contacts, last
    // clear, safe point, and respawn remain the ordered fallbacks.
    if (rootInsideClosedSolid)
    {
        glm::vec3 pushDelta(0.0f);
        std::uint32_t pushSolid = 0;
        if (findSolidPushOut(world, actor.pos, standoff, pushDelta, pushSolid))
        {
            translateRoot(actor, pushDelta);
            result.pushedOut = true;
            result.pushSolidId = pushSolid;
            result.pushCorrection = pushDelta;
            result.corrected = true;
            result.correction += pushDelta;
            sample = sampleFinalPose(actor, world, standoff);
            result.finalPenetration = sample.maxPenetration;
            result.budgetExceeded = result.budgetExceeded || sample.budgetExceeded;
            copyContacts(sample.contacts, result, world);
            if (!sample.budgetExceeded &&
                !actorRootInsideClosedSolid(world, actor.pos) &&
                sample.maxPenetration <= clearTolerance)
            {
                result.clear = true;
                acceptClearPose(actor, state);
                return true;
            }
        }
    }

    glm::vec3 totalCorrection(0.0f);
    float previousPenetration = sample.maxPenetration;
    for (int iteration = 0; iteration < limits.maxContainmentIterations; ++iteration)
    {
        const glm::vec3 normal = deepestNormal(sample);
        if (glm::dot(normal, normal) < 0.5f)
            break;

        // Move only the excess beyond the allowed standoff. Adding the full
        // standoff every tick makes a grounded actor drift upward forever
        // because ordinary floor skin contact is re-detected each tick.
        glm::vec3 correction =
            normal * (sample.maxPenetration - clearTolerance + limits.clearanceEpsilon);
        const float correctionLength = glm::length(correction);
        if (correctionLength > limits.maxCorrectionPerIteration)
            correction *= limits.maxCorrectionPerIteration / correctionLength;
        if (correctionLength < limits.contactEpsilon)
            break;

        result.iterations = iteration + 1;
        result.corrected = true;
        translateRoot(actor, correction);
        totalCorrection += correction;
        result.correction = totalCorrection;

        sample = sampleFinalPose(actor, world, standoff);
        result.finalPenetration = sample.maxPenetration;
        result.budgetExceeded = result.budgetExceeded ||
            sample.budgetExceeded;
        copyContacts(sample.contacts, result, world);
        if (!sample.budgetExceeded &&
            !actorRootInsideClosedSolid(world, actor.pos) &&
            sample.maxPenetration <= clearTolerance)
        {
            result.clear = true;
            acceptClearPose(actor, state);
            return true;
        }
        if (sample.maxPenetration >= previousPenetration - limits.contactEpsilon)
            break;
        if (sample.budgetExceeded)
            break;
        if (glm::length(totalCorrection) >= limits.maxTotalCorrection)
            break;
        previousPenetration = sample.maxPenetration;
    }

    result.clear = false;
    if (state.hasClearPose)
    {
        PoseSample restoredSample;
        if (validateAt(actor, world, state.clearPosition, standoff,
                       restoredSample))
        {
            restoreRoot(actor, state.clearPosition, state.clearYaw,
                        state.clearOnGround);
            result.restored = true;
            result.resetReason = "last_clear";
            result.finalPenetration = restoredSample.maxPenetration;
            return false;
        }
        result.budgetExceeded = result.budgetExceeded ||
            restoredSample.budgetExceeded;
    }

    PoseSample safeSample;
    glm::vec3 safePoint{0.0f};
    if (findBoundedSafePoint(actor, world, state, standoff, safePoint,
                             safeSample))
    {
        restoreRoot(actor, safePoint, actor.yaw, false);
        result.usedSafePoint = true;
        result.resetReason = "safe_point";
        result.finalPenetration = safeSample.maxPenetration;
        acceptClearPose(actor, state);
        return false;
    }
    result.budgetExceeded = result.budgetExceeded || safeSample.budgetExceeded;

    if (state.hasClearPose)
        restoreRoot(actor, state.clearPosition, state.clearYaw,
                    state.clearOnGround);
    result.failed = true;
    result.resetReason = "no_valid_pose";
    return false;
}

namespace {

void addQuad(World& world, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d)
{
    auto add = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2) {
        glm::vec3 n = glm::cross(p1 - p0, p2 - p0);
        const float length = glm::length(n);
        if (length < 1e-6f)
            return;
        CollisionTriangle triangle;
        triangle.a = p0;
        triangle.b = p1;
        triangle.c = p2;
        triangle.normal = n / length;
        world.collision().collisionMesh.triangles.push_back(triangle);
    };
    add(a, b, c);
    add(a, c, d);
}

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
        {0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4},
        {2, 3, 7, 6}, {1, 2, 6, 5}, {3, 0, 4, 7}
    };
    for (const auto& quad : quads)
    {
        auto push = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
            glm::vec3 n = glm::cross(b - a, c - a);
            const float length = glm::length(n);
            if (length < 1e-6f)
                return;
            CollisionTriangle triangle;
            triangle.a = a;
            triangle.b = b;
            triangle.c = c;
            triangle.normal = n / length;
            out.push_back(triangle);
        };
        push(v[quad[0]], v[quad[1]], v[quad[2]]);
        push(v[quad[0]], v[quad[2]], v[quad[3]]);
    }
}

void setupBoxActor(Player& actor, glm::vec3 center, float halfXY)
{
    actor.pos = center;
    actor.yaw = 0.0f;

    PhysicalBodyPart part;
    part.name = "torso";
    part.nodeIndex = 0;
    part.collider.name = "torso";
    part.collider.localMin = glm::vec3(-halfXY, -halfXY, -halfXY);
    part.collider.localMax = glm::vec3(halfXY, halfXY, halfXY);
    buildBoxTriangles(part.collider.triangles, glm::vec3(0.0f),
                      glm::vec3(halfXY));
    actor.geometry().physicalBody.parts.clear();
    actor.geometry().physicalBody.parts.push_back(part);
    actor.geometry().nodes.resize(1);
    actor.geometry().restLocalTransforms.assign(1, glm::mat4(1.0f));
    actor.geometry().perfectPoseSkeleton.nodes.resize(1);
    actor.geometry().perfectPoseSkeleton.nodes[0].name = "root";
    actor.geometry().perfectPoseSkeleton.nodes[0].parent = -1;
    actor.geometry().perfectPoseSkeleton.nodes[0].localTransform = glm::mat4(1.0f);
    actor.geometry().perfectPoseSkeleton.restLocalTransforms.assign(1, glm::mat4(1.0f));
    actor.updateModelWorldTransforms();
}

} // namespace

bool actorFinalPoseSelfTest(std::string* outSummary)
{
    std::string report;
    bool ok = true;
    auto check = [&](bool condition, const char* name) {
        report += condition ? "  PASS: " : "  FAIL: ";
        report += name;
        report += "\n";
        if (!condition)
            ok = false;
    };

    {
        World world;
        addQuad(world, {-8, -8, 0}, {8, -8, 0}, {8, 8, 0}, {-8, 8, 0});
        addQuad(world, {0.5f, -2, 0}, {0.5f, -2, 4}, {0.5f, 2, 4},
                {0.5f, 2, 0});
        buildCollisionChunks(world, nullptr);

        Player actor(false);
        setupBoxActor(actor, glm::vec3(0.4f, 0.0f, 3.0f), 0.4f);
        ActorFinalPoseState state;
        ActorFinalPoseResult result;
        const bool contained =
            containActorFinalPose(actor, world, state, result, 0.02f);
        check(contained, "final pose is contained");
        check(result.corrected, "final pose records a root correction");
        check(actor.pos.x <= 0.131f,
              "final pose root is moved within standoff of the wall");
        check(result.finalPenetration <= 0.031f,
              "final pose residual penetration is within standoff");
    }

    {
        World world;
        addQuad(world, {-8, -8, 0}, {8, -8, 0}, {8, 8, 0}, {-8, 8, 0});
        addQuad(world, {0.5f, -2, 0}, {0.5f, -2, 4}, {0.5f, 2, 4},
                {0.5f, 2, 0});
        buildCollisionChunks(world, nullptr);

        Player actor(false);
        setupBoxActor(actor, glm::vec3(0.4f, 0.0f, 3.0f), 0.4f);
        actor.geometry().physicalBody.extraParts = std::move(actor.geometry().physicalBody.parts);
        actor.geometry().physicalBody.parts.clear();
        ActorFinalPoseState state;
        ActorFinalPoseResult result;
        const bool contained =
            containActorFinalPose(actor, world, state, result, 0.02f);
        check(contained, "extra-only final pose is contained");
        check(result.corrected,
              "extra-only final pose records a root correction");
        check(actor.pos.x <= 0.131f,
              "extra-only final pose root is moved within standoff of the wall");
    }

    {
        World world;
        addQuad(world, {-8, -8, 0}, {8, -8, 0}, {8, 8, 0}, {-8, 8, 0});
        buildCollisionChunks(world, nullptr);

        Player actor(false);
        setupBoxActor(actor, glm::vec3(0.0f, 0.0f, 3.0f), 0.4f);
        ActorFinalPoseState state;
        ActorFinalPoseResult result;
        check(containActorFinalPose(actor, world, state, result),
              "clear final pose is accepted");
        check(state.hasClearPose, "clear final pose is remembered");
        check(result.contacts.empty(), "clear final pose reports no contact");
    }

    if (outSummary)
        *outSummary = report;
    return ok;
}
