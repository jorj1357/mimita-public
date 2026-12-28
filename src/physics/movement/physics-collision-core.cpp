// 07 21 2026, 17 25
/* purpose
* Implements core shared helpers for Player collision recovery and contact response.
* Emits neutral movement contact facts while preserving existing collision projection behavior.
* Keeps local GLB/block collision files using one contact adapter.
* Does NOT own movement reset formulas, network packets, rendering, audio, or damage.
* Does NOT change projectile authority, weapon firing, server reconciliation, or input polling.
* Does NOT replace specialized GLB, block, body, or safety collision passes.
*/

#include "physics/movement/collision-movement-contact.h"
#include "physics/collision-tuning.h"
#include "physics/collision-primitives.h"
#include "physics/collision-sweep-hit.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>
#include <cmath>
#include <limits>
#include <string>
#include <glm/glm.hpp>

#include "world/world.h"
#include "world/world-collision.h"
#include "entities/player.h"
#include "physics/movement/player-movement-state.h"
#include "../../config.h"
#include "debug/debug-log.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"
#include "config/player-settings.h"
#include "physics/movement/physics-collision.h"
#include "physics/movement/physics-collision-shared.h"
#include "physics/movement/movement-step.h"
#include "hot-reload/module-host.h"
#include "modules/api/actor-contact-policy-api.h"
#include "game/resident-state-module.h"

#define PHYS_LOG(...) Debug::logThrottled(Debug::Category::Collision, "physics-collision", DebugConfig::PRINT_INTERVAL, __VA_ARGS__)
#define LOG_COLLISION(K, ...) Debug::logThrottled(Debug::Category::Collision, K, 0.25f, __VA_ARGS__)

void recoverInvalidPlayerCollisionState(Player& p, const glm::vec3& frameStart, const char* phase)
{
    if (isFiniteVec3(p.pos) && isFiniteVec3(p.vel) && isFiniteVec3(p.externalImpulse))
        return;

    glm::vec3 recovery = isFiniteVec3(frameStart) ? frameStart : p.respawnPosition;
    if (!isFiniteVec3(recovery))
        recovery = glm::vec3(0.0f);

    Debug::log(Debug::Category::Collision,
        "[COLLISION RECOVER] invalid state phase=%s pos=(%.3f %.3f %.3f) vel=(%.3f %.3f %.3f) external=(%.3f %.3f %.3f)\n",
        phase ? phase : "unknown",
        p.pos.x, p.pos.y, p.pos.z,
        p.vel.x, p.vel.y, p.vel.z,
        p.externalImpulse.x, p.externalImpulse.y, p.externalImpulse.z);

    p.pos = recovery;
    p.vel = glm::vec3(0.0f);
    p.externalImpulse = glm::vec3(0.0f);
    p.syncLegacyStateToLayers();
    p.updateModelWorldTransforms();
}

static uint32_t movementSurfaceIdFromTriangle(int triangleIndex)
{
    return triangleIndex >= 0 ? static_cast<uint32_t>(triangleIndex + 1) : 0;
}

MovementSubshape movementSubshapeFromLabel(const char* label)
{
    if (!label || !*label)
        return MovementSubshape::Unknown;

    if (std::strcmp(label, "head") == 0)     return MovementSubshape::Head;
    if (std::strcmp(label, "torso") == 0)    return MovementSubshape::Torso;
    if (std::strcmp(label, "leftArm") == 0)  return MovementSubshape::LeftArm;
    if (std::strcmp(label, "rightArm") == 0) return MovementSubshape::RightArm;
    if (std::strcmp(label, "leftLeg") == 0)  return MovementSubshape::LeftLeg;
    if (std::strcmp(label, "rightLeg") == 0) return MovementSubshape::RightLeg;
    if (std::strcmp(label, "weapon") == 0)   return MovementSubshape::Weapon;
    if (std::strcmp(label, "glb-recovery") == 0 ||
        std::strcmp(label, "recovery") == 0 ||
        std::strncmp(label, "Player_Capsule", 14) == 0)
        return MovementSubshape::RootCapsule;

    return MovementSubshape::Unknown;
}

