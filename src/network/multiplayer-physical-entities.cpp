// 2026-09-30
/* purpose
* Apply replicated destructible physical entities on a remote client. Spawn
* rebuilds the same canonical base the server used (box half extents or a GLB
* import), the cut event appends the same ordered cut, the state packet drives
* the visible transform, and despawn removes the mirror.
* Mirrors are marked serverDriven so the fixed tick never simulates them.
* Does NOT own authority, send packets, or predict cuts on mirrors.
*/

#include "network/multiplayer-context.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>

#include <nlohmann/json.hpp>
#include "utils/json-comments.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "config/material-config.h"
#include "debug/crash-handler.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "gamemode/map-config.h"
#include "impact/destructible-async-cut.h"
#include "impact/destructible-mesh-loader.h"
#include "impact/destructible-world-config.h"
#include "impact/impact-system.h"
#include "map/map-authored-geometry.h"
#include "network/packets.h"
#include "physics/physical-entity.h"
#include "vehicles/vehicle-system.h"

namespace MimitaNet {
namespace {

bool allFinite(const glm::vec3& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

double physicalStateNowMs()
{
    return (double)std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
               .count() /
           1000.0;
}

// Client-predicted chassis reconciliation thresholds. Read once from
// config/netcode/vehicle-prediction.json so they can be tuned without a build.
struct VehiclePredictionSettings
{
    float blendDistanceM = 0.20f;
    float snapDistanceM = 1.50f;
    float blendFraction = 0.18f;
    uint64_t logIntervalTicks = 30;
};

const VehiclePredictionSettings& vehiclePredictionSettings()
{
    static VehiclePredictionSettings settings;
    static bool loaded = false;
    if (!loaded)
    {
        loaded = true;
        std::ifstream file("config/netcode/vehicle-prediction.json");
        if (file.is_open())
        {
            try
            {
                const nlohmann::json root = parseJsonConfig(file);
                if (root.is_object())
                {
                    settings.blendDistanceM = root.value(
                        "blendDistanceM", settings.blendDistanceM);
                    settings.snapDistanceM = root.value(
                        "snapDistanceM", settings.snapDistanceM);
                    settings.blendFraction = std::clamp(
                        root.value("blendFraction", settings.blendFraction),
                        0.01f, 1.0f);
                    settings.logIntervalTicks = root.value(
                        "logIntervalTicks", settings.logIntervalTicks);
                }
            }
            catch (...)
            {
            }
        }
    }
    return settings;
}

} // namespace

void mpProcessPhysicalEntitySpawnEventPacket(
    MultiplayerContext& ctx, const PhysicalEntitySpawnEventPacket* event)
{
    const auto spawnStart = std::chrono::steady_clock::now();
    const glm::vec3 halfExtents(event->halfExtents[0], event->halfExtents[1],
                                event->halfExtents[2]);

    if (!allFinite(halfExtents) ||
        halfExtents.x <= 0.0f || halfExtents.y <= 0.0f || halfExtents.z <= 0.0f ||
        !std::isfinite(event->position[0]) || !std::isfinite(event->position[1]) ||
        !std::isfinite(event->position[2]) ||
        !std::isfinite(event->orientation[0]) ||
        !std::isfinite(event->orientation[1]) ||
        !std::isfinite(event->orientation[2]) ||
        !std::isfinite(event->orientation[3]) ||
        !std::isfinite(event->velocity[0]) || !std::isfinite(event->velocity[1]) ||
        !std::isfinite(event->velocity[2]) ||
        !std::isfinite(event->angularVelocity[0]) ||
        !std::isfinite(event->angularVelocity[1]) ||
        !std::isfinite(event->angularVelocity[2]) ||
        !std::isfinite(event->density) || event->density < 0.0f)
    {
        Debug::error(Debug::Category::Networking,
            "[PHYS CLIENT] rejected malformed spawn networkId=%u\n",
            event->networkId);
        recordCrashBreadcrumb("spawn", "rejected networkId=%u", event->networkId);
        return;
    }

    std::vector<CollisionTriangle> base;
    MimitaImpact::BooleanMesh baseMesh;
    bool haveMeshBase = false;

    if (event->sourceKind == PHYSICAL_ENTITY_SOURCE_SPHERE)
    {
        buildSphereCollisionTriangles(base, glm::vec3(0.0f),
                                      std::max(halfExtents.x, 0.001f));
    }
    else if (event->sourceKind == PHYSICAL_ENTITY_SOURCE_GLB &&
        event->modelPath[0] != '\0' && (event->reserved & 2u) == 0u)
    {
        const MimitaImpact::DestructibleMeshLoad load =
            MimitaImpact::loadDestructibleMeshFromGLB(event->modelPath);
        if (!load.success)
        {
            printf("[PHYS CLIENT] spawn rejected model=%s reason=%s\n",
                   event->modelPath, load.error.c_str());
            return;
        }
        baseMesh = load.mesh;
        haveMeshBase = true;
    }
    else
    {
        buildBoxCollisionTriangles(base, glm::vec3(0.0f), halfExtents);
    }

    const glm::quat orientation(event->orientation[0], event->orientation[1],
                                event->orientation[2], event->orientation[3]);
    glm::mat4 transform(1.0f);
    transform = glm::mat4_cast(glm::normalize(orientation));
    transform[3] = glm::vec4(event->position[0], event->position[1],
                             event->position[2], 1.0f);

    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    const uint32_t localId = system.addReplicated(
        event->networkId, base, transform, (PhysicalEntityMotion)event->motion,
        event->materialId);
    if (localId == 0)
    {
        // Already present (for example a re-sent reliable spawn): refresh pose.
        if (PhysicalEntity* existing = system.findByNetworkId(event->networkId))
        {
            existing->transform = transform;
            existing->previousTransform = transform;
            existing->orientation = glm::normalize(orientation);
            existing->renderModel = (event->reserved & 1u) != 0;
            existing->collisionBox = (event->reserved & 2u) != 0;
            existing->collidesWithActors = (event->reserved & 8u) == 0;
            if (existing->collisionBox)
                existing->shape = PhysicalEntityShape::Box;
        }
        return;
    }

    PhysicalEntity* e = system.find(localId);
    if (!e)
        return;
    e->halfExtents = halfExtents;
    e->renderModel = (event->reserved & 1u) != 0;
    e->collisionBox = (event->reserved & 2u) != 0;
    e->collidesWithActors = (event->reserved & 8u) == 0;
    // The arena ball keeps its gameplay identity on the client. The camera and
    // arena rules look it up by persistenceId; a replicated sphere would
    // otherwise be just "runtime-physical-N" and ball cam would freeze.
    if ((event->reserved & 4u) != 0)
    {
        e->persistenceId = "arena-ball";
        e->serverDriven = false;
        e->clientPredicted = true;
        e->replicate = false;
        e->renderPoseTimed = false;
        // Local ball prediction so a hit responds on this client's tick. The
        // server remains authoritative for goals/resets and the state packet
        // reconciles this copy instead of overwriting it.
        const MapObjectiveConfig& map =
            MapConfigRegistry::instance().current();
        const ArenaBallConfig& ball = map.arena.ball;
        e->mass = std::max(ball.massKg, 0.001f);
        const float radius = std::max(ball.radius, 0.001f);
        const float volume =
            (4.0f / 3.0f) * glm::pi<float>() * radius * radius * radius;
        e->density = std::max(e->mass / volume, 0.001f);
        e->restitution = ball.restitution;
        e->friction = ball.friction;
        e->linearDamping = ball.linearDamping;
        e->linearDampingOverride = ball.linearDamping;
        e->angularDamping = ball.linearDamping;
        e->angularDampingOverride = ball.linearDamping;
        e->maxAngularSpeed = 66.0f;
        const float worldGravity = std::fabs(
            MimitaImpact::DestructibleWorldConfig::instance().objectGravity());
        e->gravityScale =
            worldGravity <= 0.01f ? 1.0f : ball.gravityMps2 / worldGravity;
        refreshEntityMassProperties(*e);
    }
    e->modelPath = event->modelPath;
    e->density = event->density > 0.0f ? event->density : 1.0f;
    e->velocity = glm::vec3(event->velocity[0], event->velocity[1],
                            event->velocity[2]);
    e->angularVelocity = glm::vec3(event->angularVelocity[0],
                                   event->angularVelocity[1],
                                   event->angularVelocity[2]);
    e->texturePath = event->texturePath;
    const bool sphere = event->sourceKind == PHYSICAL_ENTITY_SOURCE_SPHERE;
    if (sphere)
    {
        e->shape = PhysicalEntityShape::Sphere;
        const float radius = std::max(halfExtents.x, 0.001f);
        e->halfExtents = glm::vec3(radius);
        const float volume = (4.0f / 3.0f) * glm::pi<float>() * radius * radius * radius;
        e->mass = std::max(e->density * volume, 0.001f);
        refreshEntityMassProperties(*e);
    }
    else if (e->collisionBox)
    {
        // The box/GLB path above already built box collision triangles for a
        // replicated collisionBox. The shape is what the local actor sweep
        // checks, so leaving the default TriangleMesh let the local player pass
        // through the Payload cart until the server corrected the position.
        e->shape = PhysicalEntityShape::Box;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "physical_entity.mirror_spawned", std::to_string(event->networkId),
        "client created a replicated physical entity mirror", 0,
        nlohmann::json{{"local_id", localId},
                       {"network_id", event->networkId},
                       {"source_kind", event->sourceKind},
                       {"reserved", event->reserved},
                       {"shape", static_cast<int>(e->shape)},
                       {"collision_box", e->collisionBox},
                       {"motion", event->motion},
                       {"half_extents", {halfExtents.x, halfExtents.y, halfExtents.z}},
                       {"position", {event->position[0], event->position[1],
                                     event->position[2]}}});

    if (MimitaImpact::MaterialConfig::instance().revision() == 0)
        MimitaImpact::MaterialConfig::instance().load();

    if (haveMeshBase)
        MimitaImpact::ImpactSystem::instance().initializeEntityFromMesh(
            *e, std::move(baseMesh), halfExtents, event->materialId);
    else if (!sphere)
        MimitaImpact::ImpactSystem::instance().initializeEntity(*e, event->materialId,
                                                                halfExtents);

    const std::string modelPath(event->modelPath);
    const size_t marker = modelPath.rfind("#node:");
    double mapHideMs = 0.0;
    if (haveMeshBase && ctx.activeWorld && marker != std::string::npos)
    {
        try {
            const int nodeIndex = std::stoi(modelPath.substr(marker + 6));
            const auto hideStart = std::chrono::steady_clock::now();
            hideDestructibleMapNode(*ctx.activeWorld, nodeIndex,
                                    &e->renderTextureHandle);
            mapHideMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - hideStart).count();
        } catch (const std::exception&) {
            Debug::warn(Debug::Category::Networking,
                        "[PHYS CLIENT] invalid map node path=%s\n", event->modelPath);
        }
    }

