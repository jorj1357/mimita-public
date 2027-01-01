// 2026-09-30
/* purpose
* Apply replicated destructible physical entities on a remote client. Spawn
* rebuilds the same canonical base the server used (box half extents or a GLB
* import), the cut event appends the same ordered cut, the state packet drives
* the visible transform, and despawn removes the mirror.
* Mirrors are marked serverDriven so the fixed tick never simulates them.
* Does NOT own authority, send packets, or predict cuts on mirrors.
*/

#include "physics/collision-primitives.h"
#include "network/schema/packet-physical.h"
#include "network/multiplayer-context.h"
#include "vehicles/rl-physics-owner.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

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
    bool authoredMirror = false;
    bool authoredIdentity = false;
    std::string authoredBlockId;
    constexpr const char* kAuthoredPrefix = "authored-block:";
    if (std::strncmp(event->modelPath, kAuthoredPrefix,
                     std::strlen(kAuthoredPrefix)) == 0) {
        const std::string encoded =
            event->modelPath + std::strlen(kAuthoredPrefix);
        authoredBlockId = encoded.substr(0, encoded.find('|'));
        authoredIdentity = !authoredBlockId.empty();
    }

    if (event->sourceKind == PHYSICAL_ENTITY_SOURCE_SPHERE)
    {
        // Analytic sphere: no local triangle soup. The client uses the same
        // exact sphere-vs-world and sphere-vs-body paths as the server.
    }
    else if (event->sourceKind == PHYSICAL_ENTITY_SOURCE_GLB &&
        authoredIdentity && (event->reserved & 2u) == 0u)
    {
        // Authored primitive mirror: rebuild the same local shape triangles
        // and keep the authored persistence id. The descriptor carries compact
        // shape parameters so a late-joining client does not depend on its
        // remote map-config snapshot order.
        const std::string encoded =
            event->modelPath + std::strlen(kAuthoredPrefix);
        const size_t separator = encoded.find('|');
        AuthoredBlock local;
        local.position = glm::vec3(0.0f);
        local.rotationEuler = glm::vec3(0.0f);
        bool haveDescriptor = false;
        if (separator != std::string::npos) {
            const auto field = [&](const char* key) -> std::string {
                const std::string needle = std::string("|") + key + "=";
                const size_t start = encoded.find(needle);
                if (start == std::string::npos) return {};
                const size_t valueStart = start + needle.size();
                const size_t end = encoded.find('|', valueStart);
                return encoded.substr(valueStart,
                                      end == std::string::npos ? end : end - valueStart);
            };
            local.shape = field("s");
            const std::string sizeText = field("z");
            if (std::sscanf(sizeText.c_str(), "%f,%f,%f",
                            &local.size.x, &local.size.y, &local.size.z) == 3) {
                haveDescriptor = true;
                try {
                    local.profileAxis = std::stoi(field("a"));
                    local.radiusTop = std::stof(field("rt"));
                    local.segments = std::stoi(field("g"));
                    local.arcDegrees = std::stof(field("c"));
                    local.convex = field("v") == "1";
                    local.profileFlip = field("f") == "1";
                } catch (const std::exception&) {
                    haveDescriptor = false;
                }
            }
            const bool simpleShape =
                local.shape == "cone" || local.shape == "cylinder" ||
                local.shape == "wedge" || local.shape == "sphere";
            if (!simpleShape) haveDescriptor = false;
        }
        if (!haveDescriptor) {
            const AuthoredBlock* authored =
                MapConfigRegistry::instance().findBlock(authoredBlockId);
            if (!authored) {
                bool alreadyQueued = false;
                for (const PhysicalEntitySpawnEventPacket& pending :
                     ctx.pendingAuthoredEntitySpawns)
                    if (pending.networkId == event->networkId)
                        alreadyQueued = true;
                if (!alreadyQueued) {
                    ctx.pendingAuthoredEntitySpawns.push_back(*event);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Important,
                        "physical_entity.authored_spawn_deferred",
                        std::to_string(event->networkId),
                        "authored mirror deferred until remote map config applies",
                        0,
                        nlohmann::json{{"network_id", event->networkId},
                                       {"authored_id", authoredBlockId},
                                       {"model_path", event->modelPath}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                printf("[PHYS CLIENT] spawn deferred authored block=%s reason=not_found\n",
                       authoredBlockId.c_str());
                return;
            }
            local = *authored;
            local.position = glm::vec3(0.0f);
            local.rotationEuler = glm::vec3(0.0f);
        }
        if (!buildAuthoredBlockWorldTriangles(local, base) || base.empty()) {
            printf("[PHYS CLIENT] spawn rejected authored block=%s reason=no_shape_triangles\n",
                   authoredBlockId.c_str());
            return;
        }
        authoredMirror = true;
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
    if (authoredIdentity) {
        // Listen host: the local authoritative body already owns this authored
        // Part's presentation. Do not add a second serverDriven mirror copy.
        const std::string authoredPersistenceId =
            "authored-block:" + authoredBlockId;
        for (const PhysicalEntity& existing : system.entities()) {
            if (!existing.serverDriven &&
                existing.persistenceId == authoredPersistenceId) {
                if (PhysicalEntity* mutableExisting = system.find(existing.id))
                    mutableExisting->networkId = event->networkId;
                return;
            }
        }
    }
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
        // R-RL-NET-01: RocketGPU is server authoritative. The client mirrors
        // the server ball snapshot through the existing timed interpolation
        // path instead of stepping a second independent solver that the
        // server corrections could never reach.
        if (rocketGpuBackendRequested())
        {
            e->serverDriven = true;
            e->clientPredicted = false;
            e->replicate = false;
            e->renderPoseTimed = false;
        }
        else
        {
            e->serverDriven = false;
            e->clientPredicted = true;
            e->replicate = false;
            e->renderPoseTimed = false;
        }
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
        e->angularDamping = ball.angularDamping;
        e->angularDampingOverride = ball.angularDamping;
        e->maxAngularSpeed = std::max(ball.maxAngularSpeed, 0.01f);
        e->maxLinearSpeedOverride =
            ball.maxSpeed > 0.0f ? ball.maxSpeed : 0.0f;
        const float worldGravity = std::fabs(
            MimitaImpact::DestructibleWorldConfig::instance().objectGravity());
        e->gravityScale =
            worldGravity <= 0.01f ? 1.0f : ball.gravityMps2 / worldGravity;
        refreshEntityMassProperties(*e);
    }
    e->modelPath = event->modelPath;
    if (authoredIdentity) {
        e->persistenceId = "authored-block:" + authoredBlockId;
        if (authoredMirror)
            e->shape = PhysicalEntityShape::TriangleMesh;
    }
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
                       {"authored_id", authoredBlockId},
                       {"persistence_id", e->persistenceId},
                       {"local_triangles", e->localTriangles.size()},
                       {"position", {event->position[0], event->position[1],
                                     event->position[2]}}});

    if (MimitaImpact::MaterialConfig::instance().revision() == 0)
        MimitaImpact::MaterialConfig::instance().load();

    if (haveMeshBase)
        MimitaImpact::ImpactSystem::instance().initializeEntityFromMesh(
            *e, std::move(baseMesh), halfExtents, event->materialId);
    else if (!sphere && !authoredMirror)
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