MovementContact movementContactFromRecoveryContact(
    const RecoveryContact& recovery,
    MovementContactKind kind,
    MovementContactSource source,
    MovementShapeKind shapeKind,
    uint64_t simulationTick,
    MovementLifecycleIdentity targetLifecycle,
    uint32_t materialId)
{
    MovementContact contact;
    contact.kind = kind;
    contact.source = source;
    contact.shapeKind = shapeKind;
    contact.subshape = movementSubshapeFromLabel(recovery.label);
    contact.targetLifecycle = targetLifecycle;
    contact.surfaceId = movementSurfaceIdFromTriangle(recovery.triangleIndex);
    contact.materialId = materialId;
    contact.simulationTick = simulationTick;
    contact.point = isFiniteVec3(recovery.point) ? recovery.point : glm::vec3(0.0f);
    contact.normal = isFiniteVec3(recovery.normal) ? recovery.normal
                                                   : glm::vec3(0.0f, 0.0f, 1.0f);
    contact.sweepVelocity = isFiniteVec3(recovery.sweepDelta) ? recovery.sweepDelta
                                                              : glm::vec3(0.0f);
    contact.penetrationDepth = recovery.penetration;
    contact.strength = recovery.penetration;
    contact.resetsAbilities = true;
    return contact;
}

MovementContact movementContactFromSweepHit(
    const SweepHit& hit,
    MovementContactKind kind,
    MovementContactSource source,
    MovementShapeKind shapeKind,
    uint64_t simulationTick,
    MovementLifecycleIdentity targetLifecycle,
    const glm::vec3& sweepVelocity,
    const glm::vec3& surfaceVelocity,
    uint32_t materialId)
{
    MovementContact contact;
    contact.kind = kind;
    contact.source = source;
    contact.shapeKind = shapeKind;
    contact.subshape = movementSubshapeFromLabel(hit.colliderName.c_str());
    contact.targetLifecycle = targetLifecycle;
    contact.surfaceId = movementSurfaceIdFromTriangle(hit.triangleIndex);
    contact.materialId = materialId;
    contact.simulationTick = simulationTick;
    contact.point = isFiniteVec3(hit.point) ? hit.point : glm::vec3(0.0f);
    contact.normal = isFiniteVec3(hit.normal) ? hit.normal
                                              : glm::vec3(0.0f, 0.0f, 1.0f);
    contact.sweepVelocity = isFiniteVec3(sweepVelocity) ? sweepVelocity
                                                        : glm::vec3(0.0f);
    contact.surfaceVelocity = isFiniteVec3(surfaceVelocity) ? surfaceVelocity
                                                            : glm::vec3(0.0f);
    contact.penetrationDepth = 0.0f;
    contact.resetsAbilities = true;
    return contact;
}

MovementContactKind classifyCollisionMovementContactKind(const glm::vec3& normal,
                                                         bool grounded,
                                                         bool step)
{
    MovementConfig config;
    config.walkableSlopeDot = MAX_WALKABLE_SLOPE_DOT;
    return classifyMovementContactKindFromNormal(normal, config, grounded, step);
}

void appendPlayerMovementContact(Player& p,
                                 MovementContactKind kind,
                                 const glm::vec3& normal,
                                 glm::vec3 point,
                                 float penetration,
                                 int triangleIndex,
                                 MovementContactSource source)
{
    MovementContact contact;
    if (source == MovementContactSource::StaticWorld) {
        contact = makeStaticWorldMovementContact(
            kind,
            p.movementSimulationTick,
            MovementLifecycleIdentity{p.spawnGeneration, 0},
            point,
            normal,
            movementSurfaceIdFromTriangle(triangleIndex),
            penetration);
    } else {
        contact = makeEntityMovementContact(
            kind,
            source,
            0,
            0,
            0,
            p.movementSimulationTick,
            MovementLifecycleIdentity{p.spawnGeneration, 0},
            point,
            normal,
            penetration);
        contact.surfaceId = movementSurfaceIdFromTriangle(triangleIndex);
        contact.penetrationDepth = penetration;
    }
    p.movementState().movementContacts.addDeduplicated(contact);
}