    const double spawnMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - spawnStart).count();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Performance, StructuredLevel::Verbose,
        "physical_entity.spawn-step", std::to_string(event->networkId),
        "client finished a replicated destructible spawn", 0,
        {{"network_id", event->networkId},
         {"local_id", localId},
         {"source_kind", event->sourceKind},
         {"spawn_ms", spawnMs},
         {"map_hide_ms", mapHideMs},
         {"triangles", e->localTriangles.size()}});
    printf("[PHYS CLIENT] spawn networkId=%u localId=%u tris=%zu half=(%.2f %.2f %.2f)\n",
           event->networkId, localId, e->localTriangles.size(),
           halfExtents.x, halfExtents.y, halfExtents.z);
}

void mpProcessPhysicalEntityDespawnEventPacket(
    MultiplayerContext& ctx, const PhysicalEntityDespawnEventPacket* event)
{
    if (PhysicalEntity* entity =
            PhysicalEntitySystem::instance().findByNetworkId(event->networkId))
    {
        const size_t marker = entity->modelPath.rfind("#node:");
        if (ctx.activeWorld && marker != std::string::npos)
            try {
                restoreDestructibleMapNode(*ctx.activeWorld,
                    std::stoi(entity->modelPath.substr(marker + 6)));
            } catch (const std::exception&) { }
    }
    MimitaImpact::DestructibleAsyncCutWorker::instance().forget(
        event->networkId);
    if (PhysicalEntitySystem::instance().removeByNetworkId(event->networkId))
        printf("[PHYS CLIENT] despawn networkId=%u\n", event->networkId);
    VehicleSystem::instance().despawnByChassisNetworkId(event->networkId);
}

