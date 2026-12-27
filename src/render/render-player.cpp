// Bloodtest presentation fade pass 2026-11-25
// C:\important\quiet\n\mimita-priv-v7\src\render\render-player.cpp
// feb 10 2026
/**
 * purpose
 * rned erplauer
 * render plauer
 * wrapper
 * small wrapper so that the game faster i 
 * think
 */

#include "entities/player-geometry.h"
#include "entities/actor-body.h"
#include "physics/config.h"
#include "avatar/avatar.h"
#include "render-player.h"
#include "npc/npc.h"
#include "game/gl-resource-bridge-module.h"
#include "entities/player.h"
#include "entities/player-avatar-animations.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <nlohmann/json.hpp>
#include "camera.h"
#include "config.h"
#include "config/camera-config.h"
#include "renderer/renderer.h"
#include "terminal/terminal-state.h"
#include "avatar/cosmetic-system.h"
#include "config/player-settings.h"
#include "config/player-visuals-config.h"
#include "render/dynamic-light.h"
#include "debug/debug-log.h"
#include "debug/config-npc.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"
#include "perf/perf-spike.h"
#include "hot-reload/module-host.h"
#include "modules/api/actor-rendering-api.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "render/render-command.h"
#include "render/world-shader.h"
#include "debug/jitter-probe.h"

namespace r = mimita::game::render;

extern Renderer* gRenderer;

namespace {

struct PlayerTrailPoint {
    glm::vec3 position{0.0f};
    std::chrono::steady_clock::time_point time;
};
struct PlayerTrailHistory {
    std::deque<PlayerTrailPoint> points;
    std::chrono::steady_clock::time_point lastSample{};
    std::chrono::steady_clock::time_point lastSeen{};
};

struct TrailVertex {
    glm::vec3 position;
    glm::vec4 color;
};

std::unordered_map<uint32_t, PlayerTrailHistory> gTrailHistories;
std::vector<TrailVertex> gTrailBatch;

bool gPlayerVisualDebug = false;
bool gFirstPersonHideCosmetics = false;
int gPlayerVisualLayerFilter = 0;
uint64_t gPlayerVisualDumpGeneration = 0;

struct ActorVisualBounds {
    bool valid = false;
    uint32_t parts = 0;
    uint32_t meshBoundsParts = 0;
    uint32_t meshBoundsMissing = 0;
    glm::vec3 min{0.0f};
    glm::vec3 max{0.0f};
    glm::vec3 size{0.0f};
    float maxOffset = 0.0f;
    float maxPreviousOffset = 0.0f;
    float maxWorldExtent = 0.0f;
    float maxPartScale = 0.0f;
};

void ensureActorMeshBounds(Player& player)
{
    if (!ModuleHost::instance().moduleLoaded("actor-rendering")) return;
    auto populate = [](Mesh& mesh) {
        if (mesh.verts.empty()) return;
        for (Mesh::Batch& batch : mesh.batches) {
            if (batch.hasBounds || batch.count == 0 || batch.first > UINT32_MAX ||
                batch.count > UINT32_MAX || batch.first > mesh.verts.size() ||
                batch.count > mesh.verts.size() - batch.first) continue;
            mimita_actor_rendering::BoundsV1 request{};
            request.vertices = reinterpret_cast<const std::uint8_t*>(&mesh.verts[0].pos);
            request.first = static_cast<std::uint32_t>(batch.first);
            request.count = static_cast<std::uint32_t>(batch.count);
            request.stride = sizeof(Vertex);
            if (ModuleHost::instance().invokeEvent(mimita_module::EVENT_ACTOR_RENDER_BOUNDS,
                                                   &request, sizeof(request)) && request.valid) {
                batch.boundsMin = {request.minimum[0], request.minimum[1], request.minimum[2]};
                batch.boundsMax = {request.maximum[0], request.maximum[1], request.maximum[2]};
                batch.hasBounds = true;
            }
        }
    };
    for (Mesh& mesh : player.geometry().physicalBody.partMeshes) populate(mesh);
    for (Mesh& mesh : player.geometry().physicalBody.extraPartMeshes) populate(mesh);
    populate(player.geometry().renderMesh);
}

ActorVisualBounds computeActorVisualBounds(const Player& player)
{
    ActorVisualBounds bounds;
    bool first = true;
    auto include = [&](const std::vector<PhysicalBodyPart>& parts,
                       const std::vector<Mesh>& meshes) {
        for (size_t i = 0; i < parts.size(); ++i) {
            const PhysicalBodyPart& part = parts[i];
            const glm::vec3 position(part.worldTransform[3]);
            if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
                !std::isfinite(position.z))
                continue;
            if (first) {
                bounds.min = bounds.max = position;
                first = false;
            } else {
                bounds.min = glm::min(bounds.min, position);
                bounds.max = glm::max(bounds.max, position);
            }
            bounds.maxOffset = std::max(bounds.maxOffset,
                glm::length(position - player.pos));
            const glm::vec3 previous(part.previousWorldTransform[3]);
            if (std::isfinite(previous.x) && std::isfinite(previous.y) &&
                std::isfinite(previous.z)) {
                bounds.maxPreviousOffset = std::max(bounds.maxPreviousOffset,
                    glm::length(previous - player.pos));
            }
            const float partScale = std::max({
                glm::length(glm::vec3(part.worldTransform[0])),
                glm::length(glm::vec3(part.worldTransform[1])),
                glm::length(glm::vec3(part.worldTransform[2]))});
            if (std::isfinite(partScale))
                bounds.maxPartScale = std::max(bounds.maxPartScale, partScale);
            if (i < meshes.size()) {
                bool coveredMesh = false;
                for (const Mesh::Batch& batch : meshes[i].batches) {
                    if (!batch.hasBounds || !std::isfinite(partScale)) continue;
                    coveredMesh = true;
                    const glm::vec3 localRadius = glm::max(
                        glm::abs(batch.boundsMin), glm::abs(batch.boundsMax));
                    const float radius = glm::length(localRadius) * partScale;
                    bounds.min = glm::min(bounds.min, position - glm::vec3(radius));
                    bounds.max = glm::max(bounds.max, position + glm::vec3(radius));
                    bounds.maxWorldExtent = std::max(bounds.maxWorldExtent,
                        glm::length(position - player.pos) + radius);
                    ++bounds.meshBoundsParts;
                }
                if (!meshes[i].verts.empty() && !coveredMesh)
                    ++bounds.meshBoundsMissing;
            }
            ++bounds.parts;
        }
    };
    include(player.geometry().physicalBody.parts, player.geometry().physicalBody.partMeshes);
    include(player.geometry().physicalBody.extraParts, player.geometry().physicalBody.extraPartMeshes);
    // Avatars without physical body parts render through the single-mesh
    // fallback. Their outline/wireframe guard still needs real bounds, or the
    // guard rejects every frame and those actors never receive a silhouette.
    if (bounds.parts == 0 && !player.geometry().renderMesh.verts.empty())
    {
        const glm::mat4 model =
            glm::translate(glm::mat4(1.0f), player.pos) *
            glm::rotate(glm::mat4(1.0f), glm::radians(player.yaw), glm::vec3(0, 0, 1));
        for (const Mesh::Batch& batch : player.geometry().renderMesh.batches)
        {
            if (!batch.hasBounds)
                continue;
            const glm::vec3 localCenter = (batch.boundsMin + batch.boundsMax) * 0.5f;
            const glm::vec3 localHalf = (batch.boundsMax - batch.boundsMin) * 0.5f;
            const glm::vec3 center = glm::vec3(model * glm::vec4(localCenter, 1.0f));
            const float radius = glm::length(localHalf);
            if (first) {
                bounds.min = center - glm::vec3(radius);
                bounds.max = center + glm::vec3(radius);
                first = false;
            } else {
                bounds.min = glm::min(bounds.min, center - glm::vec3(radius));
                bounds.max = glm::max(bounds.max, center + glm::vec3(radius));
            }
            bounds.maxOffset = std::max(bounds.maxOffset,
                glm::length(center - player.pos) + radius);
            bounds.maxWorldExtent = std::max(bounds.maxWorldExtent,
                glm::length(center - player.pos) + radius);
            ++bounds.meshBoundsParts;
            ++bounds.parts;
        }
        if (bounds.meshBoundsParts == 0)
            ++bounds.meshBoundsMissing;
    }
    if (bounds.parts == 0)
        return bounds;
    bounds.size = bounds.max - bounds.min;
    bounds.valid = std::isfinite(bounds.size.x) && std::isfinite(bounds.size.y) &&
        std::isfinite(bounds.size.z) && std::isfinite(bounds.maxOffset) &&
        std::isfinite(bounds.maxPreviousOffset) &&
        std::isfinite(bounds.maxWorldExtent) && std::isfinite(bounds.maxPartScale);
    return bounds;
}