void appendPlayerMovementContactForNormal(Player& p,
                                          bool grounded,
                                          bool step,
                                          const glm::vec3& normal,
                                          glm::vec3 point,
                                          float penetration,
                                          int triangleIndex,
                                          MovementContactSource source)
{
    appendPlayerMovementContact(
        p,
        classifyCollisionMovementContactKind(normal, grounded, step),
        normal,
        point,
        penetration,
        triangleIndex,
        source);
}

void applyCollisionContact(
    Player& p,
    bool& groundedThisFrame,
    const glm::vec3& normal,
    glm::vec3 point,
    float penetration,
    int triangleIndex,
    const char* label
) {
    if (DebugConfig::COLLISION_VERBOSE)
        Debug::log(Debug::Category::Collision,
                   "[CONTACT] label=%s tri=%d normal=(%.3f %.3f %.3f) penetration=%.4f\n",
                   label, triangleIndex, normal.x, normal.y, normal.z, penetration);

    // Static-world contacts delivered here by the legacy capsule pipeline
    // must use the same configured impact response as the actor-triangle path.
    // The stable contact kind plus triangle ID dedupes multiple reports of one
    // surface this tick without suppressing a distinct wall/corner impact.
    static constexpr char kRootCapsuleContact[] = "root_capsule";
    const bool groundedSupport =
        (p.ground.onGround || p.ground.stableOnGround || groundedThisFrame) &&
        normal.z >= MAX_WALKABLE_SLOPE_DOT;
    if (groundedSupport)
        projectVelocityAgainstNormal(p, normal);
    else
        respondVelocityAgainstNormal(
            p, normal, glm::vec3(0.0f), false, penetration,
            kRootCapsuleContact, triangleIndex);

    const PlayerSettings& cfg = GetPlayerSettings();

    p.ground.realWorldContactThisFrame = true;
    p.ground.hasWorldContact = true;
    p.ground.worldContactLostTimer = 0.033f;

    if (normal.z > MAX_WALKABLE_SLOPE_DOT)
    {
        Capsule cap = p.getCapsule();
        float feetZ = cap.a.z - cap.r;
        if (point.z <= feetZ + 0.15f)
        {
            LOG_COLLISION("contact_ground", "[CONTACT] GROUND label=%s tri=%d normal=(%.3f,%.3f,%.3f)"
                          " pointZ=%.3f feetZ=%.3f pen=%.4f velZ=%.3f",
                          label ? label : "?", triangleIndex, normal.x, normal.y, normal.z,
                          point.z, feetZ, penetration, p.vel.z);

            groundedThisFrame = true;
            appendPlayerMovementContact(
                p, MovementContactKind::Ground, normal, point, penetration, triangleIndex);

            respondVelocityAgainstNormal(p, normal);

            if (p.externalImpulse.z > 0.0f)
                p.externalImpulse.z = 0.0f;

            DebugVis::recordGroundNormal(point, normal, label);
        }
        else
        {
            PHYS_LOG("[GROUND REJECT] source=%s tri=%d normal=(%.3f %.3f %.3f) point=(%.3f %.3f %.3f) feetZ=%.3f dist=%.3f pos=(%.3f %.3f %.3f) reason=contact_above_feet\n",
                label, triangleIndex, normal.x, normal.y, normal.z,
                point.x, point.y, point.z, feetZ, point.z - feetZ,
                p.pos.x, p.pos.y, p.pos.z);
            appendPlayerMovementContact(
                p, MovementContactKind::StaticWorld, normal, point, penetration, triangleIndex);
            projectVelocityAgainstNormal(p, normal);
        }
    }
    else if (normal.z > 0.0f)
    {
        LOG_COLLISION("contact_slope", "[CONTACT] SLOPE label=%s normal=(%.3f,%.3f,%.3f) pen=%.4f vel projected",
                      label ? label : "?", normal.x, normal.y, normal.z, penetration);
        appendPlayerMovementContact(
            p, MovementContactKind::Slope, normal, point, penetration, triangleIndex);
        respondVelocityAgainstNormal(p, normal);
    }
    else if (normal.z < -MAX_WALKABLE_SLOPE_DOT)
    {
        LOG_COLLISION("contact_ceiling", "[CONTACT] CEILING label=%s normal=(%.3f,%.3f,%.3f) velZ=%.3f",
                      label ? label : "?", normal.x, normal.y, normal.z, p.vel.z);
        appendPlayerMovementContact(
            p, MovementContactKind::Ceiling, normal, point, penetration, triangleIndex);
        respondVelocityAgainstNormal(p, normal);
    }
    else
    {
        LOG_COLLISION("contact_wall", "[CONTACT] WALL label=%s normal=(%.3f,%.3f,%.3f) velZ=%.3f",
                      label ? label : "?", normal.x, normal.y, normal.z, p.vel.z);
        respondVelocityAgainstNormal(p, normal);
        appendPlayerMovementContact(
            p, MovementContactKind::Wall, normal, point, penetration, triangleIndex);
    }

    DebugVis::recordContact(point, normal, penetration, triangleIndex, label);
}

