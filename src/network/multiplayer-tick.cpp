// build cache refresh 2026-11-24
// 08 24 2026, 10 50
/* purpose
* Owns client multiplayer tick IO, packet receive dispatch, snapshot processing, and input sends.
* Converts local shared movement state into Stage 3A client movement reports.
* Keeps local and remote snapshot lifecycle filtering consistent across legacy and chunked snapshots.
* Does NOT define server validation policy, render interpolation math, or packet binary layouts.
* Does NOT own physics simulation, weapon runtime reconciliation internals, or server authority.
* Does NOT apply stale local snapshots before lifecycle checks pass.
* Rule: R-NET-JOIN-01 (report the exact initial-join timeout stage).
*/

#include "entities/player-geometry.h"
#include "network/avatar-transfer.h"
#include "entities/actor-body.h"
#include "entities/actor-part-transforms.h"
#include "replay/replay.h"
#include "network/schema/packet-vehicle.h"
#include "network/schema/packet-snapshot.h"
#include "network/schema/packet-session.h"
#include "network/schema/packet-player.h"
#include "network/schema/packet-physical.h"
#include "network/schema/packet-luau.h"
#include "network/schema/packet-input.h"
#include "network/schema/packet-ids.h"
#include "network/schema/packet-header.h"
#include "network/schema/packet-gamemode.h"
#include "network/schema/packet-common.h"
#include "network/schema/packet-combat.h"
#include "entities/luau-rig-replication.h"
#include "ragdoll/ragdoll-replication.h"
#include "network/schema/packet-chat.h"
#include "network/schema/packet-avatar.h"
#include "network/multiplayer-context.h"
#include "network/local-gameplay-readiness.h"
#include "audio/audio.h"
#include "network/network-events.h"
#include "game/socket-bridge-module.h"
#include "game/resident-state-module.h"
#include "interaction/interaction-system.h"
#include "luau/luau-script-host.h"
#include "luau/luau-session-state.h"
#include "motion/motion-policy.h"
#include "network/script-sound-codes.h"
#include "network/schema/packet-rpg-profile.h"
#include "network/packet-route.h"
#include "duel/duel-queue.h"
#include "network/community-match-client.h"
#include "rpg/rpg-profile-store.h"
#include "terminal/rpg-profile-commands.h"
#include "profile/local-profile-system.h"
#include "network/server-gamemode.h"
#include "gamemode/gamemode.h"
#include "gamemode/map-config.h"
#include "network/snapshot-chunks.h"
#include "network/remote-entity-lifecycle.h"
#include "network/badconn/badconn.h"
#include "network/reconnect-visuals.h"
#include "avatar/avatar.h"
#include "config/player-settings.h"
#include "config/networking-config.h"
#include "config/camera-config.h"
#include "auth/auth-system.h"
#include "website/api-client.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "perf/perf-spike.h"
#include "terminal/terminal-state.h"
#include "devtools/terminal.h"
#include "devtools/scenario-player.h"
#include "gui/hud/chat-history.h"
#include "gui/hud/chat-window.h"
#include "gui/hud/chat-bubble.h"
#include "gui/hud/world-labels.h"
#include "world/world.h"
#include "entities/player.h"
#include "entities/luau-animation-authoring.h"
#include "impact/destructible-async-cut.h"
#include "ragdoll/ragdoll-mode.h"
#include "replay/replay-scene.h"
#include "notifications/notifications.h"
#include "effects/effect-part.h"
#include "gamemode/disaster-environment.h"
#include "gui/hud/reward-popup.h"
#include "killfeed/killfeed.h"
#include "npc/npc-avatar.h"
#include "gui/password-popup.h"
#include "entities/player-avatar-animations.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
#include <optional>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <nlohmann/json.hpp>

namespace MimitaNet {

namespace {

// R-REWARD-VISUAL-01: one presentation-only collection effect. Every client
// runs this from the authoritative kill event; it changes no reward state.
void spawnRpgRewardEffect(const glm::vec3& position)
{
    auto& effects = EffectPartSystem::instance();
    for (int i = 0; i < 3; ++i) {
        EffectPart beam{};
        beam.position = position + glm::vec3(0.0f, 0.25f + 0.35f * (float)i, 0.0f);
        beam.endPosition = beam.position + glm::vec3(0.0f, 2.4f, 0.0f);
        beam.color = glm::vec3(1.0f, 0.82f, 0.22f);
        beam.endColor = glm::vec3(1.0f, 0.55f, 0.08f);
        beam.useEndColor = true;
        beam.beam = true;
        beam.thickness = 0.09f;
        beam.endThickness = 0.02f;
        beam.lifetime = 0.55f;
        beam.maxLifetime = 0.55f;
        beam.alpha = 0.95f;
        beam.endAlpha = 0.0f;
        beam.useEndAlpha = true;
        beam.replayType = "rpg_reward";
        beam.label = "rpg.reward";
        effects.spawn(beam);
    }
}

std::string chatUtcNow()
{
    const std::time_t now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    std::tm utc{};
    gmtime_s(&utc, &now);
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return buf;
}

// A snapshot tick gap larger than this (~500ms of missed snapshots) means a
// blackout/reconnect, not ordinary packet loss. It arms the client's post-gap
// resync so the local player snaps back to the server's authoritative position.
constexpr uint32_t POST_GAP_RESYNC_TICKS = 30;
// How long the post-gap resync stays armed after the gap is detected.
constexpr uint64_t POST_GAP_RESYNC_WINDOW_MS = 1000;

struct ClientRpgProfileAssembly {
    uint64_t revision = 0;
    uint64_t touchedMs = 0;
    uint32_t ownerPlayerId = 0;
    uint32_t totalBytes = 0;
    uint32_t receivedBytes = 0;
    uint16_t chunkCount = 0;
    std::vector<std::vector<uint8_t>> chunks;
};
std::unordered_map<const MultiplayerContext*,
    std::map<std::pair<uint32_t, uint64_t>, ClientRpgProfileAssembly>>
    gClientRpgProfileAssemblies;

void processRpgProfileChunk(MultiplayerContext& ctx,
                            const RpgProfileChunkPacket& packet,
                            uint64_t now)
{
    if (packet.kind != RPG_PROFILE_BROADCAST || packet.ownerPlayerId == 0 ||
        packet.totalBytes == 0 || packet.totalBytes > RPG_PROFILE_MAX_SNAPSHOT_BYTES ||
        packet.chunkCount == 0 || packet.chunkCount > RPG_PROFILE_MAX_CHUNKS ||
        packet.chunkCount != (packet.totalBytes + RPG_PROFILE_CHUNK_BYTES - 1) /
                                 RPG_PROFILE_CHUNK_BYTES ||
        packet.chunkIndex >= packet.chunkCount ||
        packet.payloadBytes > RPG_PROFILE_CHUNK_BYTES ||
        packet.payloadBytes != std::min<uint32_t>(RPG_PROFILE_CHUNK_BYTES,
            packet.totalBytes - packet.chunkIndex * RPG_PROFILE_CHUNK_BYTES))
        return;

    if (!mpAcceptReliableEventOnce(ctx, packet.eventId, packet.eventSessionId))
        return;
    auto& playerAssemblies = gClientRpgProfileAssemblies[&ctx];
    for (auto it = playerAssemblies.begin(); it != playerAssemblies.end();) {
        if (now - it->second.touchedMs > 30000)
            it = playerAssemblies.erase(it);
        else
            ++it;
    }
    const auto key = std::make_pair(packet.ownerPlayerId, packet.profileRevision);
    auto found = playerAssemblies.find(key);
    if (found == playerAssemblies.end()) {
        if (playerAssemblies.size() >= 8) {
            auto oldest = std::min_element(playerAssemblies.begin(),
                playerAssemblies.end(), [](const auto& a, const auto& b) {
                    return a.second.touchedMs < b.second.touchedMs;
                });
            if (oldest != playerAssemblies.end()) playerAssemblies.erase(oldest);
        }
        ClientRpgProfileAssembly fresh;
        fresh.revision = packet.profileRevision;
        fresh.ownerPlayerId = packet.ownerPlayerId;
        fresh.totalBytes = packet.totalBytes;
        fresh.chunkCount = packet.chunkCount;
        fresh.chunks.resize(packet.chunkCount);
        found = playerAssemblies.emplace(key, std::move(fresh)).first;
    }
    auto& assembly = found->second;
    if (assembly.totalBytes != packet.totalBytes ||
        assembly.chunkCount != packet.chunkCount)
        return;
    assembly.touchedMs = now;
    auto& chunk = assembly.chunks[packet.chunkIndex];
    if (chunk.empty()) {
        chunk.assign(packet.payload, packet.payload + packet.payloadBytes);
        assembly.receivedBytes += packet.payloadBytes;
    }
    if (assembly.receivedBytes != assembly.totalBytes) return;

    std::string text;
    text.reserve(assembly.totalBytes);
    for (const auto& part : assembly.chunks)
        text.append(reinterpret_cast<const char*>(part.data()), part.size());
    const uint32_t owner = assembly.ownerPlayerId;
    const uint64_t revision = assembly.revision;
    playerAssemblies.erase(key);
    if (playerAssemblies.empty()) gClientRpgProfileAssemblies.erase(&ctx);
    try {
        const auto root = nlohmann::json::parse(text);
        if (!root.is_object() || root.value("revision", uint64_t{0}) != revision ||
            !root.contains("gold") || !root["gold"].is_number_integer() ||
            !root.contains("xp") || !root["xp"].is_number_integer() ||
            !root.contains("playtime_ticks") ||
            !root["playtime_ticks"].is_number_integer() ||
            !root.contains("items") || !root["items"].is_object() ||
            root["items"].size() > 512)
            return;
        RpgProfileState profile;
        profile.revision = revision;
        profile.gold = root["gold"].get<int64_t>();
        profile.xp = root["xp"].get<int64_t>();
        profile.playtimeTicks = root["playtime_ticks"].get<int64_t>();
        for (auto it = root["items"].begin(); it != root["items"].end(); ++it) {
            if (!it.value().is_number_integer()) return;
            profile.items.emplace(it.key(), it.value().get<int64_t>());
        }
        const std::string world = ctx.requiredMapId;
        if (world.empty()) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Errors,
                "rpg.profile.sync.rejected", "player:" + std::to_string(owner),
                "profile snapshot has no accepted session world identity",
                ctx.tick,
                {{"player_id", owner}, {"revision", revision},
                 {"reason_code", "missing_session_world"},
                 {"bytes", text.size()}},
                __FILE__, __LINE__, __FUNCTION__);
            return;
        }
        auto& store = RpgProfileStore::instance();
        std::string localName = LocalProfileSystem::instance().currentUsername();
        if (localName.empty()) localName = "local-player";
        store.setScope(world, localName);
        if (!store.storeSessionProfile(world, owner, profile)) return;
        const bool local = owner == ctx.localPlayerId;
        const bool applied = local && store.applyCurrentProfileSnapshot(profile);
        if (local && applied) ctx.rpgProfilePublished = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "rpg.profile.sync.applied", "player:" + std::to_string(owner),
            "complete RPG profile revision reassembled", ctx.tick,
            {{"player_id", owner}, {"revision", revision}, {"world", world},
             {"bytes", text.size()}, {"item_types", profile.items.size()},
             {"local_profile", local}, {"local_applied", applied}},
            __FILE__, __LINE__, __FUNCTION__);
    } catch (...) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Errors,
            "rpg.profile.sync.rejected", "player:" + std::to_string(owner),
            "malformed complete RPG profile revision", ctx.tick,
            {{"player_id", owner}, {"revision", revision}, {"bytes", text.size()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

// Runtime run/build identity differences are diagnostic metadata, not a
// connection security boundary. A locally hosted server or a restarted
// dev-loop server can legitimately differ from the client's launch identity.
// Warn once in the journal and continue; protocol/version validation already
// decided whether the transport is compatible.
void warnServerIdentityMismatch(MultiplayerContext& ctx, const char* stage,
                                const char* expectedRunId,
                                const char* expectedBuildId,
                                const char* actualRunId,
                                const char* actualBuildId)
{
    const bool runDiffers =
        expectedRunId && *expectedRunId &&
        std::string(expectedRunId) != (actualRunId ? actualRunId : "");
    const bool buildDiffers =
        expectedBuildId && *expectedBuildId &&
        std::string(expectedBuildId) != (actualBuildId ? actualBuildId : "");
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "network.server-identity-warning", "", 
        "runtime identity metadata differs; connection continues",
        ctx.tick,
        {{"stage", stage ? stage : ""},
         {"expected_run_id", expectedRunId ? expectedRunId : ""},
         {"actual_run_id", actualRunId ? actualRunId : ""},
         {"expected_build_id", expectedBuildId ? expectedBuildId : ""},
         {"actual_build_id", actualBuildId ? actualBuildId : ""},
         {"run_differs", runDiffers},
         {"build_differs", buildDiffers},
         {"blocked", false}},
        __FILE__, __LINE__, __FUNCTION__);
    printf("[NET CONNECT] identity warning stage=%s expectedRun=%s "
           "actualRun=%s expectedBuild=%s actualBuild=%s; continuing\n",
           stage ? stage : "",
           expectedRunId ? expectedRunId : "",
           actualRunId ? actualRunId : "",
           expectedBuildId ? expectedBuildId : "",
           actualBuildId ? actualBuildId : "");
}

std::optional<bool> activeModeGoldPopupOverride()
{
    const auto& match = CommunityMatchClient::instance();
    if (match.mode().empty()) return std::nullopt;
    const auto& presentation = GamemodeRegistry::instance().get(match.mode()).presentation;
    if (!presentation.hasGoldRewardPopup) return std::nullopt;
    return presentation.goldRewardPopup;
}

void processMapConfigSnapshotPacket(
    MultiplayerContext& ctx, const MapConfigSnapshotPacket& packet)
{
    const uint32_t chunkBytes = packet.chunkBytes;
    const uint32_t totalBytes = packet.totalBytes;
    const std::string mapId(
        packet.mapId, strnlen(packet.mapId, sizeof(packet.mapId)));
    if (mapId.empty() || chunkBytes > sizeof(packet.data) ||
        totalBytes == 0 || totalBytes > MAP_CONFIG_SNAPSHOT_MAX_BYTES ||
        packet.offset > totalBytes ||
        chunkBytes > totalBytes - packet.offset)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map.geometry.snapshot.rejected", mapId,
            "invalid map config snapshot fragment", ctx.tick,
            {{"map", mapId}, {"offset", packet.offset},
             {"chunk_bytes", chunkBytes}, {"total_bytes", totalBytes}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }

    auto& assembly = ctx.mapConfigSnapshotAssembly;
    const bool sameSnapshot =
        assembly.active && assembly.mapId == mapId &&
        assembly.configRevision == packet.configRevision &&
        assembly.geometryRevision == packet.geometryRevision &&
        assembly.geometrySignature == packet.geometrySignature &&
        assembly.contentHash == packet.contentHash &&
        assembly.totalBytes == totalBytes;
    if (!sameSnapshot) {
        if (assembly.active) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map.geometry.snapshot.superseded", mapId,
                "newer map config snapshot replaced an incomplete one", ctx.tick,
                {{"map", mapId}, {"old_hash", assembly.contentHash},
                 {"new_hash", packet.contentHash}});
        }
        assembly = MultiplayerContext::MapConfigSnapshotAssembly{};
        assembly.active = true;
        assembly.mapId = mapId;
        assembly.configRevision = packet.configRevision;
        assembly.geometryRevision = packet.geometryRevision;
        assembly.geometrySignature = packet.geometrySignature;
        assembly.contentHash = packet.contentHash;
        assembly.totalBytes = totalBytes;
        assembly.startedMs = nowMs();
        assembly.bytes.assign(totalBytes, 0);
    }

    std::memcpy(assembly.bytes.data() + packet.offset, packet.data, chunkBytes);
    assembly.receivedBytes += chunkBytes;
    if (assembly.receivedBytes < assembly.totalBytes)
        return;

    const std::string json(assembly.bytes.begin(), assembly.bytes.end());
    const uint64_t actualHash = mapConfigContentHash(json);
    if (actualHash != assembly.contentHash) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map.geometry.snapshot.rejected", mapId,
            "map config snapshot content hash mismatch", ctx.tick,
            {{"map", mapId}, {"expected_hash", assembly.contentHash},
             {"actual_hash", actualHash}, {"bytes", totalBytes}},
            __FILE__, __LINE__, __FUNCTION__);
        assembly = MultiplayerContext::MapConfigSnapshotAssembly{};
        return;
    }

    MultiplayerContext::PendingMapConfigSnapshot pending;
    pending.mapId = assembly.mapId;
    pending.configRevision = assembly.configRevision;
    pending.geometryRevision = assembly.geometryRevision;
    pending.geometrySignature = assembly.geometrySignature;
    pending.contentHash = assembly.contentHash;
    pending.json = std::move(json);
    ctx.pendingMapConfigSnapshot = std::move(pending);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map.geometry.snapshot.received", assembly.mapId,
        "authoritative map config snapshot assembled; awaiting safe apply",
        ctx.tick,
        {{"map", assembly.mapId},
         {"config_revision", assembly.configRevision},
         {"geometry_revision", assembly.geometryRevision},
         {"geometry_signature", assembly.geometrySignature},
         {"bytes", assembly.totalBytes}});
    assembly = MultiplayerContext::MapConfigSnapshotAssembly{};
}

// R-LUAU-PROMPT-01 / R-LUAU-REMOTE-01 receive side. Reassembly state is
// file-static (one client context per process) so multiplayer-context.h
// does not change. Mirrors processMapConfigSnapshotPacket validation.
// issue-968b4a30abcf: snapshot kinds may interleave on map-ready and reliable
// chunks may be retransmitted; keep one bounded incomplete assembly per kind
// and count unique byte coverage so a kind cannot be superseded by another
// kind or completed early by duplicates.
struct LuauSnapshotAssembly
{
    uint32_t eventSessionId = 0;
    uint64_t revision = 0;
    uint64_t contentHash = 0;
    uint32_t totalBytes = 0;
    uint32_t receivedBytes = 0;
    std::string bytes;
    std::vector<uint8_t> receivedBits;
};

std::map<uint8_t, LuauSnapshotAssembly> gLuauSnapshotAssemblies;

void applyCompletedLuauSnapshot(MultiplayerContext& ctx, uint8_t kind,
                                uint64_t revision,
                                const std::string& jsonText)
{
    using Json = nlohmann::json;
    Json payload;
    try
    {
        payload = Json::parse(jsonText);
    }
    catch (const std::exception&)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "luau.snapshot.rejected", "client",
            "luau snapshot payload is not valid JSON", ctx.tick,
            {{"kind", static_cast<int>(kind)}, {"revision", revision}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }
    if (kind == LUAU_SNAPSHOT_KIND_CLIENT_PROJECT)
    {
        const std::string projectId =
            payload.value("project_id", std::string());
        const std::string revisionText =
            payload.value("revision", std::string());
        LuauScriptHost::applyRemoteClientProject(projectId, jsonText,
                                                 revisionText);
        return;
    }
    if (kind == LuauMotionPolicy::kLuauMotionSnapshotKind)
    {
        LuauMotionPolicy::applyReplicatedJson(payload, revision, ctx.tick);
        return;
    }
    if (kind == WorldLabels::kSnapshotKind)
    {
        WorldLabels::applyClientSnapshot(payload, revision, ctx.tick);
        return;
    }
    if (kind == LUAU_SNAPSHOT_KIND_MAP_VOTE)
    {
        LuauScriptHost::applyRemoteMapVote(jsonText, revision, ctx.tick);
        return;
    }
    if (kind == LUAU_SNAPSHOT_KIND_WEAPON_DEFINITIONS)
    {
        LuauScriptHost::applyRemoteWeaponDefinitions(jsonText, revision,
                                                     ctx.tick);
        return;
    }
    if (kind == LUAU_SNAPSHOT_KIND_TOOL_VISUALS)
    {
        LuauScriptHost::applyRemoteToolVisuals(jsonText, revision, ctx.tick);
        return;
    }
    if (kind == LUAU_SNAPSHOT_KIND_SESSION_STATE)
    {
        LuauSession::clientApplyState(jsonText, revision, ctx.localPlayerId,
                                      ctx.tick);
        return;
    }
    // Interactions: presentation-only prompts. The server stays the
    // activation authority; F still reaches it through the input packet.
    const std::string owner = "luau-remote";
    InteractionSystem& interactions = InteractionSystem::instance();
    interactions.clearOwner(owner);
    uint32_t registered = 0;
    if (payload.contains("targets") && payload["targets"].is_array())
    {
        for (const Json& entry : payload["targets"])
        {
            if (!entry.value("enabled", true))
                continue;
            InteractionTarget target;
            target.owner = owner;
            const std::string label = entry.value("label", std::string());
            const std::string tag = entry.value("tag", std::string());
            target.label = !label.empty() ? label
                           : (!tag.empty() ? tag : "Interact");
            const glm::vec3 position(
                static_cast<float>(entry.value("x", 0.0)),
                static_cast<float>(entry.value("y", 0.0)),
                static_cast<float>(entry.value("z", 0.0)));
            target.promptOrigin = position + glm::vec3(0.0f, 0.0f, 1.2f);
            target.interactOrigin = position;
            target.radius = static_cast<float>(entry.value("radius", 2.0));
            if (!(target.radius > 0.0f))
                target.radius = 2.0f;
            // Priority 2: an active script prompt wins selection over
            // ambient map prompts when both are in range (score is
            // priority-dominated in InteractionSystem::selected).
            target.priority = 2;
            target.enabled = true;
            const uint32_t targetId =
                static_cast<uint32_t>(entry.value("id", 0));
            const std::string targetLabel = target.label;
            target.activate =
                [targetId, targetLabel](const InteractionContext&) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::General,
                        StructuredLevel::Important,
                        "luau.remote_interaction.prompt_activated", "client",
                        "remote luau prompt activated locally; server "
                        "activation follows the shared interact input",
                        0,
                        {{"target", targetId}, {"label", targetLabel}},
                        __FILE__, __LINE__, __FUNCTION__);
                    return true;
                };
            interactions.add(std::move(target));
            ++registered;
        }
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "luau.interactions.received", "client",
        "script interaction targets registered for prompts", ctx.tick,
        {{"revision", revision}, {"registered", registered}},
        __FILE__, __LINE__, __FUNCTION__);
}

void processLuauSnapshotPacket(MultiplayerContext& ctx,
                               const LuauSnapshotPacket& packet)
{
    const uint32_t chunkBytes = packet.chunkBytes;
    const uint32_t totalBytes = packet.totalBytes;
    if ((packet.snapshotKind != LUAU_SNAPSHOT_KIND_CLIENT_PROJECT &&
         packet.snapshotKind != LUAU_SNAPSHOT_KIND_INTERACTIONS &&
         packet.snapshotKind != LUAU_SNAPSHOT_KIND_MAP_VOTE &&
         packet.snapshotKind != LUAU_SNAPSHOT_KIND_WEAPON_DEFINITIONS &&
         packet.snapshotKind != LUAU_SNAPSHOT_KIND_TOOL_VISUALS &&
         packet.snapshotKind != LUAU_SNAPSHOT_KIND_SESSION_STATE &&
         packet.snapshotKind != WorldLabels::kSnapshotKind &&
         packet.snapshotKind != LuauMotionPolicy::kLuauMotionSnapshotKind) ||
        chunkBytes > sizeof(packet.data) || totalBytes == 0 ||
        totalBytes > LUAU_SNAPSHOT_MAX_BYTES ||
        packet.offset > totalBytes ||
        chunkBytes > totalBytes - packet.offset)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "luau.snapshot.rejected", "client",
            "invalid luau snapshot fragment", ctx.tick,
            {{"kind", static_cast<int>(packet.snapshotKind)},
             {"offset", packet.offset},
             {"chunk_bytes", chunkBytes},
             {"total_bytes", totalBytes}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }
    auto& assemblies = gLuauSnapshotAssemblies;
    auto found = assemblies.find(packet.snapshotKind);
    if (found != assemblies.end())
    {
        LuauSnapshotAssembly& existing = found->second;
        const bool sameSnapshot =
            existing.eventSessionId == packet.eventSessionId &&
            existing.revision == packet.revision &&
            existing.contentHash == packet.contentHash &&
            existing.totalBytes == totalBytes;
        if (!sameSnapshot)
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "luau.snapshot.superseded", "client",
                "newer luau snapshot replaced an incomplete one", ctx.tick,
                {{"kind", static_cast<int>(packet.snapshotKind)},
                 {"old_hash", existing.contentHash},
                 {"new_hash", packet.contentHash},
                 {"old_revision", existing.revision},
                 {"new_revision", packet.revision}},
                __FILE__, __LINE__, __FUNCTION__);
            assemblies.erase(found);
            found = assemblies.end();
        }
    }
    if (found == assemblies.end())
    {
        LuauSnapshotAssembly fresh;
        fresh.eventSessionId = packet.eventSessionId;
        fresh.revision = packet.revision;
        fresh.contentHash = packet.contentHash;
        fresh.totalBytes = totalBytes;
        fresh.bytes.assign(totalBytes, '\0');
        fresh.receivedBits.assign((totalBytes + 7u) / 8u, 0u);
        found = assemblies.emplace(packet.snapshotKind, std::move(fresh)).first;
    }
    LuauSnapshotAssembly& assembly = found->second;
    std::memcpy(assembly.bytes.data() + packet.offset, packet.data,
                chunkBytes);
    for (uint32_t i = packet.offset;
         i < packet.offset + chunkBytes; ++i)
    {
        uint8_t& bits = assembly.receivedBits[i >> 3];
        const uint8_t mask = static_cast<uint8_t>(1u << (i & 7u));
        if ((bits & mask) == 0)
        {
            bits |= mask;
            ++assembly.receivedBytes;
        }
    }
    if (assembly.receivedBytes < assembly.totalBytes)
        return;
    const std::string jsonText = assembly.bytes;
    const uint64_t actualHash = mapConfigContentHash(jsonText);
    const uint8_t kind = packet.snapshotKind;
    const uint64_t revision = assembly.revision;
    assemblies.erase(found);
    if (actualHash != packet.contentHash)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "luau.snapshot.rejected", "client",
            "luau snapshot content hash mismatch", ctx.tick,
            {{"kind", static_cast<int>(kind)},
             {"expected_hash", packet.contentHash},
             {"actual_hash", actualHash},
             {"bytes", totalBytes},
             {"revision", revision}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "luau.snapshot.received", "client",
        "luau snapshot assembled", ctx.tick,
        {{"kind", static_cast<int>(kind)},
         {"revision", revision},
         {"bytes", totalBytes}},
        __FILE__, __LINE__, __FUNCTION__);
    applyCompletedLuauSnapshot(ctx, kind, revision, jsonText);
}