void appendPlayerTrail(const Player& player, const Camera& cam, uint32_t entityId,
                       const PlayerTrailSettings& settings)
{
    if (entityId == 0) return;
    using Clock = std::chrono::steady_clock;
    struct TrailDiagState {
        std::string state;
        std::chrono::steady_clock::time_point emitted{};
    };
    auto emitTrailState = [&](const char* state, float speed, size_t points) {
        static std::unordered_map<uint32_t, TrailDiagState> sLastTrailState;
        const auto now = Clock::now();
        auto& last = sLastTrailState[entityId];
        if (last.state == state) return;
        // Trail point collection naturally oscillates while the actor moves.
        // Keep the first useful evidence and rate-limit repeats instead of
        // writing a journal line whenever the history drops below two points.
        const auto elapsed = last.emitted.time_since_epoch().count() == 0
            ? std::chrono::seconds(999) : now - last.emitted;
        if (last.state == "drawn" && std::string(state) == "collecting" &&
            elapsed < std::chrono::seconds(10))
            return;
        if (std::string(state) == "drawn" && elapsed < std::chrono::seconds(3))
            return;
        last.state = state;
        last.emitted = now;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "player_visuals.trail", std::to_string(entityId), state, 0,
            nlohmann::json{
                {"actor_id", entityId},
                {"enabled", settings.enabled},
                {"state", state},
                {"speed", speed},
                {"min_speed", settings.minSpeed},
                {"points", points},
                {"max_samples", settings.maxSamples},
                {"width", settings.width},
                {"alpha", settings.alpha},
                {"lifetime_seconds", settings.lifetimeSeconds},
                {"dead", player.dead}},
            __FILE__, __LINE__, __FUNCTION__);
    };
    if (!settings.enabled || player.dead) {
        gTrailHistories.erase(entityId);
        emitTrailState(!settings.enabled ? "disabled" : "dead", 0.0f, 0);
        return;
    }
    const auto now = Clock::now();
    auto& history = gTrailHistories[entityId];
    history.lastSeen = now;
    const glm::vec3 trailPosition = player.pos + glm::vec3(0.0f, 0.0f,
        std::max(0.25f, player.sizeScale * 0.9f));
    const float speed = glm::length(player.vel);
    if (speed < settings.minSpeed)
        emitTrailState("below_min_speed", speed, history.points.size());
    const auto interval = std::chrono::duration<float>(settings.sampleIntervalSeconds);
    if (speed >= settings.minSpeed &&
        (history.lastSample.time_since_epoch().count() == 0 || now - history.lastSample >= interval)) {
        if (!history.points.empty()) {
            const float elapsed = std::chrono::duration<float>(now - history.points.back().time).count();
            const float maxStep = std::max(5.0f, speed * elapsed * 2.0f + 1.0f);
            if (glm::distance(history.points.back().position, trailPosition) > maxStep)
                history.points.clear();
        }
        history.points.push_back({trailPosition, now});
        history.lastSample = now;
    }
    const auto lifetime = std::chrono::duration<float>(settings.lifetimeSeconds);
    while (!history.points.empty() && now - history.points.front().time > lifetime)
        history.points.pop_front();
    while (history.points.size() > static_cast<size_t>(settings.maxSamples))
        history.points.pop_front();

    if (history.points.size() < 2) {
        emitTrailState("collecting", speed, history.points.size());
        return;
    }

    const glm::vec3 rgb = settings.color / 255.0f;
    const float halfWidth = settings.width * std::max(0.25f, player.sizeScale) * 0.5f;
    for (size_t i = 1; i < history.points.size(); ++i) {
        const float age = std::chrono::duration<float>(now - history.points[i].time).count();
        const float alpha = settings.alpha * std::clamp(1.0f - age / settings.lifetimeSeconds, 0.0f, 1.0f);
        if (alpha <= 0.01f) continue;
        const glm::vec4 color(rgb, alpha);
        const glm::vec3 start = history.points[i - 1].position;
        const glm::vec3 end = history.points[i].position;
        const glm::vec3 segment = end - start;
        if (glm::dot(segment, segment) <= 0.000001f) continue;
        const glm::vec3 direction = glm::normalize(segment);
        // Keep the ribbon's front face toward the camera. The previous order
        // faced away from the camera, so inherited back-face culling could make
        // trails disappear as the view angle changed.
        glm::vec3 side = glm::cross(cam.front, direction);
        if (glm::dot(side, side) <= 0.000001f) side = glm::cross(cam.up, direction);
        if (glm::dot(side, side) <= 0.000001f) side = cam.right;
        side = glm::normalize(side) * halfWidth;
        const glm::vec3 startLeft = start - side;
        const glm::vec3 startRight = start + side;
        const glm::vec3 endLeft = end - side;
        const glm::vec3 endRight = end + side;
        gTrailBatch.push_back({startLeft, color});
        gTrailBatch.push_back({startRight, color});
        gTrailBatch.push_back({endRight, color});
        gTrailBatch.push_back({startLeft, color});
        gTrailBatch.push_back({endRight, color});
        gTrailBatch.push_back({endLeft, color});
    }
    emitTrailState("batched", speed, history.points.size());

    static auto lastPrune = Clock::now();
    if (now - lastPrune >= std::chrono::seconds(1)) {
        lastPrune = now;
        for (auto it = gTrailHistories.begin(); it != gTrailHistories.end();) {
            if (now - it->second.lastSeen > std::chrono::seconds(5)) it = gTrailHistories.erase(it);
            else ++it;
        }
    }
}

void logRagdollRenderStage(const Player& player, uint32_t stage,
                           const char* event, const char* reason,
                           const nlohmann::json& fields)
{
    if (!player.dead || !player.ragdollModeActive) return;
    static std::unordered_map<const Player*, uint32_t> loggedStages;
    uint32_t& seen = loggedStages[&player];
    if ((seen & stage) != 0) return;
    seen |= stage;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Ragdoll, StructuredLevel::Important,
        event, player.username, reason,
        static_cast<uint32_t>(player.movementSimulationTick),
        fields, __FILE__, __LINE__, __FUNCTION__);
}

