// 07 31 2026, 21 30
/* purpose
* Implements server-side NPC simulation by reusing the real client NpcSystem.
* Online NPCs therefore behave exactly like local ones: full movement physics on
* the map collision, chase/orbit/strafe/retreat AI, aiming, and firing.
* The existing ServerNpc map is kept as the snapshot/broadcast representation and
* is rebuilt from the simulated NPCs every tick, so all existing damage,
* projectile, and snapshot code paths stay unchanged.
* Does NOT render NPCs, spawn hit effects for the host, or own client prediction.
* Does NOT change packet schemas or the player damage pipeline.
* Player actor-pair capsules follow docs/specs/movement/movement.md#R-MOVE-CROUCH-ANCHOR-01.
*/

#include "combat/player-weapon-runtime.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include <nlohmann/json.hpp>
#include "entities/player-geometry.h"
#include "physics/collision-constants.h"
#include "network/simulation-constants.h"
#include "network/schema/packet-snapshot.h"
#include "network/schema/packet-ids.h"
#include "network/schema/packet-gamemode.h"
#include "network/schema/packet-common.h"
#include "network/schema/packet-combat.h"
#include "network/server.h"
#include "network/server-npc-admission.h"
#include "network/actor-lifecycle.h"
#include "network/server-gamemode.h"
#include "network/server-infinite-collision.h"
#include "gamemode/gamemode.h"
#include "gamemode/match-roles.h"
#include "gamemode/map-config.h"
#include "void-death/void-death.h"

#include "npc/npc.h"
#include "npc/npc-internal.h"
#include "npc/npc-template-runtime.h"
#include "npc/npc-combat.h"
#include "npc/npc-difficulty-config.h"
#include "npc/npc-behavior.h"
#include "npc/npc-navigation.h"
#include "npc/recast-navigation.h"
#include "npc/npc-targeting.h"
#include "hot-reload/module-host.h"
#include "modules/api/npc-behavior-api.h"

#include "debug/structured-log.h"
#include "debug/journal-telemetry.h"
#include "perf/perf.h"
#include "npc/npc-avatar.h"
#include "entities/player.h"
#include "entities/actor-part-transforms.h"
#include "entities/luau-animation-authoring.h"
#include "entities/player-avatar-animations.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "world/world-render.h"
#include "physics/physical-entity.h"
#include "map/map-loader-collision.h"
#include "config/spawn-velocity-config.h"
#include "config/actor-collision-config.h"
#include "game/spawn-utils.h"
#include "physics/movement/physics-collision-shared.h"
#include "physics/movement/physics-collision.h"
#include "physics/movement/actor-final-pose.h"
#include "physics/movement/actor-pair-collision.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-execution.h"
#include "combat/weapon-runtime.h"
#include "network/network-weapons.h"
#include "debug/debug-log.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <future>
#include <limits>
#include <memory>
#include <string>
#include <utility>

#ifdef MIMITA_GAME_DLL
// The game DLL compiles server-npcs.cpp but does not link the EXE-owned
// structured-log.cpp implementation. Until the EXE exports these telemetry
// accessors, the DLL uses the compiled defaults. npc.window still emits; only
// npc.telemetry-window top_types is empty in the DLL. Tracked by
// issue-879697346dab.
namespace MimitaTelemetry {
const NpcTelemetryConfig& npcTelemetryConfig()
{
    static const NpcTelemetryConfig config{};
    return config;
}
std::vector<EventTypeStat> journalEventTypeStats()
{
    return {};
}
} // namespace MimitaTelemetry
#endif

namespace MimitaNet {

// Shared server spawn policy (defined in server-gamemode.cpp).
struct ServerSpawnPolicyPoint
{
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    std::string id;
    std::string tag;
    std::string source;
    size_t sourceIndex = 0;
};

struct ServerSpawnPolicyResult
{
    std::vector<ServerSpawnPolicyPoint> authored;
    std::vector<ServerSpawnPolicyPoint> inherited;
    std::vector<ServerSpawnPolicyPoint> candidates;
    bool completeManifest = false;
    size_t disabledAuthoredExcluded = 0;
    size_t disabledManifestExcluded = 0;
    size_t excludedOpposingAuthored = 0;
    size_t invalidPositionExcluded = 0;
    uint64_t configRevision = 0;
    std::string policy;
};

ServerSpawnPolicyResult serverCollectSpawnPolicy(
    const HeadlessWorld* world, const std::string& spawnGroup,
    bool allowUntagged, bool acceptAnyAuthoredTag,
    const std::vector<glm::vec3>* excludePositions);

// NPC ids admitted by a runtime owner (native disaster primitive or Luau
// actor.spawn). The roster adoption pass must not replace their authored
// role/team/health/avatar with the mode's team_roster profile.
static std::unordered_set<uint32_t> gRuntimeOwnedNpcIds;

static std::future<RecastNavMeshCandidate> gNpcRecastPrewarm;
static std::shared_ptr<World> gNpcRecastPrewarmWorld;

// How long a killed online NPC stays dead before respawning at its spawn
// point. Kept above the 180-tick (3s) fall-over death animation so clients see
// the body freeze, fall over, and disappear before the NPC respawns.
// I WANT IT TO BE CUT OFF like show the death anim AND the alive NPC respawn and moving too
// like just constant action
// constexpr float SERVER_NPC_RESPAWN_SECONDS = 3.5f;
// what if 8 10 2026 we set to be instant so we dont need anim to play before respawn 
// 8 10 2026 keep this its so fun 
constexpr float SERVER_NPC_RESPAWN_SECONDS = 0.01f;

static bool containServerNpcFinalPose(Npc& npc, const World& world,
                                      const char* stage)
{
    ActorFinalPoseResult result;
    bool clear = containActorFinalPose(
        npc.body, world, npc.finalPose, result, 0.02f, stage);
    const uint32_t tick = static_cast<uint32_t>(npc.body.movementSimulationTick);

    // Last-resort recovery for a root trapped inside a closed authored solid.
    // The normal solver already handles ordinary penetration; this bounded push
    // only runs when the root is actually inside a closed volume and still
    // unclear after the normal pass.
    bool safetyPush = false;
    uint32_t safetySolidId = 0;
    glm::vec3 safetyCorrection(0.0f);
    if (!clear && result.rootInsideClosedSolid &&
        pushActorRootOutOfSolid(npc.body, world, 0.05f,
                                &safetyCorrection, &safetySolidId)) {
        safetyPush = true;
        npc.body.updateModelWorldTransforms();
        clear = containActorFinalPose(
            npc.body, world, npc.finalPose, result, 0.02f, stage);
    }
    if (result.pushedOut &&
        tick - npc.finalPoseLastPushoutLogTick >= 30)
    {
        npc.finalPoseLastPushoutLogTick = tick;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.root.pushout", std::to_string(npc.id), stage, tick,
            {{"npc_id", npc.id},
             {"solid_id", result.pushSolidId},
             {"correction", {result.pushCorrection.x,
                              result.pushCorrection.y,
                              result.pushCorrection.z}},
             {"clear", result.clear},
             {"root_inside_closed_solid",
              actorRootInsideClosedSolid(world, npc.body.pos)}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    const bool reset = result.restored || result.usedSafePoint || result.failed;
    const bool penetration = result.initialPenetration > 0.02f;
    const bool stuck = !clear || result.rootInsideClosedSolid;
    if (!reset && !result.budgetExceeded &&
        (!penetration || tick - npc.finalPoseLastPenetrationLogTick < 30)) {
        if (stuck && tick - npc.finalPoseLastPushoutLogTick >= 30) {
            npc.finalPoseLastPushoutLogTick = tick;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.collision.stuck", std::to_string(npc.id), stage, tick,
                {{"npc_id", npc.id},
                 {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
                 {"clear", clear},
                 {"root_inside_closed_solid", result.rootInsideClosedSolid},
                 {"initial_penetration_m", result.initialPenetration},
                 {"final_penetration_m", result.finalPenetration},
                 {"iterations", result.iterations},
                 {"reset_reason", result.resetReason},
                 {"safety_push", safetyPush},
                 {"safety_solid_id", safetySolidId},
                 {"contact_count", result.contacts.size()},
                 {"stage", stage}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return clear;
    }

    nlohmann::json parts = nlohmann::json::array();
    for (const ActorFinalPoseContact& contact : result.contacts)
    {
        parts.push_back({
            {"actor_part", contact.actorPart ? contact.actorPart : ""},
            {"world_triangle", contact.worldTriangle},
            {"point", {contact.point.x, contact.point.y, contact.point.z}},
            {"normal", {contact.normal.x, contact.normal.y, contact.normal.z}},
            {"surface_normal", {contact.surfaceNormal.x,
                                contact.surfaceNormal.y,
                                contact.surfaceNormal.z}},
            {"penetration_m", contact.penetration}});
    }
    if (penetration)
        npc.finalPoseLastPenetrationLogTick = tick;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        reset ? "npc.pose.reset" : "npc.pose.contained",
        std::to_string(npc.id), stage, tick,
        {{"actor", npc.id},
         {"stage", stage},
         {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
         {"initial_penetration_m", result.initialPenetration},
         {"final_penetration_m", result.finalPenetration},
         {"iterations", result.iterations},
         {"correction", {result.correction.x, result.correction.y,
                          result.correction.z}},
         {"clear", clear},
         {"restored", result.restored},
         {"used_safe_point", result.usedSafePoint},
         {"failed", result.failed},
         {"budget_exceeded", result.budgetExceeded},
         {"reset_reason", result.resetReason},
         {"root_inside_closed_solid", result.rootInsideClosedSolid},
         {"safety_push", safetyPush},
         {"safety_solid_id", safetySolidId},
         {"safety_correction", {safetyCorrection.x, safetyCorrection.y,
                                 safetyCorrection.z}},
         {"part_count", result.partCount},
         {"extra_part_count", result.extraPartCount},
         {"skip_reason", result.skipReason},
         {"parts", std::move(parts)}},
        __FILE__, __LINE__, __FUNCTION__);

    if ((!clear || result.rootInsideClosedSolid) &&
        tick - npc.finalPoseLastPushoutLogTick >= 30) {
        npc.finalPoseLastPushoutLogTick = tick;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.collision.stuck", std::to_string(npc.id), stage, tick,
            {{"npc_id", npc.id},
             {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}},
             {"clear", clear},
             {"root_inside_closed_solid", result.rootInsideClosedSolid},
             {"initial_penetration_m", result.initialPenetration},
             {"final_penetration_m", result.finalPenetration},
             {"iterations", result.iterations},
             {"reset_reason", result.resetReason},
             {"safety_push", safetyPush},
             {"safety_solid_id", safetySolidId},
             {"contact_count", result.contacts.size()},
             {"stage", stage}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    return clear;
}

void broadcastNpcDamageEvent(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t tick,
    uint64_t& totalPacketsOut,
    uint32_t shooterPlayerId,
    const ServerNpc& npc,
    int damage,
    bool killed,
    const glm::vec3& origin,
    const glm::vec3& hit,
    const glm::vec3& dir,
    const glm::vec3& normal,
    uint8_t weapon,
    uint8_t attackerEntityType,
    float contactForce,
    uint8_t bodyPart,
    bool punchThrough)
{
    NpcDamageEventPacket ev{};
    ev.header.type = PACKET_NPC_DAMAGE_EVENT;
    ev.header.tick = tick;
    ev.header.playerId = shooterPlayerId;
    ev.eventId = nextReliableGameplayEventId();
    ev.eventSessionId = serverReliableEventSessionId();
    ev.npcEntityId = npc.entityId;
    ev.shooterPlayerId = shooterPlayerId;
    ev.attackerEntityType = attackerEntityType;
    ev.contactForce = contactForce;
    ev.damage = damage;
    ev.npcHealth = npc.health;
    ev.killed = killed ? 1 : 0;
    ev.originX = origin.x; ev.originY = origin.y; ev.originZ = origin.z;
    ev.hitX = hit.x; ev.hitY = hit.y; ev.hitZ = hit.z;
    ev.dirX = dir.x; ev.dirY = dir.y; ev.dirZ = dir.z;
    ev.normalX = normal.x; ev.normalY = normal.y; ev.normalZ = normal.z;
    ev.weapon = weapon;
    ev.impactType = SHOT_IMPACT_ENTITY;
    ev.bodyPart = bodyPart;
    ev.punchThrough = punchThrough ? 1 : 0;

    // NPC damage/kill is reliable: it carries the kill-heal and killfeed, so it
    // must not be lost under packet loss. Retransmits until every client ACKs.
    queueReliableGameplayEventToAll(
        sock, players, &ev, sizeof(ev), ev.eventId, ev.eventSessionId,
        totalPacketsOut);
}

// Isolated navigation route proof. Runs a bounded set of named queries against
// the real map collision via the same adapter the NPCs use, and reports each as
// its own event. This is deliberately separate from NPC-movement evidence: it
// proves the adapter can route on the real map without claiming gameplay.
static void runRecastIsolatedSelfTest(const World& npcWorld,
                                      const HeadlessWorld& hw)
{
    const char* env = std::getenv("MIMITA_NPC_NAV_SELFTEST");
    if (!env || (std::string(env) != "1" && std::string(env) != "true"))
        return;

    RecastNavigationBackend& backend = RecastNavigationBackend::instance();
    const NavigationAgentProfile profile;

    auto emit = [](const char* scenario, const RecastNavigationResult& r) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.nav.selftest", "server",
            r.success ? "route_ok" :
                (r.failure.empty() ? "route_failed" : r.failure.c_str()),
            0,
            nlohmann::json{
                {"scenario", scenario},
                {"available", r.available},
                {"success", r.success},
                {"failure", r.failure},
                {"polygon_count", r.polygonCount},
                {"path_length", r.pathLength},
                {"start_poly_found", r.startPolyFound},
                {"dest_poly_found", r.destPolyFound},
                {"start_projection_m", r.startProjectionDistance},
                {"dest_projection_m", r.destProjectionDistance},
                {"query_ms", r.queryMilliseconds}},
            __FILE__, __LINE__, __FUNCTION__);
    };

    // The exact long route recorded as the P0 blocker in
    // docs/changelog/2026-10-06/20261006_164809/events.jsonl.
    emit("recorded_long_route",
         backend.query(npcWorld, glm::vec3(-868.0f, 122.6f, 2343.4f),
                       glm::vec3(-778.4f, 122.6f, 2349.3f), profile));

    if (hw.spawnPoints.size() >= 2) {
        emit("spawn_to_spawn",
             backend.query(npcWorld, hw.spawnPoints[0].position,
                           hw.spawnPoints[1].position, profile));
    }

    // Invalid input must fail explicitly, never silently project.
    emit("outside_map",
         backend.query(npcWorld, hw.boundsMin + glm::vec3(-5000.0f),
                       hw.boundsMax + glm::vec3(5000.0f), profile));
}

// Startup canary: prove the adopted whole-map mesh can answer every objective
// route. One pair per tick keeps the probe off the bake path and bounds the
// per-tick cost; a disconnected static map produces loud bad events instead of
// NPCs silently walking 8 m stubs.
static void validateRecastConnectivity(const World& world,
                                       const HeadlessWorld& hw)
{
    static uint64_t builtVersion = 0;
    static uint64_t validatedVersion = 0;
    static std::size_t pairCursor = 0;
    static std::vector<std::pair<std::string, glm::vec3>> sources;
    static std::vector<std::pair<std::string, glm::vec3>> destinations;

    const uint64_t version =
        RecastNavigationBackend::instance().navmeshVersion();
    if (version == 0 || version == validatedVersion)
        return;

    if (version != builtVersion) {
        const MapObjectiveConfig& cfg =
            MapConfigRegistry::instance().current();
        if (!cfg.loaded)
            return;
        sources.clear();
        destinations.clear();
        const ServerSpawnPolicyResult spawnPolicy =
            serverCollectSpawnPolicy(&hw, "", true, true, nullptr);
        for (const ServerSpawnPolicyPoint& spawn : spawnPolicy.candidates) {
            if (spawn.tag.empty()) continue;
            bool duplicate = false;
            for (const auto& existing : sources) {
                if (glm::length(existing.second - spawn.position) < 1.0f) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate)
                sources.emplace_back(spawn.tag, spawn.position);
            if (sources.size() >= 4) break;
        }
        for (const BombSite& site : cfg.bombSites) {
            if (site.hasPosition)
                destinations.emplace_back(
                    "bomb_site:" + site.id, site.position);
        }
        if (cfg.payload.present) {
            if (cfg.payload.hasCartOrigin)
                destinations.emplace_back("payload_cart",
                                          cfg.payload.cartOrigin);
            const std::size_t routeStep = std::max<std::size_t>(
                1, cfg.payload.route.size() / 4);
            for (std::size_t i = 0; i < cfg.payload.route.size();
                 i += routeStep) {
                if (cfg.payload.route[i].enabled)
                    destinations.emplace_back(
                        "payload_route:" + cfg.payload.route[i].id,
                        cfg.payload.route[i].position);
            }
        }
        if (sources.empty() || destinations.empty()) {
            // Not an objective map (or no authored spawn tags). Mark complete
            // so a non-objective mode does not rebuild this list every tick.
            builtVersion = version;
            validatedVersion = version;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.navmesh.connectivity", "server", "no_objectives", 0,
                nlohmann::json{{"sources", sources.size()},
                               {"destinations", destinations.size()},
                               {"navmesh_version", version}},
                __FILE__, __LINE__, __FUNCTION__);
            return;
        }
        pairCursor = 0;
        builtVersion = version;
    }

    const std::size_t total = sources.size() * destinations.size();
    if (pairCursor >= total) {
        validatedVersion = version;
        return;
    }
    const std::size_t sourceIndex = pairCursor / destinations.size();
    const std::size_t destIndex = pairCursor % destinations.size();
    ++pairCursor;
    const NavigationAgentProfile profile;
    const RecastNavigationResult route =
        RecastNavigationBackend::instance().query(
            world, sources[sourceIndex].second,
            destinations[destIndex].second, profile);
    const bool reachable = route.success && !route.partial;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.navmesh.connectivity", "server",
        reachable ? "objective_reachable" : "objective_unreachable", 0,
        nlohmann::json{
            {"from_tag", sources[sourceIndex].first},
            {"to_id", destinations[destIndex].first},
            {"from", {sources[sourceIndex].second.x,
                      sources[sourceIndex].second.y,
                      sources[sourceIndex].second.z}},
            {"to", {destinations[destIndex].second.x,
                    destinations[destIndex].second.y,
                    destinations[destIndex].second.z}},
            {"reachable", reachable},
            {"path_length", route.pathLength},
            {"straight_distance", route.straightLineDistance},
            {"polygon_count", route.polygonCount},
            {"navmesh_version", version},
            {"pair_index", pairCursor},
            {"pair_total", total}},
        __FILE__, __LINE__, __FUNCTION__);
}

static void pollNpcRecastPrewarm(const World& world)
{
    if (!gNpcRecastPrewarm.valid() ||
        gNpcRecastPrewarm.wait_for(std::chrono::seconds(0)) !=
            std::future_status::ready)
        return;

    try {
        RecastNavMeshCandidate candidate = gNpcRecastPrewarm.get();
        gNpcRecastPrewarmWorld.reset();
        const RecastNavigationResult nav = candidate.diagnostics();
        const bool adopted = nav.available &&
            RecastNavigationBackend::instance().adopt(
                world, std::move(candidate));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            adopted ? "npc.navmesh.bake-success" : "npc.navmesh.bake-failed",
            "server", adopted ? "prepared" :
                (nav.failure.empty() ? "prewarm_candidate_not_adopted"
                                     : nav.failure.c_str()),
            0,
            nlohmann::json{{"available", nav.available},
                           {"adopted", adopted},
                           {"backend", "recast_detour"},
                           {"build_ms", nav.buildMilliseconds},
                           {"coordinate_system", nav.coordinateSystem},
                           {"failure", nav.failure},
                           {"navmesh_polys", nav.navMeshPolyCount},
                           {"navmesh_verts", nav.navMeshVertCount},
                           {"tile_count", nav.tileCount},
                           {"linked_tiles", nav.linkedTileCount},
                           {"connected_components", nav.connectedComponents},
                           {"triangle_count", nav.sourceTriangleCount},
                           {"walkable_triangles", nav.walkableTriangleCount}},
            __FILE__, __LINE__, __FUNCTION__);
    } catch (const std::exception& e) {
        gNpcRecastPrewarmWorld.reset();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.navmesh.bake-failed", "server", "prewarm_worker_exception",
            0, nlohmann::json{{"failure", e.what()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

static void rebuildNpcSolidBounds(World& npcWorld)
{
    auto& mesh = npcWorld.collision().collisionMesh;
    mesh.solidBounds.clear();
    for (size_t i = 0; i < mesh.triangles.size(); ++i)
    {
        const uint32_t solidId =
            i < mesh.solidIds.size() ? mesh.solidIds[i] : 0u;
        if (solidId == 0 || solidId == kRemovedCollisionSolidId)
            continue;
        const CollisionTriangle& tri = mesh.triangles[i];
        const glm::vec3 mn = glm::min(glm::min(tri.a, tri.b), tri.c);
        const glm::vec3 mx = glm::max(glm::max(tri.a, tri.b), tri.c);
        auto it = mesh.solidBounds.find(solidId);
        if (it == mesh.solidBounds.end())
        {
            mesh.solidBounds.emplace(solidId, AABB{mn, mx});
        }
        else
        {
            it->second.min = glm::min(it->second.min, mn);
            it->second.max = glm::max(it->second.max, mx);
        }
    }
}

void buildNpcWorldCollision(World& npcWorld, const HeadlessWorld& hw,
                            bool allowRecastPrewarm)
{
    serverInfiniteCollisionReset();
    // The headless world is already decimated, unioned, and face-cleaned by the
    // map loader. Re-decimating that output collapses union vertices and can
    // create open seams/T-junctions that the client never sees. Reuse it as-is.
    npcWorld.collision().collisionMesh.triangles.clear();
    npcWorld.collision().collisionMesh.solidIds.clear();
    npcWorld.collision().collisionMesh.streamedTailTriangles = 0;
    npcWorld.collision().collisionMesh.streamedTailSolidIds = 0;
    npcWorld.collision().collisionMesh.streamedChunkCount = 0;
    npcWorld.collision().collisionMesh.triangles.reserve(hw.triangles.size());
    npcWorld.collision().collisionMesh.solidIds.reserve(hw.triangles.size());
    size_t removedTriangles = 0;
    size_t unionTriangles = 0;
    size_t unknownSolidTriangles = 0;
    for (size_t i = 0; i < hw.triangles.size(); ++i)
    {
        const uint32_t solidId =
            i < hw.solidIds.size() ? hw.solidIds[i] : 0u;
        if (solidId == kRemovedCollisionSolidId)
        {
            ++removedTriangles;
            continue;
        }
        if (solidId == kUnionCollisionSolidId)
            ++unionTriangles;
        else if (solidId == 0)
            ++unknownSolidTriangles;
        npcWorld.collision().collisionMesh.triangles.push_back(hw.triangles[i]);
        npcWorld.collision().collisionMesh.solidIds.push_back(solidId);
    }
    for (const auto& active : hw.activeDestructibleNodes)
    {
        const PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(active.second);
        if (!entity)
            continue;
        const EntitySurfaceCacheView surface = cachedEntitySurface(*entity);
        if (!surface.meshCache)
            continue;
        const auto& triangles = surface.meshCache->triangles;
        npcWorld.collision().collisionMesh.triangles.insert(
            npcWorld.collision().collisionMesh.triangles.end(), triangles.begin(),
            triangles.end());
        npcWorld.collision().collisionMesh.solidIds.insert(
            npcWorld.collision().collisionMesh.solidIds.end(), triangles.size(), 0u);
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.collision-world.summary", "server",
        "NPC collision world copied with source solid identity",
        0,
        nlohmann::json{
            {"headless_triangles", hw.triangles.size()},
            {"npc_triangles", npcWorld.collision().collisionMesh.triangles.size()},
            {"removed_triangles", removedTriangles},
            {"union_triangles", unionTriangles},
            {"unknown_solid_triangles", unknownSolidTriangles},
            {"solid_ids_aligned",
             npcWorld.collision().collisionMesh.solidIds.size() ==
                 npcWorld.collision().collisionMesh.triangles.size()}},
        __FILE__, __LINE__, __FUNCTION__);
    npcWorld.collision().collisionChunkSize = hw.collisionChunkSize;
    ++npcWorld.render().renderRevision;
    const auto logCollisionBuildPhase = [&](const char* phase,
                                            bool started,
                                            double durationMs) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.collision-world.phase", phase,
            started ? "NPC collision preparation phase started"
                    : "NPC collision preparation phase completed",
            0,
            nlohmann::json{{"phase", phase},
                           {"result", started ? "started" : "complete"},
                           {"duration_ms", durationMs},
                           {"headless_triangles", hw.triangles.size()}},
            __FILE__, __LINE__, __FUNCTION__);
    };

    auto phaseStarted = std::chrono::steady_clock::now();
    logCollisionBuildPhase("solid_bounds", true, 0.0);
    rebuildNpcSolidBounds(npcWorld);
    double solidBoundsMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - phaseStarted).count();
    logCollisionBuildPhase("solid_bounds", false, solidBoundsMs);

    // Build the same acceleration grids the client builds: chunk cells PLUS
    // the coarse large-triangle grid + sub-grids. Reusing the client builder
    // guarantees server NPC collision can never drift apart from the client's.
    // Without the coarse grid, big map pieces (floors/walls spanning > 256
    // chunks, e.g. chainofjudgement's arena floor and walls) were silently
    // dropped by appendChunkTrianglesForAABB, so server NPCs fell through the
    // floor and shot through walls.
    phaseStarted = std::chrono::steady_clock::now();
    logCollisionBuildPhase("collision_chunks", true, 0.0);
    buildCollisionChunks(npcWorld, nullptr);
    const double collisionChunksMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - phaseStarted).count();
    logCollisionBuildPhase("collision_chunks", false, collisionChunksMs);

    printf("[SERVER NPC WORLD] built CPU collision: triangles=%zu chunks=%zu "
           "largeTris=%zu largeChunks=%zu treeNodes=%zu\n",
           npcWorld.collision().collisionMesh.triangles.size(), npcWorld.collision().collisionChunks.size(),
           npcWorld.collision().collisionLargeTriangles.size(), npcWorld.collision().collisionLargeChunks.size(),
           npcWorld.collision().collisionTree.nodes.size());

    // Prewarm when the mode requests it (allowRecastPrewarm) and the test
    // switch is not disabled. This runs off the startup path; the synchronous
    // bake is skipped in the policy module, so there is no second full-map
    // bake. Modes that do not request it do not pay for it.
    const char* prewarmEnv = std::getenv("MIMITA_NPC_NAV_PREWARM");
    const bool prewarmDisabled =
        prewarmEnv && (std::string(prewarmEnv) == "0" ||
                       std::string(prewarmEnv) == "false");
    if (allowRecastPrewarm && !prewarmDisabled) {
        NavigationAgentProfile profile;
        if (!gNpcRecastPrewarm.valid()) {
            try {
                gNpcRecastPrewarmWorld = std::make_shared<World>(npcWorld);
                const auto snapshot = gNpcRecastPrewarmWorld;
                gNpcRecastPrewarm = std::async(
                    std::launch::async, [snapshot, profile] {
                        return RecastNavMeshCandidate::build(*snapshot, profile);
                    });
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Important,
                    "npc.navmesh.prewarm", "server",
                    "navmesh prewarm queued off the startup path", 0,
                    nlohmann::json{{"result", "started"},
                                   {"triangle_count",
                                    npcWorld.collision().collisionMesh.triangles.size()}},
                    __FILE__, __LINE__, __FUNCTION__);
            } catch (const std::exception& e) {
                gNpcRecastPrewarmWorld.reset();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Important,
                    "npc.navmesh.prewarm", "server",
                    "navmesh prewarm worker could not start", 0,
                    nlohmann::json{{"result", "start_failed"},
                                   {"failure", e.what()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    runRecastIsolatedSelfTest(npcWorld, hw);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        allowRecastPrewarm && !prewarmDisabled
            ? "npc.navmesh.prewarm" : "npc.navmesh.prewarm-skipped",
        "server",
        allowRecastPrewarm && !prewarmDisabled
            ? "navmesh prewarm allowed"
            : (prewarmDisabled ? "prewarm disabled by MIMITA_NPC_NAV_PREWARM"
                               : "no active NPC user; prewarm deferred"),
        0, nlohmann::json{{"allow_recast_prewarm", allowRecastPrewarm},
                          {"prewarm_disabled", prewarmDisabled}},
        __FILE__, __LINE__, __FUNCTION__);
}

bool buildNpcWorldCollisionDetached(
    World& npcWorld, const HeadlessWorld& hw,
    const std::vector<CollisionTriangle>& destructibleSurfaceTriangles,
    bool buildRecast, const NavigationAgentProfile& recastProfile,
    RecastNavMeshCandidate* navOut)
{
    npcWorld.collision().collisionMesh.triangles.clear();
    npcWorld.collision().collisionMesh.solidIds.clear();
    npcWorld.collision().collisionMesh.triangles.reserve(hw.triangles.size() +
                                             destructibleSurfaceTriangles.size());
    npcWorld.collision().collisionMesh.solidIds.reserve(hw.triangles.size() +
                                            destructibleSurfaceTriangles.size());
    for (size_t i = 0; i < hw.triangles.size(); ++i) {
        const uint32_t solidId =
            i < hw.solidIds.size() ? hw.solidIds[i] : 0u;
        if (solidId == kRemovedCollisionSolidId)
            continue;
        npcWorld.collision().collisionMesh.triangles.push_back(hw.triangles[i]);
        npcWorld.collision().collisionMesh.solidIds.push_back(solidId);
    }
    npcWorld.collision().collisionMesh.triangles.insert(
        npcWorld.collision().collisionMesh.triangles.end(),
        destructibleSurfaceTriangles.begin(), destructibleSurfaceTriangles.end());
    npcWorld.collision().collisionMesh.solidIds.insert(
        npcWorld.collision().collisionMesh.solidIds.end(),
        destructibleSurfaceTriangles.size(), 0u);
    npcWorld.collision().collisionChunkSize = hw.collisionChunkSize;
    ++npcWorld.render().renderRevision;
    rebuildNpcSolidBounds(npcWorld);
    buildCollisionChunks(npcWorld, nullptr);
    if (buildRecast) {
        // Test-scoped opt-out for issue-285dfe0720b5: the synchronous recast
        // bake in the world-rebuild worker is pathologically slow on the
        // current navigation code and blocks server startup. Freeplay has no
        // NPCs, so a run may skip the bake with MIMITA_NPC_NAV_PREWARM=0.
        const char* prewarmEnv = std::getenv("MIMITA_NPC_NAV_PREWARM");
        const bool recastDisabled =
            prewarmEnv && (std::string(prewarmEnv) == "0" ||
                           std::string(prewarmEnv) == "false");
        if (recastDisabled) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.navmesh.rebuild-skipped", "server",
                "world-rebuild recast bake skipped by MIMITA_NPC_NAV_PREWARM",
                0,
                nlohmann::json{{"reason", "MIMITA_NPC_NAV_PREWARM"},
                               {"triangle_count",
                                npcWorld.collision().collisionMesh.triangles.size()}},
                __FILE__, __LINE__, __FUNCTION__);
            return true;
        }
        if (!navOut)
            return false;
        *navOut = RecastNavMeshCandidate::build(npcWorld, recastProfile);
        if (!navOut->valid())
            return false;
    }
    return true;
}

// Adopt newly spawned ServerNpc entries (from npc_spawn requests or startup)
// into the real NpcSystem so they get full AI simulation.
static void applyRoleStartingAmmo(Npc& npc, const ActorSpawnProfile& profile);

struct NpcSpawnResolution
{
    glm::vec3 safeSpawn{0.0f};
    bool rawInside = false;
    bool safeInside = false;
    bool cached = false;
    double safeSpawnResolveMs = 0.0;
    double rawInsideMs = 0.0;
    double safeInsideMs = 0.0;
};

static NpcSpawnResolution resolveNpcSpawnCached(const World& world,
                                                uint32_t npcId,
                                                const glm::vec3& rawSpawn)
{
    struct CacheEntry
    {
        glm::vec3 rawSpawn{0.0f};
        NpcSpawnResolution resolution;
        std::uint64_t geometrySignature = 0;
    };
    static std::unordered_map<uint32_t, CacheEntry> cache;
    const std::uint64_t geometrySignature =
        world.render().renderRevision * 1315423911ull ^
        static_cast<std::uint64_t>(world.collision().collisionMesh.triangles.size());
    auto it = cache.find(npcId);
    if (it != cache.end() &&
        it->second.geometrySignature == geometrySignature &&
        glm::all(glm::equal(it->second.rawSpawn, rawSpawn)))
    {
        NpcSpawnResolution cached = it->second.resolution;
        cached.cached = true;
        return cached;
    }
    NpcSpawnResolution resolution;
    // A respawn can run inside the fixed tick. Bound the candidate search so a
    // bad raw spawn cannot stall gameplay. Spawn resolution must inspect more
    // nearby lift/ring candidates before it falls back to the raw point; keep
    // the existing 25 ms time bound so this cannot consume a whole extra tick.
    const auto safeSpawnStart = std::chrono::steady_clock::now();
    resolution.safeSpawn =
        resolveSafeStandingSpawn(world, rawSpawn, 0.60f, 2.0f, 128, 25.0);
    const double safeSpawnResolveMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - safeSpawnStart).count();
    const auto rawInsideStart = std::chrono::steady_clock::now();
    resolution.rawInside = worldPointInsideSolid(world, rawSpawn);
    const double rawInsideMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - rawInsideStart).count();
    const auto safeInsideStart = std::chrono::steady_clock::now();
    resolution.safeInside = worldPointInsideSolid(world, resolution.safeSpawn);
    const double safeInsideMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - safeInsideStart).count();
    resolution.safeSpawnResolveMs = safeSpawnResolveMs;
    resolution.rawInsideMs = rawInsideMs;
    resolution.safeInsideMs = safeInsideMs;
    cache[npcId] = CacheEntry{rawSpawn, resolution, geometrySignature};
    return resolution;
}