void logClientSnapshotDiagnostics(MultiplayerContext& ctx,
                                  uint32_t snapshotTick,
                                  uint64_t tickGap,
                                  size_t entityCount,
                                  size_t packetBytes,
                                  uint32_t chunkCount,
                                  const char* transport)
{
    const uint64_t now = nowMs();
    if (ctx.lastSnapshotDiagnosticsMs != 0 &&
        now - ctx.lastSnapshotDiagnosticsMs < 1000)
        return;
    ctx.lastSnapshotDiagnosticsMs = now;
    const uint64_t interarrivalMs = ctx.lastSnapshotDiagnosticArrivalMs == 0
        ? 0 : (now >= ctx.lastSnapshotDiagnosticArrivalMs
            ? now - ctx.lastSnapshotDiagnosticArrivalMs : 0);
    ctx.lastSnapshotDiagnosticArrivalMs = now;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "network.client.snapshot.applied", "", "complete authoritative snapshot applied",
        snapshotTick,
        {{"transport", transport},
         {"snapshot_tick", snapshotTick},
         {"tick_gap", tickGap},
         {"packet_bytes", packetBytes},
         {"chunk_count", chunkCount},
         {"entity_count", entityCount},
         {"remote_players", ctx.remotePlayers.size()},
         {"remote_npcs", ctx.remoteNpcs.size()},
         {"snapshots_received", ctx.snapshotsReceived},
         {"snapshots_missed", ctx.snapshotsMissed},
         {"snapshot_interarrival_ms", interarrivalMs},
         {"server_tick", ctx.latestServerTick}},
        __FILE__, __LINE__, __FUNCTION__);

    {
        NetworkEvents::Context context;
        context.connectionId = ctx.connectionAttemptId;
        context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
        context.playerId = ctx.localPlayerId;
        context.role = "client";
        context.transport = transport;
        context.serverAddress = ctx.serverAddress;
        context.roomCode = ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode;
        NetworkEvents::emit(
            context, "network.client.snapshot.received", "received", "ok",
            "complete_snapshot", "network.client.snapshot.applied", snapshotTick,
            nlohmann::json{{"snapshot_tick", snapshotTick},
                           {"tick_gap", tickGap},
                           {"packet_bytes", packetBytes},
                           {"chunk_count", chunkCount},
                           {"entity_count", entityCount},
                           {"snapshot_interarrival_ms", interarrivalMs}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    static bool firstSnapshotForGeneration = true;
    if (firstSnapshotForGeneration)
    {
        firstSnapshotForGeneration = false;
        NetworkEvents::Context context;
        context.connectionId = ctx.connectionAttemptId;
        context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
        context.playerId = ctx.localPlayerId;
        context.role = "client";
        context.transport = transport;
        context.serverAddress = ctx.serverAddress;
        context.roomCode = ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode;
        NetworkEvents::emit(
            context, "game.generation.first_snapshot", "applied", "ok",
            "first_generation_snapshot", "network.client.snapshot.received",
            snapshotTick,
            nlohmann::json{{"snapshot_tick", snapshotTick},
                           {"entity_count", entityCount}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (tickGap > 1)
    {
        NetworkEvents::Context context;
        context.connectionId = ctx.connectionAttemptId;
        context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
        context.playerId = ctx.localPlayerId;
        context.role = "client";
        context.transport = transport;
        context.serverAddress = ctx.serverAddress;
        context.roomCode = ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode;
        NetworkEvents::emit(
            context, "network.client.snapshot.gap", "received", "degraded",
            "snapshot_tick_gap", "network.client.health.waiting", snapshotTick,
            nlohmann::json{{"snapshot_tick", snapshotTick},
                           {"tick_gap", tickGap},
                           {"snapshots_missed", ctx.snapshotsMissed},
                           {"snapshot_interarrival_ms", interarrivalMs},
                           {"server_tick", ctx.latestServerTick}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

MimitaVip::VipAppearance vipAppearanceFromEntity(const SnapshotEntity& entity)
{
    return MimitaVip::appearanceFromBytes(
        entity.vipTier, entity.vipStyleKind, entity.vipColorR,
        entity.vipColorG, entity.vipColorB, entity.vipFlags);
}

uint32_t movementReportFlagsFromMpInput(const MpInput& input)
{
    uint32_t flags = 0;
    if (input.onGround)
        flags |= MOVEMENT_REPORT_ON_GROUND;
    if (input.stableOnGround)
        flags |= MOVEMENT_REPORT_STABLE_ON_GROUND;
    if (input.hasWorldContact)
        flags |= MOVEMENT_REPORT_HAS_WORLD_CONTACT;
    if (input.realWorldContactThisFrame)
        flags |= MOVEMENT_REPORT_REAL_WORLD_CONTACT;
    if (input.airJumpArmed)
        flags |= MOVEMENT_REPORT_AIR_JUMP_ARMED;
    if (input.airJumpLocked)
        flags |= MOVEMENT_REPORT_AIR_JUMP_LOCKED;
    if (input.dashAvailable)
        flags |= MOVEMENT_REPORT_DASH_AVAILABLE;
    if (input.dashMomentumProtectionActive)
        flags |= MOVEMENT_REPORT_DASH_PROTECTED;
    if (input.downDashAvailable)
        flags |= MOVEMENT_REPORT_DOWN_DASH_AVAILABLE;
    if (input.freezeActive)
        flags |= MOVEMENT_REPORT_FREEZE_ACTIVE;
    if (input.freezeAvailable)
        flags |= MOVEMENT_REPORT_FREEZE_AVAILABLE;
    if (input.groundReturnAvailable)
        flags |= MOVEMENT_REPORT_GROUND_RETURN_AVAILABLE;
    if (input.jumpHeld)
        flags |= MOVEMENT_REPORT_JUMP_HELD;
    if (input.dashPressed)
        flags |= MOVEMENT_REPORT_DASH_PRESSED;
    if (input.downDashPressed)
        flags |= MOVEMENT_REPORT_DOWN_DASH_PRESSED;
    if (input.freezeHeld)
        flags |= MOVEMENT_REPORT_FREEZE_HELD;
    if (input.flyUp)
        flags |= MOVEMENT_REPORT_FLY_UP;
    if (input.flyDown)
        flags |= MOVEMENT_REPORT_FLY_DOWN;
    if (input.flyFast)
        flags |= MOVEMENT_REPORT_FLY_FAST;
    if (input.secondaryHeld)
        flags |= INPUT_MOVEMENT_FLAG_SECONDARY_HELD;
    return flags;
}

static void eraseLocalReplica(MultiplayerContext& ctx, uint32_t entityId,
                              const char* reason)
{
    if (entityId == 0)
        return;
    const bool hadPlayer = ctx.remotePlayers.erase(entityId) != 0;
    const bool hadInterp = ctx.remotePlayerInterpolation.erase(entityId) != 0;
    ctx.remoteRagdoll.erase(entityId);
    RagdollModeSystem::instance().clearReplicatedBody(entityId);
    if (hadPlayer || hadInterp)
    {
        printf("[CLIENT LOCAL REPLICA DROP] playerId=%u entityId=%u reason=%s\n",
               ctx.localPlayerId, entityId, reason);
    }
}

// ── Shared snapshot entity processing ──────────────────────────────
// Called by both legacy (SnapshotPacket) and chunked (CompactEntityData)
// snapshot paths.  Handles local-player state, remote-player/NPC creation,
// interpolation, and cleanup of missing entities.
static void processSnapshotEntities(
    MultiplayerContext& ctx,
    const SnapshotEntity* entities,
    uint32_t entityCount,
    uint32_t serverTick,
    float dt,
    const char* sourceName)
{
    MIMITA_PERF_SCOPE("Network::SnapshotApply");
    // ── Authoritative membership ordering gate ──────────────────────────
    // A snapshot older than the newest already-applied membership snapshot
    // must NOT create, destroy, remove, or revive remote entities. It may
    // only feed interpolation history (which independently rejects stale
    // transform samples). Out-of-order snapshots are never allowed to
    // reconcile world membership against newer state.
    const bool membershipAllowed = snapshotMayMutateMembership(
        serverTick, ctx.latestAppliedMembershipTick);
    if (!membershipAllowed)
    {
        Debug::logThrottled(
            Debug::Category::Networking,
            "snapshot-membership-skip",
            0.25f,
            "[SNAPSHOT MEMBERSHIP SKIP] tick=%u latestAppliedMembershipTick=%u "
            "reason=older-than-current-membership\n",
            serverTick, ctx.latestAppliedMembershipTick);
    }

    const auto& lifecycleCfg =
        NetworkingConfig::instance().data().remoteEntityLifecycle;

    // Reusable membership scratch. The old per-snapshot unordered_maps
    // allocated buckets and nodes every authority update, showing up as
    // Network::ReceivePoll allocation spikes in the 200 ms performance slices.
    static thread_local std::vector<uint32_t> seenPlayers;
    static thread_local std::vector<uint32_t> seenNpcs;
    seenPlayers.clear();
    seenNpcs.clear();
    seenPlayers.reserve(16);
    seenNpcs.reserve(16);
    auto wasSeen = [](const std::vector<uint32_t>& seen, uint32_t id) {
        return std::find(seen.begin(), seen.end(), id) != seen.end();
    };

    {
    MIMITA_PERF_SCOPE("Network::SnapshotApply::EntityLoop");
    for (uint32_t i = 0; i < entityCount; ++i)
    {
        const SnapshotEntity& entity = entities[i];
        if (!entity.active || entity.networkEntityId == 0)
        {
            printf("[CLIENT ENTITY SKIP] entityId=%u reason=inactive-or-zero-id\n",
                   entity.networkEntityId);
            continue;
        }

        const bool isLocal =
            entity.entityType == ENTITY_PLAYER &&
            (entity.ownerClientId == ctx.localPlayerId ||
             entity.networkEntityId == ctx.localPlayerId);
        if (isLocal)
        {
            MIMITA_PERF_SCOPE("Network::SnapshotApply::LocalPlayerState");
            eraseLocalReplica(ctx, entity.networkEntityId, "authoritative-local-snapshot");

            const bool olderEpoch = entity.transformEpoch != 0 &&
                ctx.localServerEpoch != 0 &&
                (uint32_t)entity.transformEpoch < (uint32_t)ctx.localServerEpoch;
            const bool sameEpochOlderTick = entity.transformEpoch == ctx.localServerEpoch &&
                serverTick <= ctx.latestLocalSnapshotTick;
            const bool acceptLifecycle = !olderEpoch && !sameEpochOlderTick;

            if (!acceptLifecycle)
            {
                Debug::logThrottled(
                    Debug::Category::Networking,
                    "client-local-stale-snapshot",
                    0.5f,
                    "[CLIENT SNAPSHOT DROP] entityId=%u reason=stale-local "
                    "tick=%u latestTick=%u epoch=%u localEpoch=%u spawnGen=%u "
                    "knownSpawnGen=%u\n",
                    entity.networkEntityId,
                    serverTick,
                    ctx.latestLocalSnapshotTick,
                    (unsigned)entity.transformEpoch,
                    (unsigned)ctx.localServerEpoch,
                    entity.spawnGeneration,
                    ctx.lastKnownSpawnGeneration);
                continue;
            }

            ctx.localServerPosition = {entity.px, entity.py, entity.pz};
            ctx.localServerVelocity = {entity.vx, entity.vy, entity.vz};
            ctx.localServerYaw = entity.yaw;
            ctx.localServerOnGround = entity.onGround != 0;
            ctx.localServerLadderAttached = (entity.ladderState & 1u) != 0u;
            ctx.localServerLadderIdHash = entity.ladderIdHash;
            ctx.localServerLadderSerial = entity.ladderSerial;
            ctx.localServerLadderDetachReason =
                static_cast<uint8_t>((entity.ladderState >> 1) & 7u);
            ctx.hasLocalServerPosition = true;
            ctx.localServerHealth = entity.health;
            for (int part = 0; part < 6; ++part)
                ctx.localServerPartHealth[part] = entity.partHealth[part];
            ctx.localServerMeleePercent = entity.meleePercent;
            ctx.localServerMeleeShield = (float)entity.meleeShield / 255.0f;
            ctx.localServerStateFlags = entity.stateFlags;
            ctx.localServerEpoch = entity.transformEpoch;
            ctx.localPingMs = entity.pingMs;
            ctx.latestLocalSnapshotTick = serverTick;
            // Spawn generations are monotonic (the server never decrements
            // them), so only advance. A stale pre-respawn snapshot reordered
            // past a newer spawn must NOT revert lastKnownSpawnGeneration,
            // or the SpawnActivated generation check would silently fail and
            // leave gameplay permanently disabled.
            if (entity.spawnGeneration != 0 &&
                entity.spawnGeneration > ctx.lastKnownSpawnGeneration)
                ctx.lastKnownSpawnGeneration = entity.spawnGeneration;
            if (entity.health > 0)
                ctx.latestAliveSnapshotTick = serverTick;

            if (entity.transformEpoch != 0 &&
                (uint32_t)entity.transformEpoch > ctx.transformEpoch)
            {
                const uint32_t oldEpoch = ctx.transformEpoch;
                ctx.transformEpoch = entity.transformEpoch;
                ctx.teleportResync = true;
                static uint64_t lastEpochSyncLogMs = 0;
                uint64_t nowSnapshot = nowMs();
                if (nowSnapshot - lastEpochSyncLogMs >= 500)
                {
                    printf("[NET EPOCH SYNC] player=%u oldOutgoingEpoch=%u newServerEpoch=%u "
                           "position=(%.2f,%.2f,%.2f)\n",
                           ctx.localPlayerId, oldEpoch,
                           (uint32_t)entity.transformEpoch,
                           entity.px, entity.py, entity.pz);
                    lastEpochSyncLogMs = nowSnapshot;
                }
            }
            if (ctx.awaitingTeleportAck &&
                glm::length(ctx.localServerPosition -
                            ctx.pendingTeleportPosition) <= 1.0f)
            {
                ctx.awaitingTeleportAck = false;
                ctx.teleportResync = true;
                printf("[NET TELEPORT ACK] position=%.1f,%.1f,%.1f\n",
                       ctx.localServerPosition.x, ctx.localServerPosition.y,
                       ctx.localServerPosition.z);
            }
            if (ctx.awaitingExplodeDeath &&
                (entity.health <= 0 ||
                 (ctx.lastKnownSpawnGeneration != 0 &&
                  ctx.lastKnownSpawnGeneration !=
                      ctx.explodeRequestStartSpawnGeneration)))
            {
                ctx.awaitingExplodeDeath = false;
                ctx.explodeRequestLastSendMs = 0;
            }
            PlayerInfo& localInfo = ctx.playerRegistry[entity.networkEntityId];
            localInfo.name = entity.displayName;
            localInfo.id = entity.networkEntityId;
            localInfo.pingMs = entity.pingMs;
            localInfo.vipAppearance = vipAppearanceFromEntity(entity);
            if (entity.vipStyleEpoch != 0)
                localInfo.vipStyleEpoch = entity.vipStyleEpoch;
            auto pendingLocal = ctx.pendingVipStyles.find(entity.networkEntityId);
            if (pendingLocal != ctx.pendingVipStyles.end())
            {
                localInfo.vipStyleDetail = pendingLocal->second;
                localInfo.vipStyleEpoch = pendingLocal->second.styleEpoch;
                ctx.pendingVipStyles.erase(pendingLocal);
            }
            static uint64_t lastLocalSnapshotLogMs = 0;
            uint64_t nowLocalSnap = nowMs();
            if (nowLocalSnap - lastLocalSnapshotLogMs >= 250)
            {
                lastLocalSnapshotLogMs = nowLocalSnap;
                DBG(Network, "%s tick=%u local pos=(%.2f,%.2f,%.2f) hp=%d epoch=%u",
                    sourceName, serverTick,
                    entity.px, entity.py, entity.pz, entity.health, entity.transformEpoch);
            }
            continue;
        }

        std::unordered_map<uint32_t, Player>* replicas = nullptr;
        std::unordered_map<uint32_t, EntityInterpolationState>* interpolationMap = nullptr;
        std::vector<uint32_t>* seen = nullptr;
        const char* typeName = nullptr;
        if (entity.entityType == ENTITY_PLAYER)
        {
            if (entity.networkEntityId == ctx.localPlayerId ||
                entity.ownerClientId == ctx.localPlayerId)
            {
                eraseLocalReplica(ctx, entity.networkEntityId, "local-identity-guard");
                continue;
            }
            replicas = &ctx.remotePlayers;
            interpolationMap = &ctx.remotePlayerInterpolation;
            seen = &seenPlayers;
            typeName = "Player";
            MIMITA_PERF_SCOPE("Network::SnapshotApply::PlayerRegistry");
            PlayerInfo& remoteInfo = ctx.playerRegistry[entity.networkEntityId];
            remoteInfo.name = entity.displayName;
            remoteInfo.id = entity.networkEntityId;
            remoteInfo.pingMs = entity.pingMs;
            remoteInfo.vipAppearance = vipAppearanceFromEntity(entity);
            if (entity.vipStyleEpoch != 0)
                remoteInfo.vipStyleEpoch = entity.vipStyleEpoch;
            auto pendingRemote = ctx.pendingVipStyles.find(entity.networkEntityId);
            if (pendingRemote != ctx.pendingVipStyles.end())
            {
                remoteInfo.vipStyleDetail = pendingRemote->second;
                remoteInfo.vipStyleEpoch = pendingRemote->second.styleEpoch;
                ctx.pendingVipStyles.erase(pendingRemote);
            }
        }
        else if (entity.entityType == ENTITY_NPC)
        {
            replicas = &ctx.remoteNpcs;
            interpolationMap = &ctx.remoteNpcInterpolation;
            seen = &seenNpcs;
            typeName = "NPC";
        }
        else
        {
            printf("[CLIENT ENTITY SKIP] entityId=%u reason=unknown-entity-type-%u\n",
                   entity.networkEntityId, entity.entityType);
            continue;
        }

        bool existsBefore = false;
        {
            MIMITA_PERF_SCOPE("Network::SnapshotApply::ReplicaLookup");
            existsBefore = replicas->find(entity.networkEntityId) != replicas->end();
        }
        // A stale snapshot must never create new entities: creation implies
        // authoritative membership that only the newest complete snapshot
        // may assert. Existing entities may still receive interpolation
        // samples, which are independently freshness-rejected.
        if (!membershipAllowed && !existsBefore)
            continue;
        Player* replica = nullptr;
        EntityInterpolationState* interpolationState = nullptr;
        {
            MIMITA_PERF_SCOPE("Network::SnapshotApply::ReplicaStateAccess");
            replica = &(*replicas)[entity.networkEntityId];
            interpolationState = &(*interpolationMap)[entity.networkEntityId];
        }
        Player& p = *replica;
        p.isNpcActor = entity.entityType == ENTITY_NPC;
        if (entity.entityType == ENTITY_NPC) {
            // R-ANIM-EDITOR-CLIP-01: resolve the replicated preset index through
            // the authoritative map config (already delivered to this client).
            const auto& presets = MapConfigRegistry::instance().current().npcPresets;
            std::string assigned;
            if (entity.vipReserved < presets.size())
                assigned = presets[entity.vipReserved].animation;
            if (npcAssignedAnimationClip(p) != assigned)
                setNpcAssignedAnimationClip(p, assigned);
        } else if (!npcAssignedAnimationClip(p).empty()) {
            clearNpcAssignedAnimationClip(p);
        }
        for (int part = 0; part < 6; ++part) {
            const ActorBodyPart bodyPart = (ActorBodyPart)part;
            const uint8_t beforeHealth = p.body->partHealth[(size_t)part];
            const uint8_t afterHealth = entity.partHealth[part];
            if (beforeHealth == afterHealth)
                continue;
            const ActorBodyLayer beforeLayer = p.body->layer(bodyPart);
            p.body->partHealth[(size_t)part] = afterHealth;
            const ActorBodyLayer afterLayer = p.body->layer(bodyPart);
            if (beforeLayer != afterLayer) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "bloodtest.body-layer.changed", std::to_string(entity.networkEntityId),
                    "replicated body-part layer changed", serverTick,
                    nlohmann::json{
                        {"actor_id", entity.networkEntityId},
                        {"actor_type", entity.entityType == ENTITY_NPC ? "npc" : "player"},
                        {"part_id", actorBodyPartName(bodyPart)},
                        {"health_before", beforeHealth},
                        {"health_after", afterHealth},
                        {"layer_before", (int)beforeLayer},
                        {"layer_after", (int)afterLayer},
                        {"tick", serverTick}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
        bool isNew = !existsBefore;
        EntityInterpolationState& interpolation = *interpolationState;
        const MapObjectiveConfig& snapshotMapConfig =
            MapConfigRegistry::instance().current();
        const std::string snapshotDisplayName(entity.displayName);
        const AuthoredActor* primitiveAuthored =
            entity.entityType == ENTITY_NPC
                ? ActorParts::findAuthoredActorForWire(snapshotMapConfig,
                                                       snapshotDisplayName)
                : (entity.entityType == ENTITY_PLAYER
                       ? ActorParts::findPlayerCharacterActor(snapshotMapConfig)
                       : nullptr);
        const bool primitiveReplica = primitiveAuthored &&
            ActorParts::actorHasPrimitiveParts(snapshotMapConfig.attachments,
                                               primitiveAuthored->id);
        auto ensurePrimitiveClientRig = [&](Player& target) {
            if (!primitiveReplica) return;
            const std::string rigSignature = "primitive/" +
                primitiveAuthored->id + "/" +
                std::to_string(MapConfigRegistry::instance().revision());
            if (target.renderModelKey() == rigSignature &&
                target.modelLoaded && ActorParts::isPrimitiveRig(target))
                return;
            ActorParts::PrimitiveRigStats rigStats;
            const bool built = ActorParts::buildPrimitiveRig(
                target, *primitiveAuthored, snapshotMapConfig.attachments,
                rigSignature, &rigStats);
            target.setAvatarName("primitive_actor");
            target.username = entity.displayName;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "map-editor.actor.primitive.rig.built", primitiveAuthored->id,
                built ? "client snapshot primitive actor rig built"
                      : "client snapshot primitive actor rig rejected",
                serverTick,
                nlohmann::json{{"actor_id", primitiveAuthored->id},
                               {"npc_id", entity.networkEntityId},
                               {"built", built},
                               {"parts", rigStats.parts},
                               {"rejected", rigStats.rejected},
                               {"error", rigStats.error},
                               {"names", rigStats.names},
                               {"source", "client_snapshot"}},
                __FILE__, __LINE__, __FUNCTION__);
        };
        const bool npcNewLife = entity.entityType == ENTITY_NPC && existsBefore &&
            entity.transformEpoch != 0 &&
            interpolation.lastSnapshotTransformEpoch != 0 &&
            entity.transformEpoch != interpolation.lastSnapshotTransformEpoch;
        if (npcNewLife)
        {
            MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcLifeReset");
            // A reused NPC id is a new life, not a continuation of the old
            // prediction. Drop old damage/death overlays before this snapshot
            // can render the respawned body.
            ctx.predictedNpcHitMs.erase(entity.networkEntityId);
            ctx.predictedNpcDamage.erase(entity.networkEntityId);
            interpolation.pendingPredictedDamage = 0;
            interpolation.predictedHealthCap = -1;
            interpolation.predictedHealthUpdatedMs = 0;
            p.netPredictedDead = false;
            p.dead = false;
            const std::string npcAvatar = entity.avatarName[0] != '\0'
                ? std::string(entity.avatarName)
                : npcAvatarNameForLife(entity.networkEntityId, entity.transformEpoch);
            if (primitiveReplica) {
                p.setAvatarName("primitive_actor");
                ensurePrimitiveClientRig(p);
            } else if (!npcAvatar.empty() && p.avatarName() != npcAvatar) {
                bool avatarApplied = false;
                {
                    MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcAvatarApply");
                    avatarApplied = AvatarSystem::instance().applyAvatarToPlayer(p, npcAvatar);
                }
                // A respawn can arrive while the replacement avatar is still
                // loading asynchronously. Keep the replica's already loaded
                // model in that case instead of reloading the fallback model
                // synchronously inside mpTick on every new life.
                if (!avatarApplied && !p.modelLoaded) {
                    {
                        MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcFallbackModelLoad");
                        p.loadModel("assets/entity/player/default/mimita-char-no-animations-v4.glb");
                    }
                }
                p.setAvatarName(npcAvatar);
            }
            Debug::warn(Debug::Category::Networking,
                "[NPC LIFE RESET] npcId=%u oldEpoch=%u newEpoch=%u reason=respawn",
                entity.networkEntityId,
                (unsigned)interpolation.lastSnapshotTransformEpoch,
                (unsigned)entity.transformEpoch);
        }
        if (isNew)
        {
            MIMITA_PERF_SCOPE("Network::SnapshotApply::ReplicaCreate");
            if (entity.entityType != ENTITY_NPC)
            {
                if (primitiveReplica) {
                    p.username = entity.displayName;
                    ensurePrimitiveClientRig(p);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Avatar, StructuredLevel::Important,
                        "client.player.primitive.bind",
                        std::to_string(entity.networkEntityId),
                        "remote player snapshot bound to authored primitive-part character",
                        serverTick,
                        nlohmann::json{
                            {"actor_id", entity.networkEntityId},
                            {"authored_actor_id", primitiveAuthored->id},
                            {"avatar", "primitive_actor"},
                            {"part_count", p.geometry().physicalBody.parts.size()},
                            {"model_loaded", p.modelLoaded},
                            {"source", "client_remote_player"}});
                } else {
                std::string remoteAvatar(entity.avatarName);
                if (remoteAvatar.empty()) {
                    AvatarSystem::applySingleTexture(p, GetPlayerSettings().outfitPath);
                } else if (!AvatarSystem::instance().applyAvatarToPlayer(p, remoteAvatar)) {
                    AvatarSystem::applySingleTexture(p, GetPlayerSettings().outfitPath);
                }
                p.setAvatarName(remoteAvatar);
                Debug::warn(Debug::Category::Avatar,
                    "[REMOTE AVATAR] entityId=%u name='%s' avatar='%s' atlas=%u\n",
                    entity.networkEntityId, entity.displayName, remoteAvatar.c_str(),
                    p.avatarInstance ? p.avatarInstance->atlasTexture : 0);
                }
            }
            else
            {
                {
                    MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcUsernameAssign");
                    p.username = entity.displayName;
                }
                if (primitiveReplica) {
                    p.setAvatarName("primitive_actor");
                    ensurePrimitiveClientRig(p);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Avatar, StructuredLevel::Important,
                        "client.npc.primitive.bind",
                        std::to_string(entity.networkEntityId),
                        "npc snapshot bound to authored primitive-part actor",
                        serverTick,
                        nlohmann::json{
                            {"actor_id", entity.networkEntityId},
                            {"authored_actor_id", primitiveAuthored->id},
                            {"avatar", "primitive_actor"},
                            {"part_count", p.geometry().physicalBody.parts.size()},
                            {"model_loaded", p.modelLoaded}});
                } else {
                std::string npcAvatar;
                {
                    MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcAvatarIdentity");
                    npcAvatar = entity.avatarName[0] != '\0'
                        ? std::string(entity.avatarName)
                        : npcAvatarNameForLife(entity.networkEntityId, entity.transformEpoch);
                }
                bool avatarApplied = false;
                bool avatarPending = false;
                bool fallbackModelLoaded = false;
                if (!npcAvatar.empty()) {
                    {
                        MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcAvatarApply");
                        avatarApplied = AvatarSystem::instance().applyAvatarToPlayer(p, npcAvatar);
                    }
                    avatarPending = AvatarSystem::instance().isAvatarLoadPending(npcAvatar);
                    if (!avatarApplied && !avatarPending) {
                        {
                            MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcFallbackModelLoad");
                            p.loadModel("assets/entity/player/default/mimita-char-no-animations-v4.glb");
                            fallbackModelLoaded = p.modelLoaded;
                        }
                    }
                } else {
                    {
                        MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcFallbackModelLoad");
                        p.loadModel("assets/entity/player/default/mimita-char-no-animations-v4.glb");
                        fallbackModelLoaded = p.modelLoaded;
                    }
                }
                {
                    MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcAvatarNameAssign");
                    p.setAvatarName(npcAvatar);
                }
                {
                MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcAvatarBindLog");
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "client.npc.avatar.bind", std::to_string(entity.networkEntityId),
                    "npc snapshot avatar binding", serverTick,
                    nlohmann::json{
                        {"actor_id", entity.networkEntityId},
                        {"avatar", npcAvatar},
                        {"avatar_bytes", npcAvatar.size()},
                        {"apply_returned", avatarApplied},
                        {"avatar_instance_bound", p.avatarInstance != nullptr},
                        {"model_loaded", p.modelLoaded},
                        {"fallback_deferred", !avatarApplied && avatarPending},
                        {"fallback_model_loaded", fallbackModelLoaded},
                        {"load_pending", npcAvatar.empty()
                            ? false : avatarPending},
                        {"fallback_model", fallbackModelLoaded},
                        {"fallback_reason", avatarApplied ? "none" :
                            (avatarPending ? "avatar_async_pending" :
                             (npcAvatar.empty() ? "empty_identity" : "avatar_apply_failed"))}});
                {
                    MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcAvatarConsoleLog");
                    Debug::warn(Debug::Category::Avatar,
                        "[NPC AVATAR CLIENT] entityId=%u avatar='%s' atlas=%u\n",
                        entity.networkEntityId, npcAvatar.c_str(),
                        p.avatarInstance ? p.avatarInstance->atlasTexture : 0);
                }
                }
                }
            }
            interpolation.renderRegistered = true;
            {
                MIMITA_PERF_SCOPE("Network::SnapshotApply::ReplicaCreateConsoleLog");
                printf("[CLIENT ENTITY CREATE] entityId=%u type=%s ownerClientId=%u "
                       "mesh=%s position=(%.2f,%.2f,%.2f)\n",
                       entity.networkEntityId, typeName, entity.ownerClientId,
                       p.modelLoaded ? "player-glb" : "fallback-capsule",
                       entity.px, entity.py, entity.pz);
            }
        }

        // Avatar identity can change while a replica is alive (for example
        // after an editor save or reconnect). Re-run the shared async avatar
        // application only when the network identity actually changes.
        if (!isNew && entity.entityType != ENTITY_NPC) {
            MIMITA_PERF_SCOPE("Network::SnapshotApply::AvatarIdentitySync");
            if (primitiveReplica) {
                p.username = entity.displayName;
                ensurePrimitiveClientRig(p);
            } else {
            const std::string networkAvatar(entity.avatarName);
            if (networkAvatar != p.avatarName()) {
                if (!networkAvatar.empty())
                    AvatarSystem::instance().applyAvatarToPlayer(p, networkAvatar);
                else
                    p.clearCosmetics();
                p.setAvatarName(networkAvatar);
                Debug::warn(Debug::Category::Avatar,
                    "[REMOTE AVATAR] entityId=%u changed avatar='%s' ready=%d\n",
                    entity.networkEntityId, networkAvatar.c_str(), (int)p.modelLoaded);
            }
            }
        }

        // The first NPC bind may race the background avatar metadata/atlas
        // load. While it is queued/loading, keep model work out of mpTick; once
        // ready, the existing async model path rebinds it. A terminal failure
        // gets the default fallback once, preserving a visible replica.
        if (!isNew && entity.entityType == ENTITY_NPC &&
            !ActorParts::isPrimitiveRig(p) &&
            entity.avatarName[0] != '\0' &&
            p.avatarName() == entity.avatarName &&
            p.avatarInstance == nullptr &&
            !p.modelLoaded &&
            !AvatarSystem::instance().isAvatarLoadPending(entity.avatarName))
        {
            MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcAvatarRebind");
            const std::string networkAvatar(entity.avatarName);
            const bool rebound =
                AvatarSystem::instance().applyAvatarToPlayer(p, networkAvatar);
            bool fallbackModelLoaded = false;
            if (!rebound && !p.modelLoaded &&
                !AvatarSystem::instance().isAvatarLoadPending(networkAvatar))
            {
                MIMITA_PERF_SCOPE("Network::SnapshotApply::NpcFallbackModelLoad");
                p.loadModel("assets/entity/player/default/mimita-char-no-animations-v4.glb");
                fallbackModelLoaded = p.modelLoaded;
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "client.npc.avatar.rebind", std::to_string(entity.networkEntityId),
                "ready asynchronous NPC avatar reapplied to existing replica",
                serverTick,
                {{"actor_id", entity.networkEntityId},
                 {"avatar", networkAvatar},
                 {"apply_returned", rebound},
                 {"avatar_instance_bound", p.avatarInstance != nullptr},
                 {"model_loaded", p.modelLoaded},
                 {"fallback_model", fallbackModelLoaded}},
                __FILE__, __LINE__, __FUNCTION__);
        }

        bool interpolationAccepted = false;
        {
            MIMITA_PERF_SCOPE("Network::SnapshotApply::InterpolationInsert");
            interpolationAccepted = pushInterpolationTarget(
                interpolation, entity, serverTick);
        }
        if (!interpolationAccepted)
            continue;
        p.spawnGeneration = entity.spawnGeneration;
        if (isNew)
        {
            MIMITA_PERF_SCOPE("Network::SnapshotApply::NewReplicaPresentation");
            // Seed serial baselines so creating a replica does not replay
            // already-occurred presentation events (dash, jumps, freeze).
            baselinePresentationSerials(p, interpolation.target);
            {
                MIMITA_PERF_SCOPE("Network::SnapshotApply::ReplicaInitialPose");
                updateRenderedReplica(
                    p, interpolation, ctx.interpolationRenderTick, dt, true);
            }
        }
        if (membershipAllowed)
        {
        seen->push_back(entity.networkEntityId);
        interpolation.missingTracker.noteSeen();
        }

        static uint64_t lastEntityLogMs = 0;
        uint64_t nowEnt = nowMs();
        if (isNew || nowEnt - lastEntityLogMs >= 1000)
        {
            lastEntityLogMs = nowEnt;
            DBG(Network, "CLIENT ENTITY entityId=%u type=%s ownerId=%u isLocal=0 existsBefore=%d "
                "createdReplica=%d renderRegistered=%d position=(%.2f,%.2f,%.2f) rot=%.2f name=%s",
                entity.networkEntityId, typeName, entity.ownerClientId,
                (int)existsBefore, (int)isNew, (int)interpolation.renderRegistered,
                entity.px, entity.py, entity.pz, entity.yaw, entity.displayName);
        }
    }
    }

    if (!membershipAllowed)
    {
        // Old snapshot: interpolation history may have been updated, but the
        // live entity registry must not be reconciled. Advance the membership
        // tick only for snapshots that are actually applied as members.
        return;
    }

    {
    MIMITA_PERF_SCOPE("Network::SnapshotApply::MembershipCleanup");
    ctx.latestAppliedMembershipTick = serverTick;
    const uint64_t nowMissingMs = nowMs();

    // Clean up missing entities — only after a complete, newer membership
    // snapshot, and only after the entity has been absent across enough
    // snapshots for long enough to be authoritative rather than packet loss.
    for (auto it = ctx.remotePlayers.begin(); it != ctx.remotePlayers.end(); )
    {
        if (!wasSeen(seenPlayers, it->first))
        {
            const uint32_t eid = it->first;
            EntityInterpolationState& interp =
                ctx.remotePlayerInterpolation[eid];
            interp.missingTracker.noteMissing(nowMissingMs);
            if (interp.missingTracker.shouldRemove(
                    lifecycleCfg.missingSnapshotConfirmationCount,
                    lifecycleCfg.missingSnapshotGraceMs, nowMissingMs))
            {
                printf("[ENTITY DESTROY] reason=missing-from-snapshot-confirmed "
                       "entityId=%u type=Player name=\"%s\" tick=%u "
                       "confirmations=%u\n",
                       eid, ctx.playerRegistry[eid].name.c_str(), serverTick,
                       interp.missingTracker.confirmations);
                it = ctx.remotePlayers.erase(it);
                ctx.remotePlayerInterpolation.erase(eid);
                ctx.playerRegistry.erase(eid);
                ctx.remoteRagdoll.erase(eid);
                RagdollModeSystem::instance().clearReplicatedBody(eid);
                mpClearRemoteReconnectVisual(ctx, eid);
            }
            else
            {
                Debug::logThrottled(
                    Debug::Category::Networking,
                    "remote-entity-retain-player",
                    0.5f,
                    "[REMOTE ENTITY RETAIN] entityId=%u type=Player "
                    "snapshotTick=%u confirmations=%u reason=grace-not-elapsed\n",
                    eid, serverTick, interp.missingTracker.confirmations);
                ++it;
            }
        }
        else
            ++it;
    }
    for (auto it = ctx.remoteNpcs.begin(); it != ctx.remoteNpcs.end(); )
    {
        if (!wasSeen(seenNpcs, it->first))
        {
            const uint32_t eid = it->first;
            EntityInterpolationState& interp =
                ctx.remoteNpcInterpolation[eid];
            interp.missingTracker.noteMissing(nowMissingMs);
            if (interp.missingTracker.shouldRemove(
                    lifecycleCfg.missingSnapshotConfirmationCount,
                    lifecycleCfg.missingSnapshotGraceMs, nowMissingMs))
            {
                printf("[ENTITY DESTROY] reason=missing-from-snapshot-confirmed "
                       "entityId=%u type=NPC name=\"%s\" tick=%u "
                       "confirmations=%u\n",
                       eid, it->second.username.c_str(), serverTick,
                       interp.missingTracker.confirmations);
                it = ctx.remoteNpcs.erase(it);
                ctx.remoteNpcInterpolation.erase(eid);
                ctx.predictedNpcHitMs.erase(eid);
                ctx.predictedNpcDamage.erase(eid);
            }
            else
            {
                Debug::logThrottled(
                    Debug::Category::Networking,
                    "remote-entity-retain-npc",
                    0.5f,
                    "[REMOTE ENTITY RETAIN] entityId=%u type=NPC "
                    "snapshotTick=%u confirmations=%u reason=grace-not-elapsed\n",
                    eid, serverTick, interp.missingTracker.confirmations);
                ++it;
            }
        }
        else
            ++it;
    }
    }
}

// (anonymous namespace continues below)

bool isSameAddress(const sockaddr_in& a, const sockaddr_in& b)
{
    return a.sin_family == b.sin_family &&
        a.sin_port == b.sin_port &&
        a.sin_addr.s_addr == b.sin_addr.s_addr;
}

void copyTickName(char (&dst)[MAX_NAME_BYTES], const std::string& name)
{
    std::memset(dst, 0, sizeof(dst));
    std::strncpy(dst, name.c_str(), sizeof(dst) - 1);
}

void sendJoinRequest(MultiplayerContext& ctx, const std::string& playerName)
{
    if (ctx.sock == INVALID_SOCKET && !ctx.transport)
    {
        printf("[NET CONNECT] sendJoinRequest skipped: no transport\n");
        return;
    }
    if (ctx.vipJoinTicket.empty() && !ctx.vipJoinTicketRequested)
    {
        ctx.vipJoinTicketRequested = true;
        const AuthUser& authUser = AuthSystem::instance().user();
        const std::string roomCode = !ctx.currentRoomCode.empty()
            ? ctx.currentRoomCode
            : ctx.roomCode;
        if (!authUser.sessionToken.empty())
        {
            ctx.vipJoinTicket = requestVipJoinTicket(authUser.sessionToken, roomCode, "");
            Debug::warn(Debug::Category::Vip,
                "[VIP JOIN] ticket request result=%s room=%s\n",
                ctx.vipJoinTicket.empty() ? "free-fallback" : "issued",
                roomCode.empty() ? "empty" : "present");
        }
    }

    JoinRequestPacket join{};
    join.header.type = PACKET_JOIN_REQUEST;
    join.header.tick = ctx.tick;
    std::memset(join.joinToken, 0, sizeof(join.joinToken));
    std::strncpy(join.joinToken, ctx.joinToken.c_str(), sizeof(join.joinToken) - 1);
    std::memset(join.vipJoinTicket, 0, sizeof(join.vipJoinTicket));
    std::strncpy(join.vipJoinTicket, ctx.vipJoinTicket.c_str(), sizeof(join.vipJoinTicket) - 1);
    const auto& authUser = AuthSystem::instance().user();
    join.accountId = authUser.id > 0 ? static_cast<uint32_t>(authUser.id) : 0;
    std::memset(join.name, 0, sizeof(join.name));
    std::strncpy(join.name, playerName.c_str(), sizeof(join.name) - 1);
    std::memset(join.avatarName, 0, sizeof(join.avatarName));
    std::strncpy(join.avatarName, GetPlayerSettings().avatarName.c_str(), sizeof(join.avatarName) - 1);
    std::memset(join.password, 0, sizeof(join.password));
    std::strncpy(join.password, ctx.serverPassword.c_str(), sizeof(join.password) - 1);
    mpSendPacket(ctx, &join, sizeof(join));
    ++ctx.joinRequestSends;
    if (ctx.joinRequestSends == 1 || ctx.joinRequestSends % 10 == 0)
    {
        mpLogConnectStage(ctx, "join_request", "sent",
            nowMs() - ctx.connectStartMs, 0, "",
            "join request send #" + std::to_string(ctx.joinRequestSends));
    }
    printf("[NET CONNECT] join request sent token=%s\n", ctx.joinToken.c_str());
}

// A snapshot is authoritative gameplay traffic, but it is not proof that this
// client was accepted into the session. Promoting Connected here stops the
// Hello/JoinRequest loop and leaves requiredMapId empty, which shows
// "synchronizing map" forever. Stay in the join state until Welcome/JoinAccept.
void noteSnapshotBeforeAccept(MultiplayerContext& ctx)
{
    if (ctx.connectionState != ConnectionState::WaitJoinAccept &&
        ctx.connectionState != ConnectionState::Connecting)
        return;
    static thread_local uint64_t lastLogMs = 0;
    const uint64_t now = nowMs();
    if (now - lastLogMs < 2000)
        return;
    lastLogMs = now;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "network.join.snapshot-before-accept", "",
        "authoritative snapshot arrived before join accept; staying in join state",
        ctx.tick,
        {{"local_player_id", ctx.localPlayerId},
         {"required_map_id", ctx.requiredMapId},
         {"server_address", ctx.serverAddress},
         {"join_request_sends", ctx.joinRequestSends}},
        __FILE__, __LINE__, __FUNCTION__);
}

} // namespace

static const char* disconnectReasonStr(MultiplayerContext& ctx)
{
    if (!ctx.active) return "inactive";
    if (ctx.connectFailed) return "connection-timeout";
    if (!ctx.connected) return "not-connected";
    if (ctx.sock == INVALID_SOCKET) return "invalid-socket";
    return "unknown";
}

// ── Apply authoritative spawn state from server ──────────────────────
void applyAuthoritativeSpawn(MultiplayerContext& ctx, const PlayerRespawnedPacket* spawn)
{
    ctx.communityWeaponSetId = spawn->communityWeaponSetId;
    uint32_t oldGen = ctx.lastKnownSpawnGeneration;
    const int previousServerHealth = ctx.localServerHealth;
    ctx.lastKnownSpawnGeneration = spawn->spawnGeneration;
    ctx.spawnAppliedMs = nowMs();
    ctx.spawnAppliedSnapshotBaseline = ctx.snapshotsReceived;
    // A duel teleport can reuse the same spawn generation while advancing the
    // transform epoch. Seed the complete authoritative transform here so the
    // very next input cannot report the pre-duel local position.
    ctx.localServerPosition = {spawn->posX, spawn->posY, spawn->posZ};
    ctx.localServerVelocity = {spawn->velX, spawn->velY, spawn->velZ};
    ctx.localServerEpoch = spawn->transformEpoch;
    ctx.localServerHealth = spawn->health;
    ctx.transformEpoch = spawn->transformEpoch;
    ctx.lastAppliedEpoch = 0;
    ctx.hasLocalServerPosition = true;
    ctx.localPlayerReconciled = false;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "client.actor.spawn_packet_applied", std::to_string(ctx.localPlayerId),
        "accepted authoritative spawn packet and installed new life state",
        ctx.latestLocalSnapshotTick,
        nlohmann::json{{"actor_id", ctx.localPlayerId},
                       {"old_spawn_generation", oldGen},
                       {"new_spawn_generation", spawn->spawnGeneration},
                       {"transform_epoch", spawn->transformEpoch},
                       {"community_weapon_set_id", spawn->communityWeaponSetId},
                       {"previous_snapshot_health", previousServerHealth},
                       {"spawn_health", spawn->health},
                       {"position", {spawn->posX, spawn->posY, spawn->posZ}},
                       {"velocity", {spawn->velX, spawn->velY, spawn->velZ}},
                       {"required_map_id", ctx.requiredMapId},
                       {"server_address", ctx.serverAddress},
                       {"reliable_event_id", spawn->eventId}},
        __FILE__, __LINE__, __FUNCTION__);
    {
        NetworkEvents::Context context;
        context.connectionId = ctx.connectionAttemptId;
        context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
        context.playerId = ctx.localPlayerId;
        context.role = "client";
        context.transport = ctx.transport ? "ice" : "udp";
        context.serverAddress = ctx.serverAddress;
        context.roomCode = ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode;
        NetworkEvents::emit(
            context, "network.client.spawn.applied", "applied", "ok",
            "authoritative_spawn", "network.client.snapshot.received",
            ctx.latestLocalSnapshotTick,
            nlohmann::json{{"spawn_generation", spawn->spawnGeneration},
                           {"old_spawn_generation", oldGen},
                           {"transform_epoch", spawn->transformEpoch},
                           {"required_map_id", ctx.requiredMapId},
                           {"join_request_id", ctx.joinRequestId},
                           {"notice_id", ctx.joinNoticeId}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (oldGen == 0)
    {
        mpLogConnectStage(ctx, "spawn", "applied",
            ctx.connectStartMs ? nowMs() - ctx.connectStartMs : 0, 0, "",
            "authoritative spawn installed");
    }
    Debug::log(Debug::Category::Duel,
        "[DuelSpawnApply] player=%u generation=%u epoch=%u position=(%.3f,%.3f,%.3f) transformGate=reset\n",
        ctx.localPlayerId, spawn->spawnGeneration, spawn->transformEpoch,
        spawn->posX, spawn->posY, spawn->posZ);
    ctx.nextMovementSequence = 1;
    Debug::log(Debug::Category::Weapons,
               "[SPAWN_GENERATION_CHANGED] playerId=%u oldGen=%u newGen=%u epoch=%u\n",
               ctx.localPlayerId, oldGen, spawn->spawnGeneration, spawn->transformEpoch);

    // Cancel old-life pending attack requests
    for (auto it = ctx.pendingAttackRequests.begin(); it != ctx.pendingAttackRequests.end(); )
    {
        if (it->second.spawnGeneration == oldGen)
        {
            Debug::log(Debug::Category::Weapons, "[SPAWN SYNC CANCEL] requestId=%u oldGen=%u newGen=%u\n",
                       it->second.requestId, oldGen, spawn->spawnGeneration);
            it = ctx.pendingAttackRequests.erase(it);
        }
        else
        {
            ++it;
        }
    }

    // Clear old-life predicted state
    ctx.networkProjectiles.clear();
    ctx.predictedProjectileIds.clear();
    ctx.predictedExplosions.clear();
    ctx.predictedSelfKnockbacks.clear();
    ctx.predictedNpcHitMs.clear();
    ctx.predictedNpcDamage.clear();
    ctx.clientSimulationAccumulator = 0.0;
    ctx.clientSimulationTick = 0;
    ctx.clientSimulationStepsThisUpdate = 0;
    ctx.pendingFireRequests.clear();
    ctx.pendingReloadRequests.clear();
    ctx.fireRejections.clear();
    ctx.processedRefundSerials.clear();

    // ── Reapply gamemode camera FOV override on spawn ──────────────
    const auto& communityMatch = CommunityMatchClient::instance();
    if (communityMatch.active() && communityMatch.cameraFov() > 0.0f) {
        auto& camCfg = CamConfig::instance().data();
        if (camCfg.fov != communityMatch.cameraFov()) {
            camCfg.fov = communityMatch.cameraFov();
            Debug::log(Debug::Category::Duel,
                "[SPAWN] Reapplied gamemode FOV=%.0f\n", communityMatch.cameraFov());
        }
    }

    Debug::log(Debug::Category::Weapons, "[SPAWN SYNC APPLY] oldGen=%u newGen=%u health=%d weapons=%u\n",
               oldGen, spawn->spawnGeneration, spawn->health, spawn->weaponCount);
}

// Install the complete authoritative local transform for the current epoch. One
// owner for both the per-frame reconcile and the pending-spawn application, so
// gameplay simulation can never start from the temporary local fallback pose.
void mpApplyAuthoritativeTransform(MultiplayerContext& ctx, Player& player)
{
    player.pos = ctx.localServerPosition;
    player.lastValidWorldCollisionPosition = ctx.localServerPosition;
    player.hasLastValidWorldCollisionPosition = true;
    player.vel = ctx.localServerVelocity;
    player.yaw = ctx.localServerYaw;
    player.ground.onGround = ctx.localServerOnGround;
    player.externalImpulse = glm::vec3(0.0f);
    player.syncLegacyStateToLayers();
    player.updateModelWorldTransforms();
    if ((uint32_t)ctx.localServerEpoch > ctx.transformEpoch)
        ctx.transformEpoch = ctx.localServerEpoch;
}

// Local gameplay may only simulate once the authoritative spawn transform is
// installed. This is the single lifecyle-readiness owner consumed by
// simulateTick; it does not wait for the SpawnActivated round trip.
bool mpLocalGameplaySimulationReady(const MultiplayerContext& ctx,
                                    const Player& player)
{
    LocalGameplayReadiness view;
    view.networked = ctx.active;
    view.connected = ctx.connected;
    view.mapReadyForPlayer =
        ctx.clientMapReadySent &&
        ctx.clientMapReadySentForPlayerId == ctx.localPlayerId;
    view.waitingForMapLoad = ctx.waitingForMapLoad;
    view.hasServerPosition = ctx.hasLocalServerPosition;
    view.spawnTransformPending = ctx.pendingAuthoritativeSpawn.has_value();
    view.hasSpawnGeneration = ctx.lastKnownSpawnGeneration != 0;
    view.hasServerEpoch = ctx.localServerEpoch != 0;
    view.outgoingEpochMatches = ctx.transformEpoch == ctx.localServerEpoch;
    view.appliedEpochMatches = ctx.lastAppliedEpoch == ctx.localServerEpoch;
    // A rig-only avatar (a spike-ball with no canonical humanoid parts) still
    // has a physical body: its parts live in extraParts. Accept either so the
    // fixed-tick roll path is not skipped and the render-frame fallback is not
    // the only thing moving the actor.
    view.modelReady =
        (!player.geometry().physicalBody.parts.empty() ||
         !player.geometry().physicalBody.extraParts.empty()) &&
        !player.geometry().perfectPoseSkeleton.nodes.empty();
    return localGameplaySimulationReady(view);
}

static void emitClientMetricsWindow(MultiplayerContext& ctx)
{
    const auto& config = NetworkingConfig::instance().data();
    const uint64_t intervalMs = (uint64_t)std::max(
        100.0, config.observability.metricsWindowMs);
    const uint64_t now = nowMs();
    static thread_local uint64_t lastEmitMs = 0;
    static thread_local uint64_t lastSent = 0;
    static thread_local uint64_t lastReceived = 0;
    static thread_local uint64_t lastSnapshots = 0;
    if (lastEmitMs == 0)
    {
        lastEmitMs = now;
        lastSent = ctx.packetsSent;
        lastReceived = ctx.packetsReceived;
        lastSnapshots = ctx.snapshotsReceived;
        return;
    }
    if (now - lastEmitMs < intervalMs)
        return;

    const uint64_t sentDelta = ctx.packetsSent >= lastSent
        ? ctx.packetsSent - lastSent : ctx.packetsSent;
    const uint64_t receivedDelta = ctx.packetsReceived >= lastReceived
        ? ctx.packetsReceived - lastReceived : ctx.packetsReceived;
    const uint64_t snapshotDelta = ctx.snapshotsReceived >= lastSnapshots
        ? ctx.snapshotsReceived - lastSnapshots : ctx.snapshotsReceived;
    const uint64_t elapsedMs = now - lastEmitMs;
    lastEmitMs = now;
    lastSent = ctx.packetsSent;
    lastReceived = ctx.packetsReceived;
    lastSnapshots = ctx.snapshotsReceived;

    NetworkEvents::Context context;
    context.connectionId = ctx.connectionAttemptId;
    context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
    context.playerId = ctx.localPlayerId;
    context.role = "client";
    context.transport = ctx.transport ? "ice" : "udp";
    context.serverAddress = ctx.serverAddress;
    context.roomCode = ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode;
    NetworkEvents::emit(
        context, "network.metrics.window", "window", "ok", "metrics_window",
        "network.metrics.window", ctx.tick,
        nlohmann::json{
            {"window_ms", elapsedMs},
            {"packets_sent_delta", sentDelta},
            {"packets_received_delta", receivedDelta},
            {"snapshots_received_delta", snapshotDelta},
            {"packets_sent_total", ctx.packetsSent},
            {"packets_received_total", ctx.packetsReceived},
            {"snapshots_received_total", ctx.snapshotsReceived},
            {"snapshot_age_ms", ctx.lastSnapshotReceivedMs > 0
                ? now - ctx.lastSnapshotReceivedMs : 0},
            {"last_heard_age_ms", ctx.lastHeardServerMs > 0
                ? now - ctx.lastHeardServerMs : 0},
            {"server_tick", ctx.latestServerTick},
            {"connection_state", connectionStateName(ctx.connectionState)},
            {"rtt_ms", ctx.localPingMs}},
        __FILE__, __LINE__, __FUNCTION__);
}

void mpTick(MultiplayerContext& ctx, const std::string& playerName, float dt, const MpInput* input, World& world)
{
    MIMITA_PERF_SCOPE("Network::MpTick");
    {
        static bool badconnLaunchPresetApplied = false;
        if (!badconnLaunchPresetApplied) {
            badconnLaunchPresetApplied = true;
            const char* preset = std::getenv("MIMITA_BADCONN_PRESET");
            if (preset && *preset) {
                const bool loaded = badconn::loadConfig(badconn::configPath());
                bool applied = false;
                if (std::strcmp(preset, "0") == 0) {
                    badconn::disable();
                    applied = true;
                } else {
                    applied = badconn::activatePreset(preset);
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network,
                    applied && badconn::active() ? StructuredLevel::Important : StructuredLevel::Errors,
                    "network.badconn.preset-applied", preset,
                    applied && badconn::active()
                        ? "client badconn launch preset activated"
                        : "client badconn launch preset could not be activated",
                    0,
                    {{"preset", preset}, {"loaded", loaded}, {"applied", applied},
                     {"active", badconn::active()},
                     {"active_preset_id", badconn::activePresetId()},
                     {"preset_count", badconn::presets().size()},
                     {"config_path", badconn::configPath()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    ctx.activeWorld = &world;
    // Seed the server with this client's loaded profile once per connection so
    // the server can act as the shop/purchase authority. Retry until the server
    // accepts a revision (the RPG world enables profile sharing at mode start,
    // which can land after the first upload attempt).
    if (ctx.active && ctx.localPlayerId != 0 && !ctx.rpgProfilePublished &&
        !ctx.requiredMapId.empty())
    {
        auto& store = RpgProfileStore::instance();
        const uint64_t now = nowMs();
        if (store.snapshot().revision > 0 &&
            (ctx.lastRpgProfilePublishMs == 0 ||
             now - ctx.lastRpgProfilePublishMs >= 2000))
        {
            std::string localName = LocalProfileSystem::instance().currentUsername();
            if (localName.empty()) localName = "local-player";
            store.setScope(ctx.requiredMapId, localName);
            publishProfileSnapshot(store.snapshot(), true);
            ctx.lastRpgProfilePublishMs = now;
        }
    }
    // Install any completed off-thread mirror cut surface before prediction and
    // rendering read collision geometry this frame.
    MimitaImpact::DestructibleAsyncCutWorker::instance().drainAndApply();
    // Network gameplay prediction advances on the same fixed 60 Hz clock as
    // server collision/damage. Render FPS and a bad connection must not change
    // how many projectile collision steps are simulated.
    constexpr double kClientSimulationDt = 1.0 / 60.0;
    ctx.clientSimulationAccumulator += std::max(0.0, (double)dt);
    ctx.clientSimulationStepsThisUpdate = 0;
    while (ctx.clientSimulationAccumulator >= kClientSimulationDt &&
           ctx.clientSimulationStepsThisUpdate < 5)
    {
        ctx.clientSimulationAccumulator -= kClientSimulationDt;
        ++ctx.clientSimulationTick;
        ++ctx.clientSimulationStepsThisUpdate;
    }
    if (ctx.clientSimulationStepsThisUpdate == 5 &&
        ctx.clientSimulationAccumulator >= kClientSimulationDt)
        ctx.clientSimulationAccumulator = kClientSimulationDt;

    Debug::logThrottled(Debug::Category::Networking, "client-fixed-step", 1.0,
        "[CLIENT FIXED STEP] tick=%u steps=%u accumulator=%.5f hz=60\n",
        ctx.clientSimulationTick, ctx.clientSimulationStepsThisUpdate,
        ctx.clientSimulationAccumulator);

    // ── Async ICE connect job ───────────────────────────────────────────
    // The ICE connect runs on a background thread; poll it every frame so the
    // game never blocks. Progress messages surface on the HUD via
    // ctx.connectionStatus. On success the finished transport is installed
    // here (main thread) and the normal handshake continues below.
    {
        IceConnectStatus connect = mpIceConnectPoll();
        if (connect.active)
        {
            ctx.connectionStatus = connect.message;
        }
        else if (connect.done)
        {
            if (connect.success)
            {
                printf("[ICE CONNECT] transport installed; starting handshake\n");
                mpInstallIceConnectSuccess(ctx, connect);
            }
            else if (!connect.cancelled)
            {
                const bool reconnectFailed = ctx.reconnectTransportPending;
                printf("[ICE CONNECT] failed: %s\n", connect.message.c_str());
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Errors,
                    "network.ice-join-failed", connect.roomCode,
                    reconnectFailed
                        ? "reconnect ICE negotiation finished without a transport"
                        : "client ICE join finished without a transport",
                    ctx.tick,
                    {{"room_code", connect.roomCode},
                     {"reason", connect.message},
                     {"reconnect", reconnectFailed}},
                    __FILE__, __LINE__, __FUNCTION__);
                ctx.reconnectTransportPending = false;
                ctx.reconnectTransportPlayerId = 0;
                ctx.reconnectTransportToken.clear();
                ctx.reconnectTransportRoomCode.clear();
                ctx.connectionStatus = connect.message;
                {
                    NetworkEvents::Context context;
                    context.connectionId = ctx.connectionAttemptId;
                    context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
                    context.playerId = ctx.localPlayerId;
                    context.role = "client";
                    context.transport = "ice";
                    context.serverAddress = ctx.serverAddress;
                    context.roomCode = ctx.roomCode.empty()
                        ? ctx.currentRoomCode : ctx.roomCode;
                    NetworkEvents::emit(
                        context,
                        reconnectFailed ? "network.client.reconnect.rejected"
                                        : "network.client.transport.failed",
                        "transport", "failed",
                        reconnectFailed ? "ice_reconnect_transport_failed"
                                        : "ice_join_transport_failed",
                        reconnectFailed ? "network.client.reconnect.terminal"
                                        : "network.client.connect.requested",
                        ctx.tick,
                        nlohmann::json{{"message", connect.message},
                                       {"room_code", connect.roomCode}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                ctx.connectionState = reconnectFailed
                    ? ConnectionState::ReconnectFailed
                    : ConnectionState::Disconnected;
                ctx.connectFailed = true;
                {
                    const std::string failureMessage = connect.message;
                    std::string reasonCode = "transport_failed";
                    if (failureMessage.find("full") != std::string::npos)
                        reasonCode = "server_full";
                    else if (failureMessage.find("ended") != std::string::npos)
                        reasonCode = "room_expired";
                    else if (failureMessage.find("different MiMITA") != std::string::npos)
                        reasonCode = "incompatible_version";
                    else if (failureMessage.find("still starting") != std::string::npos)
                        reasonCode = "room_not_ready";
                    else if (failureMessage.find("Coordinator") != std::string::npos)
                        reasonCode = "coordinator_unreachable";
                    NetworkEvents::Context context;
                    context.connectionId = ctx.connectionAttemptId;
                    context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
                    context.playerId = ctx.localPlayerId;
                    context.role = "client";
                    context.transport = "ice";
                    context.serverAddress = ctx.serverAddress;
                    context.roomCode = ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode;
                    NetworkEvents::emit(
                        context, "network.client.join.failed", "failed", "terminal",
                        reasonCode.c_str(), "none", ctx.tick,
                        nlohmann::json{{"join_request_id", ctx.joinRequestId},
                                       {"notice_id", ctx.joinNoticeId},
                                       {"source", ctx.joinSource},
                                       {"stage", "ice_connect"},
                                       {"user_message", failureMessage},
                                       {"retryable", reasonCode == "coordinator_unreachable" ||
                                                     reasonCode == "transport_failed"}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                NotificationSystem::instance().pushCritical(
                    reconnectFailed ? "Reconnect failed" : "Connection failed",
                    std::string(connect.message), 0);
                if (!reconnectFailed)
                    teardownPreviousSession(ctx, DisconnectPolicy::ConnectionFailure);
            }
        }
    }

    if (!ctx.active)
        return;
    if (ctx.sock == INVALID_SOCKET && !ctx.transport)
    {
        Debug::warn(Debug::Category::Networking,
               "[NET TICK] sock=INVALID_SOCKET state=%s connected=%d active=%d transport=%d\n",
               connectionStateName(ctx.connectionState), (int)ctx.connected, (int)ctx.active,
               (int)(ctx.transport != nullptr));
        return;
    }

    // Explode is a client request, but it must survive badconn loss. The
    // server operation is idempotent: retries are ignored once already dead.
    if (ctx.awaitingExplodeDeath &&
        ctx.lastKnownSpawnGeneration != 0 &&
        ctx.lastKnownSpawnGeneration != ctx.explodeRequestStartSpawnGeneration)
    {
        // The server already published a new life. Never re-send explode into
        // it; the request has been acknowledged by the generation change.
        ctx.awaitingExplodeDeath = false;
        ctx.explodeRequestLastSendMs = 0;
    }
    if (ctx.awaitingExplodeDeath && ctx.localPlayerId)
    {
        const uint64_t now = nowMs();
        if (ctx.explodeRequestLastSendMs == 0 || now - ctx.explodeRequestLastSendMs >= 200)
        {
            ExplodeRequestPacket request{};
            request.header.type = PACKET_EXPLODE_REQUEST;
            request.header.tick = ctx.tick;
            request.header.playerId = ctx.localPlayerId;
            request.header.transformEpoch = ctx.transformEpoch;
            mpSendPacket(ctx, &request, sizeof(request));
            ctx.explodeRequestLastSendMs = now;
            Debug::log(Debug::Category::Networking,
                "[EXPLODE REQUEST RETRY] player=%u epoch=%u\n",
                ctx.localPlayerId, ctx.transformEpoch);
        }
    }

    uint64_t currentMs = nowMs();

    // ── Honest connection-health machine ───────────────────────────────
    // Packet-freshness drives Connected → WeakConnection → Reconnecting →
    // ReconnectFailed. The server slot stays alive for the grace window, and
    // every transition surfaces a notification (see mpNotifyConnectionStateChange).
    // This replaces the old "silently teardown at clientTimeoutMs" behavior.
    mpUpdateConnectionHealth(ctx);

    // The health machine may have torn the session down on give-up; nothing
    // below is valid with a closed socket / released transport.
    if (!ctx.active)
        return;

    emitClientMetricsWindow(ctx);

    // Decay old disagreement events
    {
        constexpr uint64_t DISAGREEMENT_LIFETIME_MS = 3000;
        for (size_t i = 0; i < ctx.disagreementEvents.size(); )
        {
            if (currentMs - ctx.disagreementEvents[i].timeMs > DISAGREEMENT_LIFETIME_MS)
                ctx.disagreementEvents.erase(ctx.disagreementEvents.begin() + i);
            else
                ++i;
        }
    }

    badconn::tick(ctx.transport.get());
    mpSweepHitClaims(ctx);
    const uint64_t connectTimeoutMs =
        (uint64_t)NetworkingConfig::instance().data().timeouts.connectTimeoutMs;
    // connectStartMs belongs to the initial handshake. Once an established
    // session enters Reconnecting, connected is intentionally false, but the
    // initial-connect timeout must not tear down that session immediately.
    const bool waitingForInitialConnection =
        ctx.connectionState == ConnectionState::Connecting ||
        ctx.connectionState == ConnectionState::WaitJoinAccept;
    if (waitingForInitialConnection && !ctx.connected && !ctx.connectFailed &&
        currentMs - ctx.connectStartMs > connectTimeoutMs)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Errors,
            "network.client.connect.timed-out",
            std::to_string(ctx.connectionAttemptId),
            "initial connection did not reach acceptance before its configured deadline",
            ctx.tick,
            {{"connection_id", ctx.connectionAttemptId},
             {"stage", connectionStateName(ctx.connectionState)},
             {"elapsed_ms", currentMs - ctx.connectStartMs},
             {"connect_timeout_ms", connectTimeoutMs},
             {"server_address", ctx.serverAddress},
             {"transport", ctx.transport ? "ice" : "udp"},
             {"room_code", ctx.roomCode.empty()
                                ? ctx.currentRoomCode : ctx.roomCode},
             {"reason_code", "connect_timeout"},
             {"next_expected_event", "network.client.transport.closed"}},
            __FILE__, __LINE__, __func__);
        ctx.connectionStatus = "Connection timed out";
        printf("[NET CONNECT] timeout server=%s\n", ctx.serverAddress.c_str());
        NotificationSystem::instance().pushCritical(
            "Connection timed out",
            "Server status: Connection timed out — " + ctx.serverAddress, 0);
        teardownPreviousSession(ctx, DisconnectPolicy::ConnectionFailure);
    }

    // ── Password popup result: re-trigger join with new password ──────
    if (ctx.wrongPassword && !PasswordPopup::isOpen() && !PasswordPopup::getPassword().empty())
    {
        ctx.serverPassword = PasswordPopup::getPassword();
        ctx.wrongPassword = false;
        PasswordPopup::clearResult();
        const std::string roomCode = !ctx.currentRoomCode.empty()
            ? ctx.currentRoomCode : ctx.roomCode;
        const bool restarted = mpIceConnectStart(ctx, roomCode, playerName);
        printf("[NET CONNECT] password submitted, restarting ICE join room=%s started=%d\n",
               roomCode.c_str(), (int)restarted);
    }

    // ── Connection state machine ───────────────────────────────────────
    if (ctx.connectionState == ConnectionState::Connecting ||
        ctx.connectionState == ConnectionState::WaitJoinAccept)
    {
        if (!ctx.wrongPassword && !ctx.serverIdentityMismatch &&
            currentMs - ctx.lastHelloMs > 500)
        {
            if (!ctx.joinToken.empty())
            {
                sendJoinRequest(ctx, playerName);
                ctx.connectionState = ConnectionState::WaitJoinAccept;
                NetworkEvents::Context context;
                context.connectionId = ctx.connectionAttemptId;
                context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
                context.playerId = ctx.localPlayerId;
                context.role = "client";
                context.transport = ctx.transport ? "ice" : "udp";
                context.serverAddress = ctx.serverAddress;
                context.roomCode = ctx.roomCode.empty()
                    ? ctx.currentRoomCode : ctx.roomCode;
                const std::string joinTokenFp = avatarSha256Hex(
                    reinterpret_cast<const uint8_t*>(ctx.joinToken.data()),
                    ctx.joinToken.size()).substr(0, 12);
                NetworkEvents::emit(
                    context, "network.client.join.request_sent", "sent", "ok",
                    "join_token_present", "network.server.join.received",
                    ctx.tick,
                    nlohmann::json{{"join_request_sends", ctx.joinRequestSends},
                                   {"join_request_id", ctx.joinRequestId},
                                   {"notice_id", ctx.joinNoticeId},
                                   {"join_token_fingerprint", joinTokenFp}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            else
            {
                HelloPacket hello{};
                hello.header.type = PACKET_HELLO;
                hello.header.tick = ctx.tick;
                copyTickName(hello.name, playerName);
                std::memset(hello.avatarName, 0, sizeof(hello.avatarName));
                std::strncpy(hello.avatarName, GetPlayerSettings().avatarName.c_str(), sizeof(hello.avatarName) - 1);
                mpSendPacket(ctx, &hello, sizeof(hello));
                if (ctx.lastHelloMs == 0)
                {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network,
                        StructuredLevel::Important,
                        "network.client.hello.sent", "",
                        "sent first handshake hello to server", ctx.tick,
                        {{"server_address", ctx.serverAddress},
                         {"transport", ctx.transport ? "active" : "missing"}},
                        __FILE__, __LINE__, __func__);
                }
            }
            ctx.lastHelloMs = currentMs;
        }
    }

    if (ctx.connectionState == ConnectionState::Reconnecting)
    {
        mpTickReconnect(ctx);
    }

    // ── Receive loop ──
    // Polls either the ICE transport or raw UDP socket for incoming packets.
    // Processes each packet through the shared dispatch chain.
    char buffer[MAX_RECEIVE_PACKET_BYTES];

    // Lambda to process a single validated packet from buffer[0..bytes)
    auto processPacket = [&](int bytes) {
        MIMITA_PERF_SCOPE("Network::PacketDispatch");
        PacketHeader* header = reinterpret_cast<PacketHeader*>(buffer);
        if (bytes < (int)sizeof(PacketHeader) ||
            header->magic != PROTOCOL_MAGIC ||
            header->version != PROTOCOL_VERSION)
            return;

        MimitaNet::PacketRoute::record(
            MimitaNet::PacketRoute::Direction::Client, header->type, "dll",
            __FILE__);

        // Any validated packet from the server resets the real-time heartbeat
        // so connection timeouts are measured with monotonic wall-clock time,
        // never snapshot sequence gaps or entity absence.
        ctx.lastHeardServerMs = nowMs();

        if (header->type == PACKET_WELCOME && bytes >= (int)sizeof(WelcomePacket))
        {
            WelcomePacket* welcome = reinterpret_cast<WelcomePacket*>(buffer);
            const char* expectedRunId = std::getenv("MIMITA_EXPECTED_RUN_ID");
            const char* expectedBuildId = std::getenv("MIMITA_EXPECTED_BUILD_ID");
            const bool runMismatch = expectedRunId && *expectedRunId &&
                std::strncmp(expectedRunId, welcome->runtimeRunId,
                             sizeof(welcome->runtimeRunId)) != 0;
            const bool buildMismatch = expectedBuildId && *expectedBuildId &&
                std::strncmp(expectedBuildId, welcome->runtimeBuildId,
                             sizeof(welcome->runtimeBuildId)) != 0;
            if (runMismatch || buildMismatch)
            {
                warnServerIdentityMismatch(
                    ctx, "welcome", expectedRunId, expectedBuildId,
                    welcome->runtimeRunId, welcome->runtimeBuildId);
            }
            if (ctx.connected &&
                ctx.localPlayerId == welcome->assignedPlayerId &&
                ctx.requiredMapId == std::string(welcome->mapId) &&
                ctx.reliableEventSessionId == welcome->reliableEventSessionId)
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.client.join.duplicate-accept-ignored",
                    std::to_string(ctx.connectionAttemptId),
                    "ignored duplicate Welcome for the already applied session",
                    ctx.tick,
                    {{"join_request_id", ctx.joinRequestId},
                     {"notice_id", ctx.joinNoticeId},
                     {"assigned_player_id", ctx.localPlayerId},
                     {"required_map_id", std::string(welcome->mapId)}},
                    __FILE__, __LINE__, __FUNCTION__);
                return;
            }
            const uint32_t previousPlayerId = ctx.localPlayerId;
            const std::string previousRequiredMap = ctx.requiredMapId;
            const uint32_t previousEpoch = ctx.transformEpoch;
            ctx.localPlayerId = welcome->assignedPlayerId;
            ctx.connected = true;
            ctx.connectFailed = false;
            ctx.connectionState = ConnectionState::Connected;
            ctx.connectionStatus = "Connected";
            ctx.approvedLocalName = welcome->approvedName;
            ctx.reconnectToken = welcome->reconnectToken;
            ctx.reliableEventSessionId = welcome->reliableEventSessionId;
            // A new session cannot complete chunks from the previous one.
            gLuauSnapshotAssemblies.clear();
            ctx.requiredMapId = welcome->mapId;
            ctx.transformEpoch = welcome->header.transformEpoch;
            ctx.nextMovementSequence = 1;
            ctx.joinAcceptedMs = nowMs();
            ctx.playableEmitted = false;
            ctx.spawnAppliedSnapshotBaseline = 0;
            {
                NetworkEvents::Context context;
                context.connectionId = ctx.connectionAttemptId;
                context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
                context.playerId = ctx.localPlayerId;
                context.role = "client";
                context.transport = ctx.transport ? "ice" : "udp";
                context.serverAddress = ctx.serverAddress;
                context.roomCode = ctx.roomCode.empty()
                    ? ctx.currentRoomCode : ctx.roomCode;
                NetworkEvents::emit(
                    context, "network.client.join.accepted", "accepted", "ok",
                    "welcome", "network.client.map.sync.start",
                    welcome->header.tick,
                    nlohmann::json{{"assigned_player_id", ctx.localPlayerId},
                                   {"required_map_id", std::string(welcome->mapId)},
                                   {"server_build_id", std::string(welcome->runtimeBuildId)},
                                   {"server_run_id", std::string(welcome->runtimeRunId)},
                                   {"join_request_id", ctx.joinRequestId},
                                   {"notice_id", ctx.joinNoticeId},
                                   {"source", ctx.joinSource},
                                   {"join_token_fingerprint", avatarSha256Hex(
                                        reinterpret_cast<const uint8_t*>(ctx.joinToken.data()),
                                        ctx.joinToken.size()).substr(0, 12)},
                                   {"reconnect_attempt",
                                    ctx.reconnectAttempts}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            const bool mapSyncIdentityChanged =
                previousPlayerId != ctx.localPlayerId ||
                previousRequiredMap != ctx.requiredMapId ||
                previousEpoch != ctx.transformEpoch;
            if (mapSyncIdentityChanged) {
                ctx.clientMapReadySent = false;
                ctx.lastClientMapReadySendMs = 0;
                ctx.clientMapReadySentForMap.clear();
                ctx.clientMapReadySentForPlayerId = 0;
                ctx.mapLoadAttempts = 0;
                ctx.lastMapLoadAttemptMs = 0;
            }
            mpLogConnectStage(ctx, "join_accept", "ok",
                nowMs() - ctx.connectStartMs, 0, "", "welcome received");
            mpLogConnectStage(ctx, "map_required", "ok", 0, 0, "",
                std::string(welcome->mapId));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.map-required", "",
                "server-required map received", welcome->header.tick,
                {{"source", "welcome"},
                 {"required_map_id", std::string(welcome->mapId)},
                 {"assigned_player_id", ctx.localPlayerId},
                 {"server_build_id", std::string(welcome->runtimeBuildId)}},
                __FILE__, __LINE__, __FUNCTION__);
            // Reset reconciliation state for new connection
            ctx.hasLocalServerPosition = false;
            ctx.localPlayerReconciled = false;
            ctx.localServerEpoch = 0;
            ctx.lastAppliedEpoch = 0;
            ctx.teleportResync = false;
            ctx.awaitingTeleportAck = false;
            printf("[NET CONNECT] player=%u serverTick=%u tickRate=%.0f mapId=%s epoch=%u\n",
                   ctx.localPlayerId, welcome->header.tick, welcome->tickRate,
                   welcome->mapId, ctx.transformEpoch);
            ctx.playerRegistry[ctx.localPlayerId] = {
                ctx.approvedLocalName.empty() ? playerName : ctx.approvedLocalName,
                ctx.localPlayerId,
                0,
                MimitaVip::freeAppearance()
            };
            eraseLocalReplica(ctx, ctx.localPlayerId, "welcome");
            printf("[NET CONNECT] player=%u serverTick=%u tickRate=%.0f mapId=%s\n",
                   ctx.localPlayerId, welcome->header.tick, welcome->tickRate,
                   welcome->mapId);
            mpNotifyConnectionStateChange(ctx, ConnectionState::Connecting,
                                          ConnectionState::Connected);
        }
        else if (header->type == PACKET_JOIN_ACCEPT && bytes >= (int)sizeof(JoinAcceptPacket))
        {
            const JoinAcceptPacket* accept = reinterpret_cast<const JoinAcceptPacket*>(buffer);
            const char* expectedRunId = std::getenv("MIMITA_EXPECTED_RUN_ID");
            const char* expectedBuildId = std::getenv("MIMITA_EXPECTED_BUILD_ID");
            const bool identityMismatch =
                (expectedRunId && *expectedRunId && std::strncmp(expectedRunId, accept->runtimeRunId, sizeof(accept->runtimeRunId)) != 0) ||
                (expectedBuildId && *expectedBuildId && std::strncmp(expectedBuildId, accept->runtimeBuildId, sizeof(accept->runtimeBuildId)) != 0);
            if (identityMismatch)
            {
                warnServerIdentityMismatch(
                    ctx, "join_accept", expectedRunId, expectedBuildId,
                    accept->runtimeRunId, accept->runtimeBuildId);
            }
            // JoinRequest retries under loss/latency can queue duplicate accepts.
            // Re-applying one resets map/spawn state after authoritative spawn.
            if (ctx.connected &&
                ctx.localPlayerId == accept->assignedPlayerId &&
                ctx.requiredMapId == std::string(accept->mapId) &&
                ctx.reliableEventSessionId == accept->reliableEventSessionId)
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.client.join.duplicate-accept-ignored",
                    std::to_string(ctx.connectionAttemptId),
                    "ignored duplicate JoinAccept for the already applied session",
                    ctx.tick,
                    {{"join_request_id", ctx.joinRequestId},
                     {"notice_id", ctx.joinNoticeId},
                     {"assigned_player_id", ctx.localPlayerId},
                     {"required_map_id", std::string(accept->mapId)}},
                    __FILE__, __LINE__, __FUNCTION__);
                return;
            }
            const uint32_t previousPlayerId = ctx.localPlayerId;
            const std::string previousRequiredMap = ctx.requiredMapId;
            const uint32_t previousEpoch = ctx.transformEpoch;
            ctx.localPlayerId = accept->assignedPlayerId;
            ctx.connected = true;
            ctx.connectFailed = false;
            ctx.connectionState = ConnectionState::Connected;
            ctx.connectionStatus = "Connected";
            ctx.wrongPassword = false;
            ctx.approvedLocalName = accept->approvedName;
            ctx.reconnectToken = accept->reconnectToken;
            ctx.reliableEventSessionId = accept->reliableEventSessionId;
            ctx.requiredMapId = accept->mapId;
            ctx.transformEpoch = accept->header.transformEpoch;
            ctx.nextMovementSequence = 1;
            ctx.joinAcceptedMs = nowMs();
            ctx.playableEmitted = false;
            ctx.spawnAppliedSnapshotBaseline = 0;
            {
                NetworkEvents::Context context;
                context.connectionId = ctx.connectionAttemptId;
                context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
                context.playerId = ctx.localPlayerId;
                context.role = "client";
                context.transport = ctx.transport ? "ice" : "udp";
                context.serverAddress = ctx.serverAddress;
                context.roomCode = ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode;
                NetworkEvents::emit(
                    context, "network.client.join.accepted", "accepted", "ok",
                    "join_accept", "network.client.map.sync.start",
                    accept->header.tick,
                    nlohmann::json{{"assigned_player_id", ctx.localPlayerId},
                                   {"required_map_id", std::string(accept->mapId)},
                                   {"server_build_id", std::string(accept->runtimeBuildId)},
                                   {"server_run_id", std::string(accept->runtimeRunId)},
                                   {"join_request_id", ctx.joinRequestId},
                                   {"notice_id", ctx.joinNoticeId},
                                   {"source", ctx.joinSource},
                                   {"join_token_fingerprint", avatarSha256Hex(
                                        reinterpret_cast<const uint8_t*>(ctx.joinToken.data()),
                                        ctx.joinToken.size()).substr(0, 12)}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            const bool mapSyncIdentityChanged =
                previousPlayerId != ctx.localPlayerId ||
                previousRequiredMap != ctx.requiredMapId ||
                previousEpoch != ctx.transformEpoch;
            if (mapSyncIdentityChanged) {
                ctx.clientMapReadySent = false;
                ctx.lastClientMapReadySendMs = 0;
                ctx.clientMapReadySentForMap.clear();
                ctx.clientMapReadySentForPlayerId = 0;
                ctx.mapLoadAttempts = 0;
                ctx.lastMapLoadAttemptMs = 0;
            }
            mpLogConnectStage(ctx, "join_accept", "ok",
                nowMs() - ctx.connectStartMs, 0, "", "join accept received");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.join.stage", std::to_string(ctx.connectionAttemptId),
                "client applied join accept and began required-map load", ctx.tick,
                {{"stage", "join_accept_applied"}, {"result", "success"},
                 {"join_request_id", ctx.joinRequestId},
                 {"notice_id", ctx.joinNoticeId},
                 {"player_id", ctx.localPlayerId}, {"map", ctx.requiredMapId},
                 {"room_code", ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode},
                 {"server_address", ctx.serverAddress}, {"connection_state", "Connected"},
                 {"runtime_build_id", accept->runtimeBuildId},
                 {"runtime_run_id", accept->runtimeRunId}},
                __FILE__, __LINE__, __FUNCTION__);
            mpLogConnectStage(ctx, "map_required", "ok", 0, 0, "",
                std::string(accept->mapId));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.map-required", "",
                "server-required map received", accept->header.tick,
                {{"source", "join_accept"},
                 {"required_map_id", std::string(accept->mapId)},
                 {"assigned_player_id", ctx.localPlayerId}},
                __FILE__, __LINE__, __FUNCTION__);
            // Reset reconciliation state for new connection
            ctx.hasLocalServerPosition = false;
            ctx.localPlayerReconciled = false;
            ctx.localServerEpoch = 0;
            ctx.lastAppliedEpoch = 0;
            ctx.teleportResync = false;
            ctx.awaitingTeleportAck = false;
            printf("[NET CONNECT] join accepted player=%u tickRate=%.0f mapId=%s epoch=%u\n",
                   ctx.localPlayerId, accept->tickRate, accept->mapId, ctx.transformEpoch);
            ctx.playerRegistry[ctx.localPlayerId] = {
                ctx.approvedLocalName.empty() ? playerName : ctx.approvedLocalName,
                ctx.localPlayerId,
                0,
                MimitaVip::freeAppearance()
            };
            eraseLocalReplica(ctx, ctx.localPlayerId, "join-accept");
            printf("[NET CONNECT] join accepted player=%u tickRate=%.0f mapId=%s\n",
                   ctx.localPlayerId, accept->tickRate, accept->mapId);
            mpNotifyConnectionStateChange(ctx, ConnectionState::Connecting,
                                          ConnectionState::Connected);
        }
        else if (header->type == PACKET_JOIN_REJECT && bytes >= (int)sizeof(JoinRejectPacket))
        {
            const JoinRejectPacket* reject = reinterpret_cast<const JoinRejectPacket*>(buffer);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Errors,
                "network.join.stage", std::to_string(ctx.connectionAttemptId),
                "server rejected the join request", ctx.tick,
                {{"stage", "join_rejected"}, {"result", "rejected"},
                 {"join_request_id", ctx.joinRequestId},
                 {"notice_id", ctx.joinNoticeId},
                 {"reject_reason_code", reject->reason},
                 {"room_code", ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode},
                 {"server_address", ctx.serverAddress},
                 {"required_map_id", ctx.requiredMapId}},
                __FILE__, __LINE__, __FUNCTION__);
            {
                NetworkEvents::Context context;
                context.connectionId = ctx.connectionAttemptId;
                context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
                context.playerId = ctx.localPlayerId;
                context.role = "client";
                context.transport = ctx.transport ? "ice" : "udp";
                context.serverAddress = ctx.serverAddress;
                context.roomCode = ctx.roomCode.empty()
                    ? ctx.currentRoomCode : ctx.roomCode;
                const std::string reasonCode =
                    "join_reject_reason_" + std::to_string(reject->reason);
                NetworkEvents::emit(
                    context, "network.client.join.rejected", "rejected",
                    "rejected", reasonCode.c_str(),
                    reject->reason == 5 ? "network.client.connect.requested" : "none",
                    ctx.tick, nlohmann::json{{"reject_reason_code", reject->reason},
                                            {"join_request_id", ctx.joinRequestId},
                                            {"notice_id", ctx.joinNoticeId},
                                            {"join_token_fingerprint", avatarSha256Hex(
                                                 reinterpret_cast<const uint8_t*>(ctx.joinToken.data()),
                                                 ctx.joinToken.size()).substr(0, 12)}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            if (reject->reason == 5)
            {
                ctx.wrongPassword = true;
                ctx.connectionStatus = "Wrong password";
                ctx.connectionState = ConnectionState::Disconnected;
                PasswordPopup::open(ctx.roomCode, "");
                PasswordPopup::setWrongPassword(true);
                printf("[NET CONNECT] join rejected reason=5 wrong-password\n");
            }
            else
            {
                std::string reasonCode = "rejected";
                std::string message = "Server rejected the join request";
                if (reject->reason == 1) {
                    reasonCode = "server_full";
                    message = "Server is full - try again later";
                } else if (reject->reason == 2) {
                    reasonCode = "join_token_rejected";
                    message = "Server could not verify the join token - try again";
                } else if (reject->reason == 3) {
                    reasonCode = "server_restricted";
                    message = "Server is not accepting this player";
                }
                ctx.connectionStatus = message;
                printf("[NET CONNECT] join rejected reason=%u code=%s\n",
                       reject->reason, reasonCode.c_str());
                {
                    NetworkEvents::Context context;
                    context.connectionId = ctx.connectionAttemptId;
                    context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
                    context.playerId = ctx.localPlayerId;
                    context.role = "client";
                    context.transport = ctx.transport ? "ice" : "udp";
                    context.serverAddress = ctx.serverAddress;
                    context.roomCode = ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode;
                    NetworkEvents::emit(
                        context, "network.client.join.failed", "failed", "terminal",
                        reasonCode.c_str(), "none", ctx.tick,
                        nlohmann::json{{"join_request_id", ctx.joinRequestId},
                                       {"notice_id", ctx.joinNoticeId},
                                       {"source", ctx.joinSource},
                                       {"stage", "join_reject"},
                                       {"reject_reason_code", reject->reason},
                                       {"user_message", message},
                                       {"retryable", false}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                NotificationSystem::instance().pushCritical("Could not join server", message, 0);
                teardownPreviousSession(ctx, DisconnectPolicy::Rejected);
            }
        }
        else if (header->type == PACKET_RECONNECT_ACCEPT && bytes >= (int)sizeof(ReconnectAcceptPacket))
        {
            const ReconnectAcceptPacket* accept = reinterpret_cast<const ReconnectAcceptPacket*>(buffer);
            const char* expectedRunId = std::getenv("MIMITA_EXPECTED_RUN_ID");
            const char* expectedBuildId = std::getenv("MIMITA_EXPECTED_BUILD_ID");
            const bool identityMismatch =
                (expectedRunId && *expectedRunId && std::strncmp(expectedRunId, accept->runtimeRunId, sizeof(accept->runtimeRunId)) != 0) ||
                (expectedBuildId && *expectedBuildId && std::strncmp(expectedBuildId, accept->runtimeBuildId, sizeof(accept->runtimeBuildId)) != 0);
            if (identityMismatch)
            {
                warnServerIdentityMismatch(
                    ctx, "reconnect_accept", expectedRunId, expectedBuildId,
                    accept->runtimeRunId, accept->runtimeBuildId);
            }
            ctx.localPlayerId = accept->assignedPlayerId;
            // Resume transport sends so the server can keep producing
            // authoritative state, but do not publish a Connected health
            // state until that state has actually arrived.
            ctx.connected = true;
            ctx.connectFailed = false;
            // The accept restores the player slot, but it is not a gameplay
            // snapshot. Keep Reconnecting until mpUpdateConnectionHealth sees
            // a fresh authoritative snapshot; otherwise a stale-snapshot
            // reconnect immediately flips back to Connected and loops.
            ctx.approvedLocalName = accept->approvedName;
            ctx.reconnectToken = accept->reconnectToken;
            ctx.reliableEventSessionId = accept->reliableEventSessionId;
            // A reconnect accept restores the player slot, but older servers
            // could omit the map id. Preserve the previous authoritative map
            // in that case instead of clearing map-sync and looping on
            // "synchronizing map".
            const std::string previousRequiredMap = ctx.requiredMapId;
            const std::string acceptedMap = accept->mapId[0] != '\0'
                ? std::string(accept->mapId)
                : previousRequiredMap;
            ctx.requiredMapId = acceptedMap;
            // Re-arm the map-ready handshake for this transport. The server
            // re-arms its transform epoch when it receives the fresh ready,
            // including when the required map did not change.
            ctx.clientMapReadySent = false;
            ctx.lastClientMapReadySendMs = 0;
            ctx.clientMapReadySentForMap.clear();
            ctx.clientMapReadySentForPlayerId = 0;
            ctx.mapLoadAttempts = 0;
            ctx.lastMapLoadAttemptMs = 0;
            if (accept->spawnGeneration != 0)
                ctx.lastKnownSpawnGeneration = accept->spawnGeneration;
            ctx.localServerPosition = {accept->restorePx, accept->restorePy, accept->restorePz};
            ctx.localServerHealth = accept->restoredHealth;
            ctx.hasLocalServerPosition = true;
            ctx.transformEpoch = accept->header.transformEpoch;
            ctx.localServerEpoch = accept->header.transformEpoch;
            ctx.nextMovementSequence = 1;
            ctx.lastAppliedEpoch = 0;
            ctx.localPlayerReconciled = false;
            ctx.teleportResync = false;
            ctx.awaitingTeleportAck = false;
            eraseLocalReplica(ctx, ctx.localPlayerId, "reconnect-accept");
            printf("[NET RECONNECT] accepted player=%u health=%d kills=%d deaths=%d epoch=%u spawnGen=%u\n",
                   ctx.localPlayerId, accept->restoredHealth,
                   accept->restoredKills, accept->restoredDeaths,
                   ctx.transformEpoch, ctx.lastKnownSpawnGeneration);
            {
                NetworkEvents::Context context;
                context.connectionId = ctx.connectionAttemptId;
                context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
                context.playerId = ctx.localPlayerId;
                context.role = "client";
                context.transport = ctx.transport ? "ice" : "udp";
                context.serverAddress = ctx.serverAddress;
                context.roomCode = ctx.roomCode.empty()
                    ? ctx.currentRoomCode : ctx.roomCode;
                NetworkEvents::emit(
                    context, "network.client.reconnect.accepted", "accepted",
                    "ok", "reconnect_accept", "network.client.snapshot.recovery",
                    ctx.tick,
                    nlohmann::json{{"assigned_player_id", ctx.localPlayerId},
                                   {"required_map_id", ctx.requiredMapId},
                                   {"spawn_generation", ctx.lastKnownSpawnGeneration},
                                   {"server_build_id", std::string(accept->runtimeBuildId)}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.join.stage", std::to_string(ctx.connectionAttemptId),
                "client applied reconnect accept and is waiting for fresh authoritative state",
                ctx.tick,
                {{"stage", "reconnect_accept_applied"},
                 {"result", "waiting_for_snapshot"},
                 {"player_id", ctx.localPlayerId},
                 {"connection_state", connectionStateName(ctx.connectionState)},
                 {"connected_transport", ctx.connected},
                 {"server_address", ctx.serverAddress},
                 {"room_code", ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode},
                 {"runtime_build_id", accept->runtimeBuildId},
                 {"runtime_run_id", accept->runtimeRunId}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        else if (header->type == PACKET_DISAGREEMENT && bytes >= (int)sizeof(DisagreementPacket))
        {
            mpProcessDisagreementPacket(ctx, reinterpret_cast<const DisagreementPacket*>(buffer));
        }
        else if (header->type == PACKET_SNAPSHOT && bytes >= (int)sizeof(SnapshotPacket))
        {
            SnapshotPacket* snapshot = reinterpret_cast<SnapshotPacket*>(buffer);
            const uint64_t priorSnapshotTick = ctx.lastSnapshotTick;
            if (ctx.lastSnapshotTick != 0 &&
                snapshot->header.tick > ctx.lastSnapshotTick + 1)
            {
                ctx.snapshotsMissed +=
                    snapshot->header.tick - ctx.lastSnapshotTick - 1;
                if (snapshot->header.tick - ctx.lastSnapshotTick > POST_GAP_RESYNC_TICKS)
                {
                    ctx.postGapResync = true;
                    ctx.postGapResyncDeadlineMs = nowMs() + POST_GAP_RESYNC_WINDOW_MS;
                }
            }
            noteSnapshotBeforeAccept(ctx);
            ++ctx.snapshotsReceived;
            // Monotonic: a reordered older snapshot must never regress the
            // newest-seen tick used for missed-snapshot accounting and UI.
            if (snapshot->header.tick > ctx.lastSnapshotTick)
                ctx.lastSnapshotTick = snapshot->header.tick;
            if (snapshot->header.tick > ctx.latestServerTick)
                ctx.latestServerTick = snapshot->header.tick;
            ctx.lastSnapshotReceivedMs = nowMs();
            uint32_t count = std::min(snapshot->entityCount, (uint32_t)MAX_SNAPSHOT_ENTITIES);

            processSnapshotEntities(ctx, snapshot->entities, count,
                                    snapshot->header.tick, dt, "legacy");
            logClientSnapshotDiagnostics(ctx, snapshot->header.tick,
                                         priorSnapshotTick == 0 || snapshot->header.tick <= priorSnapshotTick
                                             ? 0 : snapshot->header.tick - priorSnapshotTick,
                                         count, static_cast<size_t>(bytes), 1, "legacy");
        }
        else if (header->type == PACKET_SHOT_EVENT &&
                 bytes >= (int)sizeof(ShotEventPacket))
        {
            mpProcessShotEventPacket(ctx, reinterpret_cast<const ShotEventPacket*>(buffer));
        }
        // Chunked snapshot: smaller than legacy SnapshotPacket = chunk
        else if (header->type == PACKET_SNAPSHOT &&
                 bytes >= (int)sizeof(PacketHeader) + 12 &&
                 bytes < (int)sizeof(SnapshotPacket))
        {
            noteSnapshotBeforeAccept(ctx);

            SnapshotChunkPacket chunk{};
            std::string chunkError;
            if (!parseSnapshotChunk(buffer, (size_t)bytes, chunk, &chunkError))
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "client.snapshot.chunk-rejected", "snapshot-chunk",
                    "snapshot chunk rejected before reassembly", header->tick,
                    {{"bytes", bytes}, {"reason", chunkError}},
                    __FILE__, __LINE__, __FUNCTION__);
                return;
            }

            // Buffer the chunk
            // NOTE: ctx.latestServerTick is NOT advanced per chunk — a partial
            // chunk set is not a usable snapshot, and advancing the newest tick
            // would let the monotonic render clock over-run the buffer while
            // the remaining chunks assemble. It advances only on full
            // reassembly below.
            auto& bufMap = ctx.snapshotChunkBuffers[chunk.header.tick];
            bufMap.chunks[chunk.chunkIndex] = chunk;
            bufMap.lastReceiveMs = nowMs();
            // A live chunk is proof the server is still sending even while the
            // rest of this tick is in flight. Do not let one missing chunk
            // trigger the reconnect state machine.
            ctx.lastSnapshotReceivedMs = nowMs();
            while (ctx.snapshotChunkBuffers.size() > 8) {
                auto oldest = ctx.snapshotChunkBuffers.begin();
                for (auto it = ctx.snapshotChunkBuffers.begin();
                     it != ctx.snapshotChunkBuffers.end(); ++it)
                    if (it->first < oldest->first &&
                        it->first != chunk.header.tick)
                        oldest = it;
                if (oldest->first == chunk.header.tick)
                    break;
                ctx.snapshotChunkBuffers.erase(oldest);
            }

            // Do NOT increment snapshotsReceived per chunk — wait for full reassembly
            // Do NOT update lastSnapshotTick yet — wait until all chunks arrive

            // Check if all chunks for this tick have arrived
            if (bufMap.chunks.size() != chunk.chunkCount)
            {
                static uint64_t lastChunkProgressLogMs = 0;
                const uint64_t nowProgress = nowMs();
                if (nowProgress - lastChunkProgressLogMs >= 1000)
                {
                    lastChunkProgressLogMs = nowProgress;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Important,
                        "client.snapshot.chunk-progress", "snapshot-chunk",
                        "snapshot is waiting for remaining chunks", chunk.header.tick,
                        {{"snapshot_tick", chunk.header.tick},
                         {"chunk_index", chunk.chunkIndex},
                         {"received_chunks", bufMap.chunks.size()},
                         {"expected_chunks", chunk.chunkCount},
                         {"entity_count_in_chunk", chunk.entityCount}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                // Clean stale buffers
                uint64_t nowClean = nowMs();
                const uint64_t chunkTimeoutMs = (uint64_t)(
                    NetworkingConfig::instance().data().snapshotBuffer.chunkReassemblyTimeoutSeconds * 1000.0);
                for (auto it = ctx.snapshotChunkBuffers.begin(); it != ctx.snapshotChunkBuffers.end(); )
                {
                    if (nowClean - it->second.lastReceiveMs > chunkTimeoutMs)
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Network, StructuredLevel::Important,
                            "client.snapshot.chunk-timeout", "snapshot-chunk",
                            "incomplete snapshot discarded after reassembly timeout",
                            it->first,
                            {{"snapshot_tick", it->first},
                             {"received_chunks", it->second.chunks.size()},
                             {"expected_chunks", chunk.chunkCount},
                             {"timeout_ms", chunkTimeoutMs}},
                            __FILE__, __LINE__, __FUNCTION__);
                        it = ctx.snapshotChunkBuffers.erase(it);
                    }
                    else ++it;
                }
                return;
            }

            // All chunks received — sort and reassemble
            const uint64_t priorSnapshotTick = ctx.lastSnapshotTick;
            std::vector<SnapshotChunkPacket> sorted;
            sorted.reserve(chunk.chunkCount);
            for (uint16_t ci = 0; ci < chunk.chunkCount; ++ci)
            {
                auto it = bufMap.chunks.find(ci);
                if (it == bufMap.chunks.end()) { sorted.clear(); break; }
                sorted.push_back(it->second);
            }
            if (sorted.empty())
            {
                ctx.snapshotChunkBuffers.erase(chunk.header.tick);
                return;
            }

            std::vector<CompactEntityData> outEntities;
            std::string reassemblyError;
            if (!reassembleSnapshotChunks(sorted, outEntities, &reassemblyError))
            {
                static uint64_t lastReassemblyFailMs = 0;
                const uint64_t nowReassemblyFailMs = nowMs();
                if (nowReassemblyFailMs - lastReassemblyFailMs >= 1000) {
                    lastReassemblyFailMs = nowReassemblyFailMs;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Errors,
                        "client.snapshot.reassemble-failed", "snapshot-chunk",
                        "snapshot discarded during chunk reassembly",
                        chunk.header.tick,
                        {{"snapshot_tick", chunk.header.tick},
                         {"chunk_count", chunk.chunkCount},
                         {"entity_count", outEntities.size()},
                         {"reason", reassemblyError.empty() ? "unknown" : reassemblyError}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                ctx.snapshotChunkBuffers.erase(chunk.header.tick);
                return;
            }

            // Track missed snapshots
            if (ctx.lastSnapshotTick != 0 &&
                chunk.header.tick > ctx.lastSnapshotTick + 1)
            {
                ctx.snapshotsMissed += chunk.header.tick - ctx.lastSnapshotTick - 1;
                if (chunk.header.tick - ctx.lastSnapshotTick > POST_GAP_RESYNC_TICKS)
                {
                    ctx.postGapResync = true;
                    ctx.postGapResyncDeadlineMs = nowMs() + POST_GAP_RESYNC_WINDOW_MS;
                }
            }

            // Update stats exactly once per complete snapshot
            ++ctx.snapshotsReceived;
            if (chunk.header.tick > ctx.lastSnapshotTick)
                ctx.lastSnapshotTick = chunk.header.tick;
            if (chunk.header.tick > ctx.latestServerTick)
                ctx.latestServerTick = chunk.header.tick;
            ctx.lastSnapshotReceivedMs = nowMs();

            // Convert compact entities to snapshot entities and process
            std::vector<SnapshotEntity> snapshotEntities;
            snapshotEntities.reserve(outEntities.size());
            for (const auto& ce : outEntities)
                snapshotEntities.push_back(snapshotEntityFromCompact(ce));

            // printf("[CLIENT CHUNK SNAPSHOT] tick=%u chunks=%d entities=%zu snapshotsReceived=%llu\n",
            //        chunk.header.tick, chunk.chunkCount, snapshotEntities.size(),
            //        (unsigned long long)ctx.snapshotsReceived);

            processSnapshotEntities(ctx, snapshotEntities.data(),
                                    (uint32_t)snapshotEntities.size(),
                                    chunk.header.tick, dt, "chunk");

            static uint64_t lastNpcAvatarSnapshotLogMs = 0;
            const uint64_t avatarLogNow = nowMs();
            if (avatarLogNow - lastNpcAvatarSnapshotLogMs >= 1000)
            {
                uint32_t npcCount = 0;
                uint32_t npcEmptyAvatarCount = 0;
                for (const SnapshotEntity& entity : snapshotEntities)
                {
                    if (entity.entityType != ENTITY_NPC)
                        continue;
                    ++npcCount;
                    if (entity.avatarName[0] == '\0')
                        ++npcEmptyAvatarCount;
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "client.npc-avatar.snapshot-reassembled", "client-npc-avatar",
                    "complete snapshot reassembled before NPC avatar binding", chunk.header.tick,
                    {{"snapshot_tick", chunk.header.tick},
                     {"chunk_count", chunk.chunkCount},
                     {"entity_count", snapshotEntities.size()},
                     {"npc_count", npcCount},
                     {"npc_empty_avatar_count", npcEmptyAvatarCount}},
                    __FILE__, __LINE__, __FUNCTION__);
                lastNpcAvatarSnapshotLogMs = avatarLogNow;
            }

            logClientSnapshotDiagnostics(ctx, chunk.header.tick,
                                         priorSnapshotTick == 0 || chunk.header.tick <= priorSnapshotTick
                                             ? 0 : chunk.header.tick - priorSnapshotTick,
                                         snapshotEntities.size(), static_cast<size_t>(bytes),
                                         chunk.chunkCount, "chunk");

            ctx.snapshotChunkBuffers.erase(chunk.header.tick);
        }
        else if (header->type == PACKET_PROJECTILE_SPAWN_EVENT &&
                 bytes >= (int)sizeof(ProjectileSpawnEventPacket))
        {
            mpProcessProjectileSpawnEventPacket(
                ctx, reinterpret_cast<const ProjectileSpawnEventPacket*>(buffer));
        }
        else if (header->type == PACKET_PROJECTILE_STATE_EVENT &&
                 bytes >= (int)sizeof(ProjectileStateEventPacket))
        {
            mpProcessProjectileStateEventPacket(
                ctx, reinterpret_cast<const ProjectileStateEventPacket*>(buffer));
        }
        else if (header->type == PACKET_PROJECTILE_EXPLODE_EVENT &&
                 bytes >= (int)sizeof(ProjectileExplodeEventPacket))
        {
            mpProcessProjectileExplodeEventPacket(
                ctx, reinterpret_cast<const ProjectileExplodeEventPacket*>(buffer));
        }
        else if (header->type == PACKET_PROJECTILE_DESPAWN_EVENT &&
                 bytes >= (int)sizeof(ProjectileDespawnEventPacket))
        {
            mpProcessProjectileDespawnEventPacket(
                ctx, reinterpret_cast<const ProjectileDespawnEventPacket*>(buffer));
        }
        else if (header->type == PACKET_AVATAR_MANIFEST &&
                 bytes >= (int)sizeof(AvatarManifestChunkPacket))
        {
            mpProcessAvatarManifestPacket(
                ctx, *reinterpret_cast<const AvatarManifestChunkPacket*>(buffer), bytes);
        }
        else if (header->type == PACKET_AVATAR_ASSET_CHUNK &&
                 bytes >= (int)sizeof(AvatarAssetChunkPacket))
        {
            mpProcessAvatarAssetChunkPacket(
                ctx, *reinterpret_cast<const AvatarAssetChunkPacket*>(buffer), bytes);
        }
        else if (header->type == PACKET_ATTACK_RESULT &&
                 bytes >= (int)sizeof(AttackResultPacket))
        {
            const AttackResultPacket* ar = reinterpret_cast<const AttackResultPacket*>(buffer);
            mpProcessAttackResultPacket(ctx, ar);
        }
        else if (header->type == PACKET_PROJECTILE_FIRE_RESULT &&
                 bytes >= (int)sizeof(ProjectileFireResultPacket))
        {
            mpProcessProjectileFireResultPacket(
                ctx, reinterpret_cast<const ProjectileFireResultPacket*>(buffer));
        }
        else if (header->type == PACKET_PELLET_BLAST_EVENT &&
                 bytes >= (int)sizeof(PelletBlastEventPacket))
        {
            mpProcessPelletBlastEventPacket(
                ctx, reinterpret_cast<const PelletBlastEventPacket*>(buffer));
        }
        else if (header->type == PACKET_MELEE_HIT_EVENT &&
                 bytes >= (int)sizeof(MeleeHitEventPacket))
        {
            mpProcessMeleeHitEventPacket(
                ctx, reinterpret_cast<const MeleeHitEventPacket*>(buffer));
        }
        else if (header->type == PACKET_DAMAGE_CONFIRMED_EVENT &&
                 bytes >= (int)sizeof(DamageConfirmedEventPacket))
        {
            mpProcessDamageConfirmedEventPacket(
                ctx, reinterpret_cast<const DamageConfirmedEventPacket*>(buffer));
        }
        else if (header->type == PACKET_DUEL_STATE &&
                 bytes >= (int)offsetof(DuelStatePacket, modeOvertime))
        {
            // Servers send the original 2022-byte wire prefix (within the
            // 2048-byte ICE TCP buffer); copy it into a zeroed full struct so
            // the appended Vehicle Match tail is never read uninitialized.
            DuelStatePacket duelCopy{};
            const std::size_t copyBytes = std::min<std::size_t>(
                sizeof(DuelStatePacket), static_cast<std::size_t>(bytes));
            std::memcpy(&duelCopy, buffer, copyBytes);
            const DuelStatePacket* duel = &duelCopy;
            Debug::log(Debug::Category::Duel,
                "[DuelPacketRecv] type=DuelStatePacket reliable=1 duel=%u mapVersion=%u anchorVersion=%u state=%u phase=%u score=%d-%d players=%u/%u\n",
                duel->duelId, duel->mapVersion, duel->spawnAnchorVersion, duel->stateVersion,
                (unsigned)duel->phase, duel->scoreA, duel->scoreB,
                duel->playerAId, duel->playerBId);
            if (!mpAcceptReliableEventOnce(ctx, duel->eventId, duel->eventSessionId))
                return;
            // Shared mode policy (including JSON presentation) is applied by
            // CommunityMatchClient for every community match. The legacy
            // DuelQueue also needs the same packet for its queue-specific UI.
            CommunityMatchClient::instance().onState(*duel);
            if (std::string(duel->matchMode) == "duel")
                DuelQueue::instance().onDuelState(*duel);
        }
        else if (header->type == PACKET_BOMB_TAG_STATE &&
                 bytes >= (int)sizeof(BombTagStatePacket))
        {
            const BombTagStatePacket* bt = reinterpret_cast<const BombTagStatePacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, bt->eventId, bt->eventSessionId))
                return;
            CommunityMatchClient::instance().onBombTagState(*bt);
        }
        else if (header->type == PACKET_DISASTER_STATE &&
                 bytes >= (int)sizeof(DisasterStatePacket))
        {
            const DisasterStatePacket* disaster =
                reinterpret_cast<const DisasterStatePacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, disaster->eventId, disaster->eventSessionId))
                return;
            CommunityMatchClient::instance().onDisasterState(*disaster);
        }
        else if (header->type == PACKET_DISASTER_WORLD_EFFECT &&
                 bytes >= (int)sizeof(DisasterWorldEffectPacket))
        {
            const DisasterWorldEffectPacket* effect =
                reinterpret_cast<const DisasterWorldEffectPacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, effect->eventId,
                                           effect->eventSessionId))
                return;
            const glm::vec3 point(effect->position[0], effect->position[1],
                                  effect->position[2]);
            glm::vec3 color(1.0f, 0.75f, 0.2f);
            float radius = 0.25f;
            if (effect->effectId == DISASTER_WORLD_EFFECT_EXPLOSION) {
                color = glm::vec3(1.0f, 0.35f, 0.05f);
                radius = 0.6f;
            } else if (effect->effectId == DISASTER_WORLD_EFFECT_SNOW_BURST) {
                color = glm::vec3(0.92f, 0.96f, 1.0f);
                radius = 0.5f;
            } else if (effect->effectId == DISASTER_WORLD_EFFECT_HEAL_PULSE) {
                color = glm::vec3(0.25f, 1.0f, 0.55f);
                radius = 0.35f;
            }
            EffectPartSystem::instance().spawnImpactSphereTick(
                point, color, radius * std::max(0.1f, effect->scale));
            if (effect->effectId == DISASTER_WORLD_EFFECT_HEAL_PULSE &&
                (effect->flags & DISASTER_WORLD_EFFECT_FLAG_SOUND) != 0) {
                playWorldSound("parry-success", point, 0.35f, 1.0f, 20.0f,
                               AudioCategory::UI);
            }
        }
        else if (header->type == PACKET_DISASTER_ENVIRONMENT &&
                 bytes >= (int)sizeof(DisasterEnvironmentPacket))
        {
            const DisasterEnvironmentPacket* environment =
                reinterpret_cast<const DisasterEnvironmentPacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, environment->eventId,
                                           environment->eventSessionId))
                return;
            DisasterEnvironment::instance().onPacket(*environment);
        }
        else if (header->type == PACKET_DUEL_ENEMY_SPAWN &&
                 bytes >= (int)sizeof(DuelEnemySpawnPacket))
        {
            const DuelEnemySpawnPacket* enemy = reinterpret_cast<const DuelEnemySpawnPacket*>(buffer);
            Debug::log(Debug::Category::Duel,
                "[DuelPacketRecv] type=DuelEnemySpawnPacket reliable=1 duel=%u mapVersion=%u anchorVersion=%u respawn=%u enemy=%u pos=(%.3f,%.3f,%.3f)\n",
                enemy->duelId, enemy->mapVersion, enemy->spawnAnchorVersion, enemy->respawnSequence,
                enemy->enemyPlayerId, enemy->posX, enemy->posY, enemy->posZ);
            if (!mpAcceptReliableEventOnce(ctx, enemy->eventId, enemy->eventSessionId))
                return;
            DuelQueue::instance().onDuelEnemySpawn(
                *enemy);
        }
        else if (header->type == PACKET_MAP_CHANGE &&
                 bytes >= (int)sizeof(MapChangePacket))
        {
            const MapChangePacket* mc = reinterpret_cast<const MapChangePacket*>(buffer);
            Debug::log(Debug::Category::Duel,
                "[DuelPacketRecv] type=MapChangePacket reliable=1 duel=%u mapVersion=%u map=%s\n",
                mc->duelId, mc->mapVersion, mc->mapId);
            if (!mpAcceptReliableEventOnce(ctx, mc->eventId, mc->eventSessionId))
                return;
            Debug::log(Debug::Category::Networking, "[NET MAP CHANGE] new=%s\n", mc->mapId);
            // A map change replaces the authoritative world. Drop every remote
            // actor/projectile from the previous map before the new snapshots
            // arrive; otherwise ghosts render against the new map.
            if (ctx.requiredMapId != mc->mapId) {
                mpClearRemoteWorldState(ctx, "map-change");
                DisasterEnvironment::instance().reset();
            }
            // Re-arm the existing map-sync (engine-tick-net) so it loads the
            // new map and re-sends CLIENT_MAP_READY with the fresh id.
            ctx.requiredMapId = mc->mapId;
            ctx.clientMapReadySent = false;
            ctx.lastClientMapReadySendMs = 0;
            ctx.clientMapReadySentForMap.clear();
            ctx.clientMapReadySentForPlayerId = 0;
            ctx.mapLoadAttempts = 0;
            ctx.lastMapLoadAttemptMs = 0;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "world-stream.identity", std::string(mc->mapId),
                "client received canonical world descriptor", ctx.tick,
                {{"side", "client"},
                 {"map", std::string(mc->mapId)},
                 {"seed", mc->worldSeed},
                 {"generator_version", std::string(mc->generatorVersion)},
                 {"descriptor_hash", mc->descriptorHash}},
                __FILE__, __LINE__, __FUNCTION__);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.map-required", "",
                "server-required map changed", ctx.tick,
                {{"source", "map_change"},
                 {"required_map_id", std::string(mc->mapId)},
                 {"duel_id", mc->duelId},
                 {"map_version", mc->mapVersion}},
                __FILE__, __LINE__, __FUNCTION__);
            DuelQueue::instance().onMapChange(mc->mapId, mc->duelId, mc->mapVersion);
        }
        else if (header->type == PACKET_MAP_CONFIG_SNAPSHOT &&
                 bytes >= (int)offsetof(MapConfigSnapshotPacket, data))
        {
            const MapConfigSnapshotPacket* snapshot =
                reinterpret_cast<const MapConfigSnapshotPacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, snapshot->eventId,
                                           snapshot->eventSessionId))
                return;
            processMapConfigSnapshotPacket(ctx, *snapshot);
        }
        else if (header->type == PACKET_LUAU_SNAPSHOT &&
                 bytes >= (int)offsetof(LuauSnapshotPacket, data))
        {
            const LuauSnapshotPacket* snapshot =
                reinterpret_cast<const LuauSnapshotPacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, snapshot->eventId,
                                           snapshot->eventSessionId))
                return;
            processLuauSnapshotPacket(ctx, *snapshot);
        }
        else if (header->type == PACKET_KILL_EVENT &&
                 bytes >= (int)sizeof(KillEventPacket))
        {
            const KillEventPacket* kill = reinterpret_cast<const KillEventPacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, kill->eventId, kill->eventSessionId))
                return;
            const std::string killerName(kill->killerName,
                strnlen(kill->killerName, sizeof(kill->killerName)));
            const std::string victimName(kill->victimName,
                strnlen(kill->victimName, sizeof(kill->victimName)));
            std::string weaponDisplay(kill->weaponDisplay,
                strnlen(kill->weaponDisplay, sizeof(kill->weaponDisplay)));
            if (weaponDisplay.empty()) weaponDisplay = "unknown";
            const uint64_t eventKey =
                ((uint64_t)kill->eventSessionId << 32) | kill->eventId;
            KillfeedManager::instance().onKill(
                killerName, victimName, weaponDisplay, false,
                kill->serverTick, eventKey);
            // R-REWARD-VISUAL-01: the authoritative kill event drives one
            // shared, presentation-only reward effect. Every client (killer,
            // victim, observers) spawns it from the same server position.
            // Persistence is owned by PACKET_RPG_REWARD below.
            if (kill->victimEntityType == ENTITY_NPC &&
                (kill->rewardGold > 0 || kill->rewardXp > 0)) {
                spawnRpgRewardEffect(glm::vec3(kill->victimX, kill->victimY,
                                              kill->victimZ));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rpg.reward.effect", std::to_string(kill->eventId),
                    "replicated reward collection effect spawned", kill->serverTick,
                    nlohmann::json{{"kill_event_id", kill->eventId},
                                   {"victim", kill->victimId},
                                   {"gold", kill->rewardGold},
                                   {"xp", kill->rewardXp},
                                   {"local_player", ctx.localPlayerId}});
            }
            Debug::log(Debug::Category::Networking,
                "[KILL EVENT RX] killer=%s kind=%u victim=%s kind=%u weapon=%s tick=%u event=%u\n",
                killerName.c_str(), (unsigned)kill->killerEntityType,
                victimName.c_str(), (unsigned)kill->victimEntityType,
                weaponDisplay.c_str(), kill->serverTick, kill->eventId);
        }
        else if (header->type == PACKET_RPG_REWARD &&
                 bytes >= (int)sizeof(RpgRewardPacket))
        {
            const RpgRewardPacket* reward =
                reinterpret_cast<const RpgRewardPacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, reward->eventId,
                                           reward->eventSessionId))
                return;
            // R-REWARD-SHARE-01: apply only this player's server-decided share,
            // exactly once. The reliable-event dedupe above already rejects a
            // replayed event id.
            if (ctx.localPlayerId != 0 &&
                reward->creditedPlayerId == ctx.localPlayerId) {
                const int32_t rewardGold = std::max<int32_t>(0, reward->gold);
                const int32_t rewardXp = std::max<int32_t>(0, reward->xp);
                auto& store = RpgProfileStore::instance();
                const bool goldApplied = rewardGold > 0 && store.addGold(rewardGold);
                const bool xpApplied = rewardXp > 0 && store.addXp(rewardXp);
                const uint64_t operation = store.enqueueSave();
                const auto profile = store.snapshot();
                // Publish the reward-updated local test profile to the session
                // host so server-validated shop purchases (and peers) observe
                // the same accepted revision/gold instead of the pre-reward
                // session snapshot.
                const bool published = publishProfileSnapshot(profile, true);
                RewardPopupSystem::instance().pushProgression(
                    reward->victimEntityType == ENTITY_NPC ? 1 : 0,
                    "NPC-" + std::to_string(reward->victimId), "",
                    activeModeGoldPopupOverride());
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rpg.reward.applied", std::to_string(reward->eventId),
                    "server-confirmed damage-share reward applied to the world profile",
                    reward->serverTick,
                    nlohmann::json{{"event_id", reward->eventId},
                                   {"kill_event_id", reward->killEventId},
                                   {"victim", reward->victimId},
                                   {"damage", reward->damage},
                                   {"total_damage", reward->totalDamage},
                                   {"gold", rewardGold},
                                   {"xp", rewardXp},
                                   {"gold_applied", goldApplied},
                                   {"xp_applied", xpApplied},
                                   {"revision", profile.revision},
                                   {"gold_total", profile.gold},
                                   {"xp_total", profile.xp},
                                   {"operation_id", operation},
                                   {"profile_published", published}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
        else if (header->type == PACKET_SHOP_RESULT &&
                 bytes >= (int)sizeof(RpgShopResultPacket))
        {
            mpProcessShopResultPacket(ctx,
                reinterpret_cast<const RpgShopResultPacket*>(buffer));
        }
        else if (header->type == PACKET_LUAU_SESSION_RESULT &&
                 bytes >= (int)offsetof(LuauSessionResultPacket, resultJson))
        {
            const LuauSessionResultPacket* result =
                reinterpret_cast<const LuauSessionResultPacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, result->eventId,
                                           result->eventSessionId))
                return;
            if (ctx.localPlayerId != 0 &&
                result->header.playerId == ctx.localPlayerId)
            {
                const std::string reason(result->reason,
                    strnlen(result->reason, sizeof(result->reason)));
                const uint16_t available = static_cast<uint16_t>(std::max(0,
                    bytes - static_cast<int>(
                        offsetof(LuauSessionResultPacket, resultJson))));
                const uint16_t resultBytes = std::min<uint16_t>(
                    std::min<uint16_t>(result->resultBytes, available),
                    static_cast<uint16_t>(sizeof(result->resultJson)));
                const std::string resultJson(result->resultJson, resultBytes);
                LuauSession::clientReceiveResponse(
                    ctx.localPlayerId, result->requestId,
                    result->accepted != 0, reason, resultJson,
                    result->revision, ctx.tick);
            }
        }
        else if (header->type == PACKET_PROGRESSION_EVENT &&
                 bytes >= (int)sizeof(ProgressionEventPacket))
        {
            const auto* event = reinterpret_cast<const ProgressionEventPacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, event->eventId, event->eventSessionId)) return;
            if (event->kind <= 4)
                RewardPopupSystem::instance().pushProgression(event->kind,
                    std::string(event->name, strnlen(event->name, sizeof(event->name))),
                    std::string(event->confirmedAt, strnlen(event->confirmedAt, sizeof(event->confirmedAt))),
                    activeModeGoldPopupOverride());
        }
        else if (header->type == PACKET_SERVER_NOTIFICATION &&
                 bytes >= (int)sizeof(ServerNotificationPacket))
        {
            const ServerNotificationPacket* notification =
                reinterpret_cast<const ServerNotificationPacket*>(buffer);
            if (!mpAcceptReliableEventOnce(ctx, notification->eventId,
                                           notification->eventSessionId))
                return;
            NotificationSystem::instance().push(
                notification->title, notification->message,
                notification->durationTicks, {});
            Debug::log(Debug::Category::Networking,
                "[SERVER NOTIFICATION] title=%s message=%s\n",
                notification->title, notification->message);
        }
        else if (header->type == PACKET_RELOAD_RESULT &&
                 bytes >= (int)sizeof(ReloadResultPacket))
        {
            const ReloadResultPacket* rr = reinterpret_cast<const ReloadResultPacket*>(buffer);
            Debug::log(Debug::Category::Weapons, "[RELOAD RESULT RX] playerId=%u requestId=%u accepted=%d reason=%d ammo=%d/%d stateRev=%u\n",
                       ctx.localPlayerId, rr->requestId, (int)rr->accepted, (int)rr->reason,
                       rr->magazineAmmo, rr->reserveAmmo, rr->stateRevision);

            // Store for processing outside mpTick where Player is in scope
            ctx.pendingReloadResults.push_back(*rr);
            if (ctx.pendingReloadResults.size() > 64)
                ctx.pendingReloadResults.erase(ctx.pendingReloadResults.begin());
        }
        else if (header->type == PACKET_NPC_DAMAGE_EVENT &&
                 bytes >= (int)sizeof(NpcDamageEventPacket))
        {
            mpProcessNpcDamageEventPacket(ctx, reinterpret_cast<const NpcDamageEventPacket*>(buffer));
        }
        else if (header->type == PACKET_PROFILE &&
                 bytes >= static_cast<int>(offsetof(RpgProfileChunkPacket, payload)))
        {
            processRpgProfileChunk(ctx,
                *reinterpret_cast<const RpgProfileChunkPacket*>(buffer), nowMs());
        }
        else if (header->type == PACKET_PLAYER_RESPAWNED &&
                 bytes >= (int)sizeof(PlayerRespawnedPacket))
        {
            const PlayerRespawnedPacket* pr = reinterpret_cast<const PlayerRespawnedPacket*>(buffer);
            Debug::log(Debug::Category::Duel,
                "[DuelPacketRecv] type=PlayerRespawnedPacket reliable=1 player=%u event=%u session=%u spawnGeneration=%u epoch=%u pos=(%.3f,%.3f,%.3f) velocity=(%.3f,%.3f,%.3f)\n",
                ctx.localPlayerId, pr->eventId, pr->eventSessionId,
                pr->spawnGeneration, pr->transformEpoch, pr->posX, pr->posY, pr->posZ,
                pr->velX, pr->velY, pr->velZ);

            // Reliable-event dedup + auto-ack: the server now delivers the
            // spawn sync through the reliable-event transport (like shot
            // events), so a retransmitted copy is dropped here and ACKed.
            // A spawn is authoritative session-control traffic: adopt the
            // current server session before dedup so a reconnect or server
            // change cannot make the client drop the new life forever.
            mpAdoptReliableSession(ctx, pr->eventSessionId);
            if (!mpAcceptReliableEventOnce(ctx, pr->eventId, pr->eventSessionId))
            {
                Debug::log(Debug::Category::Weapons,
                           "[SPAWN RESPAWN DUP EVENT] playerId=%u spawnGen=%u epoch=%u eventId=%u\n",
                           ctx.localPlayerId, pr->spawnGeneration, pr->transformEpoch,
                           pr->eventId);
                return;
            }

            // Reject older spawn generation
            if (pr->spawnGeneration < ctx.lastKnownSpawnGeneration)
            {
                Debug::warn(Debug::Category::Duel,
                    "[DuelStale] type=PlayerRespawnedPacket spawnGeneration=%u current=%u action=ignored\n",
                    pr->spawnGeneration, ctx.lastKnownSpawnGeneration);
                Debug::log(Debug::Category::Weapons, "[SPAWN RESPAWN REJECT] old spawnGen=%u < %u\n",
                           pr->spawnGeneration, ctx.lastKnownSpawnGeneration);
                return;
            }

            // Duplicate spawn sync for the generation already applied (a
            // snapshot already advanced the generation). Re-queue for weapon
            // reconcile + ack so the server can still reach Active, but do NOT
            // re-apply the spawn and do NOT re-disable gameplay.
            if (pr->spawnGeneration == ctx.lastKnownSpawnGeneration)
            {
                if (ctx.active && ctx.localPlayerId)
                {
                    ctx.pendingAuthoritativeSpawn = *pr;
                    // Note: do NOT advance ctx.transformEpoch here. The snapshot
                    // processing advances it when the new-epoch snapshot actually
                    // arrives (right before the local player snaps to it). Advancing
                    // it early made the input gate send the stale pre-teleport
                    // position stamped with the new epoch, which the server accepted
                    // and overwrote the duel spawn anchor.
                    Debug::log(Debug::Category::Weapons,
                               "[SPAWN RESPAWN DUPLICATE] playerId=%u spawnGen=%u epoch=%u — re-queued, gameplay kept %d\n",
                               ctx.localPlayerId, pr->spawnGeneration, pr->transformEpoch,
                               (int)ctx.gameplayActive);
                }
                return;
            }

            applyAuthoritativeSpawn(ctx, pr);

            if (ctx.active && ctx.localPlayerId)
            {
                // Store for weapon reconciliation outside mpTick where Player is in scope.
                // SpawnAck is sent after weapon runtime reconciliation in engineTickNet.
                ctx.pendingAuthoritativeSpawn = *pr;
                ctx.gameplayActive = false;  // waiting for SpawnActivated
                Debug::log(Debug::Category::Weapons, "[SPAWN RESPAWN QUEUE] playerId=%u spawnGen=%u epoch=%u weapons=%u\n",
                           ctx.localPlayerId, pr->spawnGeneration, pr->transformEpoch, pr->weaponCount);
            }
        }
        else if (header->type == PACKET_SPAWN_ACTIVATED &&
                 bytes >= (int)sizeof(SpawnActivatedPacket))
        {
            const SpawnActivatedPacket* act = reinterpret_cast<const SpawnActivatedPacket*>(buffer);
            if (act->spawnGeneration == ctx.lastKnownSpawnGeneration)
            {
                // Server confirmed our SpawnAck — stop retrying it.
                if (ctx.pendingSpawnAckGeneration == act->spawnGeneration)
                {
                    ctx.pendingSpawnAckGeneration = 0;
                    ctx.pendingSpawnAckEpoch = 0;
                    ctx.pendingSpawnAckLastSendMs = 0;
                }
                const bool wasActive = ctx.gameplayActive;
                ctx.gameplayActive = true;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "client.actor.spawn_activated.received",
                    std::to_string(ctx.localPlayerId),
                    "server confirmed spawn acknowledgement; gameplay enabled",
                    ctx.tick,
                    nlohmann::json{{"actor_id", ctx.localPlayerId},
                                   {"spawn_generation", act->spawnGeneration},
                                   {"transform_epoch", act->transformEpoch},
                                   {"server_tick", act->serverTick},
                                   {"gameplay_active_before", wasActive},
                                   {"gameplay_active_after", ctx.gameplayActive},
                                   {"retry_cleared", ctx.pendingSpawnAckGeneration == 0}},
                    __FILE__, __LINE__, __FUNCTION__);
                Debug::log(Debug::Category::Weapons, "[SPAWN ACTIVATED RX] playerId=%u spawnGen=%u epoch=%u — gameplay enabled\n",
                           ctx.localPlayerId, act->spawnGeneration, act->transformEpoch);
            }
            else
            {
                // Visible diagnostic: a stale/delayed activation is silently
                // skipped. If this repeats, gameplay stays disabled and all
                // attacks are blocked.
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Errors,
                    "client.actor.spawn_activated.skipped",
                    std::to_string(ctx.localPlayerId),
                    "activation generation does not match the current life",
                    ctx.tick,
                    nlohmann::json{{"actor_id", ctx.localPlayerId},
                                   {"received_spawn_generation", act->spawnGeneration},
                                   {"current_spawn_generation", ctx.lastKnownSpawnGeneration},
                                   {"received_transform_epoch", act->transformEpoch},
                                   {"local_server_epoch", ctx.localServerEpoch},
                                   {"gameplay_active", ctx.gameplayActive}},
                    __FILE__, __LINE__, __FUNCTION__);
                Debug::logThrottled(Debug::Category::Weapons, "spawn-activated-skip", 0.5f,
                                    "[SPAWN ACTIVATED SKIPPED] playerId=%u recvGen=%u currentGen=%u\n",
                                    ctx.localPlayerId, act->spawnGeneration,
                                    ctx.lastKnownSpawnGeneration);
            }
        }
        else if (header->type == PACKET_CHAT_MESSAGE &&
                 bytes >= (int)sizeof(ChatPacket))
        {
            mpProcessChatPacket(ctx, reinterpret_cast<const ChatPacket*>(buffer));
        }
        else if (header->type == PACKET_CHAT_MESSAGE_EVENT &&
                 bytes >= (int)sizeof(ChatMessageEventPacket))
        {
            const ChatMessageEventPacket* ev =
                reinterpret_cast<const ChatMessageEventPacket*>(buffer);

            if (ev->requestId != 0)
                ctx.pendingChatRequests.erase(ev->requestId);

            // ACK before message-id deduplication. A duplicate reliable event
            // can arrive after the first ACK was lost; it must be ACKed again
            // even though its chat text must not be rendered twice.
            if (!mpAcceptReliableEventOnce(ctx, ev->eventId, ev->eventSessionId))
                return;

            if (ev->messageId != 0 &&
                !ctx.processedChatMessageIds.insert(ev->messageId).second)
                return;

            noteChatActivity();

            ChatHistoryEntry entry;
            entry.messageId = ev->messageId;
            entry.serverTick = ev->serverTick;
            entry.utcUnixMilliseconds = ev->utcUnixMilliseconds;
            entry.senderEntityId = ev->senderEntityId;
            entry.senderAccountId = ev->senderAccountId;
            entry.senderType = static_cast<ChatSenderType>(ev->senderType);
            entry.senderName = ev->senderName;
            entry.text = ev->utf8Message;
            entry.channel = ev->channel;
            entry.muted = false;
            auto vipIt = ctx.playerRegistry.find(ev->senderEntityId);
            if (vipIt != ctx.playerRegistry.end())
            {
                entry.senderVipAppearance = vipIt->second.vipAppearance;
                entry.senderVipStyleDetail = vipIt->second.vipStyleDetail;
            }

            Debug::log(Debug::Category::Chat,
                       "[CHAT TRACE 2 BEFORE HISTORY GATE] mimita::game::chatHistoryPtr()=%p messageId=%llu text=\"%s\"\n",
                       (void*)mimita::game::chatHistoryPtr(), (unsigned long long)ev->messageId,
                       ev->utf8Message);
            if (mimita::game::chatHistoryPtr())
            {
                gChatHistory.append(entry);
                Debug::log(Debug::Category::Chat,
                           "[CHAT DEBUG HISTORY ADD] utc=%s messageId=%llu text=\"%s\" sender=%s senderEntityId=%u senderAccountId=%u serverTick=%llu eventUtcMs=%lld count=%zu server=%s room=%s session=%s\n",
                           chatUtcNow().c_str(), (unsigned long long)ev->messageId,
                           ev->utf8Message, ev->senderName, ev->senderEntityId,
                           ev->senderAccountId, (unsigned long long)ev->serverTick,
                           (long long)ev->utcUnixMilliseconds, gChatHistory.size(),
                           ctx.serverAddress.c_str(), ctx.roomCode.c_str(),
                           ctx.sessionId.c_str());
            }
            else
            {
                Debug::warn(Debug::Category::Chat,
                            "[CHAT TRACE 2 PROBLEM] mimita::game::chatHistoryPtr() is NULL; received message was NOT added to 2D history messageId=%llu\n",
                            (unsigned long long)ev->messageId);
            }
            Debug::log(Debug::Category::Chat,
                       "[CHAT TRACE 2 AFTER HISTORY GATE] mimita::game::chatHistoryPtr()=%p messageId=%llu\n",
                       (void*)mimita::game::chatHistoryPtr(),
                       (unsigned long long)ev->messageId);

            Debug::log(Debug::Category::Chat,
                       "[CHAT DEBUG RECEIVED] utc=%s text=\"%s\" messageId=%llu sender=%s senderType=%u senderEntityId=%u senderAccountId=%u serverTick=%llu eventUtcMs=%lld bytes=%zu server=%s room=%s session=%s\n",
                       chatUtcNow().c_str(), ev->utf8Message,
                       (unsigned long long)ev->messageId, ev->senderName,
                       (unsigned)ev->senderType, ev->senderEntityId,
                       ev->senderAccountId, (unsigned long long)ev->serverTick,
                       (long long)ev->utcUnixMilliseconds,
                       std::strlen(ev->utf8Message), ctx.serverAddress.c_str(),
                       ctx.roomCode.c_str(), ctx.sessionId.c_str());

            // Also add to 3D chat bubble for the sender
            if (ev->senderType == (uint8_t)ChatSenderType::Player)
            {
                bool found = false;
                if (ev->senderEntityId == ctx.localPlayerId)
                {
                    addChatMessage(THE_PLAYER.chatState.get(), ev->utf8Message,
                                   ev->senderName);
                    found = true;
                    Debug::log(Debug::Category::Chat,
                               "[CHAT BUBBLE ASSIGNED] playerId=%u name=%s target=local\n",
                               ev->senderEntityId, ev->senderName);
                }
                if (!found)
                for (auto& kv : ctx.remotePlayers)
                {
                    if (kv.first == ev->senderEntityId ||
                        kv.second.username == ev->senderName)
                    {
                        addChatMessage(kv.second.chatState.get(), ev->utf8Message, ev->senderName);
                        found = true;
                        Debug::log(Debug::Category::Chat,
                                   "[CHAT BUBBLE ASSIGNED] playerId=%u name=%s target=remote\n",
                                   ev->senderEntityId, ev->senderName);
                        break;
                    }
                }
                if (!found)
                {
                    Debug::log(Debug::Category::Chat,
                               "[CHAT BUBBLE LOOKUP FAILED] playerId=%u name=%s\n",
                               ev->senderEntityId, ev->senderName);
                }
                playChatSound((int)std::strlen(ev->utf8Message));

                ReplayEffectEvent chatEvent;
                chatEvent.type = "chat";
                chatEvent.sourceActorId = ev->senderName;
                chatEvent.assetId = ev->utf8Message;
                chatEvent.lifetime = computeChatDuration((int)std::strlen(ev->utf8Message));
                captureReplayEffect(chatEvent);
            }

            Debug::log(Debug::Category::Chat, "[CHAT V2 RECV] messageId=%llu sender=%s tick=%llu\n",
                       (unsigned long long)ev->messageId, ev->senderName,
                       (unsigned long long)ev->serverTick);
        }
        else if (header->type == PACKET_CHAT_TYPING_STATE_EVENT &&
                 bytes >= (int)sizeof(ChatTypingStateEventPacket))
        {
            const ChatTypingStateEventPacket* ev =
                reinterpret_cast<const ChatTypingStateEventPacket*>(buffer);

            auto it = ctx.remotePlayers.find(ev->playerId);
            if (it != ctx.remotePlayers.end())
            {
                it->second.isTyping = ev->isTyping;
                if (ev->isTyping)
                    it->second.typingStartedMs = MimitaNet::nowMs();
            }
        }
        else if (header->type == PACKET_VIP_STYLE_EVENT &&
                 bytes >= (int)sizeof(VipStyleEventPacket))
        {
            const VipStyleEventPacket* ev =
                reinterpret_cast<const VipStyleEventPacket*>(buffer);
            const MimitaVip::VipStyleDetail detail = MimitaVip::styleDetailFromWire(
                ev->styleKind, ev->animation, ev->direction, ev->rainbowSpeed,
                reinterpret_cast<const uint8_t*>(ev->colors), ev->colorCount,
                ev->styleEpoch);

            auto it = ctx.playerRegistry.find(ev->playerId);
            if (it != ctx.playerRegistry.end() &&
                ev->styleEpoch >= it->second.vipStyleEpoch)
            {
                it->second.vipStyleDetail = detail;
                it->second.vipStyleEpoch = ev->styleEpoch;
            }
            else if (it == ctx.playerRegistry.end())
            {
                ctx.pendingVipStyles[ev->playerId] = detail;
            }
            auto rp = ctx.remotePlayers.find(ev->playerId);
            if (rp != ctx.remotePlayers.end())
                rp->second.vipStyleDetail() = detail;
            if (ev->playerId == ctx.localPlayerId && mimita::game::playerPtr())
                mimita::game::playerPtr()->vipStyleDetail() = detail;

            Debug::warn(Debug::Category::Vip,
                "[VIP STYLE RX] player=%u epoch=%u kind=%u colors=%u anim=%u\n",
                ev->playerId, ev->styleEpoch, (int)detail.styleKind,
                (int)detail.colorCount(), (int)detail.animation);
        }
        else if (header->type == PACKET_PLAYER_CONNECTION_STATE &&
                 bytes >= (int)sizeof(PlayerConnectionStatePacket))
        {
            // Peer connection-state notice: drive the red reconnect effect on
            // a frozen body (disconnect) or the green effect on recovery.
            const PlayerConnectionStatePacket* pc =
                reinterpret_cast<const PlayerConnectionStatePacket*>(buffer);
            if (pc->header.playerId != ctx.localPlayerId)
            {
                if (pc->connected)
                    mpNoteRemotePlayerReconnected(ctx, pc->header.playerId);
                else
                    mpNoteRemotePlayerDisconnected(ctx, pc->header.playerId,
                                                   pc->disconnectedAtMs);
            }
        }
        else if (header->type == PACKET_GODBALL_STATE &&
                 bytes >= (int)sizeof(GodballStatePacket))
        {
            const GodballStatePacket* gb =
                reinterpret_cast<const GodballStatePacket*>(buffer);
            if (gb->ownerPlayerId != ctx.localPlayerId)
            {
                auto it = ctx.remotePlayers.find(gb->ownerPlayerId);
                if (it != ctx.remotePlayers.end())
                {
                    it->second.godballActive = gb->active != 0;
                    it->second.godballPosition = {gb->posX, gb->posY, gb->posZ};
                    it->second.godballVelocity = {gb->velX, gb->velY, gb->velZ};
                }
            }
        }
        else if (header->type == PACKET_RAGDOLL_STATE &&
                 bytes >= (int)sizeof(RagdollStatePacket))
        {
            const RagdollStatePacket* rs =
                reinterpret_cast<const RagdollStatePacket*>(buffer);
            if (rs->ownerPlayerId != ctx.localPlayerId ||
                rs->mode == RAGDOLL_NET_LUAU)
            {
                const bool luauMode = rs->mode == RAGDOLL_NET_LUAU;
                const std::uint8_t chunkIndex = header->reserved;
                const int totalCount = luauMode
                    ? static_cast<int>(std::min<int>(rs->count, kMaxLuauRigParts))
                    : static_cast<int>(rs->count > 6 ? 6 : rs->count);
                if (luauMode && rs->active != 0 && totalCount > 0) {
                    const int base = static_cast<int>(chunkIndex) *
                                     kLuauRigPartsPerChunk;
                    const int available = std::max(
                        0, std::min(kLuauRigPartsPerChunk,
                                    totalCount - base));
                    if (chunkIndex * kLuauRigPartsPerChunk < totalCount &&
                        available > 0) {
                        LuauRigLimbPose chunkLimbs[kLuauRigPartsPerChunk]{};
                        for (int i = 0; i < available; ++i) {
                            chunkLimbs[i].translation =
                                {rs->limbs[i].px, rs->limbs[i].py,
                                 rs->limbs[i].pz};
                            chunkLimbs[i].orientation = glm::normalize(glm::quat(
                                rs->limbs[i].qw, rs->limbs[i].qx,
                                rs->limbs[i].qy, rs->limbs[i].qz));
                            chunkLimbs[i].scale =
                                {rs->limbs[i].hx, rs->limbs[i].hy,
                                 rs->limbs[i].hz};
                        }
                        LuauRigReplication::acceptChunk(
                            rs->ownerPlayerId, chunkIndex,
                            static_cast<std::uint8_t>(totalCount),
                            rs->sourceTick, rs->header.tick,
                            rs->ownershipRevision, rs->ownedMask,
                            chunkLimbs, available);
                    }
                }
                // Chunk 0 carries the legacy six-limb view used by ownership
                // gating and first-six presentation; extension chunks only feed
                // the full-rig buffer.
                if (!luauMode || chunkIndex == 0) {
                    RagdollReplicationPose pose;
                    pose.active = rs->active != 0;
                    pose.mode = rs->mode;
                    pose.sourceTick = rs->sourceTick;
                    pose.serverTick = rs->header.tick;
                    pose.ownershipRevision = rs->ownershipRevision;
                    pose.ownedMask = rs->ownedMask;
                    pose.rootPosition = {rs->rootX, rs->rootY, rs->rootZ};
                    pose.rootYaw = rs->rootYaw;
                    pose.count = static_cast<uint8_t>(
                        totalCount > 6 ? 6 : totalCount);
                    for (int i = 0; i < pose.count; ++i) {
                        pose.limbs[i].position =
                            {rs->limbs[i].px, rs->limbs[i].py, rs->limbs[i].pz};
                        pose.limbs[i].orientation = glm::normalize(glm::quat(
                            rs->limbs[i].qw, rs->limbs[i].qx,
                            rs->limbs[i].qy, rs->limbs[i].qz));
                        pose.limbs[i].hitCenter =
                            {rs->limbs[i].hx, rs->limbs[i].hy, rs->limbs[i].hz};
                        pose.limbs[i].hitHalf =
                            {rs->limbs[i].hhx, rs->limbs[i].hhy, rs->limbs[i].hhz};
                    }
                    if (luauMode && rs->ownerPlayerId == ctx.localPlayerId) {
                        const std::uint32_t count = static_cast<std::uint32_t>(
                            totalCount > 0 ? totalCount : pose.count);
                        const std::uint32_t mask = pose.ownedMask != 0
                            ? pose.ownedMask
                            : (count >= 32
                                ? 0xffffffffu : ((1u << count) - 1u));
                        LuauAnim::noteReplicatedLocalOwnership(
                            pose.active, mask, count);
                    }
                    ctx.remoteRagdoll[rs->ownerPlayerId].push(pose, (double)nowMs());
                    if (luauMode)
                    {
                        static std::unordered_map<uint32_t, uint32_t> lastLogTick;
                        uint32_t& logged = lastLogTick[rs->ownerPlayerId];
                        if (logged == 0 || ctx.tick >= logged + 60u)
                        {
                            logged = ctx.tick == 0 ? 1u : ctx.tick;
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Avatar, StructuredLevel::Important,
                                "luau.pose.received", std::to_string(rs->ownerPlayerId),
                                "client received server-authored Luau limb pose",
                                ctx.tick,
                                {{"actor_id", rs->ownerPlayerId},
                                 {"source_tick", rs->sourceTick},
                                 {"server_tick", pose.serverTick},
                                 {"ownership_revision", pose.ownershipRevision},
                                 {"owned_mask", pose.ownedMask},
                                 {"limb_count", totalCount},
                                 {"wire_count", pose.count},
                                 {"mode", rs->mode},
                                 {"active", pose.active}});
                        }
                    }
                }
            }
        }
        else if (header->type == PACKET_SERVER_COMMAND_RESULT &&
                 bytes >= (int)sizeof(ServerCommandResultPacket))
        {
            // Host-command ack from the server (applied or rejected).
            const ServerCommandResultPacket* res =
                reinterpret_cast<const ServerCommandResultPacket*>(buffer);
            const std::string status(res->statusText,
                                     strnlen(res->statusText, sizeof(res->statusText)));
            ScenarioPlayer::instance().onServerCommandResult(
                res->accepted != 0, status);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network,
                StructuredLevel::Important,
                "network.server-command.result",
                "player:" + std::to_string(ctx.localPlayerId),
                "server returned a host-command result",
                ctx.tick,
                {{"accepted", res->accepted != 0},
                 {"status", status},
                 {"room_code", ctx.roomCode},
                 {"server_name", ctx.serverName},
                 {"local_player_id", ctx.localPlayerId}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(
                std::string(res->accepted ? "[SERVER] " : "[SERVER REJECT] ") + status);
            if (res->accepted)
            {
                Debug::warn(Debug::Category::Networking,
                    "[HOST COMMAND APPLIED] %s\n", status.c_str());
                NotificationSystem::instance().pushHostCommand(
                    "Host command applied", status, 0);
            }
            else
            {
                Debug::warn(Debug::Category::Networking,
                    "[HOST COMMAND REJECTED] %s\n", status.c_str());
                NotificationSystem::instance().pushHostCommand(
                    "Host command rejected", status, 0);
            }
        }
        else if (header->type == PACKET_PING &&
                 bytes >= (int)sizeof(PingPacket))
        {
            const PingPacket* ping =
                reinterpret_cast<const PingPacket*>(buffer);
            ctx.localPingMs = (int)std::min<uint64_t>(
                9999, nowMs() - ping->clientTimeMs);
        }
        else if (header->type == PACKET_PHYSICAL_ENTITY_SPAWN &&
                 bytes >= (int)sizeof(PhysicalEntitySpawnEventPacket))
        {
            const PhysicalEntitySpawnEventPacket* spawn =
                reinterpret_cast<const PhysicalEntitySpawnEventPacket*>(buffer);
            if (mpAcceptReliableEventOnce(ctx, spawn->eventId, spawn->eventSessionId))
                mpProcessPhysicalEntitySpawnEventPacket(ctx, spawn);
        }
        else if (header->type == PACKET_PHYSICAL_ENTITY_DESPAWN &&
                 bytes >= (int)sizeof(PhysicalEntityDespawnEventPacket))
        {
            const PhysicalEntityDespawnEventPacket* despawn =
                reinterpret_cast<const PhysicalEntityDespawnEventPacket*>(buffer);
            if (mpAcceptReliableEventOnce(ctx, despawn->eventId, despawn->eventSessionId))
                mpProcessPhysicalEntityDespawnEventPacket(ctx, despawn);
        }
        else if (header->type == PACKET_ENTITY_CUT_EVENT &&
                 bytes >= (int)sizeof(PhysicalEntityCutEventPacket))
        {
            const PhysicalEntityCutEventPacket* cut =
                reinterpret_cast<const PhysicalEntityCutEventPacket*>(buffer);
            if (mpAcceptReliableEventOnce(ctx, cut->eventId, cut->eventSessionId))
                mpProcessEntityCutEventPacket(ctx, cut);
        }
        else if (header->type == PACKET_PHYSICAL_ENTITY_STATE &&
                 bytes >= (int)sizeof(PhysicalEntityStatePacket))
        {
            const PhysicalEntityStatePacket* state =
                reinterpret_cast<const PhysicalEntityStatePacket*>(buffer);
            mpProcessPhysicalEntityStatePacket(ctx, state);
        }
        else if (header->type == PACKET_HOLD_STATE &&
                 bytes >= (int)sizeof(HoldStatePacket))
        {
            const HoldStatePacket* hold =
                reinterpret_cast<const HoldStatePacket*>(buffer);
            const bool changed = hold->count != ctx.holdCount;
            ctx.holdCount = std::min<uint16_t>(hold->count,
                                               MAX_HOLD_STATE_ENTRIES);
            for (uint16_t i = 0; i < ctx.holdCount; ++i)
                ctx.holdStates[i] = hold->holds[i];
            ctx.holdTick = hold->header.tick;
            if (changed)
            {
                const HoldStateEntry* first = ctx.holdCount > 0
                    ? &ctx.holdStates[0] : nullptr;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Physics, StructuredLevel::Important,
                    "gravity.present.received", "client", "hold state received",
                    ctx.tick,
                    {{"count", ctx.holdCount},
                     {"holder_id", first ? first->holderId : 0},
                     {"target_kind", first ? first->targetKind : 0},
                     {"target_id", first ? first->targetId : 0},
                     {"distance_m", first ? first->distanceM : 0.0f}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
        else if (header->type == PACKET_IMPACT_SOUND &&
                 bytes >= (int)sizeof(ImpactSoundPacket))
        {
            const ImpactSoundPacket* sound =
                reinterpret_cast<const ImpactSoundPacket*>(buffer);
            const glm::vec3 position(sound->position[0], sound->position[1],
                                     sound->position[2]);
            const char* authoredSound = MimitaNet::scriptSoundName(
                sound->materialId);
            const char* soundName = authoredSound ? authoredSound
                                                  : "world_impact";
            playSoundAt(soundName, position, sound->volume);
            StructuredLogger::instance().writeEvent(
                authoredSound ? StructuredCategory::World
                              : StructuredCategory::Physics,
                StructuredLevel::Important,
                authoredSound ? "luau.sound.received" : "impact.surface.sound",
                std::to_string(sound->eventId),
                authoredSound ? "client played an authored sound event"
                              : "client played a physical impact sound",
                ctx.tick,
                {{"event_id", sound->eventId},
                 {"sound", soundName},
                 {"material_id", sound->materialId},
                 {"position", {position.x, position.y, position.z}},
                 {"speed_mps", sound->speedMps},
                 {"volume", sound->volume}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        else if (header->type == PACKET_VEHICLE_SPAWN_EVENT &&
                 bytes >= (int)sizeof(VehicleSpawnEventPacket))
        {
            const VehicleSpawnEventPacket* spawn =
                reinterpret_cast<const VehicleSpawnEventPacket*>(buffer);
            if (mpAcceptReliableEventOnce(ctx, spawn->eventId,
                                          spawn->eventSessionId))
                mpProcessVehicleSpawnEventPacket(ctx, spawn);
        }
        else if (header->type == PACKET_VEHICLE_DESPAWN_EVENT &&
                 bytes >= (int)sizeof(VehicleDespawnEventPacket))
        {
            const VehicleDespawnEventPacket* despawn =
                reinterpret_cast<const VehicleDespawnEventPacket*>(buffer);
            if (mpAcceptReliableEventOnce(ctx, despawn->eventId,
                                          despawn->eventSessionId))
                mpProcessVehicleDespawnEventPacket(ctx, despawn);
        }
        else if (header->type == PACKET_VEHICLE_SEAT_EVENT &&
                 bytes >= (int)sizeof(VehicleSeatEventPacket))
        {
            const VehicleSeatEventPacket* seat =
                reinterpret_cast<const VehicleSeatEventPacket*>(buffer);
            if (mpAcceptReliableEventOnce(ctx, seat->eventId,
                                          seat->eventSessionId))
                mpProcessVehicleSeatEventPacket(ctx, seat);
        }
        else if (header->type == PACKET_VEHICLE_STATE &&
                 bytes >= (int)sizeof(VehicleStatePacket))
        {
            const VehicleStatePacket* state =
                reinterpret_cast<const VehicleStatePacket*>(buffer);
            mpProcessVehicleStatePacket(ctx, state);
        }
        else if (header->type == PACKET_VEHICLE_POSE &&
                 bytes >= (int)sizeof(VehiclePosePacket))
        {
            const VehiclePosePacket* pose =
                reinterpret_cast<const VehiclePosePacket*>(buffer);
            mpProcessVehiclePosePacket(ctx, pose);
        }
        else if (header->type == PACKET_BOOST_PAD_STATE &&
                 bytes >= (int)sizeof(BoostPadStatePacket))
        {
            const BoostPadStatePacket* pads =
                reinterpret_cast<const BoostPadStatePacket*>(buffer);
            mpProcessBoostPadStatePacket(ctx, pads);
        }
    };

    // ── Poll ICE transport (if available) ──
    {
    MIMITA_PERF_SCOPE("Network::ReceivePoll");
    // Incoming reliable cut/spawn bursts can otherwise spend several ms in one
    // render frame. Process a bounded batch and keep the rest FIFO for the next
    // frame; reliable events are still deduplicated/acked by the server.
    static thread_local std::vector<ReceivedPacket> pendingPackets;
    const auto pollStart = std::chrono::steady_clock::now();
    constexpr size_t kMaxPacketsPerFrame = 256;
    constexpr double kReceiveBudgetMs = 2.5;
    size_t processedPackets = 0;
    auto processReceived = [&](const ReceivedPacket& rp)
    {
        static thread_local uint32_t firstReceiveProbeAttemptId = 0;
        if (ctx.connectionAttemptId != 0 &&
            ctx.connectionState != ConnectionState::Connected &&
            firstReceiveProbeAttemptId != ctx.connectionAttemptId)
        {
            firstReceiveProbeAttemptId = ctx.connectionAttemptId;
            const bool headerPresent = rp.bytes.size() >= sizeof(PacketHeader);
            const PacketHeader* receivedHeader = headerPresent
                ? reinterpret_cast<const PacketHeader*>(rp.bytes.data())
                : nullptr;
            const bool magicValid = receivedHeader &&
                receivedHeader->magic == PROTOCOL_MAGIC;
            const bool versionValid = receivedHeader &&
                receivedHeader->version == PROTOCOL_VERSION;
            const bool headerValid = magicValid && versionValid;
            const bool completeWelcome = headerValid &&
                receivedHeader->type == PACKET_WELCOME &&
                rp.bytes.size() >= sizeof(WelcomePacket);
            const char* nextExpected = !headerValid
                ? "packet_rejected_before_packet_route"
                : receivedHeader->type == PACKET_WELCOME && !completeWelcome
                    ? "welcome_size_validation"
                    : completeWelcome
                        ? "network.client.join.accepted"
                        : "packet_dispatch";
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.client.first-packet.received",
                std::to_string(ctx.connectionAttemptId),
                "first server datagram observed before packet validation",
                ctx.tick,
                {{"connection_attempt_id", ctx.connectionAttemptId},
                 {"connection_state", connectionStateName(ctx.connectionState)},
                 {"server_address", ctx.serverAddress},
                 {"bytes", rp.bytes.size()},
                 {"header_present", headerPresent},
                 {"packet_type", receivedHeader
                     ? static_cast<int>(receivedHeader->type) : -1},
                 {"header_tick", receivedHeader ? receivedHeader->tick : 0},
                 {"magic_valid", magicValid},
                 {"version_valid", versionValid},
                 {"next_expected_event", nextExpected}},
                __FILE__, __LINE__, __func__);
        }
        if (rp.bytes.size() < (int)sizeof(PacketHeader))
            return;
        if (rp.bytes.size() > sizeof(buffer))
            return;
        const uint8_t packetType =
            reinterpret_cast<const PacketHeader*>(rp.bytes.data())->type;
        if (packetType == PACKET_SERVER_COMMAND_RESULT) {
            const auto* header = reinterpret_cast<const PacketHeader*>(
                rp.bytes.data());
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.server-command.result-packet", "receive",
                "client received a server command result packet", ctx.tick,
                {{"bytes", rp.bytes.size()},
                 {"header_tick", header->tick},
                 {"header_player", header->playerId},
                 {"transport", ctx.transport ? "active" : "raw-udp"}},
                __FILE__, __LINE__, __func__);
        }
        const auto packetStart = std::chrono::steady_clock::now();
        memcpy(buffer, rp.bytes.data(), rp.bytes.size());
        processPacket((int)rp.bytes.size());
        const double packetMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - packetStart).count();
        ++processedPackets;
        if (packetMs >= 0.4)
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Performance, StructuredLevel::Verbose,
                "network.packet-slow", "receive",
                "single packet exceeded the receive budget", ctx.tick,
                {{"type", packetType},
                 {"bytes", rp.bytes.size()},
                 {"ms", packetMs}});
    };
    auto processList = [&](std::vector<ReceivedPacket>& list)
    {
        size_t index = 0;
        for (; index < list.size(); ++index)
        {
            if (index >= kMaxPacketsPerFrame)
                break;
            const double elapsed = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - pollStart).count();
            const bool snapshotChunk =
                list[index].bytes.size() >= (int)sizeof(PacketHeader) &&
                reinterpret_cast<const PacketHeader*>(
                    list[index].bytes.data())->type == PACKET_SNAPSHOT;
            if (elapsed >= kReceiveBudgetMs && !snapshotChunk)
                break;
            processReceived(list[index]);
        }
        if (index < list.size())
        {
            pendingPackets.insert(pendingPackets.end(),
                std::make_move_iterator(list.begin() + index),
                std::make_move_iterator(list.end()));
        }
    };

    if (!pendingPackets.empty())
    {
        std::vector<ReceivedPacket> pending;
        pending.swap(pendingPackets);
        processList(pending);
    }

    if (ctx.transport)
    {
        // Persistent receive buffer: transport poll reuses packet byte
        // capacities, avoiding one heap allocation per received datagram.
        static thread_local std::vector<ReceivedPacket> pkts;
        ctx.transport->poll(pkts);
        // Keep transport-polled (ICE) traffic in the same receive counter as
        // raw UDP datagrams; otherwise metrics report packets_received=0 while
        // snapshots and other packets are being processed normally.
        ctx.packetsReceived += pkts.size();
        badconn::processIncoming(pkts);
        processList(pkts);
        pkts.clear();
    }
    else
    {
        // ── Raw UDP recv loop ──
        static thread_local std::vector<ReceivedPacket> rawPkts;
        size_t rawUsed = 0;
        for (;;)
        {
            sockaddr_in from{};
            std::uint32_t bytes = 0;
            bool wouldBlock = false;
            if (!mimita::game::recvFromSocket(ctx.sock, buffer, sizeof(buffer), &from,
                                              &bytes, &wouldBlock)) {
                printf("[NET RX ERROR] recv failed\n");
                break;
            }
            if (wouldBlock) break;
            if (bytes == 0) break;
            ++ctx.packetsReceived;
            if (!isSameAddress(from, ctx.serverAddr))
            {
                printf("[NET PACKET FILTER] accepted=0 reason=not-server from=%s\n",
                       addressToString(from).c_str());
                continue;
            }
            if (rawUsed >= rawPkts.size())
                rawPkts.emplace_back();
            ReceivedPacket& rp = rawPkts[rawUsed++];
            rp.bytes.assign(buffer, buffer + bytes);
            rp.receivedAtMs = nowMs();
        }
        rawPkts.resize(rawUsed);
        badconn::processIncoming(rawPkts);
        processList(rawPkts);
    }

    if (processedPackets > 0 || !pendingPackets.empty())
    {
        const double elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - pollStart).count();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Verbose,
            "network.rx-budget", "receive",
            "bounded packet receive batch", ctx.tick,
            {{"processed", processedPackets},
             {"deferred", pendingPackets.size()},
             {"ms", elapsed},
             {"budget_ms", kReceiveBudgetMs},
             {"max_packets", kMaxPacketsPerFrame}});
    }
    }

    // Retry chat requests until the server's reliable event confirms them.
    {
    MIMITA_PERF_SCOPE("Network::PostReceive");
    {
        const uint64_t now = nowMs();
        const uint64_t retryMs = (uint64_t)NetworkingConfig::instance().data().reliableEvents.retryMs;
        const uint64_t timeoutMs = (uint64_t)NetworkingConfig::instance().data().reliableEvents.ttlMs;
        for (auto it = ctx.pendingChatRequests.begin(); it != ctx.pendingChatRequests.end(); )
        {
            auto& pending = it->second;
            if (now - pending.firstSentMs > timeoutMs)
            {
                Debug::warn(Debug::Category::Chat,
                            "[CHAT REQUEST TIMEOUT] requestId=%u attempts=%d\n",
                            pending.requestId, pending.attempts);
                it = ctx.pendingChatRequests.erase(it);
                continue;
            }
            if (now - pending.lastSentMs >= retryMs)
            {
                ChatRequestPacket retry{};
                retry.header.type = PACKET_CHAT_REQUEST;
                retry.header.tick = ctx.tick;
                retry.header.playerId = ctx.localPlayerId;
                retry.requestId = pending.requestId;
                retry.clientSimulationTick = ctx.tick;
                std::strncpy(retry.utf8Message, pending.message.c_str(),
                             sizeof(retry.utf8Message) - 1);
                mpSendPacket(ctx, &retry, sizeof(retry));
                pending.lastSentMs = now;
                ++pending.attempts;
            }
            ++it;
        }
    }

    // ── SpawnAck retry (reliable respawn handshake) ───────────────────
    // The initial SpawnAck is sent from engineTickNet after weapon reconcile
    // (it stamps pendingSpawnAckLastSendMs). If the server never confirms
    // (dropped ack or dropped SpawnActivated), re-send the ack until the
    // matching SpawnActivated arrives so the server cannot stay wedged in
    // AwaitingSpawnAck with the player frozen at the spawn point.
    if (ctx.connected && ctx.localPlayerId && ctx.pendingSpawnAckGeneration != 0)
    {
        const uint64_t nowSpawnAck = nowMs();
        if (nowSpawnAck >= ctx.pendingSpawnAckLastSendMs &&
            nowSpawnAck - ctx.pendingSpawnAckLastSendMs >= 100)
        {
            SpawnAckPacket retry{};
            retry.header.type = PACKET_SPAWN_ACK;
            retry.header.tick = ctx.tick;
            retry.header.playerId = ctx.localPlayerId;
            retry.spawnGeneration = ctx.pendingSpawnAckGeneration;
            retry.transformEpoch = ctx.pendingSpawnAckEpoch;
            mpSendPacket(ctx, &retry, sizeof(retry));
            ctx.pendingSpawnAckLastSendMs = nowSpawnAck;
            Debug::log(Debug::Category::Weapons,
                       "[SPAWN ACK RETRY] playerId=%u spawnGen=%u epoch=%u\n",
                       ctx.localPlayerId, ctx.pendingSpawnAckGeneration,
                       ctx.pendingSpawnAckEpoch);
        }
    }

    const double inputIntervalMs = 1000.0 /
        NetworkingConfig::instance().data().runtimeRates.inputSendRateHz;
    const bool inputDue =
        ctx.lastInputSentMs == 0 ||
        (double)(currentMs - ctx.lastInputSentMs) >= inputIntervalMs;

    // procedural_world_teleport_highest has no client-known destination.
    // Do not send the old predicted transform while waiting for the server's
    // newer epoch.  The server command itself uses its separate reliable
    // command packet, so suppressing this movement packet cannot cancel the
    // teleport request.
    if (ctx.proceduralTeleportPending &&
        currentMs - ctx.proceduralTeleportSentMs >= 3000)
    {
        // A lost command must not freeze movement forever.  The server-side
        // transform-ack timeout is also bounded, so use the same recovery
        // principle here and allow normal input to resume.
        printf("[CLIENT PROCEDURAL TELEPORT TIMEOUT] playerId=%u startEpoch=%u\n",
               ctx.localPlayerId, (unsigned)ctx.proceduralTeleportStartEpoch);
        ctx.proceduralTeleportPending = false;
        ctx.teleportResync = true;
    }

    if (ctx.connected && ctx.localPlayerId && input && inputDue &&
        !ctx.proceduralTeleportPending)
    {
        InputPacket in{};
        in.header.type = PACKET_INPUT;
        in.header.tick = ctx.tick;
        in.header.playerId = ctx.localPlayerId;
        in.header.transformEpoch = ctx.transformEpoch;

        // Rate-limited log around respawn epoch
        {
            static uint64_t lastInputEpochLogMs = 0;
            uint64_t nowInputLog = nowMs();
            if (nowInputLog - lastInputEpochLogMs >= 1000)
            {
                printf("[CLIENT INPUT EPOCH] player=%u packetEpoch=%u serverEpoch=%u lastAppliedEpoch=%u "
                       "pos=(%.2f,%.2f,%.2f) dead=%d\n",
                       ctx.localPlayerId, ctx.transformEpoch,
                       (uint32_t)ctx.localServerEpoch, (uint32_t)ctx.lastAppliedEpoch,
                       input->position.x, input->position.y, input->position.z,
                       (int)(input->position.z < -10.0f ? 1 : 0));
                lastInputEpochLogMs = nowInputLog;
            }
        }

        // Build state flags from MpInput — rebuilt from zero every frame
        uint16_t stateFlags = 0;
        const bool walking =
            std::abs(input->wishX) > 0.001f ||
            std::abs(input->wishY) > 0.001f;
        if (walking) stateFlags |= NET_STATE_WALKING;
        if (input->jumpHeld) stateFlags |= NET_STATE_JUMPING;
        if (input->dashPressed) stateFlags |= NET_STATE_DASHING;
        if (input->downDashPressed) stateFlags |= NET_STATE_DOWN_DASHING;
        if (input->freezeHeld) stateFlags |= NET_STATE_FREEZING;
        if (input->attackPressed) stateFlags |= NET_STATE_ATTACKING;
        if (input->shieldHeld) stateFlags |= NET_STATE_SHIELDING;
        if (input->grabHeld) stateFlags |= NET_STATE_GRABBING;
        if (input->crouchHeld) stateFlags |= NET_STATE_CROUCHING;
        if (input->interactHeld) stateFlags |= NET_STATE_INTERACTING;
        if (input->sprintHeld) stateFlags |= NET_STATE_SPRINTING;
        if (input->interactHeld && !ctx.lastSentInteractHeld)
        {
            ++ctx.nextLocalInteractSerial;
            if (ctx.nextLocalInteractSerial == 0)
                ctx.nextLocalInteractSerial = 1;
        }
        ctx.lastSentInteractHeld = input->interactHeld;

        // Rate-limited walk send logging
        {
            static uint64_t lastWalkSendLogMs = 0;
            uint64_t nowWalk = nowMs();
            if (nowWalk - lastWalkSendLogMs >= 1000)
            {
                printf("[WALK CLIENT SEND] playerId=%u tick=%u wish=(%.2f,%.2f) "
                       "walking=%d stateFlags=0x%04x walkingBit=%d velocity=(%.2f,%.2f,%.2f)\n",
                       ctx.localPlayerId, ctx.tick,
                       input->wishX, input->wishY,
                       (int)walking, (unsigned)stateFlags,
                       (int)((stateFlags & NET_STATE_WALKING) != 0),
                       input->velocity.x, input->velocity.y, input->velocity.z);
                lastWalkSendLogMs = nowWalk;
            }
        }

        in.wishX = input->wishX;
        in.wishY = input->wishY;
        in.camForwardX = input->camForward.x;
        in.camForwardY = input->camForward.y;
        in.camForwardZ = input->camForward.z;
        in.yaw = input->yaw;
        in.lookPitch = input->lookPitch;

        // ── Client authoritative-transform gate ────────────────────────
        // If we have received a new server epoch but haven't applied it
        // locally yet, send the server's authoritative position instead of
        // our stale local position.  This prevents old local transforms from
        // overwriting the server spawn, respawn, or teleport position.
        const bool authoritativeTransformApplied =
            ctx.hasLocalServerPosition &&
            ctx.localServerEpoch != 0 &&
            ctx.lastAppliedEpoch == ctx.localServerEpoch &&
            ctx.transformEpoch == ctx.localServerEpoch &&
            ctx.localPlayerReconciled;

        if (!authoritativeTransformApplied && ctx.hasLocalServerPosition)
        {
            in.clientPx = ctx.localServerPosition.x;
            in.clientPy = ctx.localServerPosition.y;
            in.clientPz = ctx.localServerPosition.z;
            in.clientVx = ctx.localServerVelocity.x;
            in.clientVy = ctx.localServerVelocity.y;
            in.clientVz = ctx.localServerVelocity.z;
            in.externalImpulseX = 0.0f;
            in.externalImpulseY = 0.0f;
            in.externalImpulseZ = 0.0f;
        }
        else
        {
            in.clientPx = input->position.x;
            in.clientPy = input->position.y;
            in.clientPz = input->position.z;
            in.clientVx = input->velocity.x;
            in.clientVy = input->velocity.y;
            in.clientVz = input->velocity.z;
            in.externalImpulseX = input->externalImpulse.x;
            in.externalImpulseY = input->externalImpulse.y;
            in.externalImpulseZ = input->externalImpulse.z;
        }

        {
            static uint64_t lastTransformGateLogMs = 0;
            uint64_t nowGate = nowMs();
            if (nowGate - lastTransformGateLogMs >= 1000)
            {
                printf("[CLIENT TRANSFORM GATE] playerId=%u "
                       "usingAuthoritative=%d packetEpoch=%u serverEpoch=%u "
                       "lastAppliedEpoch=%u reconciled=%d hasServerPos=%d "
                       "inputPos=(%.2f,%.2f,%.2f) outgoingPos=(%.2f,%.2f,%.2f)\n",
                       ctx.localPlayerId,
                       (int)(!authoritativeTransformApplied && ctx.hasLocalServerPosition),
                       ctx.transformEpoch, (uint32_t)ctx.localServerEpoch,
                       (uint32_t)ctx.lastAppliedEpoch, (int)ctx.localPlayerReconciled,
                       (int)ctx.hasLocalServerPosition,
                       input->position.x, input->position.y, input->position.z,
                       ctx.hasLocalServerPosition
                           ? (in.clientPx == ctx.localServerPosition.x
                               ? ctx.localServerPosition.x : input->position.x)
                           : input->position.x,
                       ctx.hasLocalServerPosition
                           ? (in.clientPy == ctx.localServerPosition.y
                               ? ctx.localServerPosition.y : input->position.y)
                           : input->position.y,
                       ctx.hasLocalServerPosition
                           ? (in.clientPz == ctx.localServerPosition.z
                               ? ctx.localServerPosition.z : input->position.z)
                           : input->position.z);
                lastTransformGateLogMs = nowGate;
            }
        }

        in.equippedSlot = (int16_t)input->equippedSlot;
        in.weaponState = input->weaponState;
        in.interactSerial = ctx.nextLocalInteractSerial;
        in.clientPingMs = ctx.localPingMs;
        in.stateFlags = stateFlags;
        in.movementSequence = ctx.nextMovementSequence++;
        if (ctx.nextMovementSequence == 0)
            ctx.nextMovementSequence = 1;
        in.inputCommandSequence = ctx.nextInputCommandSequence++;
        if (ctx.nextInputCommandSequence == 0)
            ctx.nextInputCommandSequence = 1;
        in.clientSimulationTick = input->movementSimulationTick != 0
            ? input->movementSimulationTick
            : ctx.clientSimulationTick;
        in.spawnGeneration = ctx.lastKnownSpawnGeneration;
        in.transformEpoch = ctx.transformEpoch;
        in.movementFlags = movementReportFlagsFromMpInput(*input);
        in.dashSerial = ctx.nextLocalDashSerial;
        in.groundJumpSerial = ctx.nextLocalGroundJumpSerial;
        in.airJumpSerial = ctx.nextLocalAirJumpSerial;
        in.downDashSerial = ctx.nextLocalDownDashSerial;
        in.directionChangeSerial = ctx.nextLocalMovementDirectionSerial;
        in.equipSerial = ctx.nextLocalEquipSerial;
        in.freezeSerial = ctx.nextLocalFreezeSerial;
        // Send pending respawn serial repeatedly until confirmed.
        // The pending serial is set in engineTickNet when the user requests
        // an instant respawn, and cleared in mpReconcileLocalPlayer after
        // the server's authoritative new-life snapshot is applied.
        in.respawnSerial = ctx.pendingRespawnSerial;

        // Rate-limited log for pending respawn
        if (ctx.pendingRespawnSerial != 0)
        {
            uint64_t nowRespawnLog = nowMs();
            if (nowRespawnLog - ctx.pendingRespawnLastSendLogMs >= 250)
            {
                printf("[CLIENT RESPAWN SEND] playerId=%u serial=%u packetEpoch=%u "
                       "pendingForMs=%llu playerDead=%d serverHealth=%d\n",
                       ctx.localPlayerId, ctx.pendingRespawnSerial,
                       ctx.transformEpoch,
                       (unsigned long long)(nowRespawnLog - ctx.pendingRespawnStartedMs),
                       (int)(input->position.z < -10.0f ? 1 : 0),
                       ctx.localServerHealth);
                ctx.pendingRespawnLastSendLogMs = nowRespawnLog;
            }
        }
        in.attackPressed = input->attackPressed ? 1 : 0;
        in.sizeScale = input->sizeScale;

        // ── Redundant movement commands (badconn loss resilience) ───────
        // Re-send the last two commands so a lost input packet still delivers
        // its movement command in the next packet. Server dedups by sequence.
        if (ctx.recentInputCommands.size() >= 2)
        {
            in.redundancy[0] =
                ctx.recentInputCommands[ctx.recentInputCommands.size() - 1];
            in.redundancy[1] =
                ctx.recentInputCommands[ctx.recentInputCommands.size() - 2];
        }
        {
            InputCommandRedundancySlot cur;
            cur.inputCommandSequence = in.inputCommandSequence;
            cur.clientSimulationTick = in.clientSimulationTick;
            cur.wishX = in.wishX;
            cur.wishY = in.wishY;
            cur.camForwardX = in.camForwardX;
            cur.camForwardY = in.camForwardY;
            cur.camForwardZ = in.camForwardZ;
            cur.yaw = in.yaw;
            cur.lookPitch = in.lookPitch;
            cur.stateFlags = in.stateFlags;
            cur.spawnGeneration = in.spawnGeneration;
            cur.transformEpoch = in.transformEpoch;
            ctx.recentInputCommands.push_back(cur);
            while (ctx.recentInputCommands.size() > 3)
                ctx.recentInputCommands.erase(ctx.recentInputCommands.begin());
        }

        mpSendPacket(ctx, &in, sizeof(in));
        ctx.lastInputSentMs = currentMs;

        if (input->godballActive)
        {
            GodballStatePacket gb{};
            gb.header.type = PACKET_GODBALL_STATE;
            gb.header.tick = ctx.tick;
            gb.header.playerId = ctx.localPlayerId;
            gb.ownerPlayerId = ctx.localPlayerId;
            gb.posX = input->godballPosition.x;
            gb.posY = input->godballPosition.y;
            gb.posZ = input->godballPosition.z;
            gb.velX = input->godballVelocity.x;
            gb.velY = input->godballVelocity.y;
            gb.velZ = input->godballVelocity.z;
            gb.active = 1;
            mpSendPacket(ctx, &gb, sizeof(gb));
        }

    }

    // A session requests: bounded reliable request chunks. Drained every frame
    // while the client is connected, independent of input packet cadence or
    // gameplay input gating so menu/secondary requests always reach the server.
    if (ctx.active && ctx.connected && ctx.localPlayerId != 0)
    {
        const uint64_t sessionNowMs = nowMs();
        for (const LuauSession::ClientRequest& request :
             LuauSession::clientTakeRequestsToSend(sessionNowMs))
        {
            std::string payload = request.payload.dump();
            if (payload.empty()) payload = "{}";
            if (payload.size() > LUAU_SESSION_MAX_PAYLOAD_BYTES)
                continue;
            const uint32_t totalBytes =
                static_cast<uint32_t>(payload.size());
            for (uint32_t offset = 0; offset < totalBytes;
                 offset += LUAU_SESSION_CHUNK_BYTES)
            {
                LuauSessionRequestPacket pkt{};
                pkt.header.type = PACKET_LUAU_SESSION_REQUEST;
                pkt.header.tick = ctx.tick;
                pkt.header.playerId = ctx.localPlayerId;
                pkt.requestId = request.requestId;
                pkt.totalBytes = totalBytes;
                pkt.offset = offset;
                pkt.chunkBytes = static_cast<uint16_t>(
                    std::min<uint32_t>(LUAU_SESSION_CHUNK_BYTES,
                                       totalBytes - offset));
                std::snprintf(pkt.action, sizeof(pkt.action), "%s",
                              request.action.c_str());
                std::memcpy(pkt.data, payload.data() + offset,
                            pkt.chunkBytes);
                mpSendPacket(ctx, &pkt, sizeof(pkt));
            }
        }
    }

    if (ctx.connected && ctx.localPlayerId)
        mpSendVehicleInput(ctx, static_cast<uint32_t>(currentMs));

    // ── Limb / ragdoll state replication (~15 Hz, unreliable) ───────────
    // Sends the local six-limb pose whenever a physical body or ragdoll is
    // running, and one inactive pose when it stops so remotes fall back to
    // procedural animation.
    if (ctx.connected && ctx.localPlayerId)
    {
        static constexpr double kRagdollStateIntervalMs = 1000.0 / 15.0;
        const double sinceMs = ctx.lastRagdollSentMs == 0
            ? 1.0e9
            : (double)(currentMs - ctx.lastRagdollSentMs);
        if (sinceMs >= kRagdollStateIntervalMs)
        {
            const RagdollReplicationPose& pose =
                RagdollModeSystem::instance().replicatedPose();
            RagdollStatePacket rp{};
            rp.header.type = PACKET_RAGDOLL_STATE;
            rp.header.tick = ctx.tick;
            rp.header.playerId = ctx.localPlayerId;
            rp.ownerPlayerId = ctx.localPlayerId;
            rp.sourceTick = pose.sourceTick;
            rp.ownershipRevision = pose.ownershipRevision;
            rp.ownedMask = pose.ownedMask;
            rp.rootX = pose.rootPosition.x;
            rp.rootY = pose.rootPosition.y;
            rp.rootZ = pose.rootPosition.z;
            rp.rootYaw = pose.rootYaw;
            rp.active = pose.active ? 1 : 0;
            rp.mode = pose.mode;
            rp.count = pose.count > 6 ? 6 : pose.count;
            for (int i = 0; i < rp.count; ++i) {
                rp.limbs[i].px = pose.limbs[i].position.x;
                rp.limbs[i].py = pose.limbs[i].position.y;
                rp.limbs[i].pz = pose.limbs[i].position.z;
                rp.limbs[i].qx = pose.limbs[i].orientation.x;
                rp.limbs[i].qy = pose.limbs[i].orientation.y;
                rp.limbs[i].qz = pose.limbs[i].orientation.z;
                rp.limbs[i].qw = pose.limbs[i].orientation.w;
                rp.limbs[i].hx = pose.limbs[i].hitCenter.x;
                rp.limbs[i].hy = pose.limbs[i].hitCenter.y;
                rp.limbs[i].hz = pose.limbs[i].hitCenter.z;
                rp.limbs[i].hhx = pose.limbs[i].hitHalf.x;
                rp.limbs[i].hhy = pose.limbs[i].hitHalf.y;
                rp.limbs[i].hhz = pose.limbs[i].hitHalf.z;
            }
            mpSendPacket(ctx, &rp, sizeof(rp));
            ctx.lastRagdollSentMs = currentMs;
        }
    }

    // ── Retry unacknowledged generic attack requests ────────────────────
    {
        const uint64_t now = nowMs();
        for (auto it = ctx.pendingAttackRequests.begin(); it != ctx.pendingAttackRequests.end(); )
        {
            MultiplayerContext::PendingAttackRequest& p = it->second;
            if (p.accepted || p.rejected)
            {
                it = ctx.pendingAttackRequests.erase(it);
                continue;
            }
            const auto& retryCfg = NetworkingConfig::instance().data().retries;
            if (now - p.lastSentMs >=
                    (uint64_t)retryCfg.attackRetryIntervalMs &&
                p.attempts < (int)retryCfg.attackRetryMaxAttempts)
            {
                AttackRequestPacket retry{};
                retry.header.type = PACKET_ATTACK_REQUEST;
                retry.header.tick = ctx.tick;
                retry.header.playerId = ctx.localPlayerId;
                retry.requestId = p.requestId;
                retry.spawnGeneration = p.spawnGeneration;
                retry.clientSimulationTick = p.clientSimulationTick;
                retry.basedOnInputSequence = p.basedOnInputSequence;
                retry.equippedSlot = p.equippedSlot;
                retry.weaponDefNetworkId = p.weaponDefNetworkId;
                retry.aimOriginX = p.aimOrigin.x;
                retry.aimOriginY = p.aimOrigin.y;
                retry.aimOriginZ = p.aimOrigin.z;
                retry.aimDirX = p.aimDirection.x;
                retry.aimDirY = p.aimDirection.y;
                retry.aimDirZ = p.aimDirection.z;
                retry.muzzlePosX = p.predictedMuzzle.x;
                retry.muzzlePosY = p.predictedMuzzle.y;
                retry.muzzlePosZ = p.predictedMuzzle.z;
                retry.deterministicSeed = p.deterministicSeed;
                retry.attackVariant = p.attackVariant;
                retry.reservedAttack[0] = (uint8_t)(p.movesetRevision & 0xff);
                retry.reservedAttack[1] = (uint8_t)((p.movesetRevision >> 8) & 0xff);
                retry.movesetHash = p.movesetHash;
                retry.claimedTargetId = p.claimedTargetId;
                retry.claimedHitX = p.claimedHit.x;
                retry.claimedHitY = p.claimedHit.y;
                retry.claimedHitZ = p.claimedHit.z;
                retry.claimedBodyPart = p.claimedBodyPart;
                retry.claimedHitCount = p.claimedHitCount;
                for (int i = 0; i < p.claimedHitCount &&
                     i < MAX_CLAIMED_HIT_TARGETS; ++i)
                    retry.claimedHits[i] = p.claimedHits[i];
                mpSendPacket(ctx, &retry, sizeof(retry));
                p.lastSentMs = now;
                p.attempts++;
                Debug::log(Debug::Category::Weapons, "[ATTACK RETRY] requestId=%u attempt=%d\n",
                           p.requestId, p.attempts);
            }
            if (now - p.firstSentMs >
                (uint64_t)retryCfg.attackRequestTimeoutMs)
            {
                Debug::log(Debug::Category::Weapons, "[ATTACK TIMEOUT] requestId=%u — removing\n",
                           p.requestId);
                mpCancelPredictedProjectileAttack(ctx, p.requestId);
                it = ctx.pendingAttackRequests.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    // ── Retry unacknowledged reload requests (lost-packet resilience) ──
    // Same timing as attack retries. The server dedups by requestId and
    // re-sends its cached result, so a retry can never double-start a reload.
    {
        const uint64_t now = nowMs();
        const auto& retryCfg = NetworkingConfig::instance().data().retries;
        for (auto it = ctx.pendingReloadRequests.begin();
             it != ctx.pendingReloadRequests.end(); )
        {
            MultiplayerContext::PendingReloadRequest& p = it->second;
            if (now - p.lastSentMs >= (uint64_t)retryCfg.attackRetryIntervalMs &&
                p.attempts < (int)retryCfg.attackRetryMaxAttempts)
            {
                ReloadRequestPacket retry{};
                retry.header.type = PACKET_RELOAD_REQUEST;
                retry.header.tick = ctx.tick;
                retry.header.playerId = ctx.localPlayerId;
                retry.requestId = p.requestId;
                retry.spawnGeneration = p.spawnGeneration;
                retry.weaponDefNetworkId = p.weaponDefNetworkId;
                retry.magazineAmmo = p.magazineAmmo;
                retry.reserveAmmo = p.reserveAmmo;
                mpSendPacket(ctx, &retry, sizeof(retry));
                p.lastSentMs = now;
                p.attempts++;
                Debug::log(Debug::Category::Weapons,
                           "[RELOAD RETRY] requestId=%u weaponNetId=%u attempt=%d pending=%zu\n",
                           p.requestId, p.weaponDefNetworkId, p.attempts,
                           ctx.pendingReloadRequests.size());
            }
            if (now - p.firstSentMs >
                (uint64_t)retryCfg.attackRequestTimeoutMs)
            {
                Debug::log(Debug::Category::Weapons,
                           "[RELOAD TIMEOUT] requestId=%u — removing\n", p.requestId);
                it = ctx.pendingReloadRequests.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    { MIMITA_PERF_SCOPE("Network::RemoteEntities"); mpUpdateRemoteEntities(ctx, dt); }
    { MIMITA_PERF_SCOPE("Network::AvatarTick"); mpAvatarNetworkTick(ctx); }
    { MIMITA_PERF_SCOPE("Network::TimelineEvents"); mpReleaseTimelineEvents(ctx); }
    { MIMITA_PERF_SCOPE("Network::RemoteSwordStates"); mpUpdateRemoteSwordStates(ctx, dt); }
    { MIMITA_PERF_SCOPE("Network::Projectiles"); mpUpdateNetworkProjectiles(ctx, dt, world); }

    if (ctx.connected &&
        currentMs - ctx.lastPingSentMs >=
            (uint64_t)NetworkingConfig::instance().data()
                .runtimeRates.pingIntervalMs)
    {
        PingPacket ping{};
        ping.header.type = PACKET_PING;
        ping.header.tick = ctx.tick;
        ping.header.playerId = ctx.localPlayerId;
        ping.clientTimeMs = currentMs;
        mpSendPacket(ctx, &ping, sizeof(ping));
        ctx.lastPingSentMs = currentMs;
    }

    const bool spawnStateInstalled = ctx.spawnAppliedMs != 0 ||
        (ctx.gameplayActive && ctx.hasLocalServerPosition);
    if (ctx.active && ctx.connected && !ctx.playableEmitted &&
        ctx.clientMapReadySent &&
        ctx.clientMapReadySentForPlayerId == ctx.localPlayerId &&
        ctx.hasLocalServerPosition && ctx.lastKnownSpawnGeneration != 0 &&
        ctx.localServerEpoch != 0 && ctx.lastAppliedEpoch == ctx.localServerEpoch &&
        spawnStateInstalled &&
        ctx.snapshotsReceived > ctx.spawnAppliedSnapshotBaseline)
    {
        ctx.playableEmitted = true;
        const char* mutationEnv = std::getenv("MIMITA_TEST_MUTATION");
        const bool omitPlayable = mutationEnv &&
            std::strcmp(mutationEnv, "omit_playable_event") == 0;
        const uint64_t playableNow = nowMs();
        const uint64_t accepted = ctx.joinAcceptedMs ? ctx.joinAcceptedMs : ctx.connectStartMs;
        const uint64_t spawnAppliedAt = ctx.spawnAppliedMs ? ctx.spawnAppliedMs : accepted;
        if (!omitPlayable)
        {
            NetworkEvents::Context context;
            context.connectionId = ctx.connectionAttemptId;
            context.attemptId = static_cast<std::uint32_t>(ctx.reconnectAttempts);
            context.playerId = ctx.localPlayerId;
            context.role = "client";
            context.transport = ctx.transport ? "ice" : "udp";
            context.serverAddress = ctx.serverAddress;
            context.roomCode = ctx.roomCode.empty() ? ctx.currentRoomCode : ctx.roomCode;
            NetworkEvents::emit(
                context, "network.client.join.playable", "applied", "ok",
                "playable_ready", "network.client.snapshot.applied",
                ctx.latestLocalSnapshotTick,
                nlohmann::json{
                    {"join_request_id", ctx.joinRequestId},
                    {"notice_id", ctx.joinNoticeId},
                    {"source", ctx.joinSource},
                    {"required_map_id", ctx.requiredMapId},
                    {"spawn_generation", ctx.lastKnownSpawnGeneration},
                    {"first_post_spawn_snapshot_tick", ctx.latestLocalSnapshotTick},
                    {"map_ready_sent", ctx.clientMapReadySent},
                    {"authoritative_spawn_applied", ctx.hasLocalServerPosition},
                    {"timings_ms", {
                        {"pre_connect_ms", ctx.joinActivatedMs && ctx.joinRequestedMs >= ctx.joinActivatedMs ? ctx.joinRequestedMs - ctx.joinActivatedMs : 0},
                        {"connection_ms", ctx.joinRequestedMs && accepted >= ctx.joinRequestedMs ? accepted - ctx.joinRequestedMs : 0},
                        {"spawn_ms", spawnAppliedAt >= accepted ? spawnAppliedAt - accepted : 0},
                        {"playable_ms", ctx.joinActivatedMs && playableNow >= ctx.joinActivatedMs ? playableNow - ctx.joinActivatedMs : 0},
                        {"playable_since_connect_ms", ctx.joinRequestedMs && playableNow >= ctx.joinRequestedMs ? playableNow - ctx.joinRequestedMs : 0}}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    ++ctx.tick;
    }
}

} // namespace MimitaNet