void logPlayerRenderState(const Player& player, uint32_t entityId, bool isLocal,
                          const char* renderGate)
{
    if (entityId == 0 || !StructuredLogger::instance().shouldLog(
            StructuredCategory::Rendering, StructuredLevel::Important)) return;
    // Cheap change detection first. The old path built and dumped an
    // nlohmann::json for every remote actor every frame just to compare it, so
    // 99 actors at 240 FPS did ~24k JSON builds/s before drawing anything.
    struct RenderLogState {
        bool dead = false;
        int health = 0;
        uint32_t spawnGeneration = 0;
        const char* renderGate = nullptr;
        bool avatarLoadPending = false;
        bool avatarBound = false;
        bool modelLoaded = false;
        bool lazyLoadRequested = false;
        std::size_t bodyMeshCount = 0;
        std::size_t fallbackBatchCount = 0;
        bool operator==(const RenderLogState& other) const {
            return dead == other.dead && health == other.health &&
                spawnGeneration == other.spawnGeneration &&
                renderGate == other.renderGate &&
                avatarLoadPending == other.avatarLoadPending &&
                avatarBound == other.avatarBound &&
                modelLoaded == other.modelLoaded &&
                lazyLoadRequested == other.lazyLoadRequested &&
                bodyMeshCount == other.bodyMeshCount &&
                fallbackBatchCount == other.fallbackBatchCount;
        }
    };
    static std::unordered_map<uint64_t, RenderLogState> lastStateByActor;
    const uint64_t key = (static_cast<uint64_t>(entityId) << 1) | (isLocal ? 1u : 0u);
    RenderLogState state;
    state.dead = player.dead;
    state.health = player.currentHp;
    state.spawnGeneration = player.spawnGeneration;
    state.renderGate = renderGate;
    state.avatarLoadPending = !player.avatarName().empty() &&
        AvatarSystem::instance().isAvatarLoadPending(player.avatarName());
    state.avatarBound = player.avatarInstance != nullptr;
    state.modelLoaded = player.modelLoaded;
    state.lazyLoadRequested = player.mLazyLoadRequested;
    state.bodyMeshCount = player.geometry().physicalBody.partMeshes.size();
    state.fallbackBatchCount = player.geometry().renderMesh.batches.size();

    auto previous = lastStateByActor.find(key);
    if (previous != lastStateByActor.end() && previous->second == state) return;
    if (previous == lastStateByActor.end() && lastStateByActor.size() >= 256)
        lastStateByActor.erase(lastStateByActor.begin());
    lastStateByActor[key] = state;

    nlohmann::json fields{{"actor_id", entityId}, {"is_local", isLocal},
        {"dead", state.dead}, {"health", state.health},
        {"spawn_generation", state.spawnGeneration}, {"render_gate", state.renderGate},
        {"avatar", player.avatarName()}, {"avatar_load_pending", state.avatarLoadPending},
        {"avatar_bound", state.avatarBound},
        {"model_loaded", state.modelLoaded}, {"lazy_load_requested", state.lazyLoadRequested},
        {"body_mesh_count", state.bodyMeshCount},
        {"fallback_batch_count", state.fallbackBatchCount}};
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "client.actor.render_state", std::to_string(entityId),
        "player render gate or avatar readiness changed",
        static_cast<uint32_t>(player.movementSimulationTick), fields,
        __FILE__, __LINE__, __FUNCTION__);
}
void renderPlayerInternal(
    const Player& player,
    const Camera& cam,
    uint32_t networkEntityId,
    bool isLocal,
    int localTeam,
    int actorTeam)
{
    // Seated in a vehicle: the car is the body. Draw nothing of the actor, which
    // is alpha 0 for the whole model (user request: "when i am in the car make
    // whole actor alpha 0.0").
    if (player.seatedVehicleId != 0)
        return;
    Player& p = const_cast<Player&>(player);
    AvatarSystem& av = AvatarSystem::instance();

    // The local player must adopt the saved avatar identity on first render,
    // otherwise spawn leaves it as the default fallback model (the "green
    // capsule") until an avatar is loaded manually.
    if (isLocal && p.avatarName().empty()) {
        const std::string& savedAvatar = GetPlayerSettings().avatarName;
        // Never leave the player as the default fallback model: fall back to
        // the jason avatar when no avatar has been chosen.
        p.setAvatarName(savedAvatar.empty() ? "jason" : savedAvatar);
    }

    // NPCs carry their own per-life avatar identity. Bind it before queuing
    // the shared async model load; this keeps avatar work out of spawn/update.
    if (!p.avatarName().empty() && !av.isAvatarLoadPending(p.avatarName()) &&
        (!p.avatarInstance || p.avatarInstance->name != p.avatarName())) {
        MIMITA_PERF_SCOPE("Rendering::NetworkPlayer::AvatarBind");
        av.applyAvatarToPlayer(p, p.avatarName());
    }

    // Kick async load once per player. Always issue the request here: an avatar
    // instance may be bound while its model request was never queued (for
    // example an avatar that failed to load before the instance was cached).
    // Leaving mLazyLoadRequested true without a pending model kept the player
    // as the fallback collision capsule forever.
    if (!p.modelLoaded && !p.mLazyLoadRequested &&
        (av.hasAvatar() || p.avatarInstance)) {
        p.mLazyLoadRequested = true;
        std::string modelPath =
            "assets/entity/player/default/mimita-char-no-animations-v4.glb";
        if (p.avatarInstance && !p.avatarInstance->definition.playerModel.empty())
            modelPath = p.avatarInstance->definition.playerModel;
        if (!std::filesystem::exists(std::filesystem::path(modelPath)))
            modelPath = "assets/entity/player/default/mimita-char-no-animations-v4.glb";
        p.requestModelLoad(modelPath);
    }
    {
        MIMITA_PERF_SCOPE("Rendering::NetworkPlayer::ModelFinalize");
        p.finalizeModelIfReady();
    }
    {
        MIMITA_PERF_SCOPE("Rendering::NetworkPlayer::MeshBounds");
        ensureActorMeshBounds(p);
    }
    {
        MIMITA_PERF_SCOPE("Rendering::NetworkPlayer::AtlasFinalize");
        av.finalizeAtlasIfReady(p);
    }
    const char* renderGate = !gRenderer ? "renderer_unavailable"
        : (player.dead && isLocal ? "local_player_dead"
        : (player.dead && !player.deathAnim.active && !player.ragdollModeActive &&
           !player.authoredDeathActive
            ? "dead_without_death_presentation" : "passed"));
    logPlayerRenderState(player, networkEntityId, isLocal, renderGate);
    if (!isLocal && networkEntityId != 0 && DebugConfig::DEBUG_NPC_TRACE &&
        DebugConfig::NPC_TRACE_TARGET == networkEntityId) {
        static std::unordered_map<uint32_t, uint64_t> sLastNpcTraceMs;
        const uint64_t nowTraceMs = (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        const uint64_t previous = sLastNpcTraceMs[networkEntityId];
        if (nowTraceMs - previous >= 1000) {
            sLastNpcTraceMs[networkEntityId] = nowTraceMs;
            const ActorVisualBounds traceBounds = computeActorVisualBounds(player);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "client.npc.trace", std::to_string(networkEntityId),
                "focused NPC client/render state", 0,
                nlohmann::json{
                    {"actor_id", networkEntityId},
                    {"name", player.username},
                    {"present_in_remote_npcs", true},
                    {"avatar", player.avatarName()},
                    {"dead", player.dead},
                    {"model_loaded", player.modelLoaded},
                    {"avatar_bound", player.avatarInstance != nullptr},
                    {"render_gate", renderGate},
                    {"position", {player.pos.x, player.pos.y, player.pos.z}},
                    {"velocity", {player.vel.x, player.vel.y, player.vel.z}},
                    {"camera_distance", glm::length(player.pos - cam.pos)},
                    {"part_count", player.geometry().physicalBody.parts.size()},
                    {"mesh_bounds_valid", traceBounds.valid},
                    {"mesh_bounds_size", {traceBounds.size.x, traceBounds.size.y,
                                           traceBounds.size.z}},
                    {"snapshot_age_unknown_in_render", true}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    static std::unordered_map<uint32_t, uint64_t> lastLogMs;
    const uint64_t nowMs = (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const bool logDraw =
        networkEntityId != 0 && nowMs - lastLogMs[networkEntityId] >= 1000;

    if (!gRenderer) {
        logRagdollRenderStage(
            player, 1u, "ragdoll.render.no_renderer", "renderer unavailable",
            {{"actor_id", player.username}, {"position", {player.pos.x, player.pos.y, player.pos.z}}});
        printf("[RENDER] renderer missing\n");
        if (logDraw)
            printf("[DRAW PLAYER] entityId=%u isLocal=%d submitted=0 reason=no-renderer\n",
                   networkEntityId, (int)isLocal);
        return;
    }

    // Remote dead bodies are still drawn while their fall-over death animation
    // plays (frozen in place, rotating over totalTicks); only once it completes
    // (deathAnim.active false) is the body hidden instantly. The local player's
    // own body is never drawn, dead or alive.
    if (player.dead && isLocal) {
        logRagdollRenderStage(
            player, 2u, "ragdoll.render.skipped", "local dead-player render gate",
            {{"actor_id", player.username}, {"gate", "local_dead"},
             {"position", {player.pos.x, player.pos.y, player.pos.z}}});
        if (logDraw)
            printf("[DRAW PLAYER] entityId=%u isLocal=%d submitted=0 reason=local-dead worldPos=(%.2f,%.2f,%.2f)\n",
                   networkEntityId, (int)isLocal,
                   player.pos.x, player.pos.y, player.pos.z);
        if (logDraw)
            lastLogMs[networkEntityId] = nowMs;
        return;
    }
    // Dead bodies without a scripted fall-over are hidden, except ragdoll
    // corpses which render their physically simulated pose.
    if (player.dead && !player.deathAnim.active && !player.ragdollModeActive &&
        !player.authoredDeathActive) {
        logRagdollRenderStage(
            player, 4u, "ragdoll.render.skipped", "dead-player render gate",
            {{"actor_id", player.username}, {"gate", "dead_without_ragdoll"},
             {"position", {player.pos.x, player.pos.y, player.pos.z}}});
        if (logDraw)
            printf("[DRAW PLAYER] entityId=%u isLocal=%d submitted=0 reason=dead worldPos=(%.2f,%.2f,%.2f)\n",
                   networkEntityId, (int)isLocal,
                   player.pos.x, player.pos.y, player.pos.z);
        if (logDraw)
            lastLogMs[networkEntityId] = nowMs;
        return;
    }

    if (player.dead && player.ragdollModeActive)
        logRagdollRenderStage(
            player, 8u, "ragdoll.render.player_entry", "passed player render gates",
            {{"actor_id", player.username}, {"shader_program", r::worldShader().program()},
             {"model_loaded", player.modelLoaded},
             {"physical_part_count", player.geometry().physicalBody.parts.size()},
             {"physical_mesh_count", player.geometry().physicalBody.partMeshes.size()},
             {"render_mesh_vertex_count", player.geometry().renderMesh.verts.size()},
             {"render_mesh_batch_count", player.geometry().renderMesh.batches.size()},
             {"dead", player.dead}, {"ragdoll_mode_active", player.ragdollModeActive},
             {"position", {player.pos.x, player.pos.y, player.pos.z}}});

    glm::mat4 view = cam.getView();
    glm::mat4 proj = cam.getProj((float)gRenderer->sceneWidth, (float)gRenderer->sceneHeight);

    if (logDraw)
    {
        printf("[REMOTE PLAYER RENDER] entityId=%u modelLoaded=%d meshCount=%zu visible=1 "
               "position=(%.2f,%.2f,%.2f)\n",
               networkEntityId, (int)player.modelLoaded,
               player.geometry().physicalBody.partMeshes.size(),
               player.pos.x, player.pos.y, player.pos.z);
        printf("[DRAW PLAYER] entityId=%u isLocal=%d submitted=1 mesh=%s "
               "bodyParts=%zu fallbackBatches=%zu worldPos=(%.2f,%.2f,%.2f)\n",
               networkEntityId, (int)isLocal,
               player.modelLoaded ? "player-glb" : "fallback-capsule",
               player.geometry().physicalBody.partMeshes.size(),
               player.geometry().renderMesh.batches.size(),
               player.pos.x, player.pos.y, player.pos.z);
        lastLogMs[networkEntityId] = nowMs;
    }

    // Apply ghost rendering for server_showghost
    if (player.renderGhost)
    {
        auto& prog = r::worldShader();
        auto colorLoc = prog.uniform("uColor");
        if (colorLoc >= 0)
        {
            // Semi-transparent dark teal tint for ghost
            r::uniform4f(colorLoc, 0.0f, 0.5f, 0.5f, 0.4f);
        }
    }

    const PlayerVisualsData& visuals = PlayerVisualsConfig::instance().data();
    const PlayerVisualsConfig& visualsConfig = PlayerVisualsConfig::instance();
    const PlayerOutlineSettings* outline = &visuals.self;
    const PlayerCapsuleSettings* capsule = &visuals.selfCapsule;
    const PlayerWireframeSettings* wireframe = &visuals.selfWireframe;
    const PlayerContrastSettings* contrast = &visuals.selfContrast;
    const PlayerTrailSettings* trail = nullptr;
    const PlayerPointLightSettings* pointLight = nullptr;
    int resolvedActorTeam = -1;
    bool teammate = false;
    if (!isLocal)
    {
        const bool modeOwnsTeamIdentity =
            visualsConfig.hasPlayerOutlinesOverride();
        resolvedActorTeam = actorTeam >= 0 ? actorTeam
            : (modeOwnsTeamIdentity ? -1 : player.matchTeam);
        teammate = localTeam >= 0 && resolvedActorTeam >= 0 && localTeam == resolvedActorTeam;
        outline = teammate ? &visuals.teammate : &visuals.enemy;
        capsule = teammate ? &visuals.teammateCapsule : &visuals.enemyCapsule;
        wireframe = teammate ? &visuals.teammateWireframe : &visuals.enemyWireframe;
        contrast = teammate ? &visuals.teammateContrast : &visuals.enemyContrast;
        trail = teammate ? &visuals.teammateTrail : &visuals.enemyTrail;
        pointLight = teammate ? &visuals.teammatePointLight : &visuals.enemyPointLight;
    }
    PlayerTrailSettings effectiveTrailSettings;
    if (trail) {
        effectiveTrailSettings = visualsConfig.effectiveTrail(teammate, *trail);
        trail = &effectiveTrailSettings;
    }
    const bool teamIdentityKnown = isLocal ||
        (localTeam >= 0 && resolvedActorTeam >= 0);
    // Unknown identity is not enough evidence to classify this actor as an
    // enemy. Team-colored layers are suppressed until both identities resolve.
    const bool modeForcesTeamOutline = !isLocal && teamIdentityKnown &&
        visualsConfig.hasPlayerOutlinesOverride() && visualsConfig.playerOutlinesEnabled() &&
        (!teammate || visualsConfig.friendlyOutlinesEnabled());
    const bool modeForcesTeamWireframe = !isLocal && teamIdentityKnown &&
        visualsConfig.hasPlayerWireframesOverride() && visualsConfig.playerWireframesEnabled() &&
        (!teammate || visualsConfig.friendlyWireframesEnabled());

    const bool visualLayersAllowed = !visualsConfig.hasPlayerOutlinesOverride();
    const bool configuredTeamOutline = !isLocal && outline->enabled &&
        (!teammate || visualsConfig.friendlyOutlinesEnabled()) &&
        (!visualsConfig.hasPlayerOutlinesOverride() || visualsConfig.playerOutlinesEnabled());
    const bool outlineAllowed = visualLayersAllowed || modeForcesTeamOutline ||
        configuredTeamOutline ||
        (isLocal && visualsConfig.hasPlayerOutlinesOverride() &&
         visualsConfig.playerOutlinesEnabled() && visualsConfig.friendlyOutlinesEnabled());
    const bool outlineEnabled = teamIdentityKnown &&
        (modeForcesTeamOutline || outline->enabled);
    const bool friendlyActor = isLocal || teammate;
    const float outlineAlpha = !friendlyActor && visualsConfig.hasEnemyOutlineAlphaOverride()
        ? visualsConfig.effectiveEnemyOutlineAlpha(outline->alpha) : outline->alpha;
    {
        static std::unordered_map<uint32_t, uint64_t> sLastDebugMs;
        static std::unordered_map<uint32_t, uint64_t> sLastDumpGeneration;
        const uint64_t nowDebugMs = (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        const uint64_t lastMs = sLastDebugMs[networkEntityId];
        const bool dumpNow = gPlayerVisualDumpGeneration != 0 &&
            sLastDumpGeneration[networkEntityId] != gPlayerVisualDumpGeneration;
        if (networkEntityId != 0 && (dumpNow ||
            (gPlayerVisualDebug && nowDebugMs - lastMs >= 1000))) {
            sLastDebugMs[networkEntityId] = nowDebugMs;
            if (dumpNow)
                sLastDumpGeneration[networkEntityId] = gPlayerVisualDumpGeneration;
            const ActorVisualBounds bounds = computeActorVisualBounds(player);
            const glm::vec3 outlineRgb = visualsConfig.effectiveOutlineColor(
                friendlyActor, outline->color);
            const glm::vec3 wireRgb = visualsConfig.effectiveWireframeColor(
                friendlyActor, wireframe->color);
            nlohmann::json partJson = nlohmann::json::array();
            for (size_t i = 0; i < player.geometry().physicalBody.parts.size() && i < 12; ++i) {
                const PhysicalBodyPart& part = player.geometry().physicalBody.parts[i];
                const glm::vec3 origin(part.worldTransform[3]);
                const float partScale = std::max({
                    glm::length(glm::vec3(part.worldTransform[0])),
                    glm::length(glm::vec3(part.worldTransform[1])),
                    glm::length(glm::vec3(part.worldTransform[2]))});
                nlohmann::json item{{"name", part.name},
                    {"origin", {origin.x, origin.y, origin.z}},
                    {"scale", partScale},
                    {"verts", i < player.geometry().physicalBody.partMeshes.size()
                        ? player.geometry().physicalBody.partMeshes[i].verts.size() : 0}};
                if (i < player.geometry().physicalBody.partMeshes.size()) {
                    const auto& batches = player.geometry().physicalBody.partMeshes[i].batches;
                    if (!batches.empty() && batches.front().hasBounds) {
                        item["batch_min"] = {batches.front().boundsMin.x,
                            batches.front().boundsMin.y, batches.front().boundsMin.z};
                        item["batch_max"] = {batches.front().boundsMax.x,
                            batches.front().boundsMax.y, batches.front().boundsMax.z};
                    }
                }
                partJson.push_back(std::move(item));
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "player_visuals.actor", std::to_string(networkEntityId),
                "actor outline/wireframe layer state and world bounds", 0,
                nlohmann::json{
                    {"actor_id", networkEntityId},
                    {"actor", player.username},
                    {"avatar", player.avatarName()},
                    {"is_local", isLocal},
                    {"dead", player.dead},
                    {"team", resolvedActorTeam},
                    {"local_team", localTeam},
                    {"teammate", teammate},
                    {"team_identity_known", teamIdentityKnown},
                    {"model_loaded", player.modelLoaded},
                    {"size_scale", player.sizeScale},
                    {"part_count", player.geometry().physicalBody.parts.size()},
                    {"extra_part_count", player.geometry().physicalBody.extraParts.size()},
                    {"position", {player.pos.x, player.pos.y, player.pos.z}},
                    {"camera_distance", glm::length(player.pos - cam.pos)},
                    {"bounds_valid", bounds.valid},
                    {"bounds_parts", bounds.parts},
                    {"bounds_mesh_parts", bounds.meshBoundsParts},
                    {"bounds_mesh_missing", bounds.meshBoundsMissing},
                    {"bounds_size", {bounds.size.x, bounds.size.y, bounds.size.z}},
                    {"bounds_world_min", {bounds.min.x, bounds.min.y, bounds.min.z}},
                    {"bounds_world_max", {bounds.max.x, bounds.max.y, bounds.max.z}},
                    {"bounds_method", "part_origin_plus_local_radius_conservative"},
                    {"bounds_max_offset", bounds.maxOffset},
                    {"bounds_max_previous_offset", bounds.maxPreviousOffset},
                    {"bounds_max_world_extent", bounds.maxWorldExtent},
                    {"bounds_max_part_scale", bounds.maxPartScale},
                    {"mode_forces_outline", modeForcesTeamOutline},
                    {"mode_forces_wireframe", modeForcesTeamWireframe},
                    {"outline_enabled", outlineEnabled},
                    {"outline_allowed", outlineAllowed},
                    {"outline_thickness", outline->thickness},
                    {"outline_alpha", outlineAlpha},
                    {"outline_color", {outlineRgb.r, outlineRgb.g, outlineRgb.b}},
                    {"wireframe_enabled", wireframe->enabled},
                    {"wireframe_alpha", wireframe->alpha},
                    {"wireframe_line_width", wireframe->lineWidth},
                    {"wireframe_color", {wireRgb.r, wireRgb.g, wireRgb.b}},
                    {"layer_filter", gPlayerVisualLayerFilter},
                    {"debug_enabled", gPlayerVisualDebug},
                    {"actor_rendering_generation", ModuleHost::instance().activeGeneration("actor-rendering")},
                    {"parts", partJson}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    if (!isLocal && pointLight) {
        const glm::vec3 lightPosition = player.pos + glm::vec3(0.0f, 0.0f, pointLight->heightOffset);
        DynamicLightManager::instance().updatePlayerVisualLight(
            networkEntityId, pointLight->enabled && !player.dead, lightPosition,
            pointLight->color / 255.0f, pointLight->intensity, pointLight->radius);
    }

    glm::vec3 playerTint(1.0f);
    if (contrast->enabled) {
        const glm::vec3 tintColor = contrast->tint / 255.0f;
        playerTint = glm::mix(glm::vec3(1.0f), tintColor, contrast->tintStrength) * contrast->brightness;
        playerTint = glm::clamp(playerTint, glm::vec3(0.0f), glm::vec3(4.0f));
    }

    // One-time per network actor: prove that the render path is about to submit
    // real geometry, not only that a model name was loaded. This separates a
    // replication/spawn problem from a body-draw or tint problem.
    {
        static std::unordered_set<uint32_t> drawEvidenceLogged;
        if (networkEntityId != 0 && !isLocal && player.modelLoaded &&
            drawEvidenceLogged.insert(networkEntityId).second) {
            uint32_t validParts = 0;
            uint32_t validBatches = 0;
            for (size_t i = 0; i < player.geometry().physicalBody.parts.size() &&
                               i < player.geometry().physicalBody.partMeshes.size(); ++i) {
                const PhysicalBodyPart& part = player.geometry().physicalBody.parts[i];
                const Mesh& mesh = player.geometry().physicalBody.partMeshes[i];
                if (part.nodeIndex < 0 ||
                    part.nodeIndex >= (int)player.geometry().perfectPoseSkeleton.nodes.size() ||
                    mesh.verts.empty())
                    continue;
                ++validParts;
                validBatches += (uint32_t)mesh.batches.size();
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "client.actor.draw-submission", std::to_string(networkEntityId),
                "remote actor body submission", 0,
                {{"actor_id", networkEntityId},
                 {"is_local", isLocal},
                 {"alive", !player.dead},
                 {"model_loaded", player.modelLoaded},
                 {"avatar", player.avatarName()},
                 {"part_count", player.geometry().physicalBody.parts.size()},
                 {"valid_parts", validParts},
                 {"valid_batches", validBatches},
                 {"fallback_batches", player.geometry().renderMesh.batches.size()},
                 {"tint", {playerTint.r, playerTint.g, playerTint.b}},
                 {"position", {player.pos.x, player.pos.y, player.pos.z}},
                 {"camera_distance", glm::length(player.pos - cam.pos)}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    const bool hideHead = isLocal && !cam.thirdPerson;
    const CameraConfigData fadeData = CamConfig::instance().effectiveData();
    r::pushState();
    if (fadeData.proximityFadeEnabled) {
        r::enable(r::Capability::Blend);
        r::blendFunc(r::BlendFactor::SrcAlpha, r::BlendFactor::OneMinusSrcAlpha);
    }
    { MIMITA_PERF_SCOPE("Rendering::Actors::PlayerBody");
      player.render(r::worldShader().programObject(), view, proj, hideHead, playerTint); }
    if (JitterProbe::active() && !player.geometry().physicalBody.parts.empty()) {
        const PhysicalBodyPart* probePart = nullptr;
        for (const auto& part : player.geometry().physicalBody.parts) {
            if (part.name == "head") { probePart = &part; break; }
        }
        if (!probePart) probePart = &player.geometry().physicalBody.parts.front();
        const glm::mat4 interpolated =
            playerRenderPartTransform(player, *probePart);
        JitterProbe::sampleActorPose(
            networkEntityId, probePart->name.c_str(),
            glm::vec3(interpolated[3]),
            glm::vec3(probePart->worldTransform[3]), 0.0f);
    }
    if (isLocal && fadeData.proximityFadeEnabled) {
        static double lastLocalFadeDiag = -1.0;
        const double now = glfwGetTime();
        if (lastLocalFadeDiag < 0.0 || now - lastLocalFadeDiag >= 1.0) {
            lastLocalFadeDiag = now;
            const CameraConfigData& fadeConfig = fadeData;
            const float rootDistance = glm::length(player.pos - cam.pos);
            const float rootAlpha = std::clamp(
                (rootDistance - fadeConfig.proximityFadeStartDistanceMeters) /
                    (fadeConfig.proximityFadeEndDistanceMeters -
                     fadeConfig.proximityFadeStartDistanceMeters),
                0.0f, 1.0f);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "camera.proximity_fade.local_actor", "camera_proximity_fade",
                "local actor body submitted with shared proximity fade shader", 0,
                nlohmann::json{
                    {"enabled", true},
                    {"fade_start_meters", fadeConfig.proximityFadeStartDistanceMeters},
                    {"fade_end_meters", fadeConfig.proximityFadeEndDistanceMeters},
                    {"distance_to_actor_root_meters", rootDistance},
                    {"expected_alpha_at_actor_root", rootAlpha},
                    {"distance_basis", "actor_root_approximation"}},
                __FILE__, __LINE__, __func__);
        }
    }
    r::popState();
    auto drawTrail = [&]() {
        if (gPlayerVisualLayerFilter != 0) return;
        if (trail && !isLocal) appendPlayerTrail(player, cam, networkEntityId, *trail);
    };

    auto drawOutline = [&]() {
    if (gPlayerVisualLayerFilter == 2 || gPlayerVisualLayerFilter == 3) return;
    const ActorVisualBounds bounds = computeActorVisualBounds(player);
    const bool drawable = outlineAllowed && outlineEnabled &&
        outline->thickness > 0.0f && outlineAlpha != 0.0f &&
        !(player.dead && outline->disappearOnDeath);
    // The mode-authored outline must be visible on the server-client path. The
    // old path passed 0.0 world thickness into the shader, which made the
    // expanded shell identical to the body and effectively invisible. Use a
    // small world-space shell scaled from the authored thickness, and render
    // the expanded back faces instead of a driver-dependent 1 px line.
    float worldThickness = std::clamp(
        outline->thickness * 0.015f, 0.01f, 0.15f);
    mimita_actor_rendering::OutlineV1 outlinePlan{};
    outlinePlan.maxOffset = bounds.maxOffset;
    outlinePlan.maxExtent = bounds.maxWorldExtent;
    outlinePlan.cameraDistance = glm::distance(cam.pos, player.pos);
    outlinePlan.sizeScale = player.sizeScale;
    outlinePlan.thickness = outline->thickness;
    outlinePlan.boundsValid = bounds.valid && bounds.meshBoundsMissing == 0 ? 1u : 0u;
    outlinePlan.isLocal = isLocal ? 1u : 0u;
    outlinePlan.draw = drawable ? 1u : 0u;
    const bool modulePlanned = ModuleHost::instance().invokeEvent(
        mimita_module::EVENT_ACTOR_RENDER_OUTLINE, &outlinePlan, sizeof(outlinePlan));
    if (modulePlanned) worldThickness = outlinePlan.worldThickness;
    const float saneRadius = std::max(64.0f, std::abs(player.sizeScale) * 64.0f);
    const bool boundsRejected = modulePlanned ? outlinePlan.rejected != 0 :
        (!bounds.valid || bounds.maxOffset > saneRadius ||
         bounds.maxWorldExtent > saneRadius * 2.0f);
    const bool submitted = drawable && !boundsRejected;
    // Body/outline pose-source proof. The combined body path historically used
    // raw fixed-tick part transforms while the outline used the interpolated
    // render pose; the shell then trailed the body. Record both positions and
    // the resulting mismatch once per second per actor.
    if (!isLocal && networkEntityId != 0 &&
        !player.geometry().physicalBody.parts.empty()) {
        const PhysicalBodyPart* probe = nullptr;
        for (const auto& p : player.geometry().physicalBody.parts) {
            if (p.nodeIndex >= 0) { probe = &p; break; }
        }
        if (probe) {
            const glm::mat4 raw = probe->worldTransform;
            const glm::mat4 interpolated =
                playerRenderPartTransform(player, *probe);
            bool allSkin = true;
            for (const auto& p : player.geometry().physicalBody.parts) {
                const ActorBodyPart kind = actorBodyPartFromName(p.name);
                if (kind == ActorBodyPart::Unknown) continue;
                if (player.body->layer(kind) != ActorBodyLayer::Skin ||
                    p.damageHoleCount > 0) {
                    allSkin = false;
                    break;
                }
            }
            const bool bodyCombined = !hideHead && allSkin;
            const glm::mat4 bodyPose = bodyCombined
                ? (combinedBodyInterpolate() ? interpolated : raw)
                : interpolated;
            const float bodyMismatch = glm::length(
                glm::vec3(bodyPose[3]) - glm::vec3(interpolated[3]));
            const float rawVsInterp = glm::length(
                glm::vec3(raw[3]) - glm::vec3(interpolated[3]));
            const uint64_t nowPoseMs =
                (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count();
            static std::unordered_map<uint32_t, uint64_t> sLastPoseMs;
            static std::unordered_map<uint32_t, float> sMaxMismatch;
            static std::unordered_map<uint32_t, uint32_t> sPoseSamples;
            sMaxMismatch[networkEntityId] = std::max(
                sMaxMismatch[networkEntityId], bodyMismatch);
            ++sPoseSamples[networkEntityId];
            uint64_t& lastMs = sLastPoseMs[networkEntityId];
            if (nowPoseMs - lastMs >= 1000) {
                const float maxMismatch = sMaxMismatch[networkEntityId];
                const uint32_t samples = sPoseSamples[networkEntityId];
                const glm::vec3 rawPos(raw[3]);
                const glm::vec3 interpPos(interpolated[3]);
                const glm::vec3 bodyPos(bodyPose[3]);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Rendering, StructuredLevel::Important,
                    "player_visuals.outline_pose", std::to_string(networkEntityId),
                    "combined body and outline pose source comparison", 0,
                    nlohmann::json{
                        {"actor_id", networkEntityId},
                        {"actor", player.username},
                        {"part", probe->name},
                        {"alpha", animationRenderAlpha()},
                        {"combined_interpolate", combinedBodyInterpolate()},
                        {"body_path", bodyCombined ? "combined" : "per_part"},
                        {"outline_path", "per_part"},
                        {"raw_position", {rawPos.x, rawPos.y, rawPos.z}},
                        {"interpolated_position",
                            {interpPos.x, interpPos.y, interpPos.z}},
                        {"body_position",
                            {bodyPos.x, bodyPos.y, bodyPos.z}},
                        {"body_mismatch_m", bodyMismatch},
                        {"raw_vs_interp_m", rawVsInterp},
                        {"max_mismatch_m", maxMismatch},
                        {"samples", samples}},
                    __FILE__, __LINE__, __FUNCTION__);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Rendering, StructuredLevel::Important,
                    "player_visuals.outline_pose_verdict",
                    std::to_string(networkEntityId),
                    "outline/body pose alignment verdict", 0,
                    nlohmann::json{
                        {"actor_id", networkEntityId},
                        {"actor", player.username},
                        {"max_mismatch_m", maxMismatch},
                        {"samples", samples},
                        {"tolerance_m", 0.001},
                        {"matches", maxMismatch <= 0.001f}},
                    __FILE__, __LINE__, __FUNCTION__);
                sMaxMismatch[networkEntityId] = 0.0f;
                sPoseSamples[networkEntityId] = 0;
                lastMs = nowPoseMs;
            }
        }
    }
    {
        static std::unordered_map<uint32_t, std::string> sLastOutlineState;
        if (!isLocal && networkEntityId != 0 &&
            visualsConfig.hasPlayerOutlinesOverride()) {
            const std::string state = submitted
                ? (std::string("drawn:") + std::to_string(outline->thickness))
                : (std::string("skipped:") +
                   (boundsRejected && drawable ?
                    (modulePlanned && outlinePlan.cameraInside ? "camera_inside_actor_bounds" : "invalid_bounds") :
                    !teamIdentityKnown ? "team_identity_unknown" :
                    !outlineAllowed ? "layers_disabled" :
                    !outlineEnabled ? "mode_layer_off" :
                    outline->thickness <= 0.0f ? "zero_thickness" :
                    outlineAlpha == 0.0f ? "zero_alpha" :
                    player.dead && outline->disappearOnDeath ? "dead" :
                    "unknown"));
            auto it = sLastOutlineState.find(networkEntityId);
            if (it == sLastOutlineState.end() || it->second != state) {
                sLastOutlineState[networkEntityId] = state;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "player_visuals.outline", std::to_string(networkEntityId),
                    submitted ? "mode_outline_drawn" : state.c_str(), 0,
                    nlohmann::json{
                        {"actor_id", networkEntityId},
                        {"is_local", isLocal},
                        {"teammate", teammate},
                        {"team_identity_known", teamIdentityKnown},
                        {"local_team", localTeam},
                        {"actor_team", resolvedActorTeam},
                        {"model_loaded", player.modelLoaded},
                        {"mode_forced", modeForcesTeamOutline},
                        {"outline_enabled", outlineEnabled},
                        {"outline_allowed", outlineAllowed},
                        {"thickness", outline->thickness},
                        {"world_thickness", worldThickness},
                        {"camera_distance", outlinePlan.cameraDistance},
                        {"camera_inside_actor_bounds", modulePlanned && outlinePlan.cameraInside != 0},
                        {"alpha", outlineAlpha},
                        {"visible_through_walls", outline->visibleThroughWalls},
                        {"drawn", submitted},
                        {"actor_rendering_generation", ModuleHost::instance().activeGeneration("actor-rendering")},
                        {"reason", state}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    if (drawable) {
        if (boundsRejected) {
            static std::unordered_map<uint32_t, uint64_t> sLastRejectMs;
            const uint64_t nowRejectMs = (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            const uint64_t previous = sLastRejectMs[networkEntityId];
            if (nowRejectMs - previous >= 1000) {
                sLastRejectMs[networkEntityId] = nowRejectMs;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "outline.rejected", player.avatarName(),
                    "outline skipped because posed geometry is outside sane actor bounds",
                    (uint32_t)player.movementSimulationTick,
                    nlohmann::json{{"actor_id", networkEntityId},
                                   {"avatar", player.avatarName()},
                                   {"actor", player.username},
                                   {"bounds_valid", bounds.valid},
                                   {"parts", bounds.parts},
                                   {"mesh_parts", bounds.meshBoundsParts},
                                   {"mesh_bounds_missing", bounds.meshBoundsMissing},
                                   {"actor_rendering_generation", ModuleHost::instance().activeGeneration("actor-rendering")},
                                   {"bounds_size", {bounds.size.x, bounds.size.y, bounds.size.z}},
                                   {"max_offset", bounds.maxOffset},
                                   {"max_previous_offset", bounds.maxPreviousOffset},
                                   {"max_world_extent", bounds.maxWorldExtent},
                                   {"max_part_scale", bounds.maxPartScale},
                                   {"radius", saneRadius},
                                   {"size_scale", player.sizeScale},
                                   {"camera_distance", glm::length(player.pos - cam.pos)}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            return;
        }
        r::pushState();
        r::enable(r::Capability::Blend);
        r::blendFunc(r::BlendFactor::SrcAlpha, r::BlendFactor::OneMinusSrcAlpha);
        if (outline->visibleThroughWalls)
            r::disable(r::Capability::DepthTest);
        else
            r::enable(r::Capability::DepthTest);
        r::depthMask(false);
        r::polygonMode(r::PolygonMode::Fill);
        r::enable(r::Capability::CullFace);
        r::cullFace(r::CullFaceMode::Front);
        const glm::vec3 outlineRgb = PlayerVisualsConfig::instance().effectiveOutlineColor(friendlyActor, outline->color);
        const glm::vec4 color(outlineRgb.r / 255.0f, outlineRgb.g / 255.0f,
                              outlineRgb.b / 255.0f, outlineAlpha);
        { MIMITA_PERF_SCOPE("Rendering::Actors::PlayerOutline");
          player.renderCurrentPose(r::worldShader().programObject(), view, proj, true, hideHead,
                                   true, worldThickness, color); }
        r::popState();
        Debug::logThrottled(Debug::Category::Render, "player_visuals_outline", 1.0f,
            "[PLAYER VISUALS] outline entity=%u category=%s throughWalls=%d thickness=%.2f world=%.3f",
            networkEntityId, isLocal ? "self" : (teammate ? "teammate" : "enemy"),
            outline->visibleThroughWalls ? 1 : 0, outline->thickness, worldThickness);
    }
    };

    auto drawCapsule = [&]() {
    if (gPlayerVisualLayerFilter != 0) return;
    if (visualLayersAllowed && capsule->enabled && capsule->alpha != 0.0f &&
        !(player.dead && outline->disappearOnDeath)) {
        const Capsule c = player.getCapsule();
        const glm::vec4 color(capsule->color.r / 255.0f, capsule->color.g / 255.0f,
                              capsule->color.b / 255.0f, capsule->alpha);
        r::pushState();
        if (capsule->visibleThroughWalls || !capsule->depthTest)
            r::disable(r::Capability::DepthTest);
        else
            r::enable(r::Capability::DepthTest);
        if (capsule->frontFaceCull || capsule->backFaceCull) {
            r::enable(r::Capability::CullFace);
            r::cullFace(capsule->frontFaceCull && capsule->backFaceCull
                            ? r::CullFaceMode::FrontAndBack
                            : (capsule->frontFaceCull ? r::CullFaceMode::Front
                                                      : r::CullFaceMode::Back));
        } else {
            r::disable(r::Capability::CullFace);
        }
        r::depthMask(capsule->depthWrite);
        const glm::vec3 axis = c.b - c.a;
        const float length = glm::length(axis);
        const glm::vec3 center = (c.a + c.b) * 0.5f;
        if (length > 0.001f)
            DebugVis::drawFilledCylinder(cam, center, axis, c.r * capsule->scale, length, color);
        DebugVis::drawFilledSphere(cam, c.a, c.r * capsule->scale, color);
        DebugVis::drawFilledSphere(cam, c.b, c.r * capsule->scale, color);
        r::popState();
    }
    };

    auto drawWireframe = [&]() {
    if (gPlayerVisualLayerFilter == 1 || gPlayerVisualLayerFilter == 3) return;
    if ((visualLayersAllowed || modeForcesTeamWireframe) &&
        (modeForcesTeamWireframe || wireframe->enabled) && wireframe->alpha != 0.0f &&
        !(player.dead && wireframe->disappearOnDeath) &&
        player.modelLoaded && !player.avatarName().empty()) {
        // Reject a stale/exploded pose rather than drawing a giant floating
        // outline. Normal avatars, including very large monsters, stay well
        // inside this bound; a failed avatar transition can produce part
        // transforms hundreds of metres from the actor.
        const ActorVisualBounds bounds = computeActorVisualBounds(player);
        const float saneRadius = std::max(64.0f, std::abs(player.sizeScale) * 64.0f);
        if (!bounds.valid || bounds.maxOffset > saneRadius ||
            bounds.maxWorldExtent > saneRadius * 2.0f) {
            static std::unordered_map<uint32_t, uint64_t> sLastRejectMs;
            const uint64_t now = (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            const uint64_t previous = sLastRejectMs[networkEntityId];
            if (now - previous >= 1000) {
                sLastRejectMs[networkEntityId] = now;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "wireframe.bounds_rejected", player.avatarName(),
                    "wireframe skipped because posed geometry is outside the sane actor bounds",
                    (uint32_t)player.movementSimulationTick,
                    nlohmann::json{{"actor_id", networkEntityId},
                                   {"avatar", player.avatarName()},
                                   {"actor", player.username},
                                   {"bounds_valid", bounds.valid},
                                   {"parts", bounds.parts},
                                   {"mesh_parts", bounds.meshBoundsParts},
                                   {"bounds_size", {bounds.size.x, bounds.size.y, bounds.size.z}},
                                   {"max_offset", bounds.maxOffset},
                                   {"max_previous_offset", bounds.maxPreviousOffset},
                                   {"max_world_extent", bounds.maxWorldExtent},
                                   {"max_part_scale", bounds.maxPartScale},
                                   {"radius", saneRadius},
                                   {"size_scale", player.sizeScale},
                                   {"model_loaded", player.modelLoaded},
                                   {"camera_distance", glm::length(player.pos - cam.pos)}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            return;
        }
        r::pushState();
        if (wireframe->visibleThroughWalls)
            r::disable(r::Capability::DepthTest);
        else
            r::enable(r::Capability::DepthTest);
        r::depthMask(false);
        r::polygonMode(r::PolygonMode::Line);
        r::lineWidth(wireframe->lineWidth);
        const glm::vec3 wireRgb = visualsConfig.effectiveWireframeColor(friendlyActor, wireframe->color);
        const glm::vec4 wireColor(wireRgb.r / 255.0f, wireRgb.g / 255.0f,
                                  wireRgb.b / 255.0f, wireframe->alpha);
        player.renderCurrentPose(r::worldShader().programObject(), view, proj, true, hideHead,
                                 true, 0.0f, wireColor);
        r::popState();
    }
    };

    std::array<bool, 4> drawn{};
    mimita_actor_rendering::DrawPlanV1 layerPlan{};
    std::fill(std::begin(layerPlan.requestedLayers), std::end(layerPlan.requestedLayers), 255);
    for (size_t i = 0; i < visuals.renderOrder.size() && i < 4; ++i) {
        const std::string& name = visuals.renderOrder[i];
        layerPlan.requestedLayers[i] = name == "trail" ? 0 : name == "capsule" ? 1 :
            name == "outline" ? 2 : name == "wireframe" ? 3 : 255;
    }
    const bool moduleLayerPlan = ModuleHost::instance().invokeEvent(
        mimita_module::EVENT_ACTOR_RENDER_DRAW_PLAN, &layerPlan, sizeof(layerPlan));
    const auto drawLayer = [&](const std::string& name) {
        if (name == "trail" && !drawn[0]) { drawn[0] = true; drawTrail(); }
        else if (name == "capsule" && !drawn[1]) { drawn[1] = true; drawCapsule(); }
        else if (name == "outline" && !drawn[2]) { drawn[2] = true; drawOutline(); }
        else if (name == "wireframe" && !drawn[3]) { drawn[3] = true; drawWireframe(); }
    };
    if (moduleLayerPlan) {
        static constexpr const char* names[] = {"trail", "capsule", "outline", "wireframe"};
        for (std::uint8_t layer : layerPlan.orderedLayers)
            if (layer < 4) drawLayer(names[layer]);
    } else {
        for (const std::string& name : visuals.renderOrder) drawLayer(name);
        for (const char* name : {"trail", "capsule", "outline", "wireframe"}) drawLayer(name);
    }

    // Render attached cosmetic meshes (hats etc.) on top of the body. Local
    // first person may hide the head and all attached cosmetics; remote actors
    // and third-person views keep them.
    const bool hideFirstPersonCosmetics = hideHead && gFirstPersonHideCosmetics;
    if (hideFirstPersonCosmetics) {
        static std::string lastHiddenActor;
        if (lastHiddenActor != player.username) {
            lastHiddenActor = player.username;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "first_person.head_hidden",
                player.username.empty() ? "local" : player.username,
                "local first-person head and attached cosmetics hidden", 0,
                nlohmann::json{
                    {"actor_id", networkEntityId},
                    {"actor", player.username},
                    {"head_hidden", true},
                    {"cosmetics_hidden", true}});
        }
    }
    if (!hideFirstPersonCosmetics) {
        MIMITA_PERF_SCOPE("Rendering::Actors::Cosmetics");
        CosmeticSystem::instance().renderCosmetics(player, view, proj);
    }

    // Reset ghost color
    if (player.renderGhost)
    {
        auto& prog = r::worldShader();
        auto colorLoc = prog.uniform("uColor");
        if (colorLoc >= 0)
            r::uniform4f(colorLoc, 1.0f, 1.0f, 1.0f, 1.0f);
    }
}

} // namespace

void setPlayerVisualDebugEnabled(bool enabled) { gPlayerVisualDebug = enabled; }
bool playerVisualDebugEnabled() { return gPlayerVisualDebug; }
void setFirstPersonHideCosmetics(bool enabled) { gFirstPersonHideCosmetics = enabled; }
bool firstPersonHideCosmetics() { return gFirstPersonHideCosmetics; }
void setPlayerVisualLayerFilter(int filter)
{
    gPlayerVisualLayerFilter = std::clamp(filter, 0, 3);
}
int playerVisualLayerFilter() { return gPlayerVisualLayerFilter; }
void requestPlayerVisualDump() { ++gPlayerVisualDumpGeneration; }

void beginPlayerTrailBatch()
{
    gTrailBatch.clear();
    if (gTrailBatch.capacity() < 6000)
        gTrailBatch.reserve(6000);
}

void drawPlayerTrailBatch(const Camera& cam)
{
    if (gTrailBatch.empty() || !gRenderer || !r::worldShader().ensureLoaded())
        return;

    static std::uint32_t vao = 0, vbo = 0;
    if (!vao) { vao = mimita::game::genVertexArray(); vbo = mimita::game::genBuffer(); }
    std::int32_t oldUseColor = 0;
    const auto useColorLoc = r::worldShader().uniform("uUseColor");
    if (useColorLoc >= 0) r::getUniformiv(r::worldShader().program(), useColorLoc, &oldUseColor, 1);
    r::pushState();
    r::useProgram(r::worldShader().program());
    const glm::mat4 model(1.0f), view = cam.getView();
    const glm::mat4 proj = cam.getProj((float)gRenderer->sceneWidth,
                                       (float)gRenderer->sceneHeight);
    r::uniformMatrix4fv(r::worldShader().uniform("model"), 1, &model[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("view"), 1, &view[0][0]);
    r::uniformMatrix4fv(r::worldShader().uniform("projection"), 1, &proj[0][0]);
    r::uniform1i(useColorLoc, 2);
    r::enable(r::Capability::DepthTest);
    r::enable(r::Capability::Blend);
    r::disable(r::Capability::CullFace);
    r::blendFunc(r::BlendFactor::SrcAlpha, r::BlendFactor::OneMinusSrcAlpha);
    r::depthMask(false);
    r::bindVertexArray(vao);
    r::bindBuffer(r::BufferTarget::Array, vbo);
    r::bufferData(r::BufferTarget::Array, vbo, gTrailBatch.data(),
                  static_cast<std::uint32_t>(gTrailBatch.size() * sizeof(TrailVertex)),
                  r::BufferUsage::Stream);
    r::vertexAttribPointer(0, 3, r::VertexType::Float, false, sizeof(TrailVertex),
                           static_cast<std::uint32_t>(offsetof(TrailVertex, position)));
    r::enableVertexAttribArray(0);
    r::vertexAttribPointer(3, 4, r::VertexType::Float, false, sizeof(TrailVertex),
                           static_cast<std::uint32_t>(offsetof(TrailVertex, color)));
    r::enableVertexAttribArray(3);
    r::disableVertexAttribArray(1);
    r::disableVertexAttribArray(2);
    r::drawArrays(r::Primitive::Triangles, 0,
                  static_cast<std::int32_t>(gTrailBatch.size()));
    static auto lastTrailBatchEvent = std::chrono::steady_clock::time_point{};
    const auto trailBatchNow = std::chrono::steady_clock::now();
    if (lastTrailBatchEvent == std::chrono::steady_clock::time_point{} ||
        trailBatchNow - lastTrailBatchEvent >= std::chrono::seconds(1)) {
        lastTrailBatchEvent = trailBatchNow;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "player_visuals.trail.batch", "player_trails",
            "camera-facing trail vertices submitted with culling disabled", 0,
            nlohmann::json{{"vertex_count", gTrailBatch.size()},
                           {"draw_submitted", true},
                           {"face_culling", false}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (useColorLoc >= 0) r::uniform1i(useColorLoc, oldUseColor);
    r::popState();
}

void renderPlayer(const Player& player, const Camera& cam)
{
    renderPlayerInternal(player, cam, 0, true, -1, -1);
}

void renderNetworkPlayer(
    const Player& player,
    const Camera& cam,
    uint32_t networkEntityId,
    bool isLocal,
    int localTeam,
    int actorTeam)
{
    renderPlayerInternal(player, cam, networkEntityId, isLocal, localTeam, actorTeam);
}