static void adoptNewServerNpcs(const std::unordered_map<uint32_t, ServerNpc>& npcs,
                               NpcSystem& npcSystem,
                               std::unordered_set<uint32_t>& npcIdsAlive,
                               const World& world)
{
    const auto adoptionStart = std::chrono::steady_clock::now();
    double simulatedIdLookupMs = 0.0;
    double spawnResolutionMs = 0.0;
    double npcSpawnMs = 0.0;
    double roleProfileResolveMs = 0.0;
    double npcProfileApplyMs = 0.0;
    double structuredLogMs = 0.0;
    double modeRoleAssignmentMs = 0.0;
    size_t adoptionCandidates = 0;
    size_t newlySimulated = 0;
    size_t deferredAdoptions = 0;
    // A full 99-actor roster costs ~156 ms to adopt (measured gen 971:
    // npc.adoption.breakdown). That is a hard fixed-tick stall, so adoption is
    // spread across ticks under this budget instead of run in one tick. A
    // deferred actor is simply not inserted into npcIdsAlive; the same pass
    // picks it up next tick.
    constexpr size_t kMaxAdoptionsPerTick = 8;
    constexpr double kAdoptionBudgetMs = 6.0;
    const auto adoptionElapsedMs = [&adoptionStart]() {
        return std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - adoptionStart).count();
    };
    static bool sRosterAdoptionDeferred = false;
    static std::chrono::steady_clock::time_point sRosterDeferStart;
    for (const auto& kv : npcs)
    {
        ++adoptionCandidates;
        bool alreadySimulated = false;
        auto phaseStart = std::chrono::steady_clock::now();
        for (const Npc& n : npcSystem.all())
        {
            if (n.id == kv.first) { alreadySimulated = true; break; }
        }
        simulatedIdLookupMs += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - phaseStart).count();
        const bool alreadyTracked = npcIdsAlive.find(kv.first) != npcIdsAlive.end();
        if (alreadyTracked && !alreadySimulated)
            continue;
        if (!alreadySimulated &&
            (newlySimulated >= kMaxAdoptionsPerTick ||
             adoptionElapsedMs() >= kAdoptionBudgetMs))
        {
            ++deferredAdoptions;
            continue;
        }
        npcIdsAlive.insert(kv.first);
        // A runtime owner already finalized this body and its role identity.
        // Skip the mode roster adoption path so team_roster cannot overwrite
        // the authored team/health/avatar/loadout.
        if (gRuntimeOwnedNpcIds.count(kv.first))
            continue;
        if (!alreadySimulated)
        {
            ++newlySimulated;
            const glm::vec3 rawSpawn = kv.second.pos;
            phaseStart = std::chrono::steady_clock::now();
            const NpcSpawnResolution resolved =
                resolveNpcSpawnCached(world, kv.first, rawSpawn);
            spawnResolutionMs += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - phaseStart).count();
            const glm::vec3& safeSpawn = resolved.safeSpawn;
            phaseStart = std::chrono::steady_clock::now();
            npcSystem.spawnNpc(kv.first, kv.second.difficulty, safeSpawn);
            npcSpawnMs += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - phaseStart).count();
            phaseStart = std::chrono::steady_clock::now();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.spawn.resolved", std::to_string(kv.first),
                "npc startup spawn validated against static geometry",
                0,
                nlohmann::json{
                    {"npc_id", kv.first},
                    {"mode", serverGamemodeState().matchMode},
                    {"raw", {rawSpawn.x, rawSpawn.y, rawSpawn.z}},
                    {"safe", {safeSpawn.x, safeSpawn.y, safeSpawn.z}},
                    {"raw_inside_solid", resolved.rawInside},
                    {"safe_inside_solid", resolved.safeInside},
                    {"cached", resolved.cached},
                    {"safe_spawn_resolve_ms", resolved.safeSpawnResolveMs},
                    {"raw_inside_query_ms", resolved.rawInsideMs},
                    {"safe_inside_query_ms", resolved.safeInsideMs},
                    {"collision_triangles", world.collision().collisionMesh.triangles.size()},
                    {"solid_bounds", world.collision().collisionMesh.solidBounds.size()},
                    {"corrected_m", glm::length(safeSpawn - rawSpawn)}},
                __FILE__, __LINE__, __FUNCTION__);
            structuredLogMs += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - phaseStart).count();
        }
        // Map-mode startup NPCs can exist before the managed match roster is
        // built. Give them the configured NPC team role before resolving their
        // spawn profile, so role movement presets apply in Sandbox too.
        ServerGamemodeState& modeState = serverGamemodeState();
        bool assignedModeRole = false;
        phaseStart = std::chrono::steady_clock::now();
        if (modeState.matchActors.find(kv.first) == modeState.matchActors.end()) {
            const Gamemode& mode = GamemodeRegistry::instance().get(modeState.matchMode);
            for (size_t teamIndex = 0; teamIndex < mode.teams.size(); ++teamIndex) {
                const GamemodeTeam& team = mode.teams[teamIndex];
                if (!team.npcs) continue;
                const std::string& roleId = team.npcRole.empty() ? team.role : team.npcRole;
                const MatchRoleDefinition* role = roleId.empty()
                    ? nullptr : MatchRoleRegistry::instance().get(roleId);
                if (!role) continue;

                ActorMatchDescriptor descriptor;
                descriptor.controller = ActorController::Npc;
                descriptor.state = ActorState::Alive;
                descriptor.teamId = static_cast<int>(teamIndex);
                descriptor.roleId = role->id;
                descriptor.movementProfileId = role->movementPreset;
                descriptor.weaponProfileId = role->weaponSet;
                modeState.matchActors[kv.first] = std::move(descriptor);
                modeState.matchTeams[kv.first] = static_cast<int>(teamIndex);
                assignedModeRole = true;
                break;
            }
        }
        modeRoleAssignmentMs += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - phaseStart).count();
        if (alreadySimulated && !assignedModeRole)
            continue;
        // Apply the role profile (health, movement, avatar, behavior, loadout)
        // so a roster NPC gets its intended first life. Shared with the
        // gamemode spawn-reset path; no CS-only branch.
        phaseStart = std::chrono::steady_clock::now();
        const ActorSpawnProfile profile = serverResolveActorSpawnProfile(kv.first);
        roleProfileResolveMs += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - phaseStart).count();
        const Gamemode& mode = GamemodeRegistry::instance().get(modeState.matchMode);
        const auto actorProfile = modeState.matchActors.find(kv.first);
        const int resolvedTeam = actorProfile != modeState.matchActors.end()
            ? actorProfile->second.teamId : kv.second.matchTeam;
        phaseStart = std::chrono::steady_clock::now();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcCombat, StructuredLevel::Important,
            "npc.roster-profile-resolved", std::to_string(kv.first),
            "npc-adopt", modeState.currentServerTick,
            nlohmann::json{
                {"actor", kv.first},
                {"team", resolvedTeam},
                {"role", profile.roleId},
                {"profile", profile.behaviorProfileId},
                {"movement_preset", profile.movementPreset},
                {"actor_preset", profile.actorPresetId},
                {"mode", modeState.matchMode},
                {"mode_preset", mode.actorPresetId},
                {"weapon_set_id", profile.weaponSetId},
                {"weapon_count", profile.weapons.size()},
                {"weapons", profile.weapons},
                {"source", "serverResolveActorSpawnProfile"}},
            __FILE__, __LINE__, __FUNCTION__);
        structuredLogMs += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - phaseStart).count();
        // Apply the healthall override to the newly adopted real NPC body.
        phaseStart = std::chrono::steady_clock::now();
        // Find the body first and process exactly one actor. Do not hold the
        // NpcSystem iterator across finalizeServerNpcSpawn: spawn finalization
        // can allocate and grow the NpcSystem vector, which invalidated the
        // iterator and crashed the next increment (game-g848/849
        // adoptNewServerNpcs, server-npcs.cpp:795).
        Npc* adoptedNpc = nullptr;
        for (Npc& n : npcSystem.all())
        {
            if (n.id == kv.first)
            {
                adoptedNpc = &n;
                break;
            }
        }
        if (adoptedNpc)
        {
            Npc& n = *adoptedNpc;
            MimitaNpcTemplate::Binding templateBinding;
            const bool templateBound =
                MimitaNpcTemplate::getBinding(n.id, templateBinding);
            // Authoritative team lives on the real body too, so the
            // per-tick mirror rebuild and the local brain both see it.
            n.body.matchTeam = resolvedTeam;
            if (serverGameOverrides().maxHpOverride > 0)
            {
                n.body.maxHp = serverGameOverrides().maxHpOverride;
                n.body.currentHp = n.body.maxHp;
            }
            else if (profile.health > 0)
            {
                n.body.maxHp = profile.health;
                n.body.currentHp = n.body.maxHp;
            }
            n.movementProfileId = profile.movementPreset;
            n.actorPresetId = profile.actorPresetId;
            serverMarkActorPresetApplied(n.id, profile.actorPresetId);
            if (!templateBound && !profile.avatarName.empty())
                n.avatarName = profile.avatarName;
            if (!templateBound)
            {
                n.behaviorProfileId = profile.behaviorProfileId;
                n.behavior = resolveNpcBehavior(profile.behaviorProfileId);
                npcApplyBehaviorDifficulty(n);
                if (n.behavior.active && n.behavior.aggression >= 0.0f)
                    n.tuning.aggression = n.behavior.aggression;
            }
            if (!profile.weapons.empty())
                npcApplyLoadout(n, profile.weapons, profile.startingWeapon);
            applyRoleStartingAmmo(n, profile);
            // A declared disaster owns the NPC loadout for this life. Pure
            // data lookup from replicated state; never a mode-name branch.
            if (!serverGamemodeState().communityWeaponSetExplicit) {
                if (const std::string* disasterWeapon =
                        MimitaGamemode::disasterWeaponForActor(
                            serverGamemodeState().disaster, n.id))
                    npcApplyLoadout(n, {*disasterWeapon}, *disasterWeapon);
            }
            finalizeServerNpcSpawn(n, ActorSpawnReason::NpcCreate);
        }
        npcProfileApplyMs += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - phaseStart).count();
    }
    const double adoptionMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - adoptionStart).count();
    // Adoption evidence: the per-tick cap must bound the roster pass and must
    // not lose an actor. roster-ready is a one-shot when the last deferred
    // actor is adopted.
    const uint32_t adoptionTick = serverGamemodeState().currentServerTick;
    // Only a real roster batch arms roster-ready; a single deferred map NPC was
    // firing a false "roster complete" at npc_system_size 1.
    const bool rosterBatch = newlySimulated + deferredAdoptions >= 8;
    if (deferredAdoptions > 0)
    {
        if (rosterBatch && !sRosterAdoptionDeferred)
        {
            sRosterAdoptionDeferred = true;
            sRosterDeferStart = std::chrono::steady_clock::now();
        }
        static uint64_t sLastAmortizedLogMs = 0;
        const uint64_t nowMs = static_cast<uint64_t>(std::chrono::duration_cast<
            std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        if (nowMs - sLastAmortizedLogMs >= 1000)
        {
            sLastAmortizedLogMs = nowMs;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Performance, StructuredLevel::Important,
                "server.tick.spawn-amortized", "server",
                "npc roster adoption spread across ticks", adoptionTick,
                nlohmann::json{{"phase", "npc_adoption"},
                               {"queued", deferredAdoptions},
                               {"spawned_this_tick", newlySimulated},
                               {"cap", kMaxAdoptionsPerTick},
                               {"budget_ms", kAdoptionBudgetMs},
                               {"elapsed_ms", adoptionMs},
                               {"npc_system_size", npcSystem.all().size()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    else if (sRosterAdoptionDeferred)
    {
        sRosterAdoptionDeferred = false;
        const double fillMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - sRosterDeferStart).count();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "server.spawn.roster-ready", "server",
            "deferred npc roster adoption complete", adoptionTick,
            nlohmann::json{{"phase", "npc_adoption"},
                           {"npcs", npcs.size()},
                           {"npc_system_size", npcSystem.all().size()},
                           {"fill_ms", fillMs},
                           {"roster_complete", true}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (adoptionMs >= 50.0)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.adoption.breakdown", "server",
            "server NPC adoption subphase timing", 0,
            nlohmann::json{{"total_ms", adoptionMs},
                           {"candidate_count", adoptionCandidates},
                           {"newly_simulated_count", newlySimulated},
                           {"npc_system_size", npcSystem.all().size()},
                           {"simulated_id_lookup_ms", simulatedIdLookupMs},
                           {"spawn_resolution_ms", spawnResolutionMs},
                           {"npc_spawn_ms", npcSpawnMs},
                           {"role_profile_resolve_ms", roleProfileResolveMs},
                           {"npc_profile_apply_ms", npcProfileApplyMs},
                           {"structured_log_ms", structuredLogMs},
                           {"mode_role_assignment_ms", modeRoleAssignmentMs}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

static void applyRoleStartingAmmo(Npc& npc, const ActorSpawnProfile& profile)
{
    for (auto& entry : npc.body.weaponRuntimeState().runtimes) {
        const auto it = profile.weaponAmmo.find(entry.first);
        if (it == profile.weaponAmmo.end()) continue;
        if (it->second.first >= 0) entry.second.currentAmmo = it->second.first;
        if (it->second.second >= 0) entry.second.reserveAmmo = it->second.second;
    }
}

// Destroy real NPCs whose ServerNpc was removed this tick (killed / void death)
// and echo authoritative health + knockback from the ServerNpc map into the
// real NPC bodies (the map is the damage target for existing server code).
static void syncServerNpcDamageToNpc(const std::unordered_map<uint32_t, ServerNpc>& npcs,
                                     NpcSystem& npcSystem,
                                     std::unordered_set<uint32_t>& npcIdsAlive)
{
    for (auto it = npcIdsAlive.begin(); it != npcIdsAlive.end(); )
    {
        if (npcs.find(*it) == npcs.end())
        {
            npcSystem.destroySelected({*it});
            it = npcIdsAlive.erase(it);
        }
        else
        {
            ++it;
        }
    }
    for (const auto& kv : npcs)
    {
        for (Npc& n : npcSystem.all())
        {
            if (n.id != kv.first) continue;
            if (n.body.currentHp != kv.second.health)
                n.body.currentHp = kv.second.health;
            if (glm::length(kv.second.knockbackImpulse) > 0.05f)
                n.body.externalImpulse += kv.second.knockbackImpulse;
            // A killed ServerNpc must stop acting immediately and start its
            // respawn countdown. updateOneNpc early-returns on dead, so the
            // body freezes until respawnServerNpc resets it.
            if (kv.second.health <= 0 && !n.body.dead)
            {
                n.body.currentHp = 0;
                n.body.dead = true;
                n.body.respawnTimer = serverActorRespawnsEnabled(n.id)
                    ? serverActorRespawnSeconds(n.id) : -1.0f;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcCombat, StructuredLevel::Important,
                    "npc.death", std::to_string(n.id), "health_depleted",
                    (uint32_t)(n.sensors.time * 60.0f),
                    nlohmann::json{
                        {"actor", n.id},
                        {"team", n.body.matchTeam},
                        {"profile", n.behaviorProfileId},
                        {"preset", n.actorPresetId},
                        {"killed_by", n.body.killedBy},
                        {"respawn_seconds", n.body.respawnTimer},
                        {"position", {n.body.pos.x, n.body.pos.y, n.body.pos.z}}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            break;
        }
    }
}

static bool applyAuthoredNpcTemplateIdentity(Npc& npc)
{
    // R-NPC-TEMPLATE-UPDATE-01: the authored template owns the live instance
    // appearance/movement after shared spawn, adoption, or respawn profile
    // resolution; explicit script behavior (for example idle) stays on the
    // instance and is not replaced by a generic combat profile.
    MimitaNpcTemplate::Binding binding;
    if (!MimitaNpcTemplate::getBinding(npc.id, binding))
        return false;
    MimitaNpcTemplate::TemplateData tmpl;
    if (!MimitaNpcTemplate::findTemplate(binding.templateId, tmpl) ||
        !tmpl.enabled)
        return false;
    if (!tmpl.appearance.empty())
    {
        npc.avatarName = tmpl.appearance;
        npc.avatarIsPlaceholder = false;
    }
    if (!tmpl.movementProfile.empty())
        npc.movementProfileId = tmpl.movementProfile;
    return true;
}

void finalizeServerNpcSpawn(Npc& npc, ActorSpawnReason reason)
{
    npc.finalPose = ActorFinalPoseState{};
    npc.finalPosePenetrating = false;
    npc.finalPoseLastPenetrationLogTick = 0;
    npc.spawnPosePending = true;
    const ServerGamemodeState& modeState = serverGamemodeState();
    const Gamemode& mode = GamemodeRegistry::instance().get(modeState.matchMode);
    if (mode.npcAvatar.configured) {
        // The constructor's generic per-life avatar is only a local/sandbox
        // placeholder. Never let it appear as the previous avatar for a mode's
        // first selection; respawns keep the real previous avatar so
        // keep_per_npc still works.
        if (npc.avatarIsPlaceholder)
            npc.avatarName.clear();
        const ActorSpawnProfile profile = serverResolveActorSpawnProfile(npc.id);
        assignNpcAvatarForMode(npc, mode.npcAvatar, modeState.matchMode,
                               profile.avatarForced ? profile.avatarName : "",
                               profile.allowedAvatars,
                               profile.deniedAvatars);
        npc.avatarIsPlaceholder = false;
    } else {
        const ActorSpawnProfile profile = serverResolveActorSpawnProfile(npc.id);
        if (!profile.avatarName.empty())
            npc.avatarName = profile.avatarName;
        else
            assignNpcAvatar(npc);
        npc.avatarIsPlaceholder = false;
    }
    applyAuthoredNpcTemplateIdentity(npc);
    npc.wakeupTimer = static_cast<float>(
        NpcDifficultyConfig::instance().settings().spawnActionDelayTicks) / 60.0f;

    ActorSpawnEvent lifecycleEvent;
    lifecycleEvent.entityId = npc.id;
    lifecycleEvent.actorKind = ActorKind::Npc;
    lifecycleEvent.reason = reason;
    lifecycleEvent.transformEpoch = npc.transformEpoch;
    lifecycleEvent.position = npc.body.pos;
    lifecycleEvent.lookDirection = glm::vec3(std::cos(npc.body.yaw),
                                             std::sin(npc.body.yaw), 0.0f);
    lifecycleEvent = finalizeActorSpawn(lifecycleEvent, npc.avatarName.c_str());
    npc.body.yaw = std::atan2(lifecycleEvent.lookDirection.y,
                              lifecycleEvent.lookDirection.x);
    npc.body.vel = lifecycleEvent.velocity;
    npc.body.externalImpulse = glm::vec3(0.0f);
    npc.body.dead = false;
    npc.body.respawnTimer = 0.0f;
    serverMeleeResetNpcForSpawn(npc.id);
    // Melee/Payload: grant the mode's spawn protection on NPC respawn.
    {
        const ServerGamemodeState& mode = serverGamemodeState();
        const uint32_t protection = mode.payloadMode
            ? (uint32_t)std::max(0, mode.payloadSpawnProtectionTicks) : 60u;
        serverActorNoteSpawn(npc.id, protection);
    }
    npc.body.syncLegacyStateToLayers();
    npc.body.updateModelWorldTransforms();
}

void admitServerNpc(std::unordered_map<uint32_t, ServerNpc>& npcs,
                    const Npc& npc, const char* source)
{
    if (npc.id == 0)
        return;
    ServerNpc record;
    record.entityId = npc.id;
    record.transformEpoch = npc.transformEpoch;
    record.name = npc.body.username.empty()
        ? "NPC " + std::to_string(npc.id)
        : npc.body.username;
    record.avatarName = npc.avatarName;
    record.pos = npc.body.pos;
    record.vel = npc.body.vel;
    {
        glm::vec3 aim = npc.lastAcceptedInput.camForward;
        if (glm::length(aim) < 0.001f) aim = npc.currentFacing;
        if (glm::length(aim) < 0.001f) aim = glm::vec3(1.0f, 0.0f, 0.0f);
        record.aim = glm::normalize(aim);
    }
    record.yaw = npc.body.yaw;
    record.sizeScale = npc.body.sizeScale;
    record.health = npc.body.currentHp;
    record.matchTeam = npc.body.matchTeam;
    record.onGround = npc.body.ground.hasWorldContact;
    record.difficulty = npc.difficulty;
    record.equippedSlot = npc.body.equippedSlot;
    record.equippedWeaponId = npc.body.equippedWeaponId;

    gRuntimeOwnedNpcIds.insert(npc.id);
    const auto existing = npcs.find(npc.id);
    const bool alreadyTracked = existing != npcs.end();
    if (alreadyTracked)
    {
        // The caller may be re-admitting a body that already owns a snapshot
        // record (for example after finalize or a runtime revision). Keep the
        // record's history/body/serial state and only refresh identity fields.
        ServerNpc& current = existing->second;
        current.transformEpoch = record.transformEpoch;
        if (current.name.empty()) current.name = record.name;
        if (current.avatarName.empty()) current.avatarName = record.avatarName;
        current.pos = record.pos;
        current.vel = record.vel;
        current.aim = record.aim;
        current.yaw = record.yaw;
        current.sizeScale = record.sizeScale;
        current.health = record.health;
        current.matchTeam = record.matchTeam;
        current.onGround = record.onGround;
        current.difficulty = record.difficulty;
        current.equippedSlot = record.equippedSlot;
        current.equippedWeaponId = record.equippedWeaponId;
    }
    else
    {
        npcs.emplace(record.entityId, std::move(record));
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "server.npc.admitted", std::to_string(npc.id),
        "runtime NPC admitted to the authoritative snapshot map", 0,
        nlohmann::json{{"actor_id", npc.id},
                       {"name", npc.body.username},
                       {"team", npc.body.matchTeam},
                       {"health", npc.body.currentHp},
                       {"avatar", npc.avatarName},
                       {"source", source ? source : ""},
                       {"already_tracked", alreadyTracked},
                       {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
}

// Reset a killed server NPC body back to full health at its spawn point so the
// snapshot pipeline re-admits it (rebuildServerNpcMap skips dead bodies).
static void respawnServerNpc(Npc& npc, const World& world)
{
    const glm::vec3 rawSpawn = effectiveServerSpawn(npc.body.respawnPosition);
    const NpcSpawnResolution resolved =
        resolveNpcSpawnCached(world, npc.id, rawSpawn);
    const glm::vec3& spawnPos = resolved.safeSpawn;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.spawn.resolved", std::to_string(npc.id),
        "npc respawn validated against static geometry",
        static_cast<uint32_t>(npc.body.movementSimulationTick),
        nlohmann::json{
            {"npc_id", npc.id},
            {"mode", serverGamemodeState().matchMode},
            {"raw", {rawSpawn.x, rawSpawn.y, rawSpawn.z}},
            {"safe", {spawnPos.x, spawnPos.y, spawnPos.z}},
            {"raw_inside_solid", resolved.rawInside},
            {"safe_inside_solid", resolved.safeInside},
            {"cached", resolved.cached},
            {"corrected_m", glm::length(spawnPos - rawSpawn)}},
        __FILE__, __LINE__, __FUNCTION__);
    npc.body.pos = spawnPos;
    npc.body.respawnPosition = spawnPos;
    // New life: bump the lifecycle counter so clients detect the respawn.
    npc.transformEpoch = static_cast<uint16_t>((npc.transformEpoch % 65535) + 1);
    const Gamemode& mode = GamemodeRegistry::instance().get(serverGamemodeState().matchMode);
    // Reapply the actor's role stats/loadout for the new life so role identity
    // is never lost across respawn.
    const ActorSpawnProfile profile = serverResolveActorSpawnProfile(npc.id);
    if (!mode.npcAvatar.configured && !profile.avatarName.empty())
        npc.avatarName = profile.avatarName;
    const int overrideHp = serverGameOverrides().maxHpOverride;
    const int maxHp = overrideHp > 0 ? overrideHp
        : (profile.health > 0 ? profile.health : npc.body.maxHp);
    npc.body.maxHp = maxHp;
    npc.body.currentHp = maxHp;
    npc.movementProfileId = profile.movementPreset;
    npc.actorPresetId = profile.actorPresetId;
    serverMarkActorPresetApplied(npc.id, profile.actorPresetId);
    applyAuthoredNpcTemplateIdentity(npc);
    npc.navigator.reset();
    npc.hasStaggeredNavResult = false;
    npc.hasTargetScanSnapshot = false;
    npc.hasCachedServerTarget = false;
    npc.hasSenseSnapshot = false;
    npc.pendingThinkingDt = 0.0f;
    npc.traversal.reset();
    npc.prevHadTarget = false;
    npc.reactionTimer = 0.0f;
    npc.serverTargetId = 0;
    npc.lastNavGoalKind = -1;  // re-emit npc.goal-changed for the new life
    npc.lastNavGoalActor = 0;
    npc.lastJumpReason = 0;
    npc.lastWallAvoidDir = glm::vec3(0.0f);
    npc.wasStuck = false;
    npc.movementDecisionTimer = 0.0f;
    npc.movementStuckEpisodeActive = false;
    npc.movementStuckClearTimer = 0.0f;
    npc.movementStuckWallAvoidCount = 0;
    npc.movementStuckRecoveryCount = 0;
    npc.movementStuckJumpCount = 0;
    npc.eliteBhopTicks = 0;
    npc.movementMetricsInitialized = false;
    npc.movementMetricsLifeStartPos = npc.body.pos;
    npc.movementMetricsPreviousPos = npc.body.pos;
    npc.movementMetricsLocalAnchor = npc.body.pos;
    npc.movementMetricsLifeSeconds = 0.0f;
    npc.movementMetricsDistanceM = 0.0f;
    npc.movementMetricsPlanarDistanceM = 0.0f;
    npc.movementMetricsLocalDwellSeconds = 0.0f;
    npc.movementMetricsMaxLocalDwellSeconds = 0.0f;
    npc.movementMetricsIntentSeconds = 0.0f;
    npc.movementMetricsBlockedMotionSeconds = 0.0f;
    npc.movementMetricsWallAvoidSeconds = 0.0f;
    npc.movementMetricsWallContactSeconds = 0.0f;
    npc.movementMetricsAirSeconds = 0.0f;
    npc.movementMetricsAirMoveSeconds = 0.0f;
    npc.movementMetricsMaxPlanarSpeedUnits = 0.0f;
    npc.movementMetricsSampleSeconds = 0.0f;
    npc.movementMetricsPoseContactSamples = 0;
    npc.movementMetricsWallAvoidSamples = 0;
    npc.movementMetricsWallContactSamples = 0;
    npc.movementMetricsJumpCount = 0;
    npc.movementMetricsBhopCount = 0;
    npc.movementMetricsDashCount = 0;
    npc.movementMetricsAirDashCount = 0;
    npc.movementMetricsDownDashCount = 0;
    npc.movementMetricsFreezeCount = 0;
    npc.movementMetricsJumpHeldLast = false;
    npc.movementMetricsWasAirborne = false;
    npc.lastNavFailureTick = 0;
    npc.lastNavFailureGoalKind = -1;
    npc.lastNavFailureReason.clear();
    npc.lastObjectiveContextKey = -1;
    npc.hasLoggedUtilityDecision = false;
    npc.lastLoggedUtilityGoal = -1;
    npc.lastLoggedUtilityAction = -1;
    npc.hasLoggedPursuitState = false;
    npc.lastLoggedPursuitTarget = 0;
    npc.lastLoggedPursuitVisible = false;
    npc.lastLoggedPursuitRemembered = false;
    npc.grenadeAvailabilityLogged = false;
    npc.lastLoggedGrenadeWeapon.clear();
    npc.jumpCooldown = 0.0f;
    npc.cycleWeapon.clear();
    npc.cycleVisitShotsRemaining = 0;
    npc.cycleVisitShotsTotal = 0;
    npc.cycleVisitSerial = 0;
    npc.cycleVisitComplete = false;
    npc.hasDecisionGoalDistance = false;
    npc.lastDecisionGoalDistance = 0.0f;
    // Reapply the role behavior profile for the new life (template-bound
    // actors keep their scripted behavior profile).
    {
        MimitaNpcTemplate::Binding templateBinding;
        if (!MimitaNpcTemplate::getBinding(npc.id, templateBinding))
        {
            npc.behaviorProfileId = profile.behaviorProfileId;
            npc.behavior = resolveNpcBehavior(profile.behaviorProfileId);
            npcApplyBehaviorDifficulty(npc);
            if (npc.behavior.active && npc.behavior.aggression >= 0.0f)
                npc.tuning.aggression = npc.behavior.aggression;
        }
    }
    if (!profile.weapons.empty())
        npcApplyLoadout(npc, profile.weapons, profile.startingWeapon);
    // A declared disaster owns the NPC loadout for this life (data lookup).
    if (!serverGamemodeState().communityWeaponSetExplicit) {
        if (const std::string* disasterWeapon =
                MimitaGamemode::disasterWeaponForActor(serverGamemodeState().disaster, npc.id))
            npcApplyLoadout(npc, {*disasterWeapon}, *disasterWeapon);
    }
    npc.body.killedBy.clear();
    npc.body.spawnFlashTimer = 10.0f;
    npc.attackCooldown = npcSpawnFireDelaySeconds(npc);
    resetAllWeaponRuntimesForSpawn(npc.body, "server-npc-respawn");
    applyRoleStartingAmmo(npc, profile);
    finalizeServerNpcSpawn(npc, ActorSpawnReason::Respawn);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcCombat, StructuredLevel::Important,
        "npc.respawn", std::to_string(npc.id), "respawned",
        (uint32_t)(npc.sensors.time * 60.0f),
        nlohmann::json{
            {"actor", npc.id},
            {"team", npc.body.matchTeam},
            {"profile", npc.behaviorProfileId},
            {"preset", npc.actorPresetId},
            {"transform_epoch", npc.transformEpoch},
            {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
        __FILE__, __LINE__, __FUNCTION__);
    printf("%s [SERVER NPC RESPAWN] id=%u pos=(%.2f,%.2f,%.2f)\n",
           serverTimestamp(), npc.id, spawnPos.x, spawnPos.y, spawnPos.z);
}

// Broadcast the visual/sound of an NPC's weapon firing to every client so the
// shot (muzzle flash, tracer, sound, weapon trigger) shows up remotely.
static void broadcastNpcFiring(SOCKET sock,
                               std::unordered_map<uint32_t, ServerPlayer>& players,
                               NpcSystem& npcSystem,
                               std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                               uint32_t& nextProjectileId,
                               uint32_t tick,
                               uint64_t& totalPacketsOut)
{
    for (Npc& n : npcSystem.all())
    {
        if (n.body.dead || n.body.currentHp <= 0) continue;
        // Broadcast only on the tick the NPC actually fired so clients get
        // exactly one shot/sound/tracer per bullet (no per-frame spam).
        if (!n.justFired) continue;
        n.justFired = false;
        const WeaponDefinition* wdef = WeaponRegistry::instance().get(n.body.equippedWeaponId);
        if (!wdef) continue;
        const uint8_t netWeapon = networkWeaponTypeForDefinition(*wdef);
        if (netWeapon == NETWORK_WEAPON_NONE) continue;

        glm::vec3 origin = n.body.pos + NpcCombat::npcMuzzleOffset();
        glm::vec3 dir;
        glm::vec3 hit;
        if (n.hasLastShot && glm::length(n.lastShotEnd - n.lastShotOrigin) > 0.001f)
        {
            // Broadcast the real fired shot so the remote tracer goes exactly
            // where the damage ray went (look == shoot == bullet endpoint).
            origin = n.lastShotOrigin;
            hit = n.lastShotEnd;
            dir = glm::normalize(hit - origin);
        }
        else
        {
            dir = glm::length(n.currentFacing) > 0.001f
                ? glm::normalize(n.currentFacing)
                : glm::vec3(1.0f, 0.0f, 0.0f);
            hit = origin + dir * 100.0f;
        }

        // For projectile weapons (rocket, grenade), create a ServerProjectile
        // and broadcast a ProjectileSpawnEventPacket — same as player rockets.
        // This is what makes the projectile visible on all clients.
        if (networkWeaponTypeIsProjectile(netWeapon))
        {
            auto cp = [&](const char* key, float fallback) -> float {
                auto it = wdef->customParams.find(key);
                return it != wdef->customParams.end() ? it->second : fallback;
            };

            // R-PROJECTILE-VARIANTS-01: preserve legacy NPC fire unless opted in.
            glm::vec3 pelletDirections[MAX_PELLETS_PER_BLAST]{};
            int pelletCount = 1;
            pelletDirections[0] = dir;
            if (cp("npcProjectilePellets", 0.0f) > 0.0f)
            {
                const int capacity = std::clamp(wdef->pelletCount, 1, MAX_PELLETS_PER_BLAST);
                pelletCount = WeaponExecution::buildPelletDirections(
                    *wdef, dir, tick ^ n.id, pelletDirections, capacity);
            }
            for (int pellet = 0; pellet < pelletCount; ++pellet)
            {
                ServerProjectile projectile;
                projectile.id = nextProjectileId++;
                if (nextProjectileId == 0) nextProjectileId = 1;
                projectile.ownerPlayerId = 0; // NPC (not a player)
                projectile.ownerNpcId = n.id; // the NPC that fired this
                projectile.fireSerial = 0;
                projectile.weaponType = netWeapon;
                projectile.weaponDefNetworkId =
                    MimitaNet::weaponDefNetworkIdFor(wdef->id);
                projectile.position = origin;
                projectile.previousPosition = origin;

                float speed = wdef->projectileSpeed > 0.0f ? wdef->projectileSpeed : 40.0f;
                float upBias = cp("upBias", 0.0f);
                projectile.velocity = pelletDirections[pellet] * speed + glm::vec3(0.0f, 0.0f, upBias);

                projectile.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
                if (netWeapon == NETWORK_WEAPON_GRENADE_LAUNCHER)
                {
                    glm::vec3 forward = glm::length(dir) > 0.0001f ? dir : glm::vec3(1.0f, 0.0f, 0.0f);
                    glm::vec3 refUp = std::fabs(forward.z) < 0.99f
                        ? glm::vec3(0.0f, 0.0f, 1.0f)
                        : glm::vec3(1.0f, 0.0f, 0.0f);
                    glm::vec3 right = glm::normalize(glm::cross(forward, refUp));
                    projectile.angularVelocity = right * cp("angSpeed", 6.0f);
                }

                projectile.lifetime = weaponGrenadeTimingConfigured(*wdef)
                    ? weaponGrenadeFuseSeconds(*wdef)
                    : (wdef->projectileLifetime > 0.0f ? wdef->projectileLifetime : 5.0f);
                projectile.radius = wdef->projectileRadius > 0.0f ? wdef->projectileRadius : 0.3f;
                projectile.splashRadius = cp("splashRadius", 8.0f);
                projectile.splashDamage = cp("rocketDirectDamage", 150.0f);
                projectile.splashEdgeDamage = cp("splashEdgeDamage", -1.0f);
                projectile.splashExponent = cp("splashExponent", 2.0f);
                projectile.knockbackStrength = cp("knockbackStrength", 160.0f);
                projectile.selfKnockbackMultiplier = cp("selfKnockbackMultiplier", 1.0f);
                projectile.gravity = cp("gravity", 20.0f);
                projectile.drag = cp("drag", 0.15f);
                projectile.restitution = cp("bounceRestitution", 0.35f);
                projectile.friction = cp("bounceFriction", 0.5f);
                projectile.armingDistance = cp("armingDistance", 2.0f);
                projectile.armingTime = cp("armingTime", 0.0f);
                projectile.minBounceSpeed = cp("minBounceSpeed", 0.1f);
                projectile.angularDrag = cp("angularDrag", 0.3f);
                projectile.maxBounceCount = (int)cp("maxBounceCount", 10.0f);
                projectile.explodeOnPlayerImpact = cp("explodeOnPlayerImpact", 1.0f) > 0.0f;
                projectile.explodeOnWorldImpact = cp("explodeOnWorldImpact", 0.0f) > 0.0f;
                projectile.explodeOnLifetime = cp("explodeOnLifetime", 1.0f) > 0.0f;
                projectile.splashLineOfSight = true;
                projectile.spawnTick = tick;

                ProjectileSpawnEventPacket spawn{};
                spawn.header.type = PACKET_PROJECTILE_SPAWN_EVENT;
                spawn.header.tick = tick;
                spawn.projectileId = projectile.id;
                spawn.ownerPlayerId = 0;
                spawn.fireSerial = 0;
                spawn.weapon = netWeapon;
                spawn.weaponDefNetworkId = projectile.weaponDefNetworkId;
                spawn.posX = projectile.position.x;
                spawn.posY = projectile.position.y;
                spawn.posZ = projectile.position.z;
                spawn.velX = projectile.velocity.x;
                spawn.velY = projectile.velocity.y;
                spawn.velZ = projectile.velocity.z;
                spawn.rotX = projectile.rotation.x;
                spawn.rotY = projectile.rotation.y;
                spawn.rotZ = projectile.rotation.z;
                spawn.rotW = projectile.rotation.w;
                spawn.angVelX = projectile.angularVelocity.x;
                spawn.angVelY = projectile.angularVelocity.y;
                spawn.angVelZ = projectile.angularVelocity.z;
                spawn.spawnTick = tick;
                spawn.lifetime = projectile.lifetime;
                spawn.radius = projectile.radius;

                projectiles[projectile.id] = projectile;

                if (netWeapon == NETWORK_WEAPON_GRENADE_LAUNCHER) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                        "npc.grenade-projectile-created", std::to_string(n.id),
                        "projectile_spawn", tick,
                        nlohmann::json{{"actor", n.id}, {"projectile_id", projectile.id},
                                       {"weapon", wdef->id},
                                       {"position", {projectile.position.x, projectile.position.y,
                                                      projectile.position.z}},
                                       {"velocity", {projectile.velocity.x, projectile.velocity.y,
                                                      projectile.velocity.z}},
                                       {"lifetime", projectile.lifetime}},
                        __FILE__, __LINE__, __FUNCTION__);
                }

                // Broadcast to ALL players (NPC has no "shooter client" to skip)
                for (const auto& pe : players)
                {
                    serverSendToPlayer(sock, pe.second, &spawn, sizeof(spawn));
                    ++totalPacketsOut;
                }

                DBG(NpcCombat, "npc=%u weapon=%s projectileId=%u "
                    "position=(%.2f,%.2f,%.2f) velocity=(%.2f,%.2f,%.2f)",
                    n.id, wdef->id.c_str(), projectile.id,
                    projectile.position.x, projectile.position.y, projectile.position.z,
                    projectile.velocity.x, projectile.velocity.y, projectile.velocity.z);

                // A 15-pellet shotgun volley creates 15 projectiles in one
                // tick. Keep one Important creation record for the volley
                // (pellet 0 / single-pellet weapons) and per-pellet detail at
                // Verbose so the event burst does not serialize and fsync 15
                // JSON envelopes on the fixed tick (run 20261219_184054).
                const bool summarizeVolley = pelletCount > 1 && pellet > 0;
                const StructuredLevel createLevel = summarizeVolley
                    ? StructuredLevel::Verbose : StructuredLevel::Important;
                if (!summarizeVolley ||
                    StructuredLogger::instance().shouldLog(
                        StructuredCategory::Weapons, createLevel)) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Weapons, createLevel,
                        "npc.projectile-created", std::to_string(projectile.id),
                        "authoritative NPC projectile spawned", tick,
                        nlohmann::json{
                            {"projectile_id", projectile.id},
                            {"pellet_index", pellet},
                            {"pellet_count", pelletCount},
                            {"owner_npc_id", n.id},
                            {"weapon", wdef->id},
                            {"weapon_def_network_id", projectile.weaponDefNetworkId},
                            {"lifetime", projectile.lifetime},
                            {"explode_on_world", projectile.explodeOnWorldImpact},
                            {"explode_on_lifetime", projectile.explodeOnLifetime},
                            {"pass_through_world", cp("passThroughWorld", 0.0f) > 0.0f},
                            {"pass_through_actors", cp("passThroughActors", 0.0f) > 0.0f}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
        }

        // For multi-pellet weapons (shotgun), broadcast a PelletBlastEventPacket
        // so remote clients see all 15 pellet tracers + hear the sound once.
        // Skip the ShotEventPacket for these — the PelletBlastEventPacket handles
        // sound, muzzle flash, and per-pellet rendering.
        if (n.pelletResultCount > 1)
        {
            PelletBlastEventPacket blast{};
            blast.header.type = PACKET_PELLET_BLAST_EVENT;
            blast.header.tick = tick;
            blast.header.playerId = n.id;
            blast.shooterPlayerId = n.id;
            blast.weapon = netWeapon;
            blast.pelletCount = (uint8_t)n.pelletResultCount;
            blast.spreadSeed = n.pelletSpreadSeed;
            blast.shotSerial = n.shotSerialCounter++;
            blast.lastServerTick = tick;
            blast.originX = origin.x;
            blast.originY = origin.y;
            blast.originZ = origin.z;
            blast.baseDirX = dir.x;
            blast.baseDirY = dir.y;
            blast.baseDirZ = dir.z;
            blast.maxRange = 100.0f;
            blast.targetCount = 0;

            int pelletsToSend = std::min(n.pelletResultCount, (int)MAX_NETWORK_PELLETS);
            int entityImpactPellets = 0;
            for (int p = 0; p < pelletsToSend; ++p)
            {
                NetworkPelletResult& pr = blast.pellets[p];
                pr.hitX = n.pelletResults[p].hitPos.x;
                pr.hitY = n.pelletResults[p].hitPos.y;
                pr.hitZ = n.pelletResults[p].hitPos.z;
                pr.normalX = n.pelletResults[p].hitNormal.x;
                pr.normalY = n.pelletResults[p].hitNormal.y;
                pr.normalZ = n.pelletResults[p].hitNormal.z;
                pr.targetPlayerId = n.cachedServerTargetIsNpc
                    ? 0u : n.serverTargetId;
                pr.impactType = n.pelletResults[p].hitEntity ? PELLET_IMPACT_PLAYER :
                    (n.pelletResults[p].hitWorld ? PELLET_IMPACT_WORLD : PELLET_IMPACT_NONE);
                pr.pelletIndex = (uint8_t)p;
                if (pr.impactType == PELLET_IMPACT_PLAYER)
                    ++entityImpactPellets;
            }
            if (entityImpactPellets > 0) {
                int targetHealthAfter = -1;
                if (n.cachedServerTargetIsNpc) {
                    for (const Npc& target : npcSystem.all()) {
                        if (target.id == n.serverTargetId) {
                            targetHealthAfter = target.body.currentHp;
                            break;
                        }
                    }
                } else {
                    auto target = players.find(n.serverTargetId);
                    if (target != players.end())
                        targetHealthAfter = target->second.health;
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcCombat, StructuredLevel::Important,
                    "server.npc.pellet-entity-impact", std::to_string(n.id),
                    "NPC shotgun packet marks entity impacts before client blood presentation",
                    tick,
                    nlohmann::json{
                        {"shooter_id", n.id},
                        {"shot_serial", blast.shotSerial},
                        {"target_actor_id", n.serverTargetId},
                        {"target_actor_type", n.cachedServerTargetIsNpc ? "npc" : "player"},
                        {"weapon", wdef->id},
                        {"pellet_count", pelletsToSend},
                        {"entity_impact_pellets", entityImpactPellets},
                        {"target_health_after_tick", targetHealthAfter}},
                    __FILE__, __LINE__, __FUNCTION__);
            }

            for (const auto& pe : players)
            {
                serverSendToPlayer(sock, pe.second, &blast, sizeof(blast));
                ++totalPacketsOut;
            }

            n.pelletResultCount = 0; // consumed
        }
        else
        {
        // Broadcast the ShotEventPacket (sound + muzzle flash on clients).
        // For projectile weapons (rocket, grenade), skip the tracer — the
        // ProjectileSpawnEventPacket renders the actual projectile instead.
        ShotEventPacket ev{};
        ev.header.type = PACKET_SHOT_EVENT;
        ev.header.tick = tick;
        ev.header.playerId = n.id;
        ev.shotSerial = 0;
        ev.clientTimeMs = 0;
        ev.shooterPlayerId = n.id;
        ev.targetPlayerId = 0;
        ev.weapon = netWeapon;
        uint16_t effectFlags = SHOT_EFFECT_MUZZLE |
            SHOT_EFFECT_SHOOT_SOUND | SHOT_EFFECT_WEAPON_TRIGGER;
        if (!networkWeaponTypeIsProjectile(netWeapon))
            effectFlags |= SHOT_EFFECT_TRACER;
        ev.impactType = SHOT_IMPACT_NONE;
        if (n.lastShotHitWorld) {
            ev.impactType = SHOT_IMPACT_WORLD;
            effectFlags |= SHOT_EFFECT_WORLD_IMPACT | SHOT_EFFECT_DEBRIS | SHOT_EFFECT_HIT_SOUND;
        }
        ev.effectFlags = effectFlags;
        ev.originX = origin.x; ev.originY = origin.y; ev.originZ = origin.z;
        ev.hitX = hit.x; ev.hitY = hit.y; ev.hitZ = hit.z;
        ev.dirX = dir.x; ev.dirY = dir.y; ev.dirZ = dir.z;
        ev.normalX = n.lastShotNormal.x;
        ev.normalY = n.lastShotNormal.y;
        ev.normalZ = n.lastShotNormal.z;

        for (const auto& pe : players)
        {
            serverSendToPlayer(sock, pe.second, &ev, sizeof(ev));
            ++totalPacketsOut;
        }

        } // end else (single-shot weapons)
    }
}

static uint8_t resolveNpcPresetIndex(const Npc& n)
{
    // R-ANIM-EDITOR-CLIP-01: replicate the map preset index bound to this NPC's
    // template so clients can resolve the assigned animation through the same
    // authoritative map config.
    MimitaNpcTemplate::Binding binding;
    if (!MimitaNpcTemplate::getBinding(n.id, binding))
        return 255;
    const auto& presets = MapConfigRegistry::instance().current().npcPresets;
    for (std::size_t i = 0; i < presets.size() && i < 254; ++i) {
        if (presets[i].id == binding.templateId)
            return static_cast<uint8_t>(i);
    }
    return 255;
}

// Rebuild the snapshot/broadcast ServerNpc map from the simulated NPCs.
// History is preserved across the rebuild so hit-rewind validation keeps the
// per-tick poses the clients actually saw (the map is cleared and repopulated
// every tick, which would otherwise discard all historical samples).
static void rebuildServerNpcMap(std::unordered_map<uint32_t, ServerNpc>& npcs,
                                NpcSystem& npcSystem,
                                std::unordered_set<uint32_t>& npcIdsAlive)
{
    static uint64_t lastNpcAvatarRefreshMs = 0;
    const uint64_t avatarRefreshNowMs = nowMs();
    const bool pollEmptyNpcAvatars =
        avatarRefreshNowMs - lastNpcAvatarRefreshMs >= 1000;
    if (pollEmptyNpcAvatars)
        lastNpcAvatarRefreshMs = avatarRefreshNowMs;
    std::unordered_map<uint32_t, ServerNpc> next;
    next.reserve(npcs.size());
    npcIdsAlive.clear();
    for (Npc& n : npcSystem.all())
    {
        // Avatar catalog discovery is asynchronous. Retry empty identities at
        // a low cadence so a completed catalog becomes authoritative without
        // putting filesystem enumeration on every fixed tick.
        if (pollEmptyNpcAvatars && n.avatarName.empty())
            n.avatarName = npcAvatarNameForLife(n.id, n.transformEpoch);
        // Dead NPCs stay in the broadcast (health 0) so clients render their
        // full fall-over death animation before the NPC respawns. Alive NPCs
        // and freshly-respawned ones are broadcast as before.
        ServerNpc sn;
        sn.entityId = n.id;
        sn.transformEpoch = n.transformEpoch;
        sn.name = n.body.username.empty()
            ? "NPC " + std::to_string(n.id)
            : n.body.username;
        sn.avatarName = n.avatarName;
        sn.npcPresetIndex = resolveNpcPresetIndex(n);
        sn.pos = n.body.pos;
        sn.vel = n.body.vel;
        {
            glm::vec3 aim = n.lastAcceptedInput.camForward;
            if (glm::length(aim) < 0.001f) aim = n.currentFacing;
            if (glm::length(aim) < 0.001f) aim = glm::vec3(1.0f, 0.0f, 0.0f);
            sn.aim = glm::normalize(aim);
        }
        sn.yaw = n.body.yaw;
        sn.sizeScale = n.body.sizeScale;
        sn.health = n.body.currentHp;
        // Preserve the authoritative team. This map is rebuilt from scratch
        // every tick, so the team must be carried over from the previous
        // record (or the real Npc body) or it resets to -1 and every NPC
        // becomes hostile to everyone (including teammates).
        sn.matchTeam = n.body.matchTeam;
        sn.onGround = n.body.ground.hasWorldContact;
        sn.difficulty = n.difficulty;
        sn.equippedSlot = n.body.equippedSlot;
        sn.equippedWeaponId = n.body.equippedWeaponId;
        sn.weaponState = 0;
        sn.replayControlled = n.replayControlled;
        sn.replayTrackId = n.replayTrackId;
        sn.hasReplayWeaponShape = n.hasReplayWeaponShape;
        sn.replayBladePreviousA = n.replayBladePreviousA;
        sn.replayBladePreviousB = n.replayBladePreviousB;
        sn.replayBladeCurrentA = n.replayBladeCurrentA;
        sn.replayBladeCurrentB = n.replayBladeCurrentB;
        sn.replayBladeRadius = n.replayBladeRadius;
        sn.bodyPartCount = 0;
        if (n.replayControlled && !n.replayBodyParts.empty())
        {
            for (const Npc::ReplayBodyPart& part : n.replayBodyParts)
            {
                if (sn.bodyPartCount >= sn.bodyParts.size())
                    break;
                ServerNpcBodyPartSample& sample =
                    sn.bodyParts[sn.bodyPartCount++];
                sample.cx = part.center.x;
                sample.cy = part.center.y;
                sample.cz = part.center.z;
                sample.hx = part.half.x;
                sample.hy = part.half.y;
                sample.hz = part.half.z;
                sample.bodyPart = static_cast<uint8_t>(WeaponExecution::HitBodyPart::Torso);
                sample.actorPart = static_cast<uint8_t>(ActorBodyPart::Torso);
            }
        }
        else
        {
            auto appendParts = [&](const std::vector<PhysicalBodyPart>& parts)
            {
                for (const PhysicalBodyPart& part : parts)
                {
                    if (sn.bodyPartCount >= sn.bodyParts.size())
                        break;
                    if (part.collider.triangles.empty())
                        continue;
                    glm::vec3 low(std::numeric_limits<float>::max());
                    glm::vec3 high = -low;
                    for (int corner = 0; corner < 8; ++corner)
                    {
                        const glm::vec3 local(
                            (corner & 1) ? part.collider.localMax.x : part.collider.localMin.x,
                            (corner & 2) ? part.collider.localMax.y : part.collider.localMin.y,
                            (corner & 4) ? part.collider.localMax.z : part.collider.localMin.z);
                        const glm::vec3 world = glm::vec3(part.worldTransform * glm::vec4(local, 1.0f));
                        low = glm::min(low, world);
                        high = glm::max(high, world);
                    }
                    if (glm::any(glm::greaterThan(low, high)))
                        continue;
                    ServerNpcBodyPartSample& sample =
                        sn.bodyParts[sn.bodyPartCount++];
                    const glm::vec3 center = (low + high) * 0.5f;
                    const glm::vec3 half = (high - low) * 0.5f;
                    sample.cx = center.x; sample.cy = center.y; sample.cz = center.z;
                    sample.hx = half.x; sample.hy = half.y; sample.hz = half.z;
                    sample.bodyPart = part.name == "head"
                        ? static_cast<uint8_t>(WeaponExecution::HitBodyPart::Head)
                        : (part.name == "leftLeg" || part.name == "rightLeg")
                            ? static_cast<uint8_t>(WeaponExecution::HitBodyPart::Leg)
                            : static_cast<uint8_t>(WeaponExecution::HitBodyPart::Torso);
                    sample.actorPart = static_cast<uint8_t>(
                        actorBodyPartFromName(part.name));
                }
            };
            appendParts(n.body.geometry().physicalBody.parts);
            appendParts(n.body.geometry().physicalBody.extraParts);
        }
        auto oldIt = npcs.find(sn.entityId);
        if (oldIt != npcs.end())
        {
            if (oldIt->second.transformEpoch == sn.transformEpoch)
                sn.body = oldIt->second.body;
            else
                sn.body.reset();
            sn.dashSerial = oldIt->second.dashSerial;
            sn.groundJumpSerial = oldIt->second.groundJumpSerial;
            sn.airJumpSerial = oldIt->second.airJumpSerial;
            sn.downDashSerial = oldIt->second.downDashSerial;
            sn.freezeSerial = oldIt->second.freezeSerial;
        }
        if (n.body.dash.didDash)
            ++sn.dashSerial;
        if (n.body.jump.didGroundJump)
            ++sn.groundJumpSerial;
        if (n.body.jump.didAirJump)
            ++sn.airJumpSerial;
        if (n.body.dash.didDownDash)
            ++sn.downDashSerial;
        if (n.body.freeze.didFreeze)
            ++sn.freezeSerial;
        {
            const auto& npcRt = n.body.weaponRuntimeState().runtimes.find(n.body.equippedWeaponId);
            if (npcRt != n.body.weaponRuntimeState().runtimes.end())
            {
                const WeaponRuntime& rt = npcRt->second;
                if (rt.shootEffectTimer > 0.0f)
                    sn.weaponState |= NET_WEAPON_STATE_FIRING;
                if (rt.isReloading)
                    sn.weaponState |= NET_WEAPON_STATE_RELOADING;
                if (rt.currentAmmo <= 0)
                    sn.weaponState |= NET_WEAPON_STATE_EMPTY;
            }
        }
        if (oldIt != npcs.end())
        {
            sn.posHistory = std::move(oldIt->second.posHistory);
            sn.lastPhysicalWeaponShape = oldIt->second.lastPhysicalWeaponShape;
            sn.hasLastPhysicalWeaponShape = oldIt->second.hasLastPhysicalWeaponShape;
            if (oldIt->second.transformEpoch == sn.transformEpoch &&
                oldIt->second.equippedWeaponId == sn.equippedWeaponId) {
                sn.meleeActionActive = oldIt->second.meleeActionActive;
                sn.meleeActionId = oldIt->second.meleeActionId;
                sn.meleeActionStartTick = oldIt->second.meleeActionStartTick;
                sn.meleeNextAttackTick = oldIt->second.meleeNextAttackTick;
            }
            // Procedural room membership belongs to the authoritative
            // ServerNpc record. Preserve it when rebuilding the broadcast
            // map, otherwise a dungeon NPC becomes room 0 on the next tick
            // and room-clear detection can never find it.
            sn.proceduralRoomNumber = oldIt->second.proceduralRoomNumber;
            // R-REWARD-ZONE-01: the authored spawn zone is kill-reward state.
            // This map is rebuilt from the NpcSystem every tick, and the
            // NpcSystem does not own the authored zone, so carry it over or
            // every zone-spawned monster pays the global fallback.
            sn.spawnZoneId = oldIt->second.spawnZoneId;
            // Fall back to the previous team when the body has none (the body
            // team is only authoritative once roster assignment has run).
            if (sn.matchTeam < 0)
                sn.matchTeam = oldIt->second.matchTeam;
        }
        static std::unordered_set<uint32_t> sNpcTraceSeen;
        const bool firstTraceObservation = sNpcTraceSeen.insert(sn.entityId).second;
        const bool lifecycleChanged = firstTraceObservation || oldIt == npcs.end() ||
            oldIt->second.health != sn.health ||
            oldIt->second.transformEpoch != sn.transformEpoch ||
            oldIt->second.avatarName != sn.avatarName;
        if (lifecycleChanged) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "server.npc.lifecycle.trace", std::to_string(sn.entityId),
                oldIt == npcs.end() ? "NPC entered snapshot map" :
                    "NPC lifecycle or avatar changed in snapshot map",
                0,
                {{"actor_id", sn.entityId}, {"name", sn.name},
                 {"avatar", sn.avatarName}, {"alive", sn.health > 0},
                 {"health", sn.health}, {"transform_epoch", sn.transformEpoch},
                 {"position", {sn.pos.x, sn.pos.y, sn.pos.z}},
                 {"snapshot_included", true}, {"previous_present", oldIt != npcs.end()},
                 {"previous_health", oldIt != npcs.end() ? oldIt->second.health : -1},
                 {"previous_transform_epoch", oldIt != npcs.end()
                    ? oldIt->second.transformEpoch : 0}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        next[sn.entityId] = std::move(sn);
        npcIdsAlive.insert(sn.entityId);
    }
    for (const auto& oldNpc : npcs) {
        if (npcIdsAlive.find(oldNpc.first) == npcIdsAlive.end()) {
            gRuntimeOwnedNpcIds.erase(oldNpc.first);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "server.npc.lifecycle.trace", std::to_string(oldNpc.first),
                "NPC removed from snapshot map", 0,
                {{"actor_id", oldNpc.first}, {"name", oldNpc.second.name},
                 {"avatar", oldNpc.second.avatarName}, {"alive", false},
                 {"health", oldNpc.second.health},
                 {"transform_epoch", oldNpc.second.transformEpoch},
                 {"position", {oldNpc.second.pos.x, oldNpc.second.pos.y,
                               oldNpc.second.pos.z}},
                 {"snapshot_included", false}, {"previous_present", true}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    npcs = std::move(next);
}

// Record the position actually broadcast to clients this tick so hit-rewind
// reads exactly what attackers saw (same contract as ServerPlayer::posHistory).
void pushNpcPositionHistory(ServerNpc& npc, uint32_t tick)
{
    ServerNpcPositionSample sample;
    sample.pos = npc.pos;
    sample.vel = npc.vel;
    sample.yaw = npc.yaw;
    sample.tick = tick;
    sample.partCount = npc.bodyPartCount;
    for (uint8_t i = 0; i < npc.bodyPartCount && i < sample.parts.size(); ++i)
        sample.parts[i] = npc.bodyParts[i];
    npc.posHistory.push_back(sample);
    while (npc.posHistory.size() > ServerNpc::MAX_POS_HISTORY)
        npc.posHistory.pop_front();
}

// Body-part AABBs the NPC rendered at a past broadcast tick, for the server's
// authoritative re-trace to validate against what the attacker actually saw.
bool getNpcBodyPartsAtTick(const ServerNpc& npc, uint32_t targetTick,
                           const ServerNpcBodyPartSample** outParts,
                           uint8_t* outPartCount)
{
    if (npc.posHistory.empty())
        return false;
    const ServerNpcPositionSample* sample = &npc.posHistory.back();
    if (targetTick <= npc.posHistory.front().tick)
        sample = &npc.posHistory.front();
    else
    {
        for (auto it = npc.posHistory.rbegin(); it != npc.posHistory.rend(); ++it)
        {
            if (it->tick <= targetTick)
            {
                sample = &(*it);
                break;
            }
        }
    }
    if (sample->partCount == 0)
        return false;
    *outParts = sample->parts.data();
    *outPartCount = sample->partCount;
    return true;
}

const std::vector<ServerPlayerBodyPartTemplate>* standardPlayerBodyTemplate()
{
    return gServerBodyTemplate.empty() ? nullptr : &gServerBodyTemplate;
}

// Interpolate the NPC's broadcast pose for a past server tick.
bool getNpcPositionAtTick(const ServerNpc& npc, uint32_t targetTick, glm::vec3& outPos)
{
    if (npc.posHistory.empty())
        return false;
    if (targetTick >= npc.posHistory.back().tick)
    {
        outPos = npc.posHistory.back().pos;
        return true;
    }
    if (targetTick <= npc.posHistory.front().tick)
    {
        outPos = npc.posHistory.front().pos;
        return true;
    }
    for (int i = (int)npc.posHistory.size() - 1; i > 0; --i)
    {
        if (npc.posHistory[i].tick == targetTick)
        {
            outPos = npc.posHistory[i].pos;
            return true;
        }
        if (npc.posHistory[i].tick < targetTick)
        {
            const auto& a = npc.posHistory[i];
            const auto& b = npc.posHistory[i + 1];
            const float frac = float(targetTick - a.tick) / float(b.tick - a.tick);
            outPos = glm::mix(a.pos, b.pos, frac);
            return true;
        }
    }
    outPos = npc.posHistory.front().pos;
    return true;
}

// Like getNpcPositionAtTick but also returns the broadcast yaw at that tick so
// NPC body-part hitboxes are reconstructed with the facing the attacker saw.
bool getNpcPoseAtTick(const ServerNpc& npc, uint32_t targetTick,
                      glm::vec3& outPos, float& outYaw)
{
    if (npc.posHistory.empty())
        return false;
    const auto& back = npc.posHistory.back();
    if (targetTick >= back.tick)
    {
        outPos = back.pos;
        outYaw = back.yaw;
        return true;
    }
    const auto& front = npc.posHistory.front();
    if (targetTick <= front.tick)
    {
        outPos = front.pos;
        outYaw = front.yaw;
        return true;
    }
    int lo = 0;
    int hi = (int)npc.posHistory.size() - 1;
    while (lo < hi - 1)
    {
        int mid = (lo + hi) / 2;
        if (npc.posHistory[mid].tick <= targetTick)
            lo = mid;
        else
            hi = mid;
    }
    const auto& a = npc.posHistory[lo];
    const auto& b = npc.posHistory[lo + 1];
    const float frac = (b.tick > a.tick)
        ? float(targetTick - a.tick) / float(b.tick - a.tick)
        : 0.0f;
    outPos = glm::mix(a.pos, b.pos, frac);
    outYaw = a.yaw + (b.yaw - a.yaw) * frac;
    return true;
}

// One authoritative actor-pair pass for every server actor. Players and NPCs
// use the same capsules, broadphase, support, and push response as clients; the
// server result is what snapshots and reconciliation carry.
static void resolveServerActorPairCollisions(
    std::unordered_map<uint32_t, ServerPlayer>& players,
    NpcSystem& npcSystem,
    const HeadlessWorld& playerWorld,
    World& npcWorld,
    uint32_t tick)
{
    static thread_local std::vector<ActorPairCollisionActor> actors;
    static thread_local std::vector<ActorPairCollisionOutput> outputs;
    static thread_local std::vector<ServerPlayer*> playerPointers;
    static thread_local std::vector<Npc*> npcPointers;

    actors.clear();
    playerPointers.clear();
    npcPointers.clear();

    const ActorCollisionConfig& collisionConfig =
        ActorCollisionConfig::instance();
    const ActorCollisionData& data = collisionConfig.data();

    for (auto& entry : players)
    {
        ServerPlayer& player = entry.second;
        if (player.spawnState != ServerPlayer::Active)
            continue;

        ActorPairCollisionActor actor;
        actor.id = player.id;
        actor.kind = ActorPairKind::Player;
        actor.pos = player.pos;
        actor.prevPos = player.hasActorCollisionPreviousPos
            ? player.actorCollisionPreviousPos : player.pos;
        actor.vel = player.vel;
        actor.externalImpulse = player.movement.externalImpulse;
        actor.yaw = player.yaw;
        actor.sizeScale = player.sizeScale;
        const bool crouching =
            (player.inputStateFlags & NET_STATE_CROUCHING) != 0;
        actor.heightScale = crouching
            ? animationRuntimeSettings().crouchHeightScale : 1.0f;
        actor.crouchAnchorMode = crouching
            ? animationRuntimeSettings().crouchHitboxAnchorMode : 1;
        actor.dead = player.dead;
        actor.staticCollider = player.dead;
        actor.onGround = player.onGround;
        actor.stableOnGround = player.movement.ground.stableOnGround ||
                               player.onGround;
        actor.hasWorldContact = player.movement.ground.hasWorldContact ||
                                player.onGround;
        actor.profile = &collisionConfig.profileFor(player.actorPresetId);
        actor.previousSupportKey = player.actorCollisionSupportKey;
        actor.previousSupportVelocity = player.actorCollisionSupportVelocity;
        actors.push_back(actor);
        playerPointers.push_back(&player);
    }

    const std::size_t playerActorCount = playerPointers.size();

    for (Npc& npc : npcSystem.all())
    {
        // Replay proxies participate in actor-pair collision so the local
        // player receives the same recorded pushes. Their recorded transform is
        // restored by the playback owner before the next contact tick.
        const bool dead = npc.body.dead || npc.body.currentHp <= 0;
        ActorPairCollisionActor actor;
        actor.id = npc.id;
        actor.kind = ActorPairKind::Npc;
        actor.pos = npc.body.pos;
        actor.prevPos = dead ? npc.body.pos : npc.previousPosition;
        actor.vel = npc.body.vel;
        actor.externalImpulse = npc.body.externalImpulse;
        actor.yaw = npc.body.yaw;
        actor.sizeScale = npc.body.sizeScale;
        actor.heightScale = npc.body.crouching
            ? animationRuntimeSettings().crouchHeightScale : 1.0f;
        actor.crouchAnchorMode = npc.body.crouching
            ? animationRuntimeSettings().crouchHitboxAnchorMode : 1;
        actor.dead = dead;
        actor.staticCollider = dead;
        actor.onGround = npc.body.ground.onGround;
        actor.stableOnGround = npc.body.ground.stableOnGround;
        actor.hasWorldContact = npc.body.ground.hasWorldContact;
        actor.profile = &collisionConfig.profileFor(npc.actorPresetId);
        actor.previousSupportKey = npc.body.collision.supportActorKey;
        actor.previousSupportVelocity = npc.body.collision.supportActorVelocity;
        actors.push_back(actor);
        npcPointers.push_back(&npc);
    }

    if (actors.empty())
        return;

    outputs.assign(actors.size(), ActorPairCollisionOutput{});
    ActorPairCollisionStats stats;
    resolveActorPairCollisions(actors.data(), actors.size(), SERVER_DT,
                               data, outputs.data(), &stats, "server", tick);

    if (stats.totalMs > 20.0) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Collision, StructuredLevel::Important,
            "npc.pair-cost", "server",
            "actor-pair collision exceeded 20 ms", tick,
            nlohmann::json{{"actors", stats.actorCount},
                           {"cell_entries", stats.cellEntries},
                           {"candidate_pairs", stats.candidatePairs},
                           {"narrow_pairs", stats.narrowPairs},
                           {"contacts", stats.contacts},
                           {"broadphase_ms", stats.broadphaseMs},
                           {"collision_ms", stats.totalMs},
                           {"truncated", stats.truncated}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    Perf::state().current.collisionPairs =
        static_cast<int>(stats.candidatePairs);
    Perf::state().current.charVsChar += stats.totalMs;

    for (std::size_t i = 0; i < playerActorCount; ++i)
    {
        ServerPlayer& player = *playerPointers[i];
        const ActorPairCollisionActor& actor = actors[i];
        const ActorPairCollisionOutput& out = outputs[i];
        if (player.dead)
            continue;
        if (!out.corrected && !out.pushed &&
            out.supportKey == actor.previousSupportKey)
            continue;

        const glm::vec3 addedImpulse =
            out.externalImpulse - actor.externalImpulse;
        player.pos = out.pos;
        player.vel = out.vel + addedImpulse;
        player.movement.externalImpulse = out.externalImpulse;
        player.onGround = out.onGround;
        player.movement.ground.onGround = out.onGround;
        player.movement.ground.stableOnGround = out.stableOnGround;
        player.movement.ground.hasWorldContact = out.hasWorldContact;
        player.actorCollisionSupportKey = out.supportKey;
        player.actorCollisionSupportVelocity = out.supportVelocity;
        player.actorCollisionChanged = out.corrected || out.pushed;

        // Re-check static geometry after any actor-pair correction, push, or
        // support. Actor support by itself is not a world floor.
        const bool recheckedWorld =
            out.corrected || out.pushed || out.supportKey != 0;
        if (recheckedWorld)
            resolveWorldCollision(player, playerWorld);
        const bool worldGrounded = recheckedWorld
            ? player.onGround : out.hasWorldContact;
        if (out.supportKey != 0)
        {
            player.onGround = true;
            player.movement.ground.onGround = true;
            player.movement.ground.stableOnGround = true;
        }
        player.movement.ground.hasWorldContact = worldGrounded;
        player.movement.ground.onGround = player.onGround;
        player.movement.ground.stableOnGround =
            player.onGround || player.movement.ground.stableOnGround;
        if (out.supportKey != 0)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "actor.collision.support-world", std::to_string(player.id),
                "actor support kept distinct from static-world contact", tick,
                {{"source", "server"}, {"actor", player.id}, {"kind", "player"},
                 {"support_key", out.supportKey},
                 {"before_has_world_contact", actor.hasWorldContact},
                 {"after_has_world_contact", worldGrounded},
                 {"actor_supported", true},
                 {"corrected", out.corrected}, {"pushed", out.pushed},
                 {"position", {player.pos.x, player.pos.y, player.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }

        player.lastAcceptedClientPosition = player.pos;
        player.lastAcceptedClientVelocity = player.vel;
        player.simBroadcastPos = player.pos;
        player.hasSimBroadcastPos = true;
    }

    for (std::size_t i = 0; i < npcPointers.size(); ++i)
    {
        Npc& npc = *npcPointers[i];
        const bool dead = npc.body.dead || npc.body.currentHp <= 0;
        if (dead)
            continue;
        const std::size_t actorIndex = playerActorCount + i;
        const ActorPairCollisionActor& actor = actors[actorIndex];
        const ActorPairCollisionOutput& out = outputs[actorIndex];
        if (!out.corrected && !out.pushed &&
            out.supportKey == actor.previousSupportKey)
            continue;

        npc.body.pos = out.pos;
        npc.body.vel = out.vel;
        npc.body.externalImpulse = out.externalImpulse;
        npc.body.ground.onGround = out.onGround;
        npc.body.ground.stableOnGround = out.stableOnGround;
        npc.body.ground.hasWorldContact = out.hasWorldContact;
        npc.body.collision.supportActorKey = out.supportKey;
        npc.body.collision.supportActorVelocity = out.supportVelocity;

        if (out.corrected || out.pushed || out.supportKey != 0)
        {
            bool grounded = false;
            doCollisions(npc.body, npcWorld, grounded, SERVER_DT);
        }
        if (out.supportKey != 0)
        {
            npc.body.ground.onGround = true;
            npc.body.ground.stableOnGround = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "actor.collision.support-world", std::to_string(npc.id),
                "actor support kept distinct from static-world contact", tick,
                {{"source", "server"}, {"actor", npc.id}, {"kind", "npc"},
                 {"support_key", out.supportKey},
                 {"before_has_world_contact", actor.hasWorldContact},
                 {"after_has_world_contact", npc.body.ground.hasWorldContact},
                 {"actor_supported", true},
                 {"corrected", out.corrected}, {"pushed", out.pushed},
                 {"position", {npc.body.pos.x, npc.body.pos.y, npc.body.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        npc.body.updateModelWorldTransforms();
        containServerNpcFinalPose(npc, npcWorld, "post_actor_pair");
    }

    static uint32_t lastProfileTick = 0;
    if (tick - lastProfileTick >= 60)
    {
        lastProfileTick = tick;
        nlohmann::json activeProfiles = nlohmann::json::object();
        for (const ActorPairCollisionActor& actor : actors)
        {
            if (!actor.profile) continue;
            activeProfiles[actor.profile->id] = {
                {"capsule_radius_m", actor.profile->capsuleRadiusM},
                {"capsule_height_m", actor.profile->capsuleHeightM},
                {"dead_capsule_length_m", actor.profile->deadCapsuleLengthM}};
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Collision, StructuredLevel::Important,
            "actor.collision.profile", "server",
            stats.truncated ? "candidate_cap_reached" : "tick_profile",
            tick,
            nlohmann::json{
                {"source", "server"},
                {"actors", stats.actorCount},
                {"cell_entries", stats.cellEntries},
                {"candidate_pairs", stats.candidatePairs},
                {"narrow_pairs", stats.narrowPairs},
                {"contacts", stats.contacts},
                {"supports", stats.supports},
                {"pushes", stats.pushes},
                {"player_player_candidates", stats.playerPlayerCandidates},
                {"player_npc_candidates", stats.playerNpcCandidates},
                {"npc_npc_candidates", stats.npcNpcCandidates},
                {"player_player_contacts", stats.playerPlayerContacts},
                {"player_npc_contacts", stats.playerNpcContacts},
                {"npc_npc_contacts", stats.npcNpcContacts},
                {"broadphase_ms", stats.broadphaseMs},
                {"collision_ms", stats.totalMs},
                {"frame_ms", Perf::state().lastFrameTimeMs},
                {"active_profiles", activeProfiles},
                {"config_revision", data.revision}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

static bool npcRootInsideWorld(const World& world, const glm::vec3& pos)
{
    if (actorRootInsideClosedSolid(world, pos))
        return true;
    // Global parity is only a fallback for a world with no usable solid
    // identity. The enclosing room shell can otherwise make an outside point
    // look inside and trigger endless recovery.
    if (world.collision().collisionMesh.solidIds.size() !=
        world.collision().collisionMesh.triangles.size())
        return worldPointInsideSolid(world, pos);
    return false;
}

// ── NPC think budget and deferred decide queue ─────────────────────────
// Movement/damage/position stay 60 Hz. Decision work is credit-budgeted; when
// the pool is spent the actor keeps its last decision and thinks next tick.
namespace {

constexpr float kNpcTickTargetMs = 10.0f;
constexpr float kNpcCoreReserveMs = 4.0f;
constexpr float kNpcThinkPoolMs = kNpcTickTargetMs - kNpcCoreReserveMs;
constexpr float kNpcMinThinkMs = 0.1f;

struct NpcThinkBudget
{
    float credit = 0.0f;
    bool pending = false;
    uint32_t lastThinkTick = 0;
};

std::unordered_map<uint32_t, NpcThinkBudget> gNpcThinkBudget;
float gNpcThinkSpentMs = 0.0f;
uint32_t gNpcThinks = 0;
uint32_t gNpcSkipped = 0;
uint32_t gNpcDeferred = 0;
float gNpcMaxThinkMs = 0.0f;
uint32_t gNpcThinkQueueEventTick = 0;

uint32_t gNpcBudgetWindowTick = 0;
uint32_t gNpcWindowThinks = 0;
uint32_t gNpcWindowSkipped = 0;
uint32_t gNpcWindowDeferred = 0;
uint32_t gNpcWindowTicks = 0;
float gNpcWindowSpentMs = 0.0f;
float gNpcWindowMaxThinkMs = 0.0f;

// ── Actor relevance cadence (R-NPC-RELEVANCE-01) ─────────────────────
// Hot actors keep full 60 Hz authority. Warm/cold actors advance along their
// cached route every tick and run the full update at a lower cadence. Cold
// actors cannot deal damage until a wake condition (player proximity, damage,
// target/retaliation) turns them hot.
struct NpcLodConfig
{
    float hotRadiusM = 60.0f;
    float warmRadiusM = 150.0f;
    float wakeRadiusM = 75.0f;
    float warmHz = 15.0f;
    float coldHz = 1.5f;
};

NpcLodConfig gNpcLodConfig;
bool gNpcLodConfigLoaded = false;

void loadNpcLodConfig()
{
    if (gNpcLodConfigLoaded)
        return;
    gNpcLodConfigLoaded = true;
    std::ifstream file("config/npc-lod.json");
    if (!file)
        return;
    nlohmann::json root;
    try
    {
        file >> root;
    }
    catch (...)
    {
        return;
    }
    const auto relevance = root.value("relevance", nlohmann::json::object());
    gNpcLodConfig.hotRadiusM =
        relevance.value("hot_radius_m", gNpcLodConfig.hotRadiusM);
    gNpcLodConfig.warmRadiusM =
        relevance.value("warm_radius_m", gNpcLodConfig.warmRadiusM);
    gNpcLodConfig.wakeRadiusM =
        relevance.value("wake_radius_m", gNpcLodConfig.wakeRadiusM);
    gNpcLodConfig.warmHz = relevance.value("warm_hz", gNpcLodConfig.warmHz);
    gNpcLodConfig.coldHz = relevance.value("cold_hz", gNpcLodConfig.coldHz);
}

struct NpcLodActor
{
    int tier = 0;
    uint32_t lastFullTick = 0;
};

std::unordered_map<uint32_t, NpcLodActor> gNpcLodActors;

struct NpcLodWindow
{
    uint64_t ticks = 0;
    uint64_t hotSamples = 0, warmSamples = 0, coldSamples = 0;
    uint64_t hotUpdates = 0, warmUpdates = 0, coldUpdates = 0;
    uint64_t pathAdvances = 0, wakes = 0;
};

NpcLodWindow gNpcLodWindow;
uint32_t gNpcLodWindowTick = 0;

void advanceNpcAlongPath(Npc& npc, float dt)
{
    if (npc.body.dead || npc.body.currentHp <= 0)
        return;
    glm::vec3 target{0.0f};
    bool haveTarget = false;
    if (npc.navigator.pathIndex >= 0 &&
        npc.navigator.pathIndex < static_cast<int>(npc.navigator.path.size()))
    {
        target = npc.navigator.path[
            static_cast<std::size_t>(npc.navigator.pathIndex)];
        haveTarget = true;
    }
    else if (npc.navigator.hasLastGoal)
    {
        target = npc.navigator.lastGoal;
        haveTarget = true;
    }
    else if (npc.utilityContext.objectiveKnown)
    {
        target = npc.utilityContext.objectivePos;
        haveTarget = true;
    }
    if (!haveTarget)
        return;
    const glm::vec3 delta = target - npc.body.pos;
    const float dist = glm::length(delta);
    if (dist < 0.4f)
    {
        if (npc.navigator.pathIndex <
            static_cast<int>(npc.navigator.path.size()))
            ++npc.navigator.pathIndex;
        return;
    }
    // Advance at the speed the last full update chose, not a fixed sprint.
    // A standing actor keeps standing; a moving actor keeps its cadence
    // distance so the client interpolation matches a hot actor.
    const float lastSpeed = glm::length(glm::vec2(npc.body.vel.x, npc.body.vel.y));
    if (lastSpeed < 0.5f)
        return;
    const float speed = std::clamp(lastSpeed, 1.0f, 12.0f);
    const float step = std::min(speed * dt, dist);
    npc.body.pos += (delta / dist) * step;
    npc.body.vel = (delta / dist) * speed;
    npc.body.updateModelWorldTransforms();
    ++gNpcLodWindow.pathAdvances;
}

// ── NPC observation telemetry (npc-behavior §19, R-NPC-TELEMETRY-01..03) ──
// Telemetry-only history kept beside the think budget so the Npc layout and the
// simulation stay untouched. 12 one-second samples cover the 10 s reversal
// window with one sample of margin.
struct NpcTelemetryHistory
{
    std::array<glm::vec3, 12> pos{};
    uint8_t head = 0;
    uint8_t count = 0;
    float lastRoute = -1.0f;
    uint32_t stuckSinceTick = 0;
    uint32_t lastStuckEventTick = 0;
    uint32_t lastReversalEventTick = 0;
    uint8_t lastReversals = 0;
    int32_t lastPathIndex = -1;
    uint8_t lastPathFlags = 0;
};
std::unordered_map<uint32_t, NpcTelemetryHistory> gNpcTelemetryHistory;
uint32_t gNpcTelemetryBudgetExceededTick = 0;
uint64_t gNpcTelemetryLastBytes = 0;

// The NPC window writer runs inside the hot game module. StructuredLogger is a
// resident EXE owner, so its config structures and per-type counters are not
// linkable from here; read the telemetry block directly and keep this copy
// cached by file mtime (config/debuglogger.json hot-reload semantics).
struct NpcTelemetrySettings
{
    int npcWindowHz = 1;
    double journalMbPerMinute = 1.5;
    int reversalWindowS = 10;
    double reversalNetM = 1.0;
    double stuckProgressM = 0.5;
};
NpcTelemetrySettings gNpcTelemetrySettings;
double gNpcTelemetrySettingsStamp = -1.0;

const NpcTelemetrySettings& npcTelemetrySettings()
{
    std::error_code error;
    const std::filesystem::path path("config/debuglogger.json");
    const auto mtime = std::filesystem::last_write_time(path, error);
    if (error)
        return gNpcTelemetrySettings;
    const double stamp =
        static_cast<double>(mtime.time_since_epoch().count());
    if (stamp == gNpcTelemetrySettingsStamp)
        return gNpcTelemetrySettings;
    gNpcTelemetrySettingsStamp = stamp;
    try {
        std::ifstream in(path);
        if (!in)
            return gNpcTelemetrySettings;
        nlohmann::json root;
        in >> root;
        if (!root.contains("telemetry") || !root["telemetry"].is_object())
            return gNpcTelemetrySettings;
        const auto& tel = root["telemetry"];
        NpcTelemetrySettings parsed = gNpcTelemetrySettings;
        auto readInt = [&](const char* key, int fallback, int lo, int hi) {
            if (!tel.contains(key) || !tel[key].is_number_integer())
                return fallback;
            const int value = tel[key].get<int>();
            return value < lo || value > hi ? fallback : value;
        };
        auto readNumber = [&](const char* key, double fallback,
                              double lo, double hi) {
            if (!tel.contains(key) || !tel[key].is_number())
                return fallback;
            const double value = tel[key].get<double>();
            return value < lo || value > hi ? fallback : value;
        };
        parsed.npcWindowHz = readInt("npc_window_hz", parsed.npcWindowHz, 1, 10);
        parsed.reversalWindowS = readInt(
            "npc_reversal_window_s", parsed.reversalWindowS, 2, 60);
        parsed.journalMbPerMinute = readNumber(
            "npc_journal_mb_per_minute", parsed.journalMbPerMinute, 0.0,
            10000.0);
        parsed.reversalNetM = readNumber(
            "npc_reversal_net_m", parsed.reversalNetM, 0.0, 100.0);
        parsed.stuckProgressM = readNumber(
            "npc_stuck_progress_m", parsed.stuckProgressM, 0.0, 100.0);
        gNpcTelemetrySettings = parsed;
    } catch (const std::exception&) {
        // Keep the last good values; the window still reports the budget.
    }
    return gNpcTelemetrySettings;
}

// Whole-journal bytes for the active run, used by npc.telemetry-window. Reads
// the launcher-provided MIMITA_EVENTS_FILE and sums the canonical segments, so
// the hot module never calls the resident logger's ioStats across the ABI.
uint64_t npcJournalBytesOnDisk()
{
    const char* eventsFile = std::getenv("MIMITA_EVENTS_FILE");
    if (!eventsFile || !*eventsFile)
        return 0;
    std::error_code error;
    const std::filesystem::path journal(eventsFile);
    uint64_t total = 0;
    for (const auto& entry :
         std::filesystem::directory_iterator(journal.parent_path(), error)) {
        if (error)
            break;
        const std::string name = entry.path().filename().string();
        if (name.rfind("events", 0) != 0 ||
            entry.path().extension() != ".jsonl")
            continue;
        const auto size = entry.file_size(error);
        if (!error)
            total += static_cast<uint64_t>(size);
        error.clear();
    }
    return total;
}

} // namespace

static glm::vec3 npcTelemetrySample(const NpcTelemetryHistory& history,
                                    uint8_t back)
{
    const std::size_t capacity = history.pos.size();
    const std::size_t index =
        (static_cast<std::size_t>(history.head) + capacity -
         (static_cast<std::size_t>(back) % capacity)) % capacity;
    return history.pos[index];
}

// One-second batched NPC observation window (R-NPC-TELEMETRY-02) plus the
// change-edge failure events and the journal budget window that explain it
// (R-NPC-TELEMETRY-03). Runs only at the existing 1 Hz budget boundary.
static void emitNpcObservationWindow(const NpcSystem& npcSystem, uint32_t tick,
                                     int livingCount)
{
    StructuredLogger& logger = StructuredLogger::instance();
    const NpcTelemetrySettings& cfg = npcTelemetrySettings();
    const auto& gamemode = serverGamemodeState();
    const auto& payload = gamemode.payloadRuntime;
    const bool payloadActive = !payload.routePoints.empty();

    const auto steadyNow = std::chrono::steady_clock::now();
    static auto lastWindowTime = steadyNow - std::chrono::seconds(1);
    double windowSeconds =
        std::chrono::duration<double>(steadyNow - lastWindowTime).count();
    lastWindowTime = steadyNow;
    if (windowSeconds <= 0.0 || windowSeconds > 10.0) windowSeconds = 1.0;

    static const nlohmann::json kColumns = nlohmann::json::array(
        {"tick", "id", "team", "x", "y", "z", "vx", "vy", "vz", "route",
         "route_total", "cart", "dz", "in_volume", "goal", "target",
         "target_distance", "path_nodes", "path_index", "blocked", "replan",
         "reversals_10s", "net_2s", "flags"});

    nlohmann::json rows = nlohmann::json::array();
    for (const Npc& npc : npcSystem.all()) {
        if (npc.body.currentHp <= 0) continue;
        const glm::vec3 p = npc.body.pos;
        const glm::vec3 v = npc.body.vel;

        NpcTelemetryHistory& history = gNpcTelemetryHistory[npc.id];
        history.head = static_cast<uint8_t>(
            (static_cast<std::size_t>(history.head) + 1) %
            history.pos.size());
        history.pos[history.head] = p;
        if (history.count < history.pos.size()) ++history.count;

        float routeTotal = 0.0f;
        const float route = payloadActive
            ? serverPayloadRouteDistance(p, routeTotal) : -1.0f;
        const float cartDistance = payloadActive
            ? glm::length(p - payload.cartPosition) : -1.0f;
        float dz = 0.0f;
        if (payloadActive) {
            const auto capsule = npc.body.getCapsule();
            const float height =
                glm::length(capsule.b - capsule.a) + 2.0f * capsule.r;
            dz = (p.z - height * 0.5f) - payload.cartPosition.z;
        }

        int pathNodes = 0;
        const int pathIndex = npc.navigator.pathIndex;
        bool pathBlocked = false;
        bool pathReplan = false;
        if (npc.hasStaggeredNavResult) {
            pathNodes = npc.staggeredNavResult.pathNodes;
            pathBlocked = npc.staggeredNavResult.blocked;
            pathReplan = npc.staggeredNavResult.replan;
        } else {
            pathNodes = static_cast<int>(npc.navigator.path.size()) - pathIndex;
        }

        // Reversal / net-displacement window over the 1 Hz samples.
        uint32_t reversals = 0;
        float net2s = -1.0f;
        if (history.count >= 3) {
            const int windowSamples = std::min<int>(
                history.count, std::max(2, cfg.reversalWindowS) + 1);
            const glm::vec3 newest = npcTelemetrySample(history, 0);
            const glm::vec3 oldest = npcTelemetrySample(
                history, static_cast<uint8_t>(windowSamples - 1));
            const float net = glm::length(
                glm::vec2(newest.x - oldest.x, newest.y - oldest.y));
            if (net <= cfg.reversalNetM) {
                glm::vec2 previousStep(0.0f);
                bool havePrevious = false;
                for (int i = windowSamples - 1; i > 0; --i) {
                    const glm::vec3 a = npcTelemetrySample(
                        history, static_cast<uint8_t>(i));
                    const glm::vec3 b = npcTelemetrySample(
                        history, static_cast<uint8_t>(i - 1));
                    const glm::vec2 step(b.x - a.x, b.y - a.y);
                    if (glm::length(step) < 0.05f) continue;
                    if (havePrevious && glm::dot(previousStep, step) < 0.0f)
                        ++reversals;
                    previousStep = step;
                    havePrevious = true;
                }
            }
            const glm::vec3 twoAgo = npcTelemetrySample(
                history, static_cast<uint8_t>(std::min(2, history.count - 1)));
            net2s = glm::length(
                glm::vec2(newest.x - twoAgo.x, newest.y - twoAgo.y));
        }

        // Route progress and corner-stuck edge.
        const glm::vec3 previousPosition = history.count >= 2
            ? npcTelemetrySample(history, 1) : p;
        const float stepDistance = glm::length(
            glm::vec2(p.x - previousPosition.x, p.y - previousPosition.y));
        float routeDelta = 0.0f;
        bool progressed =
            stepDistance >= static_cast<float>(cfg.stuckProgressM);
        if (route >= 0.0f) {
            if (history.lastRoute >= 0.0f) {
                routeDelta = route - history.lastRoute;
                progressed = std::fabs(routeDelta) >= cfg.stuckProgressM;
            } else {
                progressed = true;
            }
            history.lastRoute = route;
        }
        if (progressed) history.stuckSinceTick = tick;
        else if (history.stuckSinceTick == 0) history.stuckSinceTick = tick;
        const float stuckSeconds = progressed
            ? 0.0f
            : static_cast<float>(tick - history.stuckSinceTick) / 60.0f;

        uint8_t flags = 0;
        if (npc.utilityContext.atObjective) flags |= 1u;
        if (serverPayloadReturnActive(npc.id)) flags |= 2u;
        if (pathBlocked) flags |= 4u;
        if (npc.belief.hasVisibleTarget) flags |= 8u;
        const bool targetInLeash = npc.serverTargetId != 0 &&
            npc.utilityContext.payloadObjective &&
            npc.utilityContext.targetCartDistance <=
                npc.behavior.techniques.navigation.verticalStepSearchRadiusM;
        if (targetInLeash) flags |= 16u;

        nlohmann::json row = nlohmann::json::array();
        row.push_back(tick);
        row.push_back(npc.id);
        row.push_back(npc.body.matchTeam);
        row.push_back(p.x);
        row.push_back(p.y);
        row.push_back(p.z);
        row.push_back(v.x);
        row.push_back(v.y);
        row.push_back(v.z);
        row.push_back(route);
        row.push_back(routeTotal);
        row.push_back(cartDistance);
        row.push_back(dz);
        row.push_back(npc.utilityContext.atObjective);
        row.push_back(static_cast<int>(npc.utility.currentGoal));
        row.push_back(npc.serverTargetId);
        row.push_back(npc.serverTargetId != 0 ? npc.sensors.targetDistance
                                              : -1.0f);
        row.push_back(pathNodes);
        row.push_back(pathIndex);
        row.push_back(pathBlocked);
        row.push_back(pathReplan);
        row.push_back(reversals);
        row.push_back(net2s);
        row.push_back(flags);
        rows.push_back(std::move(row));

        const uint8_t pathFlags = static_cast<uint8_t>(
            (pathBlocked ? 1u : 0u) | (pathReplan ? 2u : 0u));
        if (pathIndex != history.lastPathIndex ||
            pathFlags != history.lastPathFlags) {
            history.lastPathIndex = pathIndex;
            history.lastPathFlags = pathFlags;
            logger.writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.path-progress", std::to_string(npc.id),
                "waypoint or path state changed", tick,
                nlohmann::json{
                    {"actor", npc.id},
                    {"route", route},
                    {"route_delta", routeDelta},
                    {"cart", cartDistance},
                    {"dz", dz},
                    {"waypoint_index", pathIndex},
                    {"path_nodes", pathNodes},
                    {"progress_mps", stepDistance / windowSeconds},
                    {"blocked_reason", pathBlocked ? "path_blocked" : "none"},
                    {"replan_reason", pathReplan ? "replanned" : "none"}},
                __FILE__, __LINE__, __FUNCTION__);
        }

        if (reversals > history.lastReversals &&
            tick - history.lastReversalEventTick >= 60u) {
            history.lastReversalEventTick = tick;
            glm::vec2 previousDirection(0.0f);
            glm::vec2 newDirection(0.0f);
            if (history.count >= 2) {
                const glm::vec3 newest = npcTelemetrySample(history, 0);
                const glm::vec3 prior = npcTelemetrySample(history, 1);
                newDirection =
                    glm::vec2(newest.x - prior.x, newest.y - prior.y);
            }
            if (history.count >= 3) {
                const glm::vec3 prior = npcTelemetrySample(history, 1);
                const glm::vec3 older = npcTelemetrySample(history, 2);
                previousDirection =
                    glm::vec2(prior.x - older.x, prior.y - older.y);
            }
            logger.writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.reversal", std::to_string(npc.id),
                "direction reversal with low net progress", tick,
                nlohmann::json{
                    {"actor", npc.id},
                    {"position", {p.x, p.y, p.z}},
                    {"route", route},
                    {"cart", cartDistance},
                    {"dz", dz},
                    {"reversals_10s", reversals},
                    {"net_2s", net2s},
                    {"previous_direction",
                     {previousDirection.x, previousDirection.y}},
                    {"new_direction", {newDirection.x, newDirection.y}},
                    {"blocker", pathBlocked ? "path_blocked" : "unknown"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        history.lastReversals =
            static_cast<uint8_t>(std::min<uint32_t>(reversals, 255u));

        if (stuckSeconds >= 5.0f &&
            tick - history.lastStuckEventTick >= 300u) {
            history.lastStuckEventTick = tick;
            nlohmann::json trail = nlohmann::json::array();
            const int trailCount = std::min<int>(history.count, 10);
            for (int i = trailCount; i > 0; --i) {
                const glm::vec3 sample = npcTelemetrySample(
                    history, static_cast<uint8_t>(i - 1));
                trail.push_back({sample.x, sample.y, sample.z});
            }
            logger.writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.corner-stuck", std::to_string(npc.id),
                "no route progress", tick,
                nlohmann::json{
                    {"actor", npc.id},
                    {"position", {p.x, p.y, p.z}},
                    {"route", route},
                    {"cart", cartDistance},
                    {"dz", dz},
                    {"path_waypoint", pathIndex},
                    {"blocker", pathBlocked ? "path_blocked" : "unknown"},
                    {"seconds_without_progress", stuckSeconds},
                    {"last_10s_positions", std::move(trail)}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    logger.writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.window", "server", "batched NPC observation", tick,
        nlohmann::json{{"cols", kColumns},
                       {"rows", std::move(rows)},
                       {"living", livingCount},
                       {"hz", cfg.npcWindowHz}},
        __FILE__, __LINE__, __FUNCTION__);

    // Per-window journal budget (R-NPC-TELEMETRY-01/03). Measured from the
    // run's canonical journal files: the hot module must not call the resident
    // logger's ioStats (different module, drifting struct ABI).
    const uint64_t diskBytes = npcJournalBytesOnDisk();
    static bool budgetBaselineReady = false;
    const uint64_t deltaBytes =
        budgetBaselineReady && diskBytes >= gNpcTelemetryLastBytes
            ? diskBytes - gNpcTelemetryLastBytes : 0;
    budgetBaselineReady = true;
    gNpcTelemetryLastBytes = diskBytes;
    const double mbPerMinute =
        static_cast<double>(deltaBytes) * 60.0 / windowSeconds /
        (1024.0 * 1024.0);
    const bool budgetMeasurable = diskBytes > 0;
    const bool budgetExceeded =
        budgetMeasurable && cfg.journalMbPerMinute > 0.0 &&
        mbPerMinute > cfg.journalMbPerMinute;

    // Per-type rankings and events/second come from the offline analyzer:
    // logger counters are resident and not safely callable from the hot module.
    nlohmann::json topTypes = nlohmann::json::array();

    logger.writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.telemetry-window", "server", "journal budget window", tick,
        nlohmann::json{
            {"bytes", deltaBytes},
            {"window_seconds", windowSeconds},
            {"window_bytes", deltaBytes},
            {"bytes_per_minute", mbPerMinute},
            {"budget_mb_per_minute", cfg.journalMbPerMinute},
            {"budget_measurable", budgetMeasurable},
            {"budget_exceeded", budgetExceeded},
            {"top_types", std::move(topTypes)},
            {"details_source", "events-query.py --stats"}},
        __FILE__, __LINE__, __FUNCTION__);

    if (budgetExceeded && tick - gNpcTelemetryBudgetExceededTick >= 3600u) {
        gNpcTelemetryBudgetExceededTick = tick;
        logger.writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.telemetry.budget-exceeded", "server",
            "journal exceeds the NPC observation budget", tick,
            nlohmann::json{{"bytes_per_minute", mbPerMinute},
                           {"budget_mb_per_minute", cfg.journalMbPerMinute}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

static void syncAuthoredNpcTemplates(NpcSystem& npcSystem, uint32_t tick)
{
    // R-NPC-TEMPLATE-UPDATE-01: apply authored template revisions according to
    // the template's update mode. Existing instances keep their actor ID and
    // only receive updates when mode is "existing"; "future" pins old spawns.
    const std::vector<MimitaNpcTemplate::Binding> bindings =
        MimitaNpcTemplate::bindings();
    if (bindings.empty())
        return;
    for (const MimitaNpcTemplate::Binding& binding : bindings)
    {
        MimitaNpcTemplate::TemplateData tmpl;
        if (!MimitaNpcTemplate::findTemplate(binding.templateId, tmpl) ||
            !tmpl.enabled)
            continue;
        if (tmpl.updateMode != "existing" || tmpl.revision == binding.revision)
            continue;
        Npc* target = nullptr;
        for (Npc& candidate : npcSystem.all())
        {
            if (candidate.id == binding.actorId)
            {
                target = &candidate;
                break;
            }
        }
        if (!target)
            continue;
        const std::string previousAvatar = target->avatarName;
        if (!tmpl.appearance.empty())
        {
            target->avatarName = tmpl.appearance;
            target->avatarIsPlaceholder = false;
        }
        if (!tmpl.movementProfile.empty())
            target->movementProfileId = tmpl.movementProfile;
        MimitaNpcTemplate::Binding updated = binding;
        updated.revision = tmpl.revision;
        updated.avatar = target->avatarName;
        updated.animation = tmpl.animation;
        MimitaNpcTemplate::updateBinding(updated);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "npc.template.applied", std::to_string(target->id),
            "authored NPC template update applied to existing instance", tick,
            nlohmann::json{
                {"actor", target->id},
                {"template", tmpl.id},
                {"mode", "existing"},
                {"update_mode", tmpl.updateMode},
                {"from_revision", binding.revision},
                {"revision", tmpl.revision},
                {"avatar_before", previousAvatar},
                {"avatar", target->avatarName},
                {"animation", tmpl.animation},
                {"movement_profile", target->movementProfileId}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

// R-MAP-EDITOR-AUTHORED-ACTOR-01: spawn persisted authored map actor records
// as runtime-owned server NPCs during Play Test. This mirrors the Luau
// actor.spawn/disaster primitive path (spawnNpc -> role/preset identity ->
// finalizeServerNpcSpawn -> admitServerNpc) so authored actors share the one
// authoritative NPC simulation, snapshot, and animation owner. It is idempotent
// per map/server session and never writes runtime IDs back to map.json.
struct AuthoredActorHealthRuntime {
    AuthoredActorHealthConfig config;
    int lastHp = 0;
    uint32_t delayElapsed = 0;
    uint32_t healAccumulator = 0;
    uint32_t lastProcessedTick = 0;
};

struct AuthoredActorPlaytestState {
    std::string mapId;
    uint32_t lastTick = 0;
    bool templatesSynced = false;
    std::unordered_map<std::string, uint32_t> spawned;
    std::unordered_set<std::string> skipped;
    std::unordered_map<std::string, AuthoredActorHealthRuntime> healthRuntime;
    std::unordered_map<std::string, std::string> modelPathOverrides;
};
static AuthoredActorPlaytestState gAuthoredActorPlaytest;

static void applyAuthoredActorPartRuntimeTransforms(
    Npc& npc, const AuthoredActor& actor, const MapObjectiveConfig& map, uint32_t tick)
{
    // Primitive-part actors are built directly by ActorParts::buildPrimitiveRig;
    // the GLB pivot delta path must not run on top of them.
    if (ActorParts::actorHasPrimitiveParts(map.attachments, actor.id)) return;
    // Runtime position/rotation share the exact authored part math used by the
    // editor preview. Scale, collision and skinning runtime remain follow-ups.
    if (!npc.body.modelLoaded ||
        static_cast<int>(npc.body.geometry().perfectPoseSkeleton.nodes.size()) <= 0)
        return;
    ActorParts::TransformStats stats;
    const auto backups = ActorParts::applyTransforms(
        npc.body, actor, map.attachments, false, stats);
    if (stats.applied <= 0) {
        ActorParts::restoreTransforms(npc.body, backups);
        return;
    }
    ActorParts::restoreTransforms(npc.body, backups);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map-editor.actor.parts.runtime.applied", actor.id,
        "authored actor part position/rotation resolved against runtime skeleton",
        tick,
        nlohmann::json{{"actor_id", actor.id},
                       {"npc_id", npc.id},
                       {"applied", stats.applied},
                       {"missing", stats.missing},
                       {"position", true}, {"rotation", true},
                       {"scale_runtime", false}, {"collision_runtime", false},
                       {"source", "server_playtest"}},
        __FILE__, __LINE__, __FUNCTION__);
}

static void syncAuthoredMapActorsForPlaytest(
    const std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    NpcSystem& npcSystem,
    std::unordered_set<uint32_t>& npcIdsAlive,
    uint32_t tick)
{
    const ServerGamemodeState& modeState = serverGamemodeState();
    if (gAuthoredActorPlaytest.mapId != modeState.mapId ||
        tick < gAuthoredActorPlaytest.lastTick) {
        for (const auto& entry : gAuthoredActorPlaytest.modelPathOverrides)
            WeaponRegistry::instance().restoreBaseModelPath(entry.first);
        gAuthoredActorPlaytest = AuthoredActorPlaytestState{};
        gAuthoredActorPlaytest.mapId = modeState.mapId;
    }
    gAuthoredActorPlaytest.lastTick = tick;
    const MapObjectiveConfig& map = MapConfigRegistry::instance().current();
    if (map.mapId != modeState.mapId) return;
    if (!gAuthoredActorPlaytest.templatesSynced) {
        // R-ANIM-EDITOR-CLIP-01 / R-NPC-IDLE-ANIM-01: dedicated servers do not
        // run the client Play Test pre-sync. Mirror the authoritative map's
        // templates before spawn/adoption so respawn keeps the authored
        // appearance/animation instead of falling back to mode defaults.
        MimitaNpcTemplate::syncFromRegistry(map.npcPresets);
        gAuthoredActorPlaytest.templatesSynced = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "npc.template.registry-synced", map.mapId,
            "server synced authored NPC templates from authoritative map config",
            tick,
            nlohmann::json{{"map", map.mapId},
                           {"preset_count", map.npcPresets.size()},
                           {"source", "syncAuthoredMapActorsForPlaytest"}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    auto emitSkipped = [&](const AuthoredActor& actor, const char* reason) {
        if (!gAuthoredActorPlaytest.skipped.insert(actor.id).second) return;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.actor.playtest.skipped", actor.id,
            "authored map actor not spawned for play test", tick,
            nlohmann::json{{"actor_id", actor.id},
                           {"reason", reason},
                           {"preset_id", actor.presetId},
                           {"mode", modeState.matchMode},
                           {"map", map.mapId},
                           {"source", "playtest"}},
            __FILE__, __LINE__, __FUNCTION__);
    };

    for (const AuthoredActor& actor : map.authoredActors) {
        if (actor.id.empty()) continue;
        if (gAuthoredActorPlaytest.spawned.find(actor.id) !=
            gAuthoredActorPlaytest.spawned.end())
            continue;
        if (!actor.enabled) {
            emitSkipped(actor, "disabled");
            continue;
        }
        if (actor.playerCharacter &&
            ActorParts::actorHasPrimitiveParts(map.attachments, actor.id)) {
            // R-MAP-EDITOR-AUTHORED-ACTOR-01: the playable character actor is
            // bound to the human player rig on clients; never spawn a second
            // NPC copy of the same authored hierarchy.
            emitSkipped(actor, "player_character");
            continue;
        }
        if (!std::isfinite(actor.position.x) ||
            !std::isfinite(actor.position.y) ||
            !std::isfinite(actor.position.z) ||
            !std::isfinite(actor.yaw)) {
            emitSkipped(actor, "invalid_position");
            continue;
        }

        const NpcPreset* preset = nullptr;
        for (const NpcPreset& candidate : map.npcPresets) {
            if (candidate.id != actor.presetId || !candidate.enabled) continue;
            preset = &candidate;
            break;
        }
        const MatchRoleDefinition* role =
            preset && !preset->roleId.empty()
                ? MatchRoleRegistry::instance().get(preset->roleId)
                : nullptr;
        const bool primitiveActor =
            ActorParts::actorHasPrimitiveParts(map.attachments, actor.id);

        std::string avatar = primitiveActor
            ? std::string("primitive_actor") : actor.avatar;
        if (!primitiveActor && avatar.empty() && preset)
            avatar = preset->appearance;
        if (!primitiveActor && avatar.empty() && role)
            avatar = role->avatarName;
        std::string behavior = actor.behaviorProfile;
        if (behavior.empty() && role) behavior = role->behaviorProfile;
        if (!behavior.empty() &&
            !BehaviorProfileRegistry::instance().get(behavior))
            behavior.clear();
        std::string movement;
        if (preset && !preset->movementProfile.empty())
            movement = preset->movementProfile;
        else if (role)
            movement = role->movementPreset;
        const int team = role && role->team >= 0 ? role->team : 1;
        int health = role && role->health > 0 ? role->health : 100;
        int startingHealth = health;
        AuthoredActorHealthRuntime healthRuntime;
        const std::string roleId = preset ? preset->roleId : std::string();
        std::string healthError;
        if (!resolveAuthoredActorSpawnHealth(actor, roleId, map.attachments,
                                             health, startingHealth, healthError)) {
            emitSkipped(actor, "invalid_health");
            continue;
        }
        if (const MapAttachment* actorObject =
                findAuthoredActorObject(map.attachments, actor.id)) {
            parseAuthoredActorHealthConfig(*actorObject,
                                           healthRuntime.config, healthError);
        }
        healthRuntime.lastHp = startingHealth;

        // Authored initial inventory references existing weapon definitions.
        std::vector<AuthoredActorInventoryEntry> inventoryEntries;
        if (const MapAttachment* actorObject =
                findAuthoredActorObject(map.attachments, actor.id)) {
            for (const MapAttachment& attachment : map.attachments) {
                if (attachment.type != "InventoryEntry") continue;
                if (attachment.parentKind != "attachment" ||
                    attachment.parentId != actorObject->id) continue;
                AuthoredActorInventoryEntry entry;
                std::string entryError;
                if (!parseAuthoredActorInventoryEntry(attachment, entry,
                                                      entryError) ||
                    !WeaponRegistry::instance().get(entry.weaponId)) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Errors,
                        "map-editor.actor.inventory.rejected", attachment.id,
                        "authored actor inventory entry skipped", tick,
                        nlohmann::json{{"actor_id", actor.id},
                                       {"entry_id", attachment.id},
                                       {"reason", entryError.empty()
                                           ? "unknown_weapon_id" : entryError}},
                        __FILE__, __LINE__, __FUNCTION__);
                    continue;
                }
                inventoryEntries.push_back(std::move(entry));
            }
        }
        std::sort(inventoryEntries.begin(), inventoryEntries.end(),
            [](const AuthoredActorInventoryEntry& a,
               const AuthoredActorInventoryEntry& b) {
                if (a.slot != b.slot) return a.slot < b.slot;
                return a.objectId < b.objectId;
            });
        std::vector<std::string> inventoryWeapons;
        for (const AuthoredActorInventoryEntry& entry : inventoryEntries) {
            if (std::find(inventoryWeapons.begin(), inventoryWeapons.end(),
                          entry.weaponId) == inventoryWeapons.end())
                inventoryWeapons.push_back(entry.weaponId);
        }
        // Authored weapon model overrides reference existing weapon definitions
        // and only overlay their model path in the active registry copy.
        std::string actorObjectId;
        if (const MapAttachment* actorObject =
                findAuthoredActorObject(map.attachments, actor.id))
            actorObjectId = actorObject->id;
        for (const MapAttachment& attachment : map.attachments) {
            if (attachment.type != "WeaponModel") continue;
            const bool underActor =
                attachment.parentKind == "authored_actor" &&
                attachment.parentId == actor.id;
            const bool underActorObject =
                attachment.parentKind == "attachment" &&
                !actorObjectId.empty() &&
                attachment.parentId == actorObjectId;
            if (!underActor && !underActorObject) continue;
            nlohmann::json doc = nlohmann::json::parse(
                attachment.value, nullptr, false);
            if (doc.is_discarded() || !doc.is_object()) continue;
            const std::string weaponId =
                doc.value("weapon_id", std::string());
            const std::string modelPath =
                doc.value("model_path", std::string());
            if (weaponId.empty() || modelPath.empty()) continue;
            std::error_code ec;
            if (!std::filesystem::is_regular_file(modelPath, ec)) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Errors,
                    "map-editor.weapon.model.rejected", attachment.id,
                    "authored weapon model path missing at runtime", tick,
                    nlohmann::json{{"actor_id", actor.id},
                                   {"weapon_id", weaponId},
                                   {"model_path", modelPath},
                                   {"reason", "model_path_not_found"}},
                    __FILE__, __LINE__, __FUNCTION__);
                continue;
            }
            if (WeaponRegistry::instance().setActiveModelPath(weaponId,
                                                              modelPath)) {
                gAuthoredActorPlaytest.modelPathOverrides[weaponId] = modelPath;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "map-editor.weapon.model.override.applied", attachment.id,
                    "authored weapon model override applied to active definition",
                    tick,
                    nlohmann::json{{"actor_id", actor.id},
                                   {"weapon_id", weaponId},
                                   {"model_path", modelPath},
                                   {"object_id", attachment.id},
                                   {"source", "playtest"}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }

        // R-MAP-EDITOR-AUTHORED-ACTOR-01: authored actors are not mode roster
        // slots. Spawn them in a reserved high ID namespace so a later RPG/TDM
        // round-reset match actor (for example id 100 or 2000xx) cannot take
        // over the authored actor identity/avatar/behavior.
        static uint32_t nextAuthoredActorId = 0x40000000u;
        if (nextAuthoredActorId < 0x40000000u || nextAuthoredActorId >= 0x7ffff000u)
            nextAuthoredActorId = 0x40000000u;
        uint32_t id = nextAuthoredActorId++;
        bool idAvailable = false;
        for (int attempt = 0; attempt < 64; ++attempt) {
            bool inNpcSystem = false;
            for (const Npc& candidate : npcSystem.all()) {
                if (candidate.id == id) { inNpcSystem = true; break; }
            }
            if (!npcs.count(id) && !players.count(id) &&
                !modeState.matchActors.count(id) && !inNpcSystem) {
                idAvailable = true;
                break;
            }
            if (nextAuthoredActorId < 0x40000000u || nextAuthoredActorId >= 0x7ffff000u)
                nextAuthoredActorId = 0x40000000u;
            id = nextAuthoredActorId++;
        }
        if (!idAvailable) {
            emitSkipped(actor, "id_exhausted");
            continue;
        }

        const std::string name =
            actor.name.empty() ? actor.id : actor.name;
        npcSystem.spawnNpc(id, 1.0f, actor.position, name);
        Npc* npc = nullptr;
        for (Npc& candidate : npcSystem.all()) {
            if (candidate.id == id) { npc = &candidate; break; }
        }
        if (!npc) {
            emitSkipped(actor, "spawn_failed");
            continue;
        }

        auto applyAuthoredIdentity = [&]() {
            npc->body.matchTeam = team;
            npc->body.maxHp = health;
            npc->body.currentHp = startingHealth;
            if (!avatar.empty()) {
                npc->avatarName = avatar;
                npc->avatarIsPlaceholder = false;
            }
            if (!movement.empty())
                npc->movementProfileId = movement;
            if (role && !role->actorPresetId.empty())
                npc->actorPresetId = role->actorPresetId;
            if (!behavior.empty()) {
                npc->behaviorProfileId = behavior;
                npc->behavior = resolveNpcBehavior(behavior);
                npcApplyBehaviorDifficulty(*npc);
                if (npc->behavior.active && npc->behavior.aggression >= 0.0f)
                    npc->tuning.aggression = npc->behavior.aggression;
            }
            if (!inventoryWeapons.empty()) {
                npcApplyLoadout(*npc, inventoryWeapons, inventoryWeapons.front());
            } else if (role && !role->startingWeapon.empty()) {
                npcApplyLoadout(*npc, {role->startingWeapon},
                                role->startingWeapon);
            }
            npc->body.pos = actor.position;
            npc->body.respawnPosition = actor.position;
            npc->body.yaw = actor.yaw;
            if (primitiveActor) {
                // The shared spawn impulse is for combat/mode spawns; an
                // authored primitive actor must start at its saved pose.
                npc->body.vel = glm::vec3(0.0f);
                npc->body.externalImpulse = glm::vec3(0.0f);
            }
            const float yawRadians = glm::radians(actor.yaw);
            npc->currentFacing = glm::vec3(std::cos(yawRadians),
                                           std::sin(yawRadians), 0.0f);
            npc->body.updateModelWorldTransforms();
        };

        if (preset) {
            MimitaNpcTemplate::Binding binding;
            binding.actorId = id;
            binding.templateId = preset->id;
            binding.revision = std::max(1, preset->revision);
            binding.avatar = avatar;
            binding.animation = preset->animation;
            MimitaNpcTemplate::bindActor(binding);
        }
        applyAuthoredIdentity();
        finalizeServerNpcSpawn(*npc, ActorSpawnReason::NpcCreate);
        // finalize can resolve mode/team defaults; authored actor fields own
        // the spawned identity for this Play Test instance.
        applyAuthoredIdentity();
        if (preset) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "npc.template.spawned", std::to_string(id),
                "NPC instance spawned from authored template revision", tick,
                nlohmann::json{{"actor", id},
                               {"name", name},
                               {"template", preset->id},
                               {"template_revision", preset->revision},
                               {"animation", preset->animation},
                               {"update_mode", preset->updateMode},
                               {"source", "map_editor_authored_actor"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        if (primitiveActor) {
            ActorParts::PrimitiveRigStats rigStats;
            const std::string rigSignature = "primitive/" + actor.id + "/" +
                std::to_string(MapConfigRegistry::instance().revision());
            const bool built = ActorParts::buildPrimitiveRig(
                npc->body, actor, map.attachments, rigSignature, &rigStats);
            npc->body.pos = actor.position;
            npc->body.yaw = actor.yaw;
            npc->body.updateModelWorldTransforms();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.actor.primitive.rig.built", actor.id,
                built ? "server playtest primitive actor rig built"
                      : "server playtest primitive actor rig rejected",
                tick,
                nlohmann::json{{"actor_id", actor.id},
                               {"npc_id", id},
                               {"built", built},
                               {"parts", rigStats.parts},
                               {"rejected", rigStats.rejected},
                               {"error", rigStats.error},
                               {"names", rigStats.names},
                               {"source", "server_playtest"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        admitServerNpc(npcs, *npc, "map_editor_authored_actor");
        applyAuthoredActorPartRuntimeTransforms(*npc, actor, map, tick);
        npcIdsAlive.insert(id);
        gAuthoredActorPlaytest.spawned[actor.id] = id;
        healthRuntime.lastProcessedTick = tick;
        gAuthoredActorPlaytest.healthRuntime[actor.id] = healthRuntime;
        if (auto mirror = npcs.find(id); mirror != npcs.end()) {
            mirror->second.health = startingHealth;
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.actor.playtest.spawned", actor.id,
            "authored map actor spawned as play test NPC", tick,
            nlohmann::json{
                {"actor_id", actor.id},
                {"npc_id", id},
                {"name", name},
                {"preset_id", preset ? preset->id : actor.presetId},
                {"preset_revision", preset ? preset->revision : 0},
                {"preset_animation",
                 preset ? preset->animation : std::string()},
                {"role_id", role ? role->id : std::string()},
                {"avatar", npc->avatarName},
                {"behavior_profile", npc->behaviorProfileId},
                {"movement_profile", npc->movementProfileId},
                {"position", {actor.position.x, actor.position.y,
                              actor.position.z}},
                {"yaw_deg", actor.yaw},
                {"team", team},
                {"health", health},
                {"starting_hp", startingHealth},
                {"maxhp", health},
                {"inventory_weapons", inventoryWeapons},
                {"primitive", primitiveActor},
                {"primitive_part_count",
                 ActorParts::actorHasPrimitiveParts(map.attachments, actor.id)
                     ? npc->body.geometry().physicalBody.parts.size()
                     : static_cast<std::size_t>(0)},
                {"heal_delay_ticks", healthRuntime.config.healDelayTicks},
                {"heal_amount", healthRuntime.config.healAmount},
                {"heal_interval_ticks", healthRuntime.config.healIntervalTicks},
                {"mode", modeState.matchMode},
                {"map", map.mapId},
                {"source", "playtest"}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Primitive-part actors: keep the shared server NPC skeleton in sync with
    // the active Luau pose before snapshot body-part samples/collision are
    // built. Rebuild only when the authored map revision changes the rig.
    for (auto& entry : gAuthoredActorPlaytest.spawned) {
        const AuthoredActor* actor =
            MapConfigRegistry::instance().findAuthoredActor(entry.first);
        if (!actor || !ActorParts::actorHasPrimitiveParts(map.attachments,
                                                          actor->id))
            continue;
        Npc* npc = nullptr;
        for (Npc& candidate : npcSystem.all())
            if (candidate.id == entry.second) { npc = &candidate; break; }
        if (!npc) continue;
        const std::string rigSignature = "primitive/" + actor->id + "/" +
            std::to_string(MapConfigRegistry::instance().revision());
        if (npc->body.renderModelKey() != rigSignature ||
            !npc->body.modelLoaded ||
            !ActorParts::isPrimitiveRig(npc->body)) {
            ActorParts::PrimitiveRigStats rigStats;
            const bool built = ActorParts::buildPrimitiveRig(
                npc->body, *actor, map.attachments, rigSignature, &rigStats);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.actor.primitive.rig.built", actor->id,
                built ? "server primitive actor rig refreshed"
                      : "server primitive actor rig refresh rejected",
                tick,
                nlohmann::json{{"actor_id", actor->id},
                               {"npc_id", npc->id},
                               {"built", built},
                               {"parts", rigStats.parts},
                               {"rejected", rigStats.rejected},
                               {"error", rigStats.error},
                               {"names", rigStats.names},
                               {"refresh", true},
                               {"source", "server_playtest_tick"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        npc->body.movementSimulationTick = tick;
        LuauAnim::applyOwnedPoseForActor(npc->id, npc->body, tick);
        npc->body.updateModelWorldTransforms();
        if (tick % 30u == 0u) {
            nlohmann::json partSamples = nlohmann::json::array();
            for (const PhysicalBodyPart& part :
                 npc->body.geometry().physicalBody.parts) {
                if (part.collider.triangles.empty())
                    continue;
                const glm::vec3 center = glm::vec3(
                    part.worldTransform *
                    glm::vec4((part.collider.localMin +
                               part.collider.localMax) * 0.5f, 1.0f));
                partSamples.push_back({
                    {"name", part.name},
                    {"center", {center.x, center.y, center.z}},
                    {"half", {(part.collider.localMax.x -
                                   part.collider.localMin.x) * 0.5f,
                              (part.collider.localMax.y -
                                   part.collider.localMin.y) * 0.5f,
                              (part.collider.localMax.z -
                                   part.collider.localMin.z) * 0.5f}}});
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.actor.primitive.server_parts", actor->id,
                "server primitive actor collision body sample", tick,
                nlohmann::json{{"actor_id", actor->id},
                               {"npc_id", npc->id},
                               {"position",
                                {npc->body.pos.x, npc->body.pos.y,
                                 npc->body.pos.z}},
                               {"yaw_deg", glm::degrees(npc->body.yaw)},
                               {"parts", std::move(partSamples)}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Authoritative fixed-tick authored actor healing (Slice 2). Damage resets
    // the delay; healing cannot exceed resolved maxhp and never writes map data.
    for (auto& entry : gAuthoredActorPlaytest.spawned) {
        const std::string& actorId = entry.first;
        auto rtIt = gAuthoredActorPlaytest.healthRuntime.find(actorId);
        if (rtIt == gAuthoredActorPlaytest.healthRuntime.end()) continue;
        AuthoredActorHealthRuntime& runtime = rtIt->second;
        if (runtime.lastProcessedTick == tick) continue;
        runtime.lastProcessedTick = tick;
        Npc* npc = nullptr;
        for (Npc& candidate : npcSystem.all())
            if (candidate.id == entry.second) { npc = &candidate; break; }
        if (!npc) continue;
        auto mirrorIt = npcs.find(entry.second);
        int current = mirrorIt != npcs.end() ? mirrorIt->second.health
                                             : npc->body.currentHp;
        const int maxHp = npc->body.maxHp;
        if (current < runtime.lastHp) {
            runtime.delayElapsed = 0;
            runtime.healAccumulator = 0;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map-editor.actor.runtime.damage", actorId,
                "authored actor damage reset healing delay", tick,
                nlohmann::json{{"actor_id", actorId},
                               {"npc_id", entry.second},
                               {"health_delta", current - runtime.lastHp},
                               {"health", current}, {"maxhp", maxHp}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        runtime.lastHp = current;
        if (runtime.config.healAmount > 0 && current > 0 &&
            current < maxHp && !npc->body.dead) {
            if (runtime.delayElapsed <
                static_cast<uint32_t>(runtime.config.healDelayTicks)) {
                ++runtime.delayElapsed;
            } else {
                ++runtime.healAccumulator;
                if (runtime.healAccumulator >=
                    static_cast<uint32_t>(runtime.config.healIntervalTicks)) {
                    runtime.healAccumulator = 0;
                    const int before = current;
                    const int after = std::min(
                        maxHp, current + runtime.config.healAmount);
                    if (after > before) {
                        npc->body.currentHp = after;
                        if (mirrorIt != npcs.end())
                            mirrorIt->second.health = after;
                        runtime.lastHp = after;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::World, StructuredLevel::Important,
                            "map-editor.actor.runtime.heal", actorId,
                            "authored actor fixed-tick heal applied", tick,
                            nlohmann::json{{"actor_id", actorId},
                                           {"npc_id", entry.second},
                                           {"before_hp", before},
                                           {"after_hp", after},
                                           {"amount", after - before},
                                           {"maxhp", maxHp},
                                           {"heal_delay_ticks",
                                            runtime.config.healDelayTicks},
                                           {"heal_amount",
                                            runtime.config.healAmount},
                                           {"heal_interval_ticks",
                                            runtime.config.healIntervalTicks},
                                           {"tick", tick}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
            }
        }
    }
}

void simulateSharedNpcs(SOCKET sock,
                        std::unordered_map<uint32_t, ServerPlayer>& players,
                        std::unordered_map<uint32_t, ServerNpc>& npcs,
                        NpcSystem& npcSystem,
                        const HeadlessWorld& playerWorld,
                        World& world,
                        Player& mirrorPlayer,
                        std::unordered_set<uint32_t>& npcIdsAlive,
                        std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                        uint32_t& nextProjectileId,
                        uint32_t tick,
                        uint64_t& totalPacketsOut)
{
    pollNpcRecastPrewarm(world);
    validateRecastConnectivity(world, playerWorld);
    syncAuthoredNpcTemplates(npcSystem, tick);
    // NPC think budget: movement/damage/position stay 60 Hz; decision work is
    // credit-budgeted and deferred when the pool is spent.
    gNpcThinkSpentMs = 0.0f;
    gNpcThinks = 0;
    gNpcSkipped = 0;
    gNpcDeferred = 0;
    gNpcMaxThinkMs = 0.0f;
    int livingNpcCount = 0;
    for (const Npc& nc : npcSystem.all())
        if (nc.body.currentHp > 0) ++livingNpcCount;
    const float npcPerCredit = livingNpcCount > 0
        ? std::clamp(kNpcThinkPoolMs / static_cast<float>(livingNpcCount),
                     0.02f, 1.0f)
        : 0.0f;
    for (Npc& nc : npcSystem.all()) {
        auto& budget = gNpcThinkBudget[nc.id];
        if (nc.body.currentHp > 0)
            budget.credit = std::min(
                budget.credit + npcPerCredit, npcPerCredit * 2.0f);
        else
            budget.pending = false;
    }
    if (tick % 600u == 0u && gNpcThinkBudget.size() > 128u) {
        for (auto it = gNpcThinkBudget.begin(); it != gNpcThinkBudget.end();) {
            bool alive = false;
            for (const Npc& nc : npcSystem.all())
                if (nc.id == it->first && nc.body.currentHp > 0) {
                    alive = true;
                    break;
                }
            if (!alive) it = gNpcThinkBudget.erase(it);
            else ++it;
        }
    }
    const auto simStart = std::chrono::steady_clock::now();
    const auto loggerIoBefore = StructuredLogger::instance().ioStats(false);
    double recoveryMs = 0.0;
    double traceMs = 0.0;
    double traceContainmentMs = 0.0;
    double postMs = 0.0;
    double npcAiMs = 0.0;
    double npcClampMs = 0.0; // per-tick ground clamp world queries
    double pairMs = 0.0;
    double respawnMs = 0.0;
    double rebuildMs = 0.0;
    double aiUpdateMs = 0.0;
    double worstAiMs = 0.0;
    uint32_t worstAiActor = 0;
    uint32_t recoveryActor = 0;
    double collisionConfigPollMs = 0.0;
    double npcDifficultyConfigPollMs = 0.0;
    double npcAdoptionMs = 0.0;
    double damageSyncMs = 0.0;
    double modeProfileSyncMs = 0.0;
    double targetingPolicyMs = 0.0;
    double beginSimulationTickMs = 0.0;
    Perf::ScopedTimer npcSimulationTimer("Server::NpcSimulation");
    auto preludeStageStart = std::chrono::steady_clock::now();
    ActorCollisionConfig::instance().pollHotReload(tick);
    collisionConfigPollMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - preludeStageStart).count();
    preludeStageStart = std::chrono::steady_clock::now();
    const bool npcDifficultyReloaded =
        NpcDifficultyConfig::instance().pollReload();
    npcDifficultyConfigPollMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - preludeStageStart).count();
    if (npcDifficultyReloaded) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcCombat, StructuredLevel::Important,
            "npc.difficulty-config.reloaded", "npc-difficulty",
            "NPC difficulty settings loaded or hot-reloaded", tick,
            nlohmann::json{{"revision",
                            NpcDifficultyConfig::instance().revision()},
                           {"tick", tick}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    preludeStageStart = std::chrono::steady_clock::now();
    syncAuthoredMapActorsForPlaytest(players, npcs, npcSystem, npcIdsAlive, tick);
    adoptNewServerNpcs(npcs, npcSystem, npcIdsAlive, world);
    npcAdoptionMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - preludeStageStart).count();
    preludeStageStart = std::chrono::steady_clock::now();
    syncServerNpcDamageToNpc(npcs, npcSystem, npcIdsAlive);
    damageSyncMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - preludeStageStart).count();

    // Keep the authoritative roster and health mirrors synchronized, but skip
    // all NPC decision, movement, physics, and actor-pair work until ACTIVE.
    const ServerGamemodeState& matchState = serverGamemodeState();
    const Gamemode& matchMode = GamemodeRegistry::instance().get(matchState.matchMode);
    const bool pauseNpcSimulation =
        matchState.phase == DUEL_PHASE_COUNTDOWN ||
        matchState.aftermathActive ||
        (matchState.phase == DUEL_PHASE_GO && matchMode.features.freezeDuringGo);
    static bool npcSimulationPaused = false;
    static uint64_t npcSimulationPauseStartedMs = 0;
    if (pauseNpcSimulation)
    {
        if (!npcSimulationPaused)
        {
            npcSimulationPaused = true;
            npcSimulationPauseStartedMs = nowMs();
            size_t livingNpcs = 0;
            for (const Npc& npc : npcSystem.all())
                if (!npc.body.dead && npc.body.currentHp > 0) ++livingNpcs;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.simulation.paused", matchState.matchMode,
                "match_countdown", tick,
                nlohmann::json{{"phase", matchState.phase},
                               {"npc_count", npcSystem.all().size()},
                               {"living_npc_count", livingNpcs}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return;
    }
    if (npcSimulationPaused)
    {
        npcSimulationPaused = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.simulation.resumed", matchState.matchMode,
            "countdown_complete", tick,
            nlohmann::json{{"paused_ms", nowMs() - npcSimulationPauseStartedMs},
                           {"phase", matchState.phase},
                           {"npc_count", npcSystem.all().size()}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Mode-level NPC profiles are the fallback for unassigned NPCs (Sandbox
    // today). Re-resolve them here so editing the active gamemode JSON changes
    // living NPCs without a respawn. Role/actor-preset NPCs keep their own
    // profile and are not overwritten by this mode fallback.
    preludeStageStart = std::chrono::steady_clock::now();
    bool modeProfileChanged = false;
    const Gamemode& activeGamemode =
        GamemodeRegistry::instance().get(serverGamemodeState().matchMode);
    const std::string& modeProfileId = activeGamemode.npcBehaviorProfile;
    if (!modeProfileId.empty() &&
        BehaviorProfileRegistry::instance().get(modeProfileId))
    {
        for (Npc& n : npcSystem.all())
        {
            if (!n.actorPresetId.empty())
                continue;
            // Runtime-owned NPCs (authored Play Test actors, Luau/disaster
            // spawns) have explicit authored behavior and must not be
            // overwritten by the mode fallback profile.
            if (gRuntimeOwnedNpcIds.count(n.id))
                continue;
            MimitaNpcTemplate::Binding templateBinding;
            if (MimitaNpcTemplate::getBinding(n.id, templateBinding))
                continue;
            if (n.behaviorProfileId == modeProfileId)
                continue;
            n.behaviorProfileId = modeProfileId;
            n.behavior = resolveNpcBehavior(modeProfileId);
            npcApplyBehaviorDifficulty(n);
            modeProfileChanged = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.profile-applied", std::to_string(n.id), "mode_profile",
                (uint32_t)(n.sensors.time * 60.0f),
                nlohmann::json{
                    {"actor", n.id},
                    {"team", n.body.matchTeam},
                    {"mode", serverGamemodeState().matchMode},
                    {"profile", modeProfileId}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    if (modeProfileChanged)
        npcSystem.refreshDifficultyTuning();
    modeProfileSyncMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - preludeStageStart).count();

    // Each NPC targets its own nearest actor. A mode may own its targeting
    // policy (team modes, e.g. Counter-Strike opposite_team); otherwise the
    // legacy npc-difficulty.json targetMode/damageOtherNpcs applies unchanged.
    // Damage stays server-authoritative: an NPC's damage to its mirror is routed
    // onto the real target, so NPCs behave exactly like players.
    auto npcTeamOf = [&](const Npc& npc) -> int {
        auto it = npcs.find(npc.id);
        return it != npcs.end() ? it->second.matchTeam : npc.body.matchTeam;
    };
    auto playerTeamOf = [&](const ServerPlayer& player) -> int {
        // The roster map is authoritative. The player mirror can be one
        // packet behind during round setup, which must not make every human
        // look teamless and therefore non-hostile.
        auto it = serverGamemodeState().matchTeams.find(player.id);
        return it != serverGamemodeState().matchTeams.end()
            ? it->second : player.matchTeam;
    };
    const auto& npcDifficulty = NpcDifficultyConfig::instance().settings();
    const bool teamMatch = serverGamemodeState().objectiveRounds;

    preludeStageStart = std::chrono::steady_clock::now();
    NpcTargetingPolicy targeting;
    const Gamemode& activeGamemodeForTargeting =
        GamemodeRegistry::instance().get(serverGamemodeState().matchMode);
    mimita_npc_behavior::TargetingPolicyV1 targetingPolicy{};
    targetingPolicy.version = mimita_npc_behavior::ABI_VERSION;
    targetingPolicy.structSize = sizeof(targetingPolicy);
    targetingPolicy.tick = 0;
    targetingPolicy.configured =
        activeGamemodeForTargeting.npcTargeting.configured ? 1u : 0u;
    std::snprintf(targetingPolicy.mode, sizeof(targetingPolicy.mode), "%s",
                  activeGamemodeForTargeting.npcTargeting.mode.c_str());
    targetingPolicy.includePlayers =
        activeGamemodeForTargeting.npcTargeting.includePlayers ? 1u : 0u;
    targetingPolicy.includeNpcs =
        activeGamemodeForTargeting.npcTargeting.includeNpcs ? 1u : 0u;
    std::snprintf(targetingPolicy.difficultyTargetMode,
                  sizeof(targetingPolicy.difficultyTargetMode), "%s",
                  npcDifficulty.targetMode.c_str());
    targetingPolicy.damageOtherNpcs =
        npcDifficulty.damageOtherNpcs ? 1u : 0u;
    targetingPolicy.teamMatch = teamMatch ? 1u : 0u;
    // Policy values are module-owned; this host loop only gathers candidates.
    if (ModuleHost::instance().npcTargetingPolicy(&targetingPolicy)) {
        targeting.configured = targetingPolicy.outConfigured != 0;
        targeting.mode = (NpcTargetingMode)targetingPolicy.outMode;
        targeting.includePlayers = targetingPolicy.outIncludePlayers != 0;
        targeting.includeNpcs = targetingPolicy.outIncludeNpcs != 0;
    } else if (activeGamemodeForTargeting.npcTargeting.configured) {
        targeting.configured = true;
        bool modeOk = false;
        targeting.mode = npcTargetingModeFromString(
            activeGamemodeForTargeting.npcTargeting.mode, modeOk);
        if (!modeOk) targeting.mode = NpcTargetingMode::Closest;
        targeting.includePlayers = activeGamemodeForTargeting.npcTargeting.includePlayers;
        targeting.includeNpcs = activeGamemodeForTargeting.npcTargeting.includeNpcs;
    } else {
        // Legacy fallback: identical to the previous npc-difficulty behavior.
        targeting.configured = false;
        targeting.mode = npcDifficulty.targetMode == "player"
            ? NpcTargetingMode::Player : NpcTargetingMode::Closest;
        targeting.includePlayers = true;
        targeting.includeNpcs = npcDifficulty.damageOtherNpcs || teamMatch;
    }
    const bool playersOnly = targeting.mode == NpcTargetingMode::Player;
    const bool considerPlayers = npcTargetingIncludesPlayers(targeting);
    const bool allowNpcTargets = npcTargetingIncludesNpcs(targeting);

    const bool freezeWaveBanner = serverGamemodeState().npcWaves
        && serverGamemodeState().waveBannerVisible
        && npcDifficulty.freezeDuringWaveBanner;
    targetingPolicyMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - preludeStageStart).count();
    preludeStageStart = std::chrono::steady_clock::now();
    npcBeginSimulationTick(tick);
    beginSimulationTickMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - preludeStageStart).count();
    const auto npcAiStart = std::chrono::steady_clock::now();
    uint64_t targetScans = 0;
    uint64_t targetScanSkipped = 0;
    uint64_t targetForcedRefreshes = 0;
    uint64_t targetPlayerCandidates = 0;
    uint64_t targetNpcCandidates = 0;
    double targetSelectionMs = 0.0;
    for (Npc& n : npcSystem.all())
    {
        // Transform-follow proxies are driven by the recorded track. Intent
        // replay proxies still run the normal movement/collision path.
        if (n.replayControlled && !n.replayUseRecordedIntent)
            continue;
        if (n.body.dead || n.body.currentHp <= 0)
            continue;
        if (freezeWaveBanner)
            continue;

        // R-NPC-RELEVANCE-01: relevance cadence. Hot actors keep full 60 Hz
        // authority; warm/cold actors advance along the cached route and run
        // the full update at a lower cadence. Damage/target/retaliation and
        // player proximity wake an actor before it can interact.
        loadNpcLodConfig();
        float nearestPlayerDistance = std::numeric_limits<float>::max();
        for (const auto& playerEntry : players)
        {
            const ServerPlayer& player = playerEntry.second;
            if (player.dead || player.downed || player.connectionStale)
                continue;
            nearestPlayerDistance = std::min(
                nearestPlayerDistance,
                glm::length(player.pos - n.body.pos));
        }
        const bool lodDamaged = n.body.currentHp < n.body.maxHp;
        const bool lodEngaged =
            n.sensors.hasTarget || n.retaliationTargetId != 0;
        const int lodTier =
            (nearestPlayerDistance <= gNpcLodConfig.hotRadiusM ||
             lodDamaged || lodEngaged)
                ? 0
                : (nearestPlayerDistance <= gNpcLodConfig.warmRadiusM ? 1 : 2);
        NpcLodActor& lod = gNpcLodActors[n.id];
        if (lodTier == 0 && lod.tier != 0)
            ++gNpcLodWindow.wakes;
        lod.tier = lodTier;
        const uint32_t lodEvery = lodTier == 0
            ? 1u
            : (lodTier == 1
                   ? std::max(1u, static_cast<uint32_t>(std::lround(
                         60.0f / std::max(0.1f, gNpcLodConfig.warmHz))))
                   : std::max(1u, static_cast<uint32_t>(std::lround(
                         60.0f / std::max(0.1f, gNpcLodConfig.coldHz)))));
        // Stagger non-hot cadence by actor id. Phase-aligning every warm actor
        // on the same tick made all full updates collide every fourth tick
        // (one 50 ms aggregate); the id offset spreads them across ticks.
        const bool lodFullUpdate =
            lodEvery <= 1u || ((tick + n.id) % lodEvery) == 0u;
        ++gNpcLodWindow.ticks;
        if (lodTier == 0)
            ++gNpcLodWindow.hotSamples;
        else if (lodTier == 1)
            ++gNpcLodWindow.warmSamples;
        else
            ++gNpcLodWindow.coldSamples;
        if (!lodFullUpdate)
        {
            advanceNpcAlongPath(n, SERVER_DT);
            auto mirror = npcs.find(n.id);
            if (mirror != npcs.end())
            {
                mirror->second.pos = n.body.pos;
                mirror->second.vel = n.body.vel;
                mirror->second.yaw = n.body.yaw;
                mirror->second.onGround = n.body.ground.onGround;
            }
            continue;
        }
        lod.lastFullTick = tick;
        if (lodTier == 0)
            ++gNpcLodWindow.hotUpdates;
        else if (lodTier == 1)
            ++gNpcLodWindow.warmUpdates;
        else
            ++gNpcLodWindow.coldUpdates;

        if (n.spawnPosePending)
        {
            n.spawnPosePending = false;
            ActorFinalPoseResult spawnPose;
            const glm::vec3 before = n.body.pos;
            const bool clear = containActorFinalPose(
                n.body, world, n.finalPose, spawnPose, 0.02f, "post_spawn");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.spawn-pose.checked", std::to_string(n.id),
                clear ? "clear" : "not_clear", tick,
                {{"actor", n.id},
                 {"avatar", n.avatarName},
                 {"actor_preset", n.actorPresetId},
                 {"from", {before.x, before.y, before.z}},
                 {"to", {n.body.pos.x, n.body.pos.y, n.body.pos.z}},
                 {"initial_penetration_m", spawnPose.initialPenetration},
                 {"final_penetration_m", spawnPose.finalPenetration},
                 {"clear", clear},
                 {"restored", spawnPose.restored},
                 {"used_safe_point", spawnPose.usedSafePoint},
                 {"failed", spawnPose.failed},
                 {"pushed_out", spawnPose.pushedOut},
                 {"push_solid_id", spawnPose.pushSolidId},
                 {"root_inside_closed_solid", spawnPose.rootInsideClosedSolid},
                 {"reset_reason", spawnPose.resetReason}},
                __FILE__, __LINE__, __FUNCTION__);
            if (!clear &&
                (spawnPose.failed || actorRootInsideClosedSolid(world, n.body.pos)))
            {
                respawnServerNpc(n, world);
                continue;
            }
            // A gamemode spawn places a roster NPC at the authored point and
            // skips resolveSafeStandingSpawn. On payload1 the defender point is
            // 34.5 m above the floor and the attacker point is inside the cart,
            // so the actor starts in the air and free-falls to the map bottom.
            // Snap once per spawn to the cached safe standing point, but only
            // when the safe point has support so intentional airborne spawns
            // are left alone.
            if (clear)
            {
                constexpr float kSpawnSupportProbe = 4.0f;
                constexpr float kNoFloor = -1.0e5f;
                if (NpcNavigation::groundHeightAt(world, n.body.pos,
                                                  kSpawnSupportProbe, 0.35f) <= kNoFloor)
                {
                    const glm::vec3 safeSpawn = resolveNpcSpawnCached(
                        world, n.id, n.body.respawnPosition).safeSpawn;
                    if (glm::length(safeSpawn - n.body.pos) > 0.05f &&
                        NpcNavigation::groundHeightAt(world, safeSpawn,
                                                      kSpawnSupportProbe, 0.35f) > kNoFloor)
                    {
                        n.body.pos = safeSpawn;
                        n.body.vel = glm::vec3(0.0f);
                        n.body.externalImpulse = glm::vec3(0.0f);
                        n.body.updateModelWorldTransforms();
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::NpcMovement, StructuredLevel::Important,
                            "npc.spawn.grounded", std::to_string(n.id),
                            "spawn had no support; snapped to the resolved safe point",
                            tick,
                            {{"actor", n.id},
                             {"from", {before.x, before.y, before.z}},
                             {"to", {safeSpawn.x, safeSpawn.y, safeSpawn.z}},
                             {"corrected_m", glm::length(safeSpawn - before)}},
                            __FILE__, __LINE__, __FUNCTION__);
                        auto mirror = npcs.find(n.id);
                        if (mirror != npcs.end())
                        {
                            mirror->second.pos = safeSpawn;
                            mirror->second.vel = glm::vec3(0.0f);
                            ++mirror->second.transformEpoch;
                        }
                    }
                }
            }
        }

        // A damage path may not have the real Npc body; pick up its queued
        // personal retaliation here.
        {
            ServerGamemodeState& mode = serverGamemodeState();
            auto pending = mode.pendingNpcRetaliation.find(n.id);
            if (pending != mode.pendingNpcRetaliation.end()) {
                n.retaliationTargetId = pending->second.attackerId;
                n.retaliationUntilTick = pending->second.untilTick;
                mode.pendingNpcRetaliation.erase(pending);
            }
        }
        if (n.retaliationTargetId != 0 && tick > n.retaliationUntilTick)
            n.retaliationTargetId = 0;

        const uint32_t prevTarget = n.serverTargetId;
        const char* targetReason = "host_fallback";
        std::uint32_t targetGeneration = 0;
        const int myTeam = npcTeamOf(n);
        ServerPlayer* nearestPlayer = nullptr;
        Npc* nearestNpc = nullptr;

        // Shared squad focus is the team's aim target. Every NPC on an elite
        // squad engages the same hostile while it is valid. The focus is
        // resolved by TeamBrain from reports (and, in non-objective modes, the
        // nearest living enemy under fair rotation), so this does not grant
        // through-wall fire: each NPC still needs its own legal line of sight
        // to shoot. A dead or invalid focus falls through to normal selection
        // for this tick and is replaced by the TeamBrain update next tick.
        uint32_t focusTargetId = 0;
        if (n.behavior.active && n.behavior.focusEnabled &&
            (myTeam == 0 || myTeam == 1)) {
            const TeamBrain& focusBrain = myTeam == 0
                ? serverGamemodeState().teamBrainA
                : serverGamemodeState().teamBrainB;
            const SquadState& squad = focusBrain.squad();
            if (squad.active)
                focusTargetId = squad.focusActorId;
        }
        const bool staggerNpcThinking = true;
        bool cachedTargetValid = false;
        if (n.hasCachedServerTarget && n.serverTargetId != 0) {
            if (n.cachedServerTargetIsNpc) {
                auto cachedNpc = npcs.find(n.serverTargetId);
                cachedTargetValid = cachedNpc != npcs.end() &&
                    cachedNpc->second.health > 0 &&
                    npcTargetingIsHostile(targeting, myTeam,
                                          cachedNpc->second.matchTeam);
            } else {
                auto cachedPlayer = players.find(n.serverTargetId);
                cachedTargetValid = cachedPlayer != players.end() &&
                    !cachedPlayer->second.dead && !cachedPlayer->second.downed &&
                    !cachedPlayer->second.connectionStale &&
                    npcTargetingIsHostile(targeting, myTeam,
                                          playerTeamOf(cachedPlayer->second));
            }
        }
        const bool targetWasInvalidated =
            n.hasCachedServerTarget && !cachedTargetValid;
        auto& thinkBudget = gNpcThinkBudget[n.id];
        const bool forcedThink = !staggerNpcThinking ||
            targetWasInvalidated || !n.hasTargetScanSnapshot;
        const bool scheduledThink = ((tick + n.id) % 4u == 0u) ||
            thinkBudget.pending;
        bool thinkingDue = forcedThink ||
            (scheduledThink && thinkBudget.credit >= kNpcMinThinkMs);
        if (thinkingDue && !forcedThink &&
            gNpcThinkSpentMs >= kNpcThinkPoolMs) {
            thinkingDue = false;
            thinkBudget.pending = true;
            ++gNpcDeferred;
            if (gNpcThinkQueueEventTick == 0 ||
                tick >= gNpcThinkQueueEventTick + 60u) {
                gNpcThinkQueueEventTick = tick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Important,
                    "npc.think-queue", std::to_string(n.id),
                    "budget_deferred", tick,
                    nlohmann::json{{"actor", n.id},
                                   {"reason", "think_pool_spent"},
                                   {"credit_ms", thinkBudget.credit},
                                   {"spent_ms", gNpcThinkSpentMs},
                                   {"pool_ms", kNpcThinkPoolMs},
                                   {"pending", true}});
            }
        }
        if (thinkingDue) thinkBudget.pending = false;

        // Resolve a concrete hostile actor into the selection slots. Shared by
        // personal retaliation, proximity awareness, and squad focus.
        auto resolveHostileActor = [&](uint32_t id) -> bool {
            if (id == 0) return false;
            auto playerIt = players.find(id);
            if (playerIt != players.end()) {
                if (playerIt->second.dead || playerIt->second.downed ||
                    playerIt->second.connectionStale)
                    return false;
                if (!npcTargetingIsHostile(targeting, myTeam,
                                           playerTeamOf(playerIt->second)))
                    return false;
                nearestPlayer = &playerIt->second;
                nearestNpc = nullptr;
                return true;
            }
            for (Npc& other : npcSystem.all()) {
                if (other.id != id) continue;
                if (other.body.dead || other.body.currentHp <= 0) return false;
                if (!npcTargetingIsHostile(targeting, myTeam,
                                           npcTeamOf(other)))
                    return false;
                nearestNpc = &other;
                nearestPlayer = nullptr;
                return true;
            }
            return false;
        };

        // R-TDM-LUAU-NPC-01: an active script combat decision owns target
        // selection for this NPC; native still validates the target exists and
        // is hostile, and shared weapon owners execute firing/damage.
        uint32_t scriptCombatTargetId = 0;
        bool scriptCombatFire = false;
        const bool scriptCombatActive = npcScriptCombatInputActive(
            n.id, tick, scriptCombatTargetId, scriptCombatFire);
        bool scriptTargetApplied = false;
        if (scriptCombatActive)
        {
            if (scriptCombatTargetId == 0)
            {
                nearestPlayer = nullptr;
                nearestNpc = nullptr;
                scriptTargetApplied = true;
                targetReason = "script_none";
            }
            else if (resolveHostileActor(scriptCombatTargetId))
            {
                scriptTargetApplied = true;
                targetReason = "script";
            }
            else
            {
                nearestPlayer = nullptr;
                nearestNpc = nullptr;
                scriptTargetApplied = true;
                targetReason = "script_invalid_target";
            }
        }

        // Target priority for ultra TDM:
        //   1. personal retaliation (the NPC that was just damaged)
        //   2. proximity awareness (a hostile human inside the awareness radius)
        //   3. squad focus
        //   4. normal selection
        bool focusApplied = false;
        if (thinkingDue && n.retaliationTargetId != 0 &&
            resolveHostileActor(n.retaliationTargetId)) {
            focusApplied = true;
            targetReason = "retaliation";
        }
        if (!focusApplied && thinkingDue && n.behavior.active &&
            n.behavior.symmetricAwareness &&
            n.behavior.awarenessRadiusMeters > 0.0f && considerPlayers) {
            const float radius = n.behavior.awarenessRadiusMeters;
            float bestD2 = radius * radius;
            ServerPlayer* closest = nullptr;
            for (auto& kv : players) {
                ServerPlayer& p = kv.second;
                if (p.dead || p.downed || p.connectionStale) continue;
                if (!npcTargetingIsHostile(targeting, myTeam,
                                           playerTeamOf(p))) continue;
                const glm::vec3 delta = p.pos - n.body.pos;
                const float d2 = glm::dot(delta, delta);
                if (d2 <= bestD2) {
                    bestD2 = d2;
                    closest = &p;
                }
            }
            if (closest) {
                nearestPlayer = closest;
                nearestNpc = nullptr;
                focusApplied = true;
                targetReason = "proximity_awareness";
            }
        }
        if (!focusApplied && thinkingDue && focusTargetId != 0 &&
            resolveHostileActor(focusTargetId)) {
            focusApplied = true;
            targetReason = "squad_focus";
        }

        const auto targetSelectionStart = std::chrono::steady_clock::now();
        if (thinkingDue) {
            ++targetScans;
            if (targetWasInvalidated)
                ++targetForcedRefreshes;
        } else {
            ++targetScanSkipped;
        }
        auto chooseNearestPlayer = [&]() {
            float bestD2 = std::numeric_limits<float>::max();
            if (considerPlayers) for (auto& kv : players)
            {
                ++targetPlayerCandidates;
                ServerPlayer& p = kv.second;
                if (p.dead || p.downed || p.connectionStale) continue;
                // Team gate: never target a same-team human. Applies in every
                // target mode, including "player" mode.
                if (!npcTargetingIsHostile(targeting, myTeam, playerTeamOf(p))) continue;
                const glm::vec3 d = p.pos - n.body.pos;
                const float d2 = glm::dot(d, d);
                if (d2 < bestD2)
                {
                    bestD2 = d2;
                    nearestPlayer = &p;
                    nearestNpc = nullptr;
                }
            }
        };

        // Off-phase ticks reuse the resolved snapshot below. Target validity
        // is checked above, so death/disconnect still causes immediate search.
        if (scriptTargetApplied)
        {
            // The script target selection is authoritative for this NPC.
        }
        else if (thinkingDue && focusApplied)
        {
            // The shared squad focus is authoritative for this thinking tick.
        }
        else if (thinkingDue && playersOnly)
        {
            // Player-priority mode: prefer the nearest live hostile human, but
            // still respect teams and fall back to hostile NPCs when no enemy
            // human is in play (so both squads actually fight each other).
            chooseNearestPlayer();
            if (!nearestPlayer && allowNpcTargets) {
                float bestD2 = std::numeric_limits<float>::max();
                for (Npc& other : npcSystem.all()) {
                    ++targetNpcCandidates;
                    if (&other == &n) continue;
                    if (other.body.dead || other.body.currentHp <= 0) continue;
                    if (!npcTargetingIsHostile(targeting, myTeam, npcTeamOf(other))) continue;
                    const glm::vec3 d = other.body.pos - n.body.pos;
                    const float d2 = glm::dot(d, d);
                    if (d2 < bestD2) { bestD2 = d2; nearestNpc = &other; nearestPlayer = nullptr; }
                }
            }
        }
        else if (thinkingDue && n.behavior.active)
        {
            // Scored target selection. Weights come only from the behavior
            // profile; the legacy nearest-hostile path is used without one.
            const NpcBehaviorTuning& b = n.behavior;
            bool moduleHandled = false;
            const ServerGamemodeState& targetModeState =
                serverGamemodeState();
            const bool fcsRetaliationTargeting =
                targetModeState.matchMode == "funcounterstrike" &&
                (myTeam == 0 || myTeam == 1);
            const TeamBrain& targetTeamBrain = myTeam == 0
                ? targetModeState.teamBrainA : targetModeState.teamBrainB;
            auto playerThreat = [&](uint32_t playerId) {
                float threat = 0.5f;
                if (fcsRetaliationTargeting) {
                    if (const EnemyReport* report =
                            targetTeamBrain.bestReport(playerId)) {
                        // A fresh, shared report that this player killed a
                        // teammate should outweigh ordinary NPC threat,
                        // while still allowing closer targets when stale.
                        threat += 3.0f * report->confidence;
                    }
                }
                return threat;
            };
            {
                mimita_npc_behavior::TargetSelectV1 request{};
                request.version = mimita_npc_behavior::ABI_VERSION;
                request.structSize = sizeof(request);
                request.actorId = n.id;
                request.tick = tick;
                request.currentTargetId = n.serverTargetId;
                request.distanceBias = b.distanceTargetBias;
                request.lowHealthBias = b.lowHealthTargetBias;
                request.threatBias = b.threatBias;
                request.stickiness = b.targetStickiness;
                request.switchThreshold = b.targetSwitchThreshold;
                auto addCandidate = [&](uint32_t id, const glm::vec3& pos,
                                        int hp, int maxHp, float threat) {
                    if (request.candidateCount >=
                        mimita_npc_behavior::MAX_TARGET_CANDIDATES)
                        return;
                    auto& candidate =
                        request.candidates[request.candidateCount++];
                    candidate.id = id;
                    const glm::vec3 relative = pos - n.body.pos;
                    candidate.position[0] = relative.x;
                    candidate.position[1] = relative.y;
                    candidate.position[2] = relative.z;
                    candidate.health = hp;
                    candidate.maxHealth = maxHp;
                    candidate.threat = threat;
                };
                if (considerPlayers) for (auto& kv : players)
                {
                    ++targetPlayerCandidates;
                    ServerPlayer& p = kv.second;
                    if (p.dead || p.downed || p.connectionStale) continue;
                    if (!npcTargetingIsHostile(targeting, myTeam, playerTeamOf(p)))
                        continue;
                    addCandidate(p.id, p.pos, p.health,
                                 std::max(1, p.maxHealth), playerThreat(p.id));
                }
                if (allowNpcTargets) for (Npc& other : npcSystem.all())
                {
                    ++targetNpcCandidates;
                    if (&other == &n) continue;
                    if (other.body.dead || other.body.currentHp <= 0) continue;
                    if (!npcTargetingIsHostile(targeting, myTeam, npcTeamOf(other)))
                        continue;
                    float threat01 = 0.0f;
                    if (const WeaponDefinition* wd =
                            WeaponRegistry::instance().get(other.body.equippedWeaponId))
                        threat01 = glm::clamp(wd->damage / 50.0f, 0.0f, 1.0f);
                    addCandidate(other.id, other.body.pos, other.body.currentHp,
                                 other.body.maxHp, threat01);
                }
                if (ModuleHost::instance().npcTargetSelect(&request)) {
                    moduleHandled = true;
                    targetGeneration = request.outGeneration;
                    targetReason = request.outReason ==
                            mimita_npc_behavior::TARGET_STICKY
                        ? "module_sticky" : request.outReason ==
                            mimita_npc_behavior::TARGET_SCORED
                        ? "module_scored" : "module_none";
                    if (request.outTargetId != 0) {
                        auto playerIt = players.find(request.outTargetId);
                        if (playerIt != players.end() && !playerIt->second.dead) {
                            nearestPlayer = &playerIt->second;
                            nearestNpc = nullptr;
                        } else {
                            for (Npc& other : npcSystem.all()) {
                                if (other.id != request.outTargetId) continue;
                                if (other.body.dead || other.body.currentHp <= 0)
                                    continue;
                                nearestNpc = &other;
                                nearestPlayer = nullptr;
                                break;
                            }
                        }
                    }
                }
            }
            if (!moduleHandled) {
            auto scoreCandidate = [&](const glm::vec3& pos, int hp, int maxHp,
                                      float threat01) {
                const glm::vec3 d = pos - n.body.pos;
                const float dist = glm::length(d);
                const float distanceScore = 1.0f / (1.0f + dist);
                const float healthFrac = maxHp > 0
                    ? glm::clamp((float)hp / (float)maxHp, 0.0f, 1.0f) : 1.0f;
                const float vulnerability = 1.0f - healthFrac;
                return distanceScore * b.distanceTargetBias
                     + vulnerability * b.lowHealthTargetBias
                     + threat01 * b.threatBias;
            };

            float bestScore = -1e30f;
            float currentScore = -1e30f;
            if (considerPlayers) for (auto& kv : players)
            {
                ++targetPlayerCandidates;
                ServerPlayer& p = kv.second;
                if (p.dead || p.downed || p.connectionStale) continue;
                if (!npcTargetingIsHostile(targeting, myTeam, playerTeamOf(p))) continue;
                float s = scoreCandidate(p.pos, p.health,
                                         std::max(1, p.maxHealth),
                                         playerThreat(p.id));
                const bool isCurrent = (p.id == n.serverTargetId);
                if (isCurrent) s += b.targetStickiness;
                if (s > bestScore) { bestScore = s; nearestPlayer = &p; nearestNpc = nullptr; }
                if (isCurrent) currentScore = s;
            }
            if (allowNpcTargets) for (Npc& other : npcSystem.all())
            {
                ++targetNpcCandidates;
                if (&other == &n) continue;
                if (other.body.dead || other.body.currentHp <= 0) continue;
                if (!npcTargetingIsHostile(targeting, myTeam, npcTeamOf(other))) continue;
                float threat01 = 0.0f;
                if (const WeaponDefinition* wd =
                        WeaponRegistry::instance().get(other.body.equippedWeaponId))
                    threat01 = glm::clamp(wd->damage / 50.0f, 0.0f, 1.0f);
                float s = scoreCandidate(other.body.pos, other.body.currentHp,
                                         other.body.maxHp, threat01);
                const bool isCurrent = (other.id == n.serverTargetId);
                if (isCurrent) s += b.targetStickiness;
                if (s > bestScore) { bestScore = s; nearestNpc = &other; nearestPlayer = nullptr; }
                if (isCurrent) currentScore = s;
            }

            // Switch only when a new candidate beats the current target by the
            // configured threshold (reduces target thrashing).
            if ((nearestPlayer || nearestNpc) && n.serverTargetId != 0 &&
                currentScore > -1e29f)
            {
                const uint32_t bestId = nearestPlayer ? nearestPlayer->id : nearestNpc->id;
                if (bestId != n.serverTargetId &&
                    bestScore <= currentScore + b.targetSwitchThreshold)
                {
                    bool kept = false;
                    for (auto& kv : players)
                    {
                        ++targetPlayerCandidates;
                        if (kv.second.id == n.serverTargetId && !kv.second.dead)
                        { nearestPlayer = &kv.second; nearestNpc = nullptr; kept = true; break; }
                    }
                    if (!kept)
                        for (Npc& other : npcSystem.all())
                        {
                            ++targetNpcCandidates;
                            if (other.id == n.serverTargetId && !other.body.dead &&
                                other.body.currentHp > 0)
                            { nearestNpc = &other; nearestPlayer = nullptr; kept = true; break; }
                        }
                }
            }
            }
        }
        else if (thinkingDue)
        {
            // Legacy nearest-hostile (unchanged when no behavior profile applies).
            float bestD2 = std::numeric_limits<float>::max();
            if (considerPlayers) for (auto& kv : players)
            {
                ++targetPlayerCandidates;
                ServerPlayer& p = kv.second;
                if (p.dead || p.downed || p.connectionStale) continue;
                if (!npcTargetingIsHostile(targeting, myTeam, playerTeamOf(p))) continue;
                const glm::vec3 d = p.pos - n.body.pos;
                const float d2 = glm::dot(d, d);
                if (d2 < bestD2) { bestD2 = d2; nearestPlayer = &p; nearestNpc = nullptr; }
            }
            if (allowNpcTargets) for (Npc& other : npcSystem.all())
            {
                ++targetNpcCandidates;
                if (&other == &n) continue;
                if (other.body.dead || other.body.currentHp <= 0) continue;
                if (!npcTargetingIsHostile(targeting, myTeam, npcTeamOf(other))) continue;
                const glm::vec3 d = other.body.pos - n.body.pos;
                const float d2 = glm::dot(d, d);
                if (d2 < bestD2) { bestD2 = d2; nearestNpc = &other; nearestPlayer = nullptr; }
            }
        }
        if (thinkingDue) {
            targetSelectionMs += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - targetSelectionStart).count();
        }

        // Payload local-combat filter (R-PAYLOAD-NPC-02 / issue-676d43d88c5a):
        // the selected aim/fire target must be inside the cart engage leash in
        // X/Y and inside the cart level band. Focus, retaliation, module, and
        // proximity selection all funnel here, so filtering at this point keeps
        // the body and the gun on the cart without touching each selection path.
        if (n.utilityContext.payloadObjective) {
            auto payloadTargetAllowed = [&](const glm::vec3& pos) {
                const glm::vec3& cart = n.utilityContext.payloadCartPos;
                const float leash = n.behavior.techniques.navigation
                    .verticalStepSearchRadiusM;
                const float band = n.behavior.techniques.navigation
                    .goalArrivalVerticalM;
                const float horiz = glm::length(glm::vec2(
                    pos.x - cart.x, pos.y - cart.y));
                // pos is the actor centre; band + 1 m covers the capsule half
                // height so a target standing on the cart floor still passes.
                return horiz <= leash &&
                    std::fabs(pos.z - cart.z) <= band + 1.0f;
            };
            if (nearestPlayer && !payloadTargetAllowed(nearestPlayer->pos))
                nearestPlayer = nullptr;
            if (nearestNpc && !payloadTargetAllowed(nearestNpc->body.pos))
                nearestNpc = nullptr;
        }
        if (thinkingDue || scriptTargetApplied || !n.hasTargetScanSnapshot) {
            n.serverTargetId = nearestPlayer ? nearestPlayer->id
                            : (nearestNpc ? nearestNpc->id : 0);
            n.hasTargetScanSnapshot = true;
            n.hasCachedServerTarget = nearestPlayer || nearestNpc;
            n.cachedServerTargetIsNpc = nearestNpc != nullptr;
            if (nearestPlayer) {
                n.cachedServerTargetPos = nearestPlayer->pos;
                n.cachedServerTargetVel = nearestPlayer->vel;
                n.cachedServerTargetYaw = nearestPlayer->yaw;
                n.cachedServerTargetHp = nearestPlayer->health;
                n.cachedServerTargetTeam = playerTeamOf(*nearestPlayer);
                n.cachedServerTargetName = nearestPlayer->name;
            } else if (nearestNpc) {
                n.cachedServerTargetPos = nearestNpc->body.pos;
                n.cachedServerTargetVel = nearestNpc->body.vel;
                n.cachedServerTargetYaw = nearestNpc->body.yaw;
                auto targetState = npcs.find(nearestNpc->id);
                n.cachedServerTargetHp = targetState != npcs.end()
                    ? targetState->second.health : nearestNpc->body.currentHp;
                n.cachedServerTargetTeam = npcTeamOf(*nearestNpc);
                n.cachedServerTargetName = nearestNpc->body.username;
            }
        }
        // Record that this team is still holding the target. The TeamBrain uses
        // the age of this stamp to rotate attention toward an enemy nobody has
        // engaged recently; the rule is identical for human and NPC enemies.
        if (n.serverTargetId != 0 && (myTeam == 0 || myTeam == 1) &&
            (nearestPlayer || nearestNpc || cachedTargetValid)) {
            TeamBrain& engagedBrain = myTeam == 0
                ? serverGamemodeState().teamBrainA
                : serverGamemodeState().teamBrainB;
            engagedBrain.state().lastTargetedTick[n.serverTargetId] = tick;
        }
        if (n.serverTargetId != prevTarget)
        {
            float targetDist = 0.0f;
            if (nearestPlayer) targetDist = glm::length(nearestPlayer->pos - n.body.pos);
            else if (nearestNpc) targetDist = glm::length(nearestNpc->body.pos - n.body.pos);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.target-changed", std::to_string(n.id), "target_changed", tick,
                nlohmann::json{
                    {"actor", n.id},
                    {"team", n.body.matchTeam},
                    {"profile", n.behaviorProfileId},
                    {"preset", n.actorPresetId},
                    {"previous_target", prevTarget},
                    {"target_actor", n.serverTargetId},
                    {"target_reason", targetReason},
                    {"generation", targetGeneration},
                    {"target_distance", targetDist},
                    {"pos", {n.body.pos.x, n.body.pos.y, n.body.pos.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }

        if (!thinkingDue && cachedTargetValid &&
            !nearestPlayer && !nearestNpc)
        {
            mirrorPlayer.pos = n.cachedServerTargetPos;
            mirrorPlayer.vel = n.cachedServerTargetVel;
            mirrorPlayer.yaw = n.cachedServerTargetYaw;
            // Keep combat's mirror health aligned with the authoritative actor
            // every cached-target tick. The cached scan pose may be reused, but
            // reusing its old HP makes later shot deltas include damage already
            // applied by this or another attacker.
            if (n.cachedServerTargetIsNpc) {
                auto cachedNpc = npcs.find(n.serverTargetId);
                mirrorPlayer.currentHp = cachedNpc != npcs.end()
                    ? cachedNpc->second.health : n.cachedServerTargetHp;
            } else {
                auto cachedPlayer = players.find(n.serverTargetId);
                mirrorPlayer.currentHp = cachedPlayer != players.end()
                    ? cachedPlayer->second.health : n.cachedServerTargetHp;
            }
            mirrorPlayer.dead = false;
            mirrorPlayer.username = n.cachedServerTargetName;
            mirrorPlayer.matchTeam = n.cachedServerTargetTeam;
        }
        else if (nearestPlayer)
        {
            mirrorPlayer.pos = nearestPlayer->pos;
            mirrorPlayer.vel = nearestPlayer->vel;
            mirrorPlayer.yaw = nearestPlayer->yaw;
            mirrorPlayer.currentHp = nearestPlayer->health;
            mirrorPlayer.dead = nearestPlayer->dead;
            mirrorPlayer.username = nearestPlayer->name;
            mirrorPlayer.matchTeam = playerTeamOf(*nearestPlayer);
        }
        else if (nearestNpc)
        {
            const int targetHp = (npcs.find(nearestNpc->id) != npcs.end())
                ? npcs.find(nearestNpc->id)->second.health
                : nearestNpc->body.currentHp;
            mirrorPlayer.pos = nearestNpc->body.pos;
            mirrorPlayer.vel = nearestNpc->body.vel;
            mirrorPlayer.yaw = nearestNpc->body.yaw;
            mirrorPlayer.currentHp = targetHp;
            mirrorPlayer.dead = nearestNpc->body.dead;
            mirrorPlayer.username = nearestNpc->body.username;
            mirrorPlayer.matchTeam = npcTeamOf(*nearestNpc);
        }
        else
        {
            // No live hostile target: still advance the NPC's physics so it
            // falls from its spawn and stands on the floor instead of hovering
            // frozen in the air. A dead mirror means no targeting, no combat,
            // and no damage.
            mirrorPlayer.pos = n.body.pos;
            mirrorPlayer.vel = glm::vec3(0.0f);
            mirrorPlayer.yaw = n.body.yaw;
            mirrorPlayer.currentHp = 0;
            mirrorPlayer.dead = true;
        }
        // Clear the mirror's impulse so it only carries the knockback applied
        // THIS tick by processPlayerHit (same knockback a player's shot gives).
        mirrorPlayer.externalImpulse = glm::vec3(0.0f);
        const int hpBefore = mirrorPlayer.currentHp;

        const auto aiUpdateStart = std::chrono::steady_clock::now();
        npcSystem.updateOneWithTarget(n.id, world, mirrorPlayer, SERVER_DT,
                                      staggerNpcThinking, thinkingDue);
        const double oneAiMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - aiUpdateStart).count();
        aiUpdateMs += oneAiMs;
        if (thinkingDue) {
            gNpcThinkSpentMs += static_cast<float>(oneAiMs);
            thinkBudget.credit = std::max(
                0.0f, thinkBudget.credit - static_cast<float>(oneAiMs));
            ++gNpcThinks;
            gNpcMaxThinkMs = std::max(gNpcMaxThinkMs,
                                      static_cast<float>(oneAiMs));
            thinkBudget.lastThinkTick = tick;
        } else {
            ++gNpcSkipped;
        }
        if (oneAiMs > worstAiMs) {
            worstAiMs = oneAiMs;
            worstAiActor = n.id;
        }
        if (aiUpdateMs > 10.0)
            npcExhaustPresentationBudget();

        // Ground clamp: only accept a floor within a small bounded distance.
        // A 100 m downward query can find a lower floor through a solid and
        // teleport the NPC into the world below. Far-below actors must fall or
        // be recovered/respawned by final-pose containment instead.
        {
            const auto clampStart = std::chrono::steady_clock::now();
            constexpr float REST_HEIGHT = 1.8f; // capsule half-height (feet at pos.z - 1.8)
            const float floorZ = NpcNavigation::groundHeightAt(
                world, n.body.pos, 4.0f, 5.0f);
            npcClampMs += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - clampStart).count();
            if (floorZ > -1e5f)
            {
                const float restZ = floorZ + REST_HEIGHT;
                if (n.body.pos.z < restZ)
                {
                    n.body.pos.z = restZ;
                    if (n.body.vel.z < 0.0f)
                        n.body.vel.z = 0.0f;
                    n.body.ground.hasWorldContact = true;
                    n.body.ground.stableOnGround = true;
                    n.body.ground.onGround = true;
                    n.body.ground.realWorldContactThisFrame = true;
                    containServerNpcFinalPose(n, world, "post_ground_clamp");
                }
            }
        }

        // Cached target scans still run combat against this mirror; resolve the
        // authoritative actor from the cached id so a hit on the other three
        // ticks is not lost merely because nearestPlayer/nearestNpc is null.
        if (hpBefore > mirrorPlayer.currentHp)
        {
            const int damage = hpBefore - mirrorPlayer.currentHp;
            ServerPlayer* damagePlayer = nearestPlayer;
            Npc* damageNpc = nearestNpc;
            if (!damagePlayer && !damageNpc && cachedTargetValid &&
                n.serverTargetId != 0)
            {
                if (n.cachedServerTargetIsNpc) {
                    for (Npc& candidate : npcSystem.all()) {
                        if (candidate.id == n.serverTargetId &&
                            !candidate.body.dead && candidate.body.currentHp > 0) {
                            damageNpc = &candidate;
                            break;
                        }
                    }
                } else {
                    auto cachedPlayer = players.find(n.serverTargetId);
                    if (cachedPlayer != players.end() &&
                        !cachedPlayer->second.dead && !cachedPlayer->second.downed &&
                        !cachedPlayer->second.connectionStale)
                        damagePlayer = &cachedPlayer->second;
                }
            }

            const char* targetResolution =
                (nearestPlayer || nearestNpc) ? "fresh_scan" : "cached_server_target";
            if (!damagePlayer && !damageNpc) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcCombat, StructuredLevel::Important,
                    "npc.damage-sync-skipped", std::to_string(n.id),
                    "NPC shot reduced mirror health but no live target actor resolved",
                    tick,
                    nlohmann::json{
                        {"actor", n.id},
                        {"target_actor_id", n.serverTargetId},
                        {"cached_target_valid", cachedTargetValid},
                        {"cached_target_is_npc", n.cachedServerTargetIsNpc},
                        {"target_scan_due", thinkingDue},
                        {"target_resolution", targetResolution},
                        {"mirror_health_before", hpBefore},
                        {"mirror_health_after", mirrorPlayer.currentHp},
                        {"mirror_damage", damage},
                        {"weapon", n.body.equippedWeaponId},
                        {"reason", "target_actor_not_resolved"}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            // Forward the exact knockback processPlayerHit applied to the mirror
            // so NPC shots push the victim like a player's shot (also fixes the
            // client HP bar, which only applies confirmed HP when knockback exists).
            const glm::vec3 knockback = mirrorPlayer.externalImpulse;
            const glm::vec3 realHit = n.lastShotEnd;
            const glm::vec3 realNormal = glm::length(n.lastShotNormal) > 0.001f
                ? glm::normalize(n.lastShotNormal) : glm::vec3(0.0f, 0.0f, 1.0f);
            uint8_t hitWeapon = NETWORK_WEAPON_NONE;
            if (const WeaponDefinition* nwdef = WeaponRegistry::instance().get(n.body.equippedWeaponId))
                hitWeapon = networkWeaponTypeForDefinition(*nwdef);
            const char* wId = networkWeaponTypeName(hitWeapon);
            std::string wDisp = wId;
            if (const WeaponDefinition* wd = WeaponRegistry::instance().get(wId))
                if (!wd->displayName.empty()) wDisp = wd->displayName;

            if (damagePlayer)
            {
                ServerActorDamageRequest damageRequest;
                damageRequest.attacker = {
                    n.id, ServerActorKind::Npc, nullptr, nullptr};
                damageRequest.victim = {
                    damagePlayer->id, ServerActorKind::Player, nullptr, nullptr};
                damageRequest.damage = damage;
                damageRequest.knockback = knockback;
                damageRequest.source = ServerDamageSource::Hitscan;
                damageRequest.serverTick = tick;
                ServerDamageResult result = applyActorDamage(
                    players, npcs, damageRequest);
                // Track NPC damage for kill attribution: if this NPC's damage
                // brings the player to 0 HP on the next tick (or the player dies
                // from self-damage shortly after), attribute the kill to this NPC.
                if (result.applied) {
                    damagePlayer->lastNpcDamageSourceId = n.id;
                    damagePlayer->lastNpcDamageTick = tick;
                }
                queueServerDamageConfirmedEvent(
                    sock, players, tick, totalPacketsOut, 0, *damagePlayer, damage, result,
                    realHit, realNormal, knockback,
                    ServerDamageSource::Hitscan, hitWeapon, 0, 0, n.id,
                    n.body.equippedWeaponId);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcCombat, StructuredLevel::Important,
                    "npc.damage", std::to_string(n.id), "npc_hits_player",
                    tick,
                    nlohmann::json{
                        {"actor", n.id},
                        {"team", n.body.matchTeam},
                        {"profile", n.behaviorProfileId},
                        {"victim_actor", damagePlayer->id},
                        {"victim_actor_type", "player"},
                        {"target_resolution", targetResolution},
                        {"target_scan_due", thinkingDue},
                        {"weapon", n.body.equippedWeaponId},
                        {"mirror_health_before", hpBefore},
                        {"mirror_health_after", mirrorPlayer.currentHp},
                        {"mirror_damage", damage},
                        {"damage", damage},
                        {"authoritative_damage_applied", result.applied ? damage : 0},
                        {"health_before", result.healthBefore},
                        {"health_after", result.healthAfter},
                        {"accepted", result.applied},
                        {"rejection_reason", result.rejectionReason},
                        {"knockback", {knockback.x, knockback.y, knockback.z}}},
                    __FILE__, __LINE__, __FUNCTION__);
                const ServerGamemodeState& gms = serverGamemodeState();
                DBG(Network,
                    "SERVER_NPC_KILLS_PLAYER proc=server npcId=%u npcName=\"%s\" "
                    "playerId=%u playerName=\"%s\" weaponId=\"%s\" weaponDisplay=\"%s\" "
                    "damage=%d healthBefore=%d healthAfter=%d killed=%d applied=%d "
                    "serverTick=%u serverCode=\"%s\" gamemode=\"%s\" matchMode=\"%s\" "
                    "phase=%d mapOnly=%d enabled=%d",
                    n.id, n.body.username.c_str(),
                    damagePlayer->id, damagePlayer->name.c_str(),
                    wId, wDisp.c_str(),
                    damage, result.healthBefore, result.healthAfter,
                    (int)result.killed, (int)result.applied,
                    tick, getServerCoordinatorCode().c_str(),
                    gms.communityMode.c_str(), gms.matchMode.c_str(),
                    (int)gms.phase, (int)gms.mapOnly, (int)gms.enabled);
            }
            else if (damageNpc)
            {
                auto victimIt = npcs.find(damageNpc->id);
                if (victimIt != npcs.end() && victimIt->second.health > 0)
                {
                    ServerNpc& victim = victimIt->second;
                    victim.health = std::max(0, victim.health - damage);
                    victim.knockbackImpulse += knockback;
                    // Retaliation is generic: whoever damages this team becomes
                    // that team's next stale-priority focus candidate. This is
                    // identical for NPC and human attackers.
                    {
                        const int victimTeam = victim.matchTeam;
                        if (victimTeam == 0 || victimTeam == 1) {
                            TeamBrain& victimBrain = victimTeam == 0
                                ? serverGamemodeState().teamBrainA
                                : serverGamemodeState().teamBrainB;
                            victimBrain.state().lastTargetedTick[n.id] = 0u;
                        }
                    }
                    damageNpc->body.currentHp = victim.health;
                    damageNpc->body.killedByWeapon = wId;
                    damageNpc->body.lastDamagedBy = n.body.username;
                    // Personal retaliation: the victim NPC turns on this
                    // attacker on its next decision tick.
                    damageNpc->retaliationTargetId = n.id;
                    damageNpc->retaliationUntilTick = tick + 300u;
                    const bool killed = victim.health <= 0;
                    if (killed)
                    {
                        victim.health = 0;
                        damageNpc->body.currentHp = 0;
                        damageNpc->body.dead = true;
                        damageNpc->body.respawnTimer = serverActorRespawnsEnabled(damageNpc->id)
                            ? serverActorRespawnSeconds(damageNpc->id) : -1.0f;
                        serverGamemodeRecordKill(sock, players, &npcs,
                            n.id, ENTITY_NPC, damageNpc->id, ENTITY_NPC,
                            wId, wDisp, tick,
                            n.body.pos, damageNpc->body.pos, tick, totalPacketsOut);
                    }
                    DBG(Network,
                        "SERVER_NPC_KILLS_NPC proc=server npcId=%u npcName=\"%s\" "
                        "victimNpcId=%u victimName=\"%s\" weaponId=\"%s\" weaponDisplay=\"%s\" "
                        "damage=%d victimHealth=%d killed=%d serverTick=%u",
                        n.id, n.body.username.c_str(),
                        damageNpc->id, damageNpc->body.username.c_str(),
                        wId, wDisp.c_str(), damage, victim.health,
                        (int)killed, tick);
                }
            }
        }
    }
    npcAiMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - npcAiStart).count();

    // Capsule recovery: keep the NPC root out of static solid geometry without
    // scanning the whole map for every NPC every tick. One candidate is checked
    // per tick, rotating through the roster. A candidate qualifies when the
    // navigation code reports it stuck, or on a staggered low-frequency
    // fallback. The deep inside-solid query is cheap enough at this rate even
    // on large maps (funworld3 has ~44k collision triangles).
    {
        const auto recoveryStart = std::chrono::steady_clock::now();
        std::vector<Npc>& allNpcs = npcSystem.all();
        if (!allNpcs.empty()) {
            static size_t recoveryCursor = 0;
            static std::unordered_map<uint32_t, uint32_t> recoveryCooldownTick;
            static std::unordered_map<uint32_t, uint32_t> belowMapSinceTick;
            const size_t start = recoveryCursor % allNpcs.size();
            for (size_t offset = 0; offset < allNpcs.size(); ++offset) {
                const size_t index = (start + offset) % allNpcs.size();
                Npc& candidate = allNpcs[index];
                if (candidate.replayControlled || candidate.body.dead ||
                    candidate.body.currentHp <= 0)
                    continue;
                const auto activeCooldown = recoveryCooldownTick.find(candidate.id);
                if (activeCooldown != recoveryCooldownTick.end() &&
                    tick < activeCooldown->second)
                    continue;
                const float mapFloorZ = world.collision().collisionMesh.boundsMin.z;
                const bool belowMap = !world.collision().collisionMesh.triangles.empty() &&
                    candidate.body.pos.z < mapFloorZ - 2.0f;
                if (belowMap)
                {
                    auto since = belowMapSinceTick.find(candidate.id);
                    if (since == belowMapSinceTick.end())
                    {
                        belowMapSinceTick.emplace(candidate.id, tick);
                        since = belowMapSinceTick.find(candidate.id);
                    }
                    if (tick - since->second >= 1u)
                    {
                        const glm::vec3 before = candidate.body.pos;
                        belowMapSinceTick.erase(candidate.id);
                        respawnServerNpc(candidate, world);
                        recoveryCooldownTick[candidate.id] = tick + 60u;
                        recoveryCursor = index + 1;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Collision,
                            StructuredLevel::Important,
                            "npc.below-map.respawned",
                            std::to_string(candidate.id),
                            "npc stayed below the map floor and was respawned",
                            tick,
                            {{"npc_id", candidate.id},
                             {"map_floor_z", mapFloorZ},
                             {"from", {before.x, before.y, before.z}},
                             {"to", {candidate.body.pos.x,
                                     candidate.body.pos.y,
                                     candidate.body.pos.z}}},
                            __FILE__, __LINE__, __FUNCTION__);
                        break;
                    }
                    // A below-map actor is already scheduled for respawn. Running
                    // the deep containment/push-out scan while it is far below a
                    // large solid was a 100-300 ms fixed-tick stall.
                    continue;
                }
                else
                {
                    belowMapSinceTick.erase(candidate.id);
                }
                const auto cooldownIt = recoveryCooldownTick.find(candidate.id);
                if (cooldownIt != recoveryCooldownTick.end() &&
                    tick < cooldownIt->second)
                    continue;
                const bool stuck =
                    NpcNavigation::isStuck(candidate) ||
                    candidate.wasStuck ||
                    candidate.movementStuckEpisodeActive;
                const bool periodic =
                    ((tick + candidate.id) % 120u) == 0u;
                if (!stuck && !periodic)
                    continue;
                recoveryCursor = index + 1;
                recoveryActor = candidate.id;
                if (npcRootInsideWorld(world, candidate.body.pos)) {
                    const glm::vec3 before = candidate.body.pos;
                    glm::vec3 pushDelta(0.0f);
                    uint32_t pushSolidId = 0;
                    if (pushActorRootOutOfSolid(candidate.body, world, 0.02f,
                                                &pushDelta, &pushSolidId))
                    {
                        // The nearest exit can be the bottom face of a floor
                        // slab. Accepting that correction clears the solid
                        // parity test while leaving the NPC underneath the
                        // walkable surface, where gravity carries it below map.
                        // Restore the original pose and use the validated
                        // standing-point fallback for any downward exit.
                        const bool downwardPushout = pushDelta.z < -0.02f;
                        if (downwardPushout)
                        {
                            candidate.body.pos = before;
                            candidate.body.updateModelWorldTransforms();
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Collision,
                                StructuredLevel::Important,
                                "npc.root.pushout.rejected",
                                std::to_string(candidate.id),
                                "downward nearest-face exit rejected; trying validated standing-point recovery",
                                tick,
                                {{"npc_id", candidate.id},
                                 {"solid_id", pushSolidId},
                                 {"position", {before.x, before.y, before.z}},
                                 {"rejected_correction", {pushDelta.x,
                                                          pushDelta.y,
                                                          pushDelta.z}}},
                                __FILE__, __LINE__, __FUNCTION__);
                        }
                        else
                        {
                            recoveryCooldownTick[candidate.id] = tick + 30u;
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Collision,
                                StructuredLevel::Important,
                                "npc.root.pushout", std::to_string(candidate.id),
                                "npc root was pushed out through the nearest enclosing solid face",
                                tick,
                                {{"npc_id", candidate.id},
                                 {"solid_id", pushSolidId},
                                 {"from", {before.x, before.y, before.z}},
                                 {"to", {candidate.body.pos.x,
                                         candidate.body.pos.y,
                                         candidate.body.pos.z}},
                                 {"correction", {pushDelta.x, pushDelta.y,
                                                  pushDelta.z}}},
                                __FILE__, __LINE__, __FUNCTION__);
                            if (!npcRootInsideWorld(world, candidate.body.pos))
                            {
                                break;
                            }
                        }
                    }
                    // Recovery runs inside the fixed tick. Bound the candidate
                    // search so one actor inside geometry cannot stall the
                    // server; unresolvable actors fall through to respawn.
                    const glm::vec3 safe = resolveSafeStandingSpawn(
                        world, before, 0.60f, 2.0f, 12, 4.0);
                    if (!npcRootInsideWorld(world, safe)) {
                        candidate.body.pos = safe;
                        candidate.body.vel = glm::vec3(0.0f);
                        candidate.body.externalImpulse = glm::vec3(0.0f);
                        candidate.body.ground.onGround = true;
                        candidate.body.ground.wasOnGround = true;
                        candidate.body.ground.stableOnGround = true;
                        candidate.body.ground.hasWorldContact = true;
                        candidate.body.ground.realWorldContactThisFrame = true;
                        candidate.body.updateModelWorldTransforms();
                        recoveryCooldownTick[candidate.id] = tick + 60u;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Collision,
                            StructuredLevel::Important,
                            "npc.root.recovered",
                            std::to_string(candidate.id),
                            "npc root was inside solid geometry and was moved to a validated standing point",
                            tick,
                            {{"npc_id", candidate.id},
                             {"from", {before.x, before.y, before.z}},
                             {"to", {candidate.body.pos.x,
                                     candidate.body.pos.y,
                                     candidate.body.pos.z}},
                             {"velocity", {candidate.body.vel.x,
                                           candidate.body.vel.y,
                                           candidate.body.vel.z}}},
                            __FILE__, __LINE__, __FUNCTION__);
                    } else {
                        const glm::vec3 beforeRespawn = candidate.body.pos;
                        respawnServerNpc(candidate, world);
                        recoveryCooldownTick[candidate.id] = tick + 60u;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Collision,
                            StructuredLevel::Important,
                            "npc.root.respawned",
                            std::to_string(candidate.id),
                            "no nearby validated standing point exists; respawned instead of continuing inside solid geometry",
                            tick,
                            {{"npc_id", candidate.id},
                             {"reason", "no_validated_safe_point"},
                             {"from", {beforeRespawn.x, beforeRespawn.y,
                                        beforeRespawn.z}},
                             {"to", {candidate.body.pos.x,
                                     candidate.body.pos.y,
                                     candidate.body.pos.z}}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
                else
                {
                    // The actor is flagged stuck but the root is clear. Without
                    // a cooldown this deep check repeated every tick and was a
                    // dominant fixed-tick cost; recheck at 0.5 s intervals.
                    recoveryCooldownTick[candidate.id] = tick + 30u;
                }
                // At most one deep inside-solid check per server tick.
                break;
            }
        }
        recoveryMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - recoveryStart).count();
        if (recoveryMs > 5.0) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "npc.containment-cost", std::to_string(recoveryActor),
                "recovery_containment", tick,
                nlohmann::json{{"phase", "recovery"},
                               {"npc_id", recoveryActor},
                               {"duration_ms", recoveryMs},
                               {"npc_count", npcSystem.all().size()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Authoritative actor-pair collision runs after all player/NPC movement
    // and damage for this tick, before dead bodies are rebuilt into the
    // broadcast map. Players and NPCs share this one pass.
    const auto pairStart = std::chrono::steady_clock::now();
    resolveServerActorPairCollisions(players, npcSystem, playerWorld, world, tick);
    pairMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - pairStart).count();

    // Respawn killed NPCs (updateOneNpc freezes dead bodies; this loop drives
    // their countdown and resets them so rebuildServerNpcMap re-admits them).
    // One-life modes never revive: the dead body stays Spectating for the round.
    const bool npcWaveMode = serverGamemodeState().npcWaves;
    const auto respawnStart = std::chrono::steady_clock::now();
    for (Npc& n : npcSystem.all())
    {
        if (n.replayControlled && !n.replayUseRecordedIntent) continue;
        if (!n.body.dead) continue;
        if (!serverActorRespawnsEnabled(n.id)) continue;
        // NPC Waves actors are one-life per wave. Reviving them makes the wave
        // clear condition unreachable even when every spawned NPC is killed.
        if (npcWaveMode) continue;
        // Procedural encounter NPCs never revive: a room completes exactly when
        // its alive count reaches zero. Dead bodies linger for their normal
        // death presentation only.
        if (serverProceduralWorldOwnsNpc(n.id)) continue;
        n.body.respawnTimer = std::max(0.0f, n.body.respawnTimer - SERVER_DT);
        if (n.body.respawnTimer <= 0.0f)
            respawnServerNpc(n, world);
    }
    respawnMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - respawnStart).count();

    // The NPC map is the authoritative lifecycle gate for its rockets. This
    // runs before the next NPC fire broadcast, so an NPC that died this tick
    // cannot leave a projectile alive or fire again while its body respawns.
    const auto postStart = std::chrono::steady_clock::now();
    cancelDeadNpcProjectiles(sock, players, npcs, projectiles, tick, totalPacketsOut);

    // Broadcast NPC weapon fire so clients see/hear the shot.
    // For projectile weapons (rocket, grenade), also creates ServerProjectile
    // and broadcasts ProjectileSpawnEventPacket — same path as player rockets.
    broadcastNpcFiring(sock, players, npcSystem, projectiles, nextProjectileId, tick, totalPacketsOut);

    // Once-per-second per-NPC fire-state summary: which gate would block firing
    // (state, ammo, reload, cooldown, distance, LOS). One aggregate line, never
    // per-frame spam.
    {
        static uint64_t lastFireStateLog = 0;
        const uint64_t nowFire = nowMs();
        if (nowFire - lastFireStateLog >= 1000)
        {
            lastFireStateLog = nowFire;
            std::string summary;
            for (const Npc& n : npcSystem.all())
            {
                const auto& rtIt = n.body.weaponRuntimeState().runtimes.find(n.body.equippedWeaponId);
                const bool hasRt = rtIt != n.body.weaponRuntimeState().runtimes.end();
                const float planarSpeed =
                    glm::length(glm::vec2(n.body.vel.x, n.body.vel.y));
                char buf[256];
                snprintf(buf, sizeof(buf),
                    "id=%u state=%s spd=%.1f ammo=%d reserve=%d reloading=%d cd=%.2f "
                    "dist=%.1f los=%d hasTarget=%d; ",
                    n.id, npcStateName(n.stateMachine.currentState).c_str(),
                    planarSpeed,
                    hasRt ? rtIt->second.currentAmmo : -1,
                    hasRt ? rtIt->second.reserveAmmo : -1,
                    hasRt ? (int)rtIt->second.isReloading : -1,
                    n.attackCooldown,
                    n.sensors.targetDistance,
                    (int)n.cachedLoSBlocked, (int)n.sensors.hasTarget);
                summary += buf;
            }
            Debug::warn(Debug::Category::NpcCombat,
                "[SERVER NPC FIRE-STATE] %s\n", summary.c_str());
        }
    }

    postMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - postStart).count();

    {
        static uint64_t lastNpcTrace = 0;
        const uint64_t nowTrace = nowMs();
        if (nowTrace - lastNpcTrace >= 2000)
        {
            lastNpcTrace = nowTrace;
            const auto traceStart = std::chrono::steady_clock::now();
            nlohmann::json actors = nlohmann::json::array();
            constexpr std::size_t kTraceActorLimit = 8;
            std::size_t tracedActors = 0;
            for (const Npc& n : npcSystem.all())
            {
                if (tracedActors >= kTraceActorLimit)
                    break;
                ++tracedActors;
                const auto containmentStart = std::chrono::steady_clock::now();
                const bool insideSolid =
                    actorRootInsideClosedSolid(world, n.body.pos);
                traceContainmentMs += std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - containmentStart).count();
                actors.push_back({
                    {"id", n.id},
                    {"team", n.body.matchTeam},
                    {"role", n.actorPresetId},
                    {"pos", {n.body.pos.x, n.body.pos.y, n.body.pos.z}},
                    {"vel", {n.body.vel.x, n.body.vel.y, n.body.vel.z}},
                    {"grounded", n.body.ground.onGround},
                    {"world_contact", n.body.ground.hasWorldContact},
                    {"stuck", NpcNavigation::isStuck(n) ||
                              n.movementStuckEpisodeActive},
                    {"inside_solid", insideSolid},
                    {"state", npcStateName(n.stateMachine.currentState)}});
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.trace", serverGamemodeState().matchMode,
                "one-second NPC position and containment summary",
                tick,
                nlohmann::json{{"mode", serverGamemodeState().matchMode},
                               {"map", serverGamemodeState().mapId},
                               {"count", actors.size()},
                               {"total_count", npcSystem.all().size()},
                               {"npcs", std::move(actors)}},
                __FILE__, __LINE__, __FUNCTION__);
            traceMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - traceStart).count();
            if (traceMs > 5.0) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Important,
                    "npc.containment-cost", "trace",
                    "trace_containment", tick,
                    nlohmann::json{{"phase", "trace"},
                                   {"duration_ms", traceMs},
                                   {"containment_ms", traceContainmentMs},
                                   {"npc_count", npcSystem.all().size()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    const auto rebuildStart = std::chrono::steady_clock::now();
    rebuildServerNpcMap(npcs, npcSystem, npcIdsAlive);

    // Record each NPC's broadcast pose for hit-rewind validation. This runs
    // after the map rebuild so the recorded pose is exactly what the snapshot
    // built for this tick will contain (what clients see and shoot at).
    for (auto& kv : npcs)
        pushNpcPositionHistory(kv.second, tick);
    rebuildMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - rebuildStart).count();

    static uint64_t lastNpcPosLog = 0;
    const uint64_t now = nowMs();
    if (now - lastNpcPosLog >= 1000)
    {
        lastNpcPosLog = now;
        size_t living = 0;
        for (const auto& kv : npcs)
            if (kv.second.health > 0)
                ++living;
        printf("[SERVER NPC SUMMARY] count=%zu living=%zu dead=%zu\n",
               npcs.size(), living, npcs.size() - living);
    }

    const double totalMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - simStart).count();
    struct NpcServerWindow {
        std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
        uint64_t ticks = 0;
        double ai = 0, recovery = 0, pairs = 0, respawn = 0, rebuild = 0, total = 0;
        double clamp = 0;
        double prelude = 0;
        double post = 0;
        double trace = 0;
        double worstActorMs = 0;
        uint32_t worstActor = 0;
        uint64_t targetScans = 0, targetScanSkipped = 0, targetForcedRefreshes = 0;
        uint64_t targetPlayerCandidates = 0, targetNpcCandidates = 0;
        double targetSelectionMs = 0.0;
    };
    static NpcServerWindow phaseWindow;
    static NpcActorPhaseWindow lastActorWindow;
    static double lastAiLoopOverheadMs = 0.0;
    static double lastOtherMs = 0.0;
    const double preludeMs =
        collisionConfigPollMs + npcDifficultyConfigPollMs + npcAdoptionMs +
        damageSyncMs + modeProfileSyncMs + targetingPolicyMs +
        beginSimulationTickMs;
    ++phaseWindow.ticks;
    phaseWindow.ai += npcAiMs;
    phaseWindow.recovery += recoveryMs;
    phaseWindow.pairs += pairMs;
    phaseWindow.respawn += respawnMs;
    phaseWindow.rebuild += rebuildMs;
    phaseWindow.clamp += npcClampMs;
    phaseWindow.total += totalMs;
    phaseWindow.prelude += preludeMs;
    phaseWindow.post += postMs;
    phaseWindow.trace += traceMs;
    phaseWindow.targetScans += targetScans;
    phaseWindow.targetScanSkipped += targetScanSkipped;
    phaseWindow.targetForcedRefreshes += targetForcedRefreshes;
    phaseWindow.targetPlayerCandidates += targetPlayerCandidates;
    phaseWindow.targetNpcCandidates += targetNpcCandidates;
    phaseWindow.targetSelectionMs += targetSelectionMs;
    if (worstAiMs > phaseWindow.worstActorMs) {
        phaseWindow.worstActorMs = worstAiMs;
        phaseWindow.worstActor = worstAiActor;
    }
    if (std::chrono::steady_clock::now() - phaseWindow.started >=
        std::chrono::seconds(1)) {
        // Drain the actor sub-phase window so every timing level in this
        // second is compared over the same interval.
        NpcActorPhaseWindow actor = npcActorPhaseWindowTake();
        // `ground_clamp_ms` is measured inside the actor loop, so it is already
        // part of npc_ai_ms; do not add it again or the reconciliation turns
        // negative by the clamp cost.
        const double knownMs = phaseWindow.prelude + phaseWindow.post +
            phaseWindow.trace + phaseWindow.ai + phaseWindow.recovery +
            phaseWindow.pairs + phaseWindow.respawn + phaseWindow.rebuild;
        const double otherMs = phaseWindow.total - knownMs;
        const double aiLoopOverheadMs = phaseWindow.ai - actor.totalMs -
            phaseWindow.targetSelectionMs;
        lastActorWindow = actor;
        lastAiLoopOverheadMs = aiLoopOverheadMs;
        lastOtherMs = otherMs;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.server-phase-window", "server",
            "one-second reconciled NPC tick totals",
            tick,
            nlohmann::json{
                {"ticks", phaseWindow.ticks},
                {"npc_count", npcSystem.all().size()},
                // Level 1: the whole caller-measured NPC simulation.
                {"npc_sim_ms", phaseWindow.total},
                {"total_ms", phaseWindow.total},
                // Level 2: the server host's NPC decision loop.
                {"npc_ai_ms", phaseWindow.ai},
                {"ai_ms", phaseWindow.ai},
                {"target_selection_ms", phaseWindow.targetSelectionMs},
                {"actor_update_ms", actor.totalMs},
                {"actor_updates", actor.updates},
                {"ai_loop_overhead_ms", aiLoopOverheadMs},
                {"pair_ms", phaseWindow.pairs},
                {"respawn_ms", phaseWindow.respawn},
                {"rebuild_ms", phaseWindow.rebuild},
                {"ground_clamp_ms", phaseWindow.clamp},
                {"recovery_ms", phaseWindow.recovery},
                {"prelude_ms", phaseWindow.prelude},
                {"post_ms", phaseWindow.post},
                {"trace_ms", phaseWindow.trace},
                {"worst_actor", phaseWindow.worstActor},
                {"worst_actor_ms", phaseWindow.worstActorMs},
                {"actor_worst_actor", actor.worstActor},
                {"actor_worst_ms", actor.worstMs},
                // Reconciliation: known stages must equal npc_sim_ms. A large
                // other_ms means an unmarked stage is missing from this event.
                {"known_ms", knownMs},
                {"other_ms", otherMs},
                {"reconciles", std::fabs(otherMs) <= 0.5},
                {"target_scans", phaseWindow.targetScans},
                {"target_scan_skipped", phaseWindow.targetScanSkipped},
                {"target_forced_refreshes", phaseWindow.targetForcedRefreshes},
                {"target_player_candidates", phaseWindow.targetPlayerCandidates},
                {"target_npc_candidates", phaseWindow.targetNpcCandidates}},
            __FILE__, __LINE__, __FUNCTION__);
        // Level 3: the per-actor sub-phase view of the same drained window. It
        // is not an independent timing family: window_ticks/npc_sim_ms/reconciles
        // tie it to the server window emitted immediately above.
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.phase-window", "server",
            "one-second actor sub-phases for the same NPC window",
            tick,
            nlohmann::json{
                {"window_ticks", phaseWindow.ticks},
                {"updates", actor.updates},
                {"npc_sim_ms", phaseWindow.total},
                {"total_ms", actor.totalMs},
                {"sense_ms", actor.senseMs},
                {"decision_ms", actor.decisionMs},
                {"decision_nav_ms", actor.decisionNavMs},
                {"navigator_ms", actor.navigatorMs},
                {"path_ms", actor.pathMs},
                {"physics_ms", actor.physicsMs},
                {"physics_config_ms", actor.physicsConfigMs},
                {"move_pre_ms", actor.movePreMs},
                {"collision_ms", actor.collisionMs},
                {"move_post_ms", actor.movePostMs},
                {"facing_ms", actor.facingMs},
                {"animation_ms", actor.animationMs},
                {"animation_skipped", actor.animationSkipped},
                {"aim_ms", actor.aimMs},
                {"aim_skipped", actor.aimSkipped},
                {"pose_containment_ms", actor.poseMs},
                {"combat_ms", actor.combatMs},
                {"untimed_tail_ms", actor.tailMs},
                {"sense_runs", actor.senseRuns},
                {"sense_skipped", actor.senseSkipped},
                {"navigation_runs", actor.navigationRuns},
                {"navigation_skipped", actor.navigationSkipped},
                {"nav_candidate_gathers", actor.navCandidateGathers},
                {"nav_candidates", actor.navCandidates},
                {"worst_actor", actor.worstActor},
                {"worst_actor_ms", actor.worstMs},
                {"other_ms", otherMs},
                {"reconciles", std::fabs(otherMs) <= 0.5},
                {"module_generation", ModuleHost::instance().activeGeneration(
                    "npc-behavior")}},
            __FILE__, __LINE__, __FUNCTION__);
        // R-NPC-RELEVANCE-01 evidence: sampled tier counts and full-update
        // counts for the same one-second NPC window.
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.lod.window", "server",
            "relevance cadence samples and full-update counts", tick,
            nlohmann::json{{"ticks", gNpcLodWindow.ticks},
                           {"hot_samples", gNpcLodWindow.hotSamples},
                           {"warm_samples", gNpcLodWindow.warmSamples},
                           {"cold_samples", gNpcLodWindow.coldSamples},
                           {"hot_updates", gNpcLodWindow.hotUpdates},
                           {"warm_updates", gNpcLodWindow.warmUpdates},
                           {"cold_updates", gNpcLodWindow.coldUpdates},
                           {"path_advances", gNpcLodWindow.pathAdvances},
                           {"wakes", gNpcLodWindow.wakes},
                           {"hot_radius_m", gNpcLodConfig.hotRadiusM},
                           {"warm_radius_m", gNpcLodConfig.warmRadiusM},
                           {"warm_hz", gNpcLodConfig.warmHz},
                           {"cold_hz", gNpcLodConfig.coldHz}},
            __FILE__, __LINE__, __FUNCTION__);
        gNpcLodWindow = NpcLodWindow{};
        phaseWindow = NpcServerWindow{};
    }
    static uint64_t lastNpcCostLog = 0;
    if (totalMs > 50.0 &&
        (lastNpcCostLog == 0 || now - lastNpcCostLog >= 1000)) {
        lastNpcCostLog = now;
        const auto loggerIoAfter = StructuredLogger::instance().ioStats(false);
        const auto loggerCounterDelta = [](uint64_t after, uint64_t before) {
            return after >= before ? after - before : after;
        };
        size_t living = 0;
        for (const auto& kv : npcs)
            if (kv.second.health > 0) ++living;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.tick-cost", "server",
            "npc fixed-tick cost exceeded 50 ms", tick,
            nlohmann::json{{"mode", serverGamemodeState().matchMode},
                           {"map", serverGamemodeState().mapId},
                           {"total_ms", totalMs},
                           {"npc_ai_ms", npcAiMs},
                           {"ai_update_ms", aiUpdateMs},
                           {"worst_ai_ms", worstAiMs},
                           {"worst_ai_actor", worstAiActor},
                           {"recovery_ms", recoveryMs},
                           {"collision_config_poll_ms", collisionConfigPollMs},
                           {"npc_difficulty_config_poll_ms", npcDifficultyConfigPollMs},
                           {"npc_adoption_ms", npcAdoptionMs},
                           {"damage_sync_ms", damageSyncMs},
                           {"mode_profile_sync_ms", modeProfileSyncMs},
                           {"targeting_policy_ms", targetingPolicyMs},
                           {"begin_simulation_tick_ms", beginSimulationTickMs},
                           {"pair_ms", pairMs},
                           {"respawn_ms", respawnMs},
                           {"rebuild_ms", rebuildMs},
                           {"npc_sim_ms", totalMs},
                           {"actor_update_ms", lastActorWindow.totalMs},
                           {"actor_updates", lastActorWindow.updates},
                           {"actor_worst_ms", lastActorWindow.worstMs},
                           {"actor_worst_actor", lastActorWindow.worstActor},
                           {"prelude_ms", preludeMs},
                           {"post_ms", postMs},
                           {"ai_loop_overhead_ms", lastAiLoopOverheadMs},
                           {"untracked_ms", lastOtherMs},
                           {"window_sense_ms", lastActorWindow.senseMs},
                           {"window_decision_ms", lastActorWindow.decisionMs},
                           {"window_navigator_ms", lastActorWindow.navigatorMs},
                           {"window_path_ms", lastActorWindow.pathMs},
                           {"window_physics_ms", lastActorWindow.physicsMs},
                           {"window_collision_ms", lastActorWindow.collisionMs},
                           {"window_animation_ms", lastActorWindow.animationMs},
                           {"window_combat_ms", lastActorWindow.combatMs},
                           {"window_pose_ms", lastActorWindow.poseMs},
                           {"window_tail_ms", lastActorWindow.tailMs},
                           {"trace_ms", traceMs},
                           {"trace_containment_ms", traceContainmentMs},
                           {"logger_mutex_wait_ms", static_cast<double>(
                                loggerCounterDelta(loggerIoAfter.mutexWaitMicroseconds,
                                                    loggerIoBefore.mutexWaitMicroseconds)) / 1000.0},
                           {"logger_mutex_hold_ms", static_cast<double>(
                                loggerCounterDelta(loggerIoAfter.mutexHoldMicroseconds,
                                                    loggerIoBefore.mutexHoldMicroseconds)) / 1000.0},
                           {"recovery_actor", recoveryActor},
                           {"npc_count", npcs.size()},
                           {"living_npcs", living},
                           {"max_hp", serverMaxHp()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    // 1 Hz NPC think-budget window. Per-tick counters are aggregated so the
    // event shows the pool, the deferrals, and the worst think in the window.
    gNpcWindowThinks += gNpcThinks;
    gNpcWindowSkipped += gNpcSkipped;
    gNpcWindowDeferred += gNpcDeferred;
    gNpcWindowSpentMs += gNpcThinkSpentMs;
    gNpcWindowMaxThinkMs = std::max(gNpcWindowMaxThinkMs, gNpcMaxThinkMs);
    ++gNpcWindowTicks;
    if (tick - gNpcBudgetWindowTick >= 60u) {
        gNpcBudgetWindowTick = tick;
        uint32_t pending = 0;
        for (const auto& kv : gNpcThinkBudget)
            if (kv.second.pending) ++pending;
        const float windowTicks =
            static_cast<float>(std::max(1u, gNpcWindowTicks));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "npc.budget.window", "server", "think_pool", tick,
            nlohmann::json{
                {"living_npcs", livingNpcCount},
                {"think_pool_ms", kNpcThinkPoolMs},
                {"core_reserve_ms", kNpcCoreReserveMs},
                {"target_tick_ms", kNpcTickTargetMs},
                {"per_npc_ms", npcPerCredit},
                {"think_count", gNpcWindowThinks},
                {"skipped_think", gNpcWindowSkipped},
                {"deferred", gNpcWindowDeferred},
                {"spent_ms_avg", gNpcWindowSpentMs / windowTicks},
                {"spent_ms_last", gNpcThinkSpentMs},
                {"max_think_ms", gNpcWindowMaxThinkMs},
                {"queue_depth", pending},
                {"ticks", gNpcWindowTicks}},
            __FILE__, __LINE__, __FUNCTION__);
        gNpcWindowThinks = 0;
        gNpcWindowSkipped = 0;
        gNpcWindowDeferred = 0;
        gNpcWindowSpentMs = 0.0f;
        gNpcWindowMaxThinkMs = 0.0f;
        gNpcWindowTicks = 0;
        // R-NPC-TELEMETRY-02/03: the batched observation window rides the same
        // 1 Hz boundary as the think-budget window.
        emitNpcObservationWindow(npcSystem, tick, livingNpcCount);
    }
}

SnapshotEntity makeNpcEntity(const ServerNpc& npc)
{
    SnapshotEntity out{};
    out.networkEntityId = npc.entityId;
    out.entityType = ENTITY_NPC;
    out.active = 1;
    out.ownerClientId = 0;
    out.transformEpoch = npc.transformEpoch;
    out.px = npc.pos.x; out.py = npc.pos.y; out.pz = npc.pos.z;
    out.vx = npc.vel.x; out.vy = npc.vel.y; out.vz = npc.vel.z;
    out.aimX = npc.aim.x; out.aimY = npc.aim.y; out.aimZ = npc.aim.z;
    out.yaw = npc.yaw;
    out.sizeScale = npc.sizeScale;
    out.health = npc.health;
    for (int i = 0; i < 6; ++i)
        out.partHealth[i] = npc.body.partHealth[(size_t)i];
    out.meleePercent = npc.meleePercent;
    out.onGround = npc.onGround ? 1 : 0;
    out.equippedSlot = npc.equippedSlot;
    out.weaponState = npc.weaponState;
    serverWriteWeaponActionSnapshot(npc.equippedWeaponId, npc.meleeActionActive,
        npc.meleeActionId, npc.meleeActionStartTick, out);
    out.dashSerial = npc.dashSerial;
    out.groundJumpSerial = npc.groundJumpSerial;
    out.airJumpSerial = npc.airJumpSerial;
    out.downDashSerial = npc.downDashSerial;
    out.freezeSerial = npc.freezeSerial;
    out.sizeScale = npc.sizeScale;
    out.stateFlags = 0;
    if (npc.onGround)
        out.stateFlags |= NET_STATE_ON_GROUND;
    if (glm::length(npc.vel) > 0.5f)
        out.stateFlags |= NET_STATE_WALKING;

    if (npc.health <= 0)
    {
        const uint16_t stateFlagsBeforeDeathSanitize = out.stateFlags;
        const uint32_t dashSerialBeforeDeathSanitize = out.dashSerial;
        const uint32_t groundJumpSerialBeforeDeathSanitize = out.groundJumpSerial;
        const uint32_t airJumpSerialBeforeDeathSanitize = out.airJumpSerial;
        const uint32_t downDashSerialBeforeDeathSanitize = out.downDashSerial;
        const uint32_t freezeSerialBeforeDeathSanitize = out.freezeSerial;

        // Dead NPCs remain replicated so the client can render their corpse,
        // but they must not replicate live movement or action presentation.
        out.stateFlags = 0;
        out.weaponState = 0;
        out.dashSerial = 0;
        out.groundJumpSerial = 0;
        out.airJumpSerial = 0;
        out.downDashSerial = 0;
        out.freezeSerial = 0;

        static uint64_t lastDeadNpcSnapshotDiagnosticMs = 0;
        const uint64_t nowDeadNpcSnapshot = nowMs();
        if (nowDeadNpcSnapshot - lastDeadNpcSnapshotDiagnosticMs >= 1000)
        {
            lastDeadNpcSnapshotDiagnosticMs = nowDeadNpcSnapshot;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "server.dead.npc.snapshot.sanitized",
                std::to_string(npc.entityId),
                "dead NPC snapshot presentation state cleared", 0,
                { {"actor_id", npc.entityId}, {"health", npc.health},
                  {"state_flags_before", stateFlagsBeforeDeathSanitize},
                  {"dash_serial_before", dashSerialBeforeDeathSanitize},
                  {"ground_jump_serial_before", groundJumpSerialBeforeDeathSanitize},
                  {"air_jump_serial_before", airJumpSerialBeforeDeathSanitize},
                  {"down_dash_serial_before", downDashSerialBeforeDeathSanitize},
                  {"freeze_serial_before", freezeSerialBeforeDeathSanitize},
                  {"state_flags_after", out.stateFlags},
                  {"dash_serial_after", out.dashSerial},
                  {"ground_jump_serial_after", out.groundJumpSerial},
                  {"air_jump_serial_after", out.airJumpSerial},
                  {"down_dash_serial_after", out.downDashSerial},
                  {"freeze_serial_after", out.freezeSerial} },
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    copyName(out.displayName, npc.name);
    std::memset(out.avatarName, 0, sizeof(out.avatarName));
    std::strncpy(out.avatarName, npc.avatarName.c_str(), sizeof(out.avatarName) - 1);
    // R-ANIM-EDITOR-CLIP-01: reserved snapshot wire slot carries the preset index.
    out.vipReserved = npc.npcPresetIndex;
    return out;
}

} // namespace MimitaNet