void mpProcessPhysicalEntityStatePacket(MultiplayerContext&,
                                        const PhysicalEntityStatePacket* event)
{
    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    const uint16_t count = event->entityCount > MAX_PHYSICAL_ENTITY_STATE_ENTRIES
        ? MAX_PHYSICAL_ENTITY_STATE_ENTRIES
        : event->entityCount;
    for (uint16_t i = 0; i < count; ++i)
    {
        const PhysicalEntityStateEntry& entry = event->entities[i];
        PhysicalEntity* e = system.findByNetworkId(entry.networkId);
        if (!e)
            continue; // State can arrive before the reliable spawn; spawn sets it.
        // A remote car whose owner relays its exact pose must not be pulled
        // back to the server's simulated chassis.
        if (e->poseRelay)
            continue;

        const glm::quat orientation(entry.orientation[0], entry.orientation[1],
                                    entry.orientation[2], entry.orientation[3]);
        const glm::vec3 serverPosition(entry.position[0], entry.position[1],
                                       entry.position[2]);
        const glm::vec3 serverVelocity(entry.velocity[0], entry.velocity[1],
                                       entry.velocity[2]);
        const glm::vec3 serverAngular(entry.angularVelocity[0],
                                      entry.angularVelocity[1],
                                      entry.angularVelocity[2]);
        if (e->persistenceId == "arena-ball")
        {
            // Locally predicted ball. Reconcile toward the server copy instead
            // of overwriting, so a hit stays immediate and the ball never
            // jumps between the local and server pose. A reset pose is the only
            // reason to snap; a large divergence is a logged safety net.
            const double now = physicalStateNowMs();
            e->lastNetworkPoseMs = now;
            const glm::vec3 localPosition(e->transform[3]);
            const glm::vec3 errorVec = serverPosition - localPosition;
            const float error = glm::length(errorVec);
            const float serverSpeed = glm::length(serverVelocity);
            const float serverCenterDistance =
                glm::length(serverPosition - glm::vec3(0.0f, 0.0f, 0.9125f));
            const bool serverResetPose =
                serverCenterDistance < 0.75f && serverSpeed < 1.0f;
            const char* hardReason = nullptr;
            if (serverResetPose && error > 0.25f)
                hardReason = "server_reset_pose";
            else if (error > 25.0f)
                hardReason = "divergence_safety";
            if (hardReason)
            {
                e->transform = glm::mat4_cast(glm::normalize(orientation));
                e->transform[3] = glm::vec4(serverPosition, 1.0f);
                e->previousTransform = e->transform;
                e->orientation = glm::normalize(orientation);
                e->velocity = serverVelocity;
                e->angularVelocity = serverAngular;
                static double sLastBallResyncLogMs = 0.0;
                if (now - sLastBallResyncLogMs > 1000.0)
                {
                    sLastBallResyncLogMs = now;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network,
                        StructuredLevel::Important,
                        "arena.ball.hard_resync",
                        std::to_string(e->networkId),
                        "predicted ball snapped to a server reset", 0,
                        {{"network_id", e->networkId},
                         {"reason", hardReason},
                         {"error_m", error},
                         {"network_tick",
                          PhysicalEntitySystem::instance().simulationTick() / 2},
                         {"local_position", {localPosition.x,
                                             localPosition.y,
                                             localPosition.z}},
                         {"server_position", {serverPosition.x,
                                              serverPosition.y,
                                              serverPosition.z}},
                         {"server_speed_mps", serverSpeed}},
                        __FILE__, __LINE__, __func__);
                }
            }
            else
            {
                // Velocity-preserving correction. The old path mixed only the
                // server velocity, so a position error had no term pulling it
                // back and 3.69 m soft-correct errors never converged. Add a
                // bounded velocity toward the server pose, then blend that
                // target into the live velocity. Never move the pose here.
                const glm::vec3 velocityBefore = e->velocity;
                glm::vec3 desired = serverVelocity + errorVec * 2.5f;
                const float desiredSpeed = glm::length(desired);
                constexpr float kMaxCorrectionSpeed = 10.0f;
                if (desiredSpeed > kMaxCorrectionSpeed)
                    desired *= kMaxCorrectionSpeed / desiredSpeed;
                e->velocity = glm::mix(e->velocity, desired, 0.20f);
                e->angularVelocity =
                    glm::mix(e->angularVelocity, serverAngular, 0.20f);
                if (error > 0.25f)
                {
                    static double sLastBallSoftCorrectMs = 0.0;
                    if (now - sLastBallSoftCorrectMs > 500.0)
                    {
                        sLastBallSoftCorrectMs = now;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Network,
                            StructuredLevel::Important,
                            "arena.ball.soft_correct",
                            std::to_string(e->networkId),
                            "predicted ball corrected toward the server pose",
                            0,
                            {{"network_id", e->networkId},
                             {"error_m", error},
                             {"network_tick",
                              PhysicalEntitySystem::instance().simulationTick() / 2},
                             {"local_position", {localPosition.x,
                                                 localPosition.y,
                                                 localPosition.z}},
                             {"server_position", {serverPosition.x,
                                                  serverPosition.y,
                                                  serverPosition.z}},
                             {"error_vector", {errorVec.x, errorVec.y,
                                               errorVec.z}},
                             {"correction_velocity",
                              {desired.x - serverVelocity.x,
                               desired.y - serverVelocity.y,
                               desired.z - serverVelocity.z}},
                             {"velocity_before",
                              {velocityBefore.x, velocityBefore.y,
                               velocityBefore.z}},
                             {"velocity_after", {e->velocity.x,
                                                 e->velocity.y,
                                                 e->velocity.z}},
                             {"server_velocity", {serverVelocity.x,
                                                   serverVelocity.y,
                                                   serverVelocity.z}}},
                            __FILE__, __LINE__, __func__);
                    }
                }
            }
            continue;
        }
        if (e->clientPredicted)
        {
            // The local car owns its pose. A server snapshot is evidence, not
            // authority: never move this car toward it. Snap only through an
            // explicit seat/reset/teleport path, not on a snapshot.
            const VehiclePredictionSettings& pred =
                vehiclePredictionSettings();
            const float error =
                glm::length(serverPosition - glm::vec3(e->transform[3]));
            if (error > pred.blendDistanceM)
            {
                static uint64_t sLastPoseErrorLogTick = 0;
                const uint64_t nowTick =
                    PhysicalEntitySystem::instance().simulationTick();
                if (nowTick > sLastPoseErrorLogTick +
                                 pred.logIntervalTicks * 4u)
                {
                    sLastPoseErrorLogTick = nowTick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network,
                        StructuredLevel::Important,
                        error > 8.0f ? "vehicle.pose.server_divergence"
                                     : "vehicle.pose.server_error",
                        std::to_string(e->networkId),
                        "server pose differs from the client-owned car (no correction)",
                        0,
                        {{"network_id", e->networkId},
                         {"error_m", error},
                         {"would_report", error > 8.0f}},
                        __FILE__, __LINE__, __func__);
                }
            }
            continue;
        }
        // The interpolated render pose uses previousTransform -> transform, so
        // keep the last pose as previous before writing the new one.
        e->previousTransform = e->transform;
        e->transform = glm::mat4_cast(glm::normalize(orientation));
        e->transform[3] = glm::vec4(serverPosition, 1.0f);
        e->orientation = glm::normalize(orientation);
        e->velocity = serverVelocity;
        e->angularVelocity = glm::vec3(entry.angularVelocity[0],
                                       entry.angularVelocity[1],
                                       entry.angularVelocity[2]);
        // Remote bodies arrive at 30 Hz. Render the incoming pose over the
        // NEXT measured interval so the drawn body trails the newest state by
        // one interval and moves continuously at the real speed. Deriving the
        // window from the previous window (which stayed at the 20 ms clamp)
        // made the body run fast for 20 ms, extrapolate, then snap.
        {
            const double now = physicalStateNowMs();
            const double measured = e->lastNetworkPoseMs > 0.0
                ? now - e->lastNetworkPoseMs
                : 0.0;
            const double span = std::clamp(
                measured > 0.0 ? measured : 33.3, 20.0, 100.0);
            e->renderPoseTimed = true;
            e->renderPoseStartMs = now;
            e->renderPoseEndMs = now + span;
            e->lastNetworkPoseMs = now;
            e->lastStateTick = event->header.tick;
        }
    }
}