glm::vec3 solveBatchedCorrection(
    const std::vector<RecoveryContact>& contacts,
    float slop,
    float* outMaxPenetration,
    glm::vec3* outWeightedNormal,
    glm::vec3 intendedMove,
    glm::vec3 debugPosition
) {
    auto t0 = std::chrono::steady_clock::now();
    const PlayerSettings& cfg = GetPlayerSettings();
    if (contacts.size() <= mimita_collision_policy::MAX_SOLVE_CONTACTS) {
        using SolverContact = mimita_collision_policy::SolverContactV1;
        static thread_local std::array<SolverContact,
            mimita_collision_policy::MAX_SOLVE_CONTACTS> input{};
        static thread_local std::array<SolverContact,
            mimita_collision_policy::MAX_SOLVE_CONTACTS> scratch{};
        bool finiteInputs = std::isfinite(slop) &&
            std::isfinite(cfg.collisionMovementBias);
        for (std::size_t i = 0; i < contacts.size() && finiteInputs; ++i) {
            const RecoveryContact& c = contacts[i];
            finiteInputs = std::isfinite(c.penetration) &&
                std::isfinite(c.normal.x) && std::isfinite(c.normal.y) &&
                std::isfinite(c.normal.z) && std::isfinite(c.point.x) &&
                std::isfinite(c.point.y) && std::isfinite(c.point.z);
            input[i] = {{c.normal.x, c.normal.y, c.normal.z},
                        {c.point.x, c.point.y, c.point.z}, c.penetration};
        }
        if (finiteInputs && std::isfinite(intendedMove.x) &&
            std::isfinite(intendedMove.y) && std::isfinite(intendedMove.z)) {
            mimita_collision_policy::ContactSolveV1 request{};
            request.version = mimita_collision_policy::ABI_VERSION;
            request.structSize = sizeof(request);
            request.count = static_cast<std::uint32_t>(contacts.size());
            request.capacity = mimita_collision_policy::MAX_SOLVE_CONTACTS;
            request.contacts = input.data();
            request.scratch = scratch.data();
            request.slop = slop;
            request.movementBias = cfg.collisionMovementBias;
            request.intendedMove[0] = intendedMove.x;
            request.intendedMove[1] = intendedMove.y;
            request.intendedMove[2] = intendedMove.z;
            if (ModuleHost::instance().collisionSolveContacts(&request)) {
                const float limit = std::max(0.5f, glm::length(intendedMove) + slop);
                bool valid = request.manifoldCount <= request.count &&
                    std::isfinite(request.maxPenetration) &&
                    request.maxPenetration >= 0.0f;
                for (int axis = 0; axis < 3; ++axis)
                    valid = valid && std::isfinite(request.correction[axis]) &&
                        std::isfinite(request.weightedNormal[axis]) &&
                        std::fabs(request.correction[axis]) <= limit + 0.001f;
                if (valid) {
                    static thread_local auto lastHotSample =
                        std::chrono::steady_clock::time_point{};
                    if (t0 - lastHotSample >= std::chrono::seconds(1)) {
                        lastHotSample = t0;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Collision,
                            StructuredLevel::Important,
                            "collision.hot-correction", "shared-solver",
                            "module_result_applied", 0,
                            nlohmann::json{{"generation", request.generation},
                                           {"contact_count", request.count},
                                           {"manifold_count", request.manifoldCount},
                                           {"max_penetration", request.maxPenetration},
                                           {"correction", {request.correction[0],
                                                           request.correction[1],
                                                           request.correction[2]}}});
                    }
                    if (outMaxPenetration)
                        *outMaxPenetration = request.maxPenetration;
                    if (outWeightedNormal)
                        *outWeightedNormal = glm::vec3(
                            request.weightedNormal[0], request.weightedNormal[1],
                            request.weightedNormal[2]);
                    return glm::vec3(request.correction[0], request.correction[1],
                                     request.correction[2]);
                }
                LOG_COLLISION("solver_module_invalid",
                    "[SOLVER] rejected invalid hot contact correction\n");
            }
        }
    }
    std::vector<RecoveryContact> manifold;
    for (const RecoveryContact& contact : contacts) {
        RecoveryContact merged = contact;
        bool found = false;
        for (RecoveryContact& existing : manifold) {
            float alignment = glm::dot(existing.normal, contact.normal);
            if (alignment >= 0.95f) {
                existing.normal = glm::normalize(existing.normal + contact.normal);
                existing.point = (existing.point + contact.point) * 0.5f;
                existing.penetration = std::max(existing.penetration, contact.penetration);
                found = true;
                break;
            }
        }
        if (!found)
            manifold.push_back(merged);
    }

    int manifoldIn = (int)manifold.size();

    std::sort(manifold.begin(), manifold.end(),
        [](const RecoveryContact& a, const RecoveryContact& b) {
            return a.penetration > b.penetration;
        });

    if (glm::dot(intendedMove, intendedMove) > 0.000001f && manifold.size() > 1) {
        glm::vec3 moveDir = glm::normalize(intendedMove);
        size_t preferred = 0;
        float preferredScore = -std::numeric_limits<float>::max();
        for (size_t i = 0; i < manifold.size(); ++i) {
            float blocks = std::max(0.0f, -glm::dot(moveDir, manifold[i].normal));
            float score = manifold[i].penetration + blocks * cfg.collisionMovementBias;
            if (score > preferredScore) {
                preferredScore = score;
                preferred = i;
            }
        }
        std::vector<RecoveryContact> filtered;
        for (size_t i = 0; i < manifold.size(); ++i) {
            bool shallowSeam = i != preferred &&
                manifold[i].penetration <= slop &&
                std::fabs(manifold[i].normal.z) < 0.45f;
            if (!shallowSeam) {
                filtered.push_back(manifold[i]);
            }
        }
        if (!filtered.empty())
            manifold.swap(filtered);
    }

    glm::vec3 correction(0.0f);
    glm::vec3 weightedNormal(0.0f);
    float maxPenetration = 0.0f;

    for (const RecoveryContact& c : manifold)
    {
        maxPenetration = std::max(maxPenetration, c.penetration);
        weightedNormal += c.normal * std::max(c.penetration + slop, slop);
    }

    constexpr int SOLVER_PASSES = 6;
    constexpr float RELAXATION = 0.8f;
    for (int pass = 0; pass < SOLVER_PASSES; ++pass)
    {
        for (const RecoveryContact& c : manifold)
        {
            float required = c.penetration + slop;
            float satisfied = glm::dot(correction, c.normal);
            if (satisfied < required)
                correction += c.normal * (required - satisfied) * RELAXATION;
        }
    }

    // A swept actor may have travelled several metres in one tick. The
    // correction must be allowed to reach the contact instead of being capped
    // at 0.5m and leaving the actor beyond a thin wall. Normal gameplay-sized
    // moves still retain the original 0.5m floor.
    const float maxAxisCorrection = std::max(
        0.5f, glm::length(intendedMove) + slop);
    correction.x = glm::clamp(correction.x, -maxAxisCorrection, maxAxisCorrection);
    correction.y = glm::clamp(correction.y, -maxAxisCorrection, maxAxisCorrection);
    correction.z = glm::clamp(correction.z, -maxAxisCorrection, maxAxisCorrection);

    auto t1 = std::chrono::steady_clock::now();
    float elapsedMs = std::chrono::duration<float, std::milli>(t1 - t0).count();

    LOG_COLLISION("solver_summary", "[SOLVER] contacts=%zu manifoldIn=%d manifoldOut=%zu passes=%d "
                  "maxPen=%.4f corr=(%.4f %.4f %.4f) elapsedMs=%.2f\n",
                  contacts.size(), manifoldIn, manifold.size(), SOLVER_PASSES,
                  maxPenetration, correction.x, correction.y, correction.z, elapsedMs);

    if (manifold.size() > 20) {
        Debug::warn(Debug::Category::Collision,
            "[SOLVER WARNING] large manifold: contacts=%zu manifold=%zu maxPen=%.4f\n",
            contacts.size(), manifold.size(), maxPenetration);
    }

    if (outMaxPenetration)
        *outMaxPenetration = maxPenetration;
    if (outWeightedNormal)
        *outWeightedNormal = weightedNormal;

    return correction;
}