void mpFlushPendingAuthoredEntitySpawns(MultiplayerContext& ctx)
{
    if (ctx.pendingAuthoredEntitySpawns.empty())
        return;
    std::vector<PhysicalEntitySpawnEventPacket> pending =
        std::move(ctx.pendingAuthoredEntitySpawns);
    ctx.pendingAuthoredEntitySpawns.clear();
    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    for (const PhysicalEntitySpawnEventPacket& packet : pending)
    {
        if (system.findByNetworkId(packet.networkId))
            continue;
        mpProcessPhysicalEntitySpawnEventPacket(ctx, &packet);
        bool queuedAgain = false;
        for (const PhysicalEntitySpawnEventPacket& retry :
             ctx.pendingAuthoredEntitySpawns)
            if (retry.networkId == packet.networkId)
                queuedAgain = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "physical_entity.authored_spawn_retried",
            std::to_string(packet.networkId),
            "deferred authored mirror retried after map config apply", 0,
            nlohmann::json{{"network_id", packet.networkId},
                           {"queued_again", queuedAgain},
                           {"mirror_present",
                            system.findByNetworkId(packet.networkId) != nullptr}},
            __FILE__, __LINE__, __FUNCTION__);
    }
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
    const bool removed =
        PhysicalEntitySystem::instance().removeByNetworkId(event->networkId);
    if (removed)
    {
        printf("[PHYS CLIENT] despawn networkId=%u\n", event->networkId);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "physical_entity.mirror_despawned", std::to_string(event->networkId),
            "client removed a replicated physical entity mirror", 0,
            nlohmann::json{{"network_id", event->networkId}});
    }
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
        if (e->persistenceId == "arena-ball" && e->clientPredicted)
        {
            // Locally predicted ball. The server snapshot is the correction
            // source, but it represents a past tick. Compare against the
            // snapshot at its actual age and correct the pose, never the
            // velocity. A velocity spring here braked fast balls (the reported
            // "beach ball") and made a resting ball tremble.
            if (e->lastStateTick != 0 &&
                static_cast<int32_t>(event->header.tick - e->lastStateTick) <= 0)
                continue;

            const double now = physicalStateNowMs();
            // A client main-thread freeze queues ball snapshots. Replaying
            // them walks the ball through stale states and then snaps metres
            // to the fresh state; gen1158 runs 20261210_010036/010056/010115
            // did exactly that. Reject a snapshot that is behind the server
            // tick expected for the elapsed wall time, and label the first
            // fresh snapshot after a local-tick gap as a stall resync rather
            // than a contact divergence.
            const uint64_t localTick =
                PhysicalEntitySystem::instance().simulationTick();
            static uint64_t sLastBallLocalTick = 0;
            static bool sClientStallPending = false;
            if (sLastBallLocalTick != 0 &&
                localTick > sLastBallLocalTick + 30u)
                sClientStallPending = true;
            sLastBallLocalTick = localTick;
            if (e->lastStateTick != 0 && e->lastNetworkPoseMs > 0.0)
            {
                const double elapsedMs =
                    std::max(0.0, now - e->lastNetworkPoseMs);
                // The live server advanced ~54-58 ticks/s in the measured
                // runs; 0.058 with a 45-tick (0.75 s) window tolerates the
                // rate difference without accepting a multi-second backlog.
                const int64_t expectedTick =
                    static_cast<int64_t>(e->lastStateTick) +
                    static_cast<int64_t>(elapsedMs * 0.058);
                const int64_t snapshotAgeTicks =
                    expectedTick - static_cast<int64_t>(event->header.tick);
                if (snapshotAgeTicks > 45)
                {
                    static uint64_t sLastStaleLogTick = 0;
                    if (localTick > sLastStaleLogTick + 60u)
                    {
                        sLastStaleLogTick = localTick;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Network,
                            StructuredLevel::Important,
                            "arena.ball.snapshot.stale",
                            std::to_string(e->networkId),
                            "stale ball snapshot rejected after a client stall",
                            static_cast<uint32_t>(localTick),
                            {{"network_id", e->networkId},
                             {"local_tick", localTick},
                             {"server_tick", event->header.tick},
                             {"last_state_tick", e->lastStateTick},
                             {"snapshot_age_ticks", snapshotAgeTicks},
                             {"elapsed_ms", elapsedMs},
                             {"client_stalled", sClientStallPending}},
                            __FILE__, __LINE__, __func__);
                    }
                    continue;
                }
            }
            // The snapshot represents the server send time. Estimate its age
            // from the measured inter-snapshot interval: half an interval is
            // the expected delay to the middle of the current sample. The old
            // tick-based estimate assumed a 60 Hz server; the live server ran
            // at ~54 Hz, so the estimate drifted to the 100 ms clamp and
            // produced a false ~0.8 m extrapolation error. A server timestamp
            // remains the WAN follow-up; localhost freeplay is the current
            // proof target.
            static double sLastBallSnapshotMs = 0.0;
            const double intervalMs = sLastBallSnapshotMs > 0.0
                ? std::clamp(now - sLastBallSnapshotMs, 1.0, 100.0)
                : 16.7;
            sLastBallSnapshotMs = now;
            const double ageMs = std::min(50.0, intervalMs * 0.5);
            const float age = static_cast<float>(ageMs / 1000.0);

            const glm::vec3 localPosition(e->transform[3]);
            const glm::vec3 localVelocity(e->velocity);
            const float worldGravity =
                MimitaImpact::DestructibleWorldConfig::instance().objectGravity();
            const glm::vec3 expectedServerPosition =
                serverPosition + serverVelocity * age +
                glm::vec3(0.0f, 0.0f,
                          0.5f * worldGravity * e->gravityScale * age * age);
            const glm::vec3 errorVec = expectedServerPosition - localPosition;
            const float error = glm::length(errorVec);
            const float serverSpeed = glm::length(serverVelocity);
            const float serverCenterDistance =
                glm::length(serverPosition - glm::vec3(0.0f, 0.0f, 0.9125f));
            const bool serverResetPose =
                serverCenterDistance < 0.75f && serverSpeed < 1.0f;

            enum class Correction {
                None,
                Position,
                SnapReset,
                SnapStallResync,
                SnapDivergence
            };
            Correction correction = Correction::None;
            if (serverResetPose && error > 0.25f)
                correction = Correction::SnapReset;
            else if (error > 2.0f)
                correction = sClientStallPending
                                 ? Correction::SnapStallResync
                                 : Correction::SnapDivergence;
            else if (error > 0.05f)
                correction = Correction::Position;

            float correctionM = 0.0f;
            const char* mode = "none";
            if (correction == Correction::Position)
            {
                // Move both poses by the same bounded delta so the render
                // interpolation stays continuous. Never touch velocity.
                glm::vec3 delta = errorVec * 0.35f;
                const float deltaLength = glm::length(delta);
                if (deltaLength > 0.05f)
                    delta *= 0.05f / deltaLength;
                correctionM = glm::length(delta);
                e->transform[3] += glm::vec4(delta, 0.0f);
                e->previousTransform[3] += glm::vec4(delta, 0.0f);
                // Physics keeps the exact corrected pose; the render offset
                // hides the step by easing the visible ball into it.
                addPhysicalEntityRenderOffset(*e, -delta);
                mode = "position";
            }
            else if (correction == Correction::SnapReset ||
                     correction == Correction::SnapStallResync ||
                     correction == Correction::SnapDivergence)
            {
                e->transform = glm::mat4_cast(glm::normalize(orientation));
                e->transform[3] = glm::vec4(serverPosition, 1.0f);
                e->previousTransform = e->transform;
                e->orientation = glm::normalize(orientation);
                e->velocity = serverVelocity;
                e->angularVelocity = serverAngular;
                correctionM = error;
                if (correction == Correction::SnapReset)
                    mode = "snap_reset";
                else if (correction == Correction::SnapStallResync)
                    mode = "resync_stall";
                else
                    mode = "snap_divergence";
                // A reset/divergence is a real teleport: snap the visual.
                clearPhysicalEntityRenderOffset(*e);
            }
            // The first accepted snapshot after a detected local-tick gap is
            // the stall resync. Later snapshots are ordinary corrections.
            sClientStallPending = false;

            // The position correction above is bounded and smoothed. Rolling
            // divergence was not: the client kept its own velocity while the
            // server rolled at a different speed/direction, so the next
            // snapshot eventually snapped. When the position is already close,
            // adopt the authoritative velocity/spin on the snapshot boundary.
            // This is a state reset, not the rejected velocity spring.
            const float velocityDelta =
                glm::length(serverVelocity - localVelocity);
            const float angularDelta =
                glm::length(serverAngular - glm::vec3(e->angularVelocity));
            const bool velocityAdopted =
                correction != Correction::SnapReset &&
                correction != Correction::SnapStallResync &&
                correction != Correction::SnapDivergence &&
                error <= 1.0f &&
                (velocityDelta > 0.35f || angularDelta > 1.0f);
            if (velocityAdopted)
            {
                // Blend toward the aged authority instead of hard-setting it.
                // The old 0.01 m/s threshold replaced the client velocity on
                // essentially every snapshot, which read as artificial drag on
                // a rolling or falling ball (run 20261214_011245:
                // 10,702 velocity corrections in 16 minutes).
                e->velocity = glm::mix(glm::vec3(e->velocity), serverVelocity,
                                       0.35f);
                e->angularVelocity = glm::mix(glm::vec3(e->angularVelocity),
                                              serverAngular, 0.35f);
                if (correction == Correction::None)
                    mode = "velocity";
            }

            // R-RL-BALL-CORRECTION-01: every applied correction is recorded.
            // The old 250 ms gate sampled at 4 Hz and hid most corrections.
            if (correction != Correction::None || velocityAdopted)
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "arena.ball.soft_correct", std::to_string(e->networkId),
                    "predicted ball corrected from the aged server snapshot",
                    PhysicalEntitySystem::instance().simulationTick(),
                    {{"network_id", e->networkId},
                     {"local_tick",
                      PhysicalEntitySystem::instance().simulationTick()},
                     {"last_interaction_tick", e->lastInteractionTick},
                     {"server_reset_pose", serverResetPose},
                     {"server_tick", event->header.tick},
                     {"snapshot_age_ms", ageMs},
                     {"correction_mode", mode},
                     {"correction_m", correctionM},
                     {"render_offset_m", glm::length(e->renderOffset)},
                     {"visible_step_m",
                      correction == Correction::Position ? 0.0f : correctionM},
                     {"error_m", error},
                     {"error_vector", {errorVec.x, errorVec.y, errorVec.z}},
                     {"local_position",
                      {localPosition.x, localPosition.y, localPosition.z}},
                     {"server_position",
                      {serverPosition.x, serverPosition.y, serverPosition.z}},
                     {"expected_server_position",
                      {expectedServerPosition.x, expectedServerPosition.y,
                       expectedServerPosition.z}},
                     {"local_velocity",
                      {localVelocity.x, localVelocity.y, localVelocity.z}},
                     {"server_velocity",
                      {serverVelocity.x, serverVelocity.y, serverVelocity.z}},
                     {"velocity_after",
                      {e->velocity.x, e->velocity.y, e->velocity.z}},
                     {"velocity_adopted", velocityAdopted},
                     {"client_stall_resync",
                      correction == Correction::SnapStallResync},
                     {"velocity_delta_mps", velocityDelta},
                     {"angular_delta_rps", angularDelta}},
                    __FILE__, __LINE__, __func__);
            }

            static double sLastHandoffLogMs = 0.0;
            if (now - sLastHandoffLogMs >= 1000.0)
            {
                sLastHandoffLogMs = now;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "arena.ball.handoff", std::to_string(e->networkId),
                    "client/server ball handoff sample", 0,
                    {{"network_id", e->networkId},
                     {"server_tick", event->header.tick},
                     {"snapshot_age_ms", ageMs},
                     {"error_m", error},
                     {"correction_mode", mode},
                     {"local_position",
                      {localPosition.x, localPosition.y, localPosition.z}},
                     {"expected_server_position",
                      {expectedServerPosition.x, expectedServerPosition.y,
                       expectedServerPosition.z}},
                     {"local_velocity",
                      {localVelocity.x, localVelocity.y, localVelocity.z}},
                     {"server_velocity",
                      {serverVelocity.x, serverVelocity.y, serverVelocity.z}}},
                    __FILE__, __LINE__, __func__);
            }

            e->lastNetworkPoseMs = now;
            e->lastStateTick = event->header.tick;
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
        // keep the last pose as previous before writing the new one. An
        // authoritative RocketGPU reset/goal teleport is a real discontinuity:
        // snap that snapshot instead of zipping across the arena.
        const glm::vec3 priorPosition(e->transform[3]);
        const bool teleport = rocketGpuBackendRequested() &&
            glm::length(serverPosition - priorPosition) > 2.0f;
        const glm::mat4 newTransform =
            glm::translate(glm::mat4(1.0f), serverPosition) *
            glm::mat4_cast(glm::normalize(orientation));
        e->previousTransform = teleport ? newTransform : e->transform;
        e->transform = newTransform;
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
            const double minSpan = rocketGpuBackendRequested() ? 8.0 : 20.0;
            const double span = std::clamp(
                measured > 0.0 ? measured : 33.3, minSpan, 100.0);
            e->renderPoseTimed = !teleport;
            if (teleport)
                e->renderOffset = glm::vec3(0.0f);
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