void mpProcessEntityCutEventPacket(MultiplayerContext&,
                                   const PhysicalEntityCutEventPacket* event)
{
    PhysicalEntity* e =
        PhysicalEntitySystem::instance().findByNetworkId(event->networkId);
    if (!e)
    {
        printf("[PHYS CLIENT] cut for unknown networkId=%u\n", event->networkId);
        return;
    }
    if (!e->destructible.enabled)
        return;

    // Reject a malformed or unsafe replicated cut before it enters the
    // authoritative history.
    const glm::vec3 localCenter(event->localCenter[0], event->localCenter[1],
                                event->localCenter[2]);
    const glm::vec3 localDirection(event->localDirection[0],
                                   event->localDirection[1],
                                   event->localDirection[2]);
    if (event->cutterType > 1u ||
        !allFinite(localCenter) ||
        !allFinite(localDirection) ||
        !std::isfinite(event->radius) || event->radius <= 0.0f ||
        !std::isfinite(event->length) || event->length < 0.0f)
    {
        Debug::error(Debug::Category::Networking,
            "[PHYS CLIENT] rejected malformed cut networkId=%u cutId=%u\n",
            event->networkId, event->cutId);
        recordCrashBreadcrumb("cut-apply", "rejected networkId=%u",
                              event->networkId);
        return;
    }

    // Explicit ordered identity: the server sends cuts in order and never
    // re-sends one. Ignore anything already present so a retransmit cannot
    // corrupt the authoritative history.
    for (const MimitaImpact::DestructionCut& existing : e->destructible.cuts)
        if (existing.cutId == event->cutId)
            return;

    recordCrashBreadcrumb("cut-apply", "networkId=%u cutId=%u",
                          event->networkId, event->cutId);

    MimitaImpact::DestructionCut cut;
    cut.cutId = event->cutId;
    cut.cutter.type = (MimitaImpact::BooleanCutterType)event->cutterType;
    cut.cutter.localCenter = localCenter;
    cut.cutter.localDirection = localDirection;
    cut.cutter.radius = event->radius;
    cut.cutter.length = event->length;
    cut.damage = event->damage;
    cut.energy = event->energy;
    cut.materialId = event->materialId;
    cut.sourceEntityId = event->sourceEntityId;
    cut.predictionKey = event->predictionKey;

    const auto enqueueStart = std::chrono::steady_clock::now();
    if (cut.cutId == 0)
        cut.cutId = e->destructible.nextCutId++;
    e->destructible.cuts.push_back(cut);
    e->destructible.health =
        std::max(0.0f, e->destructible.health - event->damage);

    std::vector<MimitaImpact::BooleanCutter> cutters;
    cutters.reserve(e->destructible.cuts.size());
    for (const MimitaImpact::DestructionCut& stored : e->destructible.cuts)
        cutters.push_back(stored.cutter);
    const uint64_t cutCount = e->destructible.cuts.size();
    MimitaImpact::DestructibleAsyncCutWorker::instance().submit(
        e->networkId, e->destructible.baseMesh, std::move(cutters), cutCount);

    const double enqueueMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - enqueueStart).count();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Performance, StructuredLevel::Verbose,
        "physical_entity.cut-queued", std::to_string(event->networkId),
        "client queued a replicated cut for the async geometry worker", 0,
        {{"network_id", event->networkId},
         {"cut_id", event->cutId},
         {"cut_count", cutCount},
         {"enqueue_ms", enqueueMs}});
}

} // namespace MimitaNet