glm::vec3 solveActorWorldCorrection(
    const std::vector<RecoveryContact>& contacts,
    float slop,
    std::uint32_t actorId,
    std::uint64_t tick,
    float* outMaxPenetration,
    glm::vec3* outWeightedNormal,
    glm::vec3 intendedMove
) {
    const PlayerSettings& cfg = GetPlayerSettings();
    if (contacts.size() <= mimita_collision_policy::MAX_ACTOR_WORLD_CONTACTS) {
        using SolverContact = mimita_collision_policy::SolverContactV1;
        static thread_local std::array<SolverContact,
            mimita_collision_policy::MAX_ACTOR_WORLD_CONTACTS> input{};
        static thread_local std::array<SolverContact,
            mimita_collision_policy::MAX_ACTOR_WORLD_CONTACTS> scratch{};
        static thread_local std::array<std::uint32_t,
            mimita_collision_policy::MAX_ACTOR_WORLD_CONTACTS> sourceTriangles{};
        bool finiteInputs = std::isfinite(slop) &&
            std::isfinite(cfg.collisionMovementBias);
        for (std::size_t i = 0; i < contacts.size() && finiteInputs; ++i) {
            const RecoveryContact& c = contacts[i];
            finiteInputs = std::isfinite(c.penetration) &&
                std::isfinite(c.normal.x) && std::isfinite(c.normal.y) &&
                std::isfinite(c.normal.z) && std::isfinite(c.point.x) &&
                std::isfinite(c.point.y) && std::isfinite(c.point.z);
            input[i] = {{c.normal.x, c.normal.y, c.normal.z},
                        {c.point.x, c.point.y, c.point.z}, c.penetration};
            sourceTriangles[i] = c.triangleIndex >= 0
                ? static_cast<std::uint32_t>(c.triangleIndex + 1) : 0u;
        }
        if (finiteInputs && std::isfinite(intendedMove.x) &&
            std::isfinite(intendedMove.y) && std::isfinite(intendedMove.z)) {
            mimita_collision_policy::ActorWorldSolveV1 request{};
            request.version = mimita_collision_policy::ABI_VERSION;
            request.structSize = sizeof(request);
            request.actorId = actorId;
            request.tick = tick;
            request.count = static_cast<std::uint32_t>(contacts.size());
            request.capacity = mimita_collision_policy::MAX_ACTOR_WORLD_CONTACTS;
            request.contacts = input.data();
            request.sourceTriangles = sourceTriangles.data();
            request.scratch = scratch.data();
            request.slop = slop;
            request.movementBias = cfg.collisionMovementBias;
            request.intendedMove[0] = intendedMove.x;
            request.intendedMove[1] = intendedMove.y;
            request.intendedMove[2] = intendedMove.z;
            if (ModuleHost::instance().collisionSolveActorWorld(&request)) {
                const float limit = std::max(0.5f, glm::length(intendedMove) + slop);
                bool valid = request.manifoldCount <= request.count &&
                    std::isfinite(request.maxPenetration) &&
                    request.maxPenetration >= 0.0f;
                for (int axis = 0; axis < 3; ++axis)
                    valid = valid && std::isfinite(request.correction[axis]) &&
                        std::isfinite(request.weightedNormal[axis]) &&
                        std::fabs(request.correction[axis]) <= limit + 0.001f;
                if (valid) {
                    static thread_local auto lastHotSample =
                        std::chrono::steady_clock::time_point{};
                    const auto now = std::chrono::steady_clock::now();
                    if (now - lastHotSample >= std::chrono::seconds(1)) {
                        lastHotSample = now;
                        const World* collisionWorld = mimita::game::worldPtr();
                        const std::uint32_t tracedContacts = std::min<
                            std::uint32_t>(request.count, 4u);
                        nlohmann::json traced = nlohmann::json::array();
                        std::uint32_t firstSolidId = 0;
                        CollisionTriangleOwnerInfo firstOwner;
                        for (std::uint32_t ci = 0; ci < tracedContacts; ++ci) {
                            const std::uint32_t encoded = sourceTriangles[ci];
                            const int triangleIndex = encoded > 0
                                ? static_cast<int>(encoded - 1u) : -1;
                            CollisionTriangleOwnerInfo owner;
                            if (collisionWorld && triangleIndex >= 0)
                                owner = collisionWorld->collision().collisionMesh
                                    .ownerInfoForTriangle(
                                        static_cast<size_t>(triangleIndex));
                            if (ci == 0) {
                                firstSolidId = owner.solidId;
                                firstOwner = owner;
                            }
                            nlohmann::json entry{
                                {"position", {input[ci].point[0],
                                              input[ci].point[1],
                                              input[ci].point[2]}},
                                {"normal", {input[ci].normal[0],
                                            input[ci].normal[1],
                                            input[ci].normal[2]}},
                                {"penetration", input[ci].penetration},
                                {"triangle_index", triangleIndex},
                                {"solid_id", owner.solidId},
                                {"owner_kind",
                                 collisionOwnerKindName(owner.kind)},
                                {"owner_id", owner.stableId},
                                {"owner_name", owner.name},
                                {"owner_source", owner.source},
                                {"node_index", owner.nodeIndex}};
                            traced.push_back(std::move(entry));
                        }
                        const int firstTriangleIndex = sourceTriangles[0] > 0
                            ? static_cast<int>(sourceTriangles[0] - 1u) : -1;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Collision,
                            StructuredLevel::Important,
                            "collision.actor-world", "shared-solver",
                            "module_result_applied", tick,
                            nlohmann::json{{"actor", actorId},
                                           {"generation", request.generation},
                                           {"contact_count", request.count},
                                           {"manifold_count", request.manifoldCount},
                                           {"max_penetration", request.maxPenetration},
                                           {"correction", {request.correction[0],
                                                           request.correction[1],
                                                           request.correction[2]}},
                                           {"grounded", request.grounded != 0},
                                           {"blocked", request.blocked != 0},
                                           {"contact_position",
                                            {input[0].point[0],
                                             input[0].point[1],
                                             input[0].point[2]}},
                                           {"contact_normal",
                                            {input[0].normal[0],
                                             input[0].normal[1],
                                             input[0].normal[2]}},
                                           {"triangle_index", firstTriangleIndex},
                                           {"solid_id", firstSolidId},
                                           {"owner_kind",
                                            collisionOwnerKindName(firstOwner.kind)},
                                           {"owner_id", firstOwner.stableId},
                                           {"owner_name", firstOwner.name},
                                           {"owner_source", firstOwner.source},
                                           {"node_index", firstOwner.nodeIndex},
                                           {"contacts", std::move(traced)},
                                           {"source_triangles",
                                            {sourceTriangles[0], sourceTriangles[1],
                                             sourceTriangles[2], sourceTriangles[3]}}});
                    }
                    if (outMaxPenetration)
                        *outMaxPenetration = request.maxPenetration;
                    if (outWeightedNormal)
                        *outWeightedNormal = glm::vec3(
                            request.weightedNormal[0], request.weightedNormal[1],
                            request.weightedNormal[2]);
                    return glm::vec3(request.correction[0], request.correction[1],
                                     request.correction[2]);
                }
                LOG_COLLISION("actor_world_module_invalid",
                    "[SOLVER] rejected invalid hot actor-world correction\n");
            }
        }
    }
    return solveBatchedCorrection(contacts, slop, outMaxPenetration,
                                  outWeightedNormal, intendedMove);
}
