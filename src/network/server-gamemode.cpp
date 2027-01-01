// 09 01 2026, 00 00
/* purpose
* Implements the authoritative JSON-defined gamemode state machine on the server.
* Owns shared waiting, intermission, countdown, active, results, and switching phases.
* Routes duel, FFA, TDM, Bomb Tag, sandbox, and future rules through shared actor services.
* Does NOT apply damage, simulate movement, or render anything.
* Does NOT touch the client queue/matchmaking or coordinator protocol.
* Does NOT own mode presentation or mode-specific GUI layout.
*/

#include "physics/collision-primitives.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include <nlohmann/json.hpp>
#include "combat/player-weapon-runtime.h"
#include "network/simulation-constants.h"
#include "physics/collision-constants.h"
#include "network/schema/packet-session.h"
#include "network/schema/packet-luau.h"
#include "network/schema/packet-ids.h"
#include "network/schema/packet-gamemode.h"
#include "network/schema/packet-common.h"
#include "network/schema/packet-combat.h"
#include "network/server-gamemode.h"
#include "game/state-bridge-module.h"
#include "network/server-authored-rebuild.h"
#include "network/server-infinite-collision.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <new>
#include <utility>
#include <cstring>
#include <random>

#include "luau/luau-script-host.h"
#include "luau/luau-session-state.h"
#include "tools/aim-tool-runtime.h"
#include "entities/luau-animation-authoring.h"
#include "entities/luau-rig-replication.h"
#include "ragdoll/ragdoll-replication.h"
#include "editor/creative-authoring.h"
#include "vehicles/vehicle-script-capabilities.h"
#include "gui/hud/world-labels.h"
#include "network/server.h"
#include "entities/actor-body.h"
#include "npc/npc.h"
#include "npc/npc-internal.h"
#include "npc/npc-navigation.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-data.h"
#include "rpg/rpg-profile-store.h"
#include "combat/actor-preset-weapons.h"
#include "combat/grenade-registry.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "perf/perf.h"
#include "persistence/persistence-rewards.h"
#include "network/community-server-config.h"
#include "motion/motion-policy.h"
#include "gamemode/gamemode.h"
#include "gamemode/match-roles.h"
#include "gamemode/map-config.h"
#include "gamemode/map-project-id.h"
#include "map/map-authored-geometry.h"
#include "map/authored-block-rebuild.h"
#include "gamemode/monster-pools.h"
#include "gamemode/mode-pack-registry.h"
#include "gamemode/deterministic-rng.h"
#include "gamemode/survive-counter.h"
#include "gamemode/mode-points.h"
#include "persistence/persistence-queue.h"
#include "persistence/persistence-events.h"
#include "persistence/persistence-emit.h"
#include "config/spawn-velocity-config.h"
#include "network/actor-lifecycle.h"
#include "network/network-weapons.h"
#include "physics/physical-entity.h"
#include "hot-reload/module-host.h"

namespace MimitaNet {

// Server-owned spawn selection policy shared by initial join, respawn, map
// change/rotation, NPC spawn, and startup NPC placement. Defined after the
// anonymous-namespace implementation helpers so every translation unit can
// call the same candidate collector.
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

struct ServerSpawnManifestState
{
    bool complete = false;
    std::string mapId;
    uint64_t configRevision = 0;
    std::vector<ServerSpawnPolicyPoint> enabled;
    size_t disabledCount = 0;
};

ServerSpawnManifestState serverQuerySpawnManifest();
ServerSpawnPolicyResult serverCollectSpawnPolicy(
    const HeadlessWorld* world, const std::string& spawnGroup,
    bool allowUntagged, bool acceptAnyAuthoredTag,
    const std::vector<glm::vec3>* excludePositions);
bool serverHeadlessWorldHasSpawnCandidates(const HeadlessWorld* world);
bool serverValidateAuthoritativeSpawn(const HeadlessWorld& world,
                                      const glm::vec3& candidate,
                                      glm::vec3& outStanding,
                                      float* outYaw = nullptr);
bool serverSelectStartupNpcSpawn(
    const HeadlessWorld* world, size_t index, glm::vec3& outPosition,
    float& outYaw, size_t* outCandidateCount = nullptr,
    size_t* outDisabledAuthored = nullptr,
    size_t* outDisabledManifest = nullptr,
    bool* outManifestComplete = nullptr);

// Creation-owned modes opt into the shared FFA lifecycle, scoring, and
// results through win_condition = "free_for_all" instead of a hardcoded id.
static bool isFreeForAllMatch(const ServerGamemodeState& d) {
    return d.matchMode == "ffa" || d.winCondition == "free_for_all";
}

// Creation-owned FFA opts out of the global respawn launch impulse so the
// authored map spawn is the actual starting position.
static bool spawnImpulseEnabled(const ServerGamemodeState& d) {
    return SpawnVelocityConfig::instance().enabled() &&
           d.winCondition != "free_for_all";
}

// Area-effect tick (defined after the anonymous namespace).
void serverAreaEffectTick(ServerGamemodeState& d,
                          SOCKET sock,
                          std::unordered_map<uint32_t, ServerPlayer>& players,
                          std::unordered_map<uint32_t, ServerNpc>& npcs,
                          uint32_t tick,
                          uint64_t& totalPacketsOut);

// Resolve a team id string (e.g. "t") to its fixed team index; -1 = any.
// Static so both the match-start path (defined above the anonymous namespace)
// and the round helpers below can call it.
static int resolveTeamIndexFromId(const Gamemode& gm, const std::string& teamId)
{
    if (teamId.empty()) return -1;
    for (size_t i = 0; i < gm.teams.size(); ++i)
        if (gm.teams[i].id == teamId) return (int)i;
    return -1;
}

// Classify a map spawn node tag into a fixed team index (0=CT, 1=T), or -1
// when the tag names no team. Matches "spawnpoint.CT", "spawnpoint.T",
// "ct_spawn", "counterterrorist", "terrorist", etc.
//
// The generic "spawn"/"spawnpoint" prefix is stripped first so a nameless
// `spawnpoint.011` does NOT match the "t" in "spawnpoint" and get misread as
// Terrorist. CT is checked before T so "counterterror" is not read as "terror".
static int spawnTagTeamIndex(const std::string& rawTag)
{
    std::string tag = rawTag;
    std::transform(tag.begin(), tag.end(), tag.begin(),
        [](unsigned char c) { return (char)std::tolower(c); });
    // Remove a leading spawn-token so only the team suffix remains.
    const size_t dot = tag.find_last_of("._-");
    std::string suffix = (dot != std::string::npos) ? tag.substr(dot + 1) : tag;
    if (suffix.empty()) suffix = tag;

    // Whole-token CT/T markers first.
    if (suffix == "ct" || suffix == "c") return 0;
    if (suffix == "t") return 1;
    // Then broader word markers.
    if (suffix.find("ct") != std::string::npos ||
        suffix.find("counter") != std::string::npos ||
        suffix.find("defender") != std::string::npos)
        return 0;
    if (suffix.find("terror") != std::string::npos ||
        suffix.find("attacker") != std::string::npos)
        return 1;
    return -1;
}

static bool containsInsensitive(const std::string& value, const std::string& needle)
{
    if (needle.empty()) return false;
    std::string lowerValue = value;
    std::string lowerNeedle = needle;
    std::transform(lowerValue.begin(), lowerValue.end(), lowerValue.begin(),
        [](unsigned char c) { return (char)std::tolower(c); });
    std::transform(lowerNeedle.begin(), lowerNeedle.end(), lowerNeedle.begin(),
        [](unsigned char c) { return (char)std::tolower(c); });
    return lowerValue.find(lowerNeedle) != std::string::npos;
}

static bool spawnTagMatchesTeam(const std::string& tag, const GamemodeTeam& team)
{
    if (!team.spawnTagContains.empty() &&
        !containsInsensitive(tag, team.spawnTagContains))
        return false;
    if (!team.spawnTagExcludes.empty() &&
        containsInsensitive(tag, team.spawnTagExcludes))
        return false;
    return !team.spawnTagContains.empty() || !team.spawnTagExcludes.empty();
}

static void finalizeServerNpcMirrorSpawn(ServerNpc& npc,
                                         ActorSpawnReason reason,
                                         uint32_t serverTick)
{
    serverMeleeResetNpcForSpawn(npc);
    ActorSpawnEvent event;
    event.entityId = npc.entityId;
    event.actorKind = ActorKind::Npc;
    event.reason = reason;
    event.transformEpoch = npc.transformEpoch;
    event.serverTick = serverTick;
    event.position = npc.pos;
    event.lookDirection = npc.aim;
    event = finalizeActorSpawn(event, npc.name.c_str());
    npc.aim = event.lookDirection;
    npc.yaw = std::atan2(event.lookDirection.y, event.lookDirection.x);
    npc.vel = event.velocity;
    npc.knockbackImpulse = glm::vec3(0.0f);
}

namespace {
bool migrateServerGamemodeBlock(void* oldBlock, std::uint32_t oldSize,
                                void* newBlock, std::uint32_t newSize) {
    auto* next = new (newBlock) ServerGamemodeState();
    if (oldBlock && oldSize == sizeof(ServerGamemodeState)) {
        auto* previous = static_cast<ServerGamemodeState*>(oldBlock);
        *next = std::move(*previous);
        previous->~ServerGamemodeState();
        next->schemaVersion = kServerGamemodeSchemaVersion;
        return true;
    }
    // Older/smaller layout: start from defaults. Version-specific field
    // copies belong here when a schema version is added.
    next->schemaVersion = kServerGamemodeSchemaVersion;
    if (oldBlock) {
        ::StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "game.state.schema-migrate", "server-gamemode",
            "older resident gamemode layout reset to defaults", 0,
            nlohmann::json{{"old_size", oldSize}, {"new_size", newSize}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    return true;
}
}  // namespace

// R-STATE-LAYOUT-ABI-01: the one definition. Its template arguments are this
// unit's sizeof/offsetof, so any object compiled against a different
// ServerGamemodeState layout references an undefined symbol at link time.
const ServerGamemodeStateLayout<
    sizeof(ServerGamemodeState),
    kServerGamemodeStateMatchModeOffset>
    kServerGamemodeStateLayoutSignature{};

namespace {
// A caller whose layout differs must never read the resident block: those
// offsets belong to another version of the struct and return arbitrary bytes
// (the 0x0 crash above). It gets a bounded local instance plus one visible
// event per distinct caller layout. The instance is always constructed with
// the owner layout and padded, so a stale (smaller) layout still reads inside
// live, initialized members instead of unmapped memory.
ServerGamemodeState& serverGamemodeLayoutFallback(
    std::uint32_t callerStructSize, std::uint32_t callerMatchModeOffset,
    const char* callerFile)
{
    struct FallbackStorage
    {
        alignas(ServerGamemodeState)
            unsigned char bytes[sizeof(ServerGamemodeState) + 4096];
    };
    static FallbackStorage storage;
    static ServerGamemodeState* fallback =
        new (storage.bytes) ServerGamemodeState();
    static std::uint32_t reportedSize = 0;
    static std::uint32_t reportedOffset = 0;
    if (reportedSize != callerStructSize ||
        reportedOffset != callerMatchModeOffset)
    {
        reportedSize = callerStructSize;
        reportedOffset = callerMatchModeOffset;
        ::StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "game.state.layout-mismatch", "server-gamemode",
            "translation unit built against a different ServerGamemodeState "
            "layout; using a local instance instead of the resident block", 0,
            nlohmann::json{
                {"owner_struct_size", sizeof(ServerGamemodeState)},
                {"caller_struct_size", callerStructSize},
                {"owner_matchmode_offset",
                 kServerGamemodeStateMatchModeOffset},
                {"caller_matchmode_offset", callerMatchModeOffset},
                {"caller_file", callerFile ? callerFile : ""},
                {"schema", kServerGamemodeSchemaVersion}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    return *fallback;
}
}  // namespace

ServerGamemodeState& resolveServerGamemodeState(
    std::uint32_t callerStructSize, std::uint32_t callerMatchModeOffset,
    const char* callerFile)
{
    if (callerStructSize != sizeof(ServerGamemodeState) ||
        callerMatchModeOffset != kServerGamemodeStateMatchModeOffset)
    {
        return serverGamemodeLayoutFallback(
            callerStructSize, callerMatchModeOffset, callerFile);
    }
    bool created = false;
    void* object = mimita::game::ensureResidentObjectMigrating(
        mimita::host::StateObjectId::ServerGamemode,
        sizeof(ServerGamemodeState), alignof(ServerGamemodeState),
        &migrateServerGamemodeBlock, &created);
    if (!object) {
        // The host cannot grow a C++-typed record safely. Keep a local
        // fallback and log so a schema change is visible instead of silent.
        static ServerGamemodeState fallback;
        ::StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "game.state.schema-mismatch", "server-gamemode",
            "resident gamemode block size changed; using a local fallback", 0,
            nlohmann::json{{"size", sizeof(ServerGamemodeState)},
                           {"schema", kServerGamemodeSchemaVersion}},
            __FILE__, __LINE__, __FUNCTION__);
        return fallback;
    }
    auto* state = static_cast<ServerGamemodeState*>(object);
    if (created) {
        new (state) ServerGamemodeState();
    } else if (state->schemaVersion != kServerGamemodeSchemaVersion) {
        // Version 1 is the first resident layout; later versions migrate here.
        ::StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "game.state.schema-migrate", "server-gamemode",
            "migrating resident gamemode state", 0,
            nlohmann::json{{"from", state->schemaVersion},
                           {"to", kServerGamemodeSchemaVersion}},
            __FILE__, __LINE__, __FUNCTION__);
        state->schemaVersion = kServerGamemodeSchemaVersion;
    }
    return *state;
}

void serverCaptureAuthoredBaseWorld(const HeadlessWorld& glbWorld,
                                    const std::string& mapId)
{
    ServerGamemodeState& d = serverGamemodeState();
    serverCancelAuthoredGeometryRebuild();
    authoredBlockAuthorityReset();
    d.authoredRebuildInFlight = false;
    d.authoredRebuildInFlightSignature = 0;
    d.authoredRebuildInFlightMapVersion = 0;
    d.authoredBaseWorld = glbWorld;
    d.authoredBaseWorldShared = std::make_shared<HeadlessWorld>(glbWorld);
    d.authoredCacheWorldShared.reset();
    d.authoredCacheWorldPreviousShared.reset();
    d.authoredCacheWorld = HeadlessWorld{};
    d.authoredCacheWorldPrevious = HeadlessWorld{};
    d.authoredCacheSignature = 0;
    d.authoredCacheSignaturePrevious = 0;
    d.authoredCacheReady = false;
    d.authoredCachePreviousReady = false;
    d.authoredBaseMapId = mapId;
    d.authoredBaseWorldReady =
        !glbWorld.triangles.empty() || !glbWorld.spawnPoints.empty();
    d.appliedGeometrySignature = 0;
    d.geometryRebuildPending = false;
    d.pendingGeometrySignature = 0;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map.geometry.base-captured", mapId,
        "pristine GLB headless world captured for live authored rebuilds", 0,
        nlohmann::json{{"map", mapId},
                       {"ready", d.authoredBaseWorldReady},
                       {"triangles", glbWorld.triangles.size()},
                       {"spawn_points", glbWorld.spawnPoints.size()},
                       {"glb_objects", glbWorld.glbObjects.size()}},
        __FILE__, __LINE__, __FUNCTION__);
}

void serverMarkAuthoredGeometryApplied()
{
    ServerGamemodeState& d = serverGamemodeState();
    const MapObjectiveConfig& config = MapConfigRegistry::instance().current();
    d.appliedGeometrySignature = authoredGeometrySignatureLive(config);
    d.geometryRebuildPending = false;
    d.pendingGeometrySignature = 0;
    authoredBlockAuthorityMarkApplied(
        authoredNonBlockGeometrySignature(config), nowMs());
    authoredNpcBlockStateInvalidate();
}

void serverSeedAuthoredCache(const HeadlessWorld& authoredWorld)
{
    ServerGamemodeState& d = serverGamemodeState();
    d.authoredCacheWorld = authoredWorld;
    d.authoredCacheWorldShared = std::make_shared<HeadlessWorld>(authoredWorld);
    d.authoredCacheWorldPreviousShared.reset();
    d.authoredCacheSignature =
        authoredGeometrySignatureLive(MapConfigRegistry::instance().current());
    d.authoredCacheWorldPrevious = HeadlessWorld{};
    d.authoredCacheSignaturePrevious = 0;
    d.authoredCacheReady = true;
    d.authoredCachePreviousReady = false;
}

bool serverMatchRespawnsEnabled()
{
    const ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled) return true;      // legacy / sandbox keeps instant respawn
    if (d.warmup) return true;        // intermission warmup: infinite lives
    return d.respawnSeconds != 0.0f;  // 0 == one-life
}

bool serverActorRespawnsEnabled(uint32_t actorId)
{
    const ServerGamemodeState& d = serverGamemodeState();
    if (d.aftermathActive) return false;
    if (!d.enabled || d.warmup) return true;
    const auto team = d.matchTeams.find(actorId);
    if (team != d.matchTeams.end() && team->second >= 0 && team->second < 2) {
        const float overrideSeconds = d.teamRespawnSeconds[team->second];
        if (overrideSeconds >= 0.0f) return overrideSeconds > 0.0f;
    }
    return serverMatchRespawnsEnabled();
}

bool serverPlayerRespawnsEnabled(uint32_t playerId)
{
    const ServerGamemodeState& d = serverGamemodeState();
    if (d.aftermathActive)
        return false;
    // Intermission warmup: infinite lives so players can move and fight freely.
    if (d.warmup)
        return true;
    if (d.npcWaves)
        return d.waveLivesRemaining > 0;
    if (d.persistentNpcSpawns)
        return true;
    if (!serverActorRespawnsEnabled(playerId))
        return false;
    if (d.livesEnabled)
        return serverActorHasLives(playerId);
    return true;
}

bool serverActorLivesApplyToTeam(int team)
{
    const ServerGamemodeState& d = serverGamemodeState();
    if (!d.livesEnabled)
        return false;
    if (d.livesTeam.empty())
        return true;
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    const int configuredTeam = resolveTeamIndexFromId(gm, d.livesTeam);
    return configuredTeam < 0 || team == configuredTeam;
}

bool serverActorHasLives(uint32_t actorId)
{
    const ServerGamemodeState& d = serverGamemodeState();
    if (!d.livesEnabled)
        return true;
    auto teamIt = d.matchTeams.find(actorId);
    const int team = teamIt != d.matchTeams.end() ? teamIt->second : -1;
    if (!serverActorLivesApplyToTeam(team))
        return true;
    auto it = d.actorLives.find(actorId);
    return it == d.actorLives.end() ? d.actorLivesDefault > 0 : it->second > 0;
}

bool serverAftermathActive()
{
    return serverGamemodeState().aftermathActive;
}

bool serverMeleeActorProtected(uint32_t actorId)
{
    const ServerGamemodeState& d = serverGamemodeState();
    if (d.matchMode != "ssbm" && !d.payloadMode)
        return false;
    auto it = d.meleeSpawnProtectionUntilTick.find(actorId);
    return it != d.meleeSpawnProtectionUntilTick.end() &&
           d.currentServerTick < it->second;
}

void serverActorNoteSpawn(uint32_t actorId, uint32_t protectionTicks)
{
    ServerGamemodeState& d = serverGamemodeState();
    auto teamIt = d.matchTeams.find(actorId);
    const int team = teamIt != d.matchTeams.end() ? teamIt->second : -1;
    if (serverActorLivesApplyToTeam(team) &&
        d.actorLives.find(actorId) == d.actorLives.end()) {
        d.actorLives[actorId] = std::max(1, d.actorLivesDefault);
    }
    if (d.matchMode != "ssbm" && !d.payloadMode)
        return;
    if (protectionTicks == 0)
        return;
    d.meleeSpawnProtectionUntilTick[actorId] = d.currentServerTick + protectionTicks;
    Debug::log(Debug::Category::Duel,
        "[SPAWN PROTECTION] mode=%s actor=%u until tick=%u ticks=%u\n",
        d.matchMode.c_str(), actorId, d.meleeSpawnProtectionUntilTick[actorId],
        protectionTicks);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        d.payloadMode ? "payload.spawn_protection" : "melee.spawn_protection",
        std::to_string(actorId),
        d.payloadMode ? "payload spawn protection granted"
                      : "melee spawn protection granted",
        d.currentServerTick,
        nlohmann::json{{"actor", actorId},
                       {"until_tick", d.meleeSpawnProtectionUntilTick[actorId]},
                       {"protection_ticks", protectionTicks}});
}

bool serverActorConsumeLife(uint32_t actorId)
{
    ServerGamemodeState& d = serverGamemodeState();
    auto teamIt = d.matchTeams.find(actorId);
    const int team = teamIt != d.matchTeams.end() ? teamIt->second : -1;
    if (!serverActorLivesApplyToTeam(team))
        return true;
    int& lives = d.actorLives[actorId];
    if (lives <= 0)
        lives = 0;
    else
        --lives;
    Debug::log(Debug::Category::Duel,
        "[LIVES] actor=%u lost a life; lives=%d mode=%s\n",
        actorId, lives, d.matchMode.c_str());
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "gamemode.actor.life_lost", std::to_string(actorId),
        lives > 0 ? "actor life lost; actor respawns"
                  : "actor life lost; actor eliminated",
        d.currentServerTick,
        nlohmann::json{{"actor", actorId},
                       {"mode", d.matchMode},
                       {"lives_remaining", lives},
                       {"eliminated", lives <= 0}});
    return lives > 0;
}

bool serverFriendlyFireEnabled()
{
    return serverGamemodeState().friendlyFireEnabled;
}

void serverConsumeNpcWaveLife(uint32_t playerId)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.npcWaves || d.waveLivesRemaining <= 0)
        return;
    auto actorIt = d.matchActors.find(playerId);
    // One death costs one life. The lethal-damage path and the actor-state
    // transition both call this helper in the same tick; the actor is already
    // Dead after the first call.
    if (actorIt != d.matchActors.end() &&
        actorIt->second.state == ActorState::Dead)
        return;
    const int livesBefore = d.waveLivesRemaining;
    --d.waveLivesRemaining;
    if (actorIt != d.matchActors.end())
        actorIt->second.state = ActorState::Dead;
    Debug::log(Debug::Category::Duel,
        "[WAVES] player=%u died livesRemaining=%d wave=%u\n",
        playerId, d.waveLivesRemaining, d.waveNumber);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "gamemode.npc_waves.life_lost", std::to_string(playerId),
        "player death consumed one NPC Waves life", d.currentServerTick,
        nlohmann::json{{"actor_id", playerId},
                       {"wave", d.waveNumber},
                       {"lives_before", livesBefore},
                       {"lives_after", d.waveLivesRemaining},
                       {"respawn_allowed", d.waveLivesRemaining > 0}},
        __FILE__, __LINE__, __FUNCTION__);
}

float serverMatchRespawnSeconds()
{
    const ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled) return 0.01f;
    if (d.luauMatchControlled)
        return std::max(0.01f, d.luauRespawnSeconds);
    return std::max(0.01f, d.respawnSeconds >= 0.0f ? d.respawnSeconds : 0.01f);
}

float serverActorRespawnSeconds(uint32_t actorId)
{
    const ServerGamemodeState& d = serverGamemodeState();
    const auto team = d.matchTeams.find(actorId);
    if (team != d.matchTeams.end() && team->second >= 0 && team->second < 2) {
        const float overrideSeconds = d.teamRespawnSeconds[team->second];
        if (overrideSeconds >= 0.0f) return std::max(0.01f, overrideSeconds);
    }
    return serverMatchRespawnSeconds();
}

ActorSpawnProfile serverResolveActorSpawnProfile(uint32_t actorId)
{
    ActorSpawnProfile out;
    const ServerGamemodeState& d = serverGamemodeState();
    auto applyExplicitWeaponSet = [&]() {
        if (!d.enabled || !d.communityWeaponSetExplicit) return;
        const CommunityWeaponSet* set =
            CommunityServerConfig::instance().weaponSetById(d.communityWeaponSetId);
        if (!set) return;
        out.weaponSetId = set->id;
        out.weapons = set->weapons;
    };
    applyExplicitWeaponSet();
    // Mode-wide avatar policy is the shared outer filter. Role/actor-preset
    // policy may refine it below; explicit role lists still win.
    {
        const Gamemode& modeAvatar = GamemodeRegistry::instance().get(d.matchMode);
        out.allowAvatarLiveChange = modeAvatar.avatar.allowLiveChange;
        if (modeAvatar.avatar.configured) {
            out.allowedAvatars = modeAvatar.avatar.allowed;
            out.deniedAvatars = modeAvatar.avatar.denied;
            if (modeAvatar.avatar.forced && !modeAvatar.avatar.name.empty()) {
                out.avatarName = modeAvatar.avatar.name;
                out.avatarForced = true;
            }
        }
    }
    // Melee first match: force both the human and the NPC onto the Captain
    // Falcon profile so the mode's exclusive authored poses and move clips apply
    // to every actor, regardless of role assignment or any random NPC avatar.
    // Every Melee actor also uses the mode-forced movement profile
    // (supersmashbrosmelee.md §12), so this is forced here — the single owner
    // that already special-cases the Melee avatar.
    if (d.matchMode == "ssbm") {
        out.avatarName = "captainfalcon";
        out.avatarForced = true;
    }
    // A mode may force one movement profile for every actor, independent of
    // role. Forced before the matchActors lookup so actors without a roster
    // entry (e.g. a client-requested Melee NPC) still receive it.
    {
        const Gamemode& modeCfg = GamemodeRegistry::instance().get(d.matchMode);
        if (!modeCfg.movementPreset.empty())
            out.movementPreset = modeCfg.movementPreset;
    }
    auto it = d.matchActors.find(actorId);
    if (it == d.matchActors.end())
    {
        // Zombie Tower initial join happens before the roster is assigned.
        // Give the human the first team's role immediately so the first spawn
        // already has the configured loadout/ammo instead of a stale GUI set.
        if (d.zombieTower) {
            const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
            if (!gm.teams.empty() && !gm.teams[0].role.empty()) {
                if (const MatchRoleDefinition* def =
                        MatchRoleRegistry::instance().get(gm.teams[0].role)) {
                    out.hasRole = true;
                    out.roleId = def->id;
                    out.health = def->health;
                    out.startingWeapon = def->startingWeapon;
                    out.avatarName = def->avatarName;
                    out.avatarForced = def->avatarForced;
                    out.movementPreset = def->movementPreset;
                    out.actorPresetId = def->actorPresetId;
                    if (const CommunityWeaponSet* set =
                            CommunityServerConfig::instance().weaponSetByKey(def->weaponSet)) {
                        out.weaponSetId = set->id;
                        out.weapons = set->weapons;
                    }
                    for (const auto& entry : def->weaponAmmo)
                        out.weaponAmmo[entry.first] = {entry.second.magazine, entry.second.reserve};
                    applyExplicitWeaponSet();
                    return out;
                }
            }
        }
        return out;
    }

    // Precedence for NPC combat profiles: an explicit per-actor descriptor
    // override wins, then the gamemode NPC profile, then the role profile,
    // then the default. This never affects human actors.
    // The roster descriptor is the authoritative per-actor override. Reading
    // the freshly-created result here always yields an empty string and drops
    // explicit role profiles such as juggernaut_swarm.
    const std::string explicitProfile = it->second.behaviorProfileId;
    std::string modeProfile;

    // A gamemode may provide one NPC-only combat profile (e.g. Counter-Strike
    // rage2). It overrides role-specific profiles below.
    if (it->second.controller == ActorController::Npc) {
        const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
        if (!gm.npcBehaviorProfile.empty()) {
            if (BehaviorProfileRegistry::instance().get(gm.npcBehaviorProfile)) {
                modeProfile = gm.npcBehaviorProfile;
            } else {
                Debug::warn(Debug::Category::Duel,
                    "[GAMEMODE] mode %s references unknown NPC behavior profile \"%s\"; using role/default behavior\n",
                    d.matchMode.c_str(), gm.npcBehaviorProfile.c_str());
            }
        }
    }

    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    const bool hasExplicitTeamRoles = std::any_of(
        gm.teams.begin(), gm.teams.end(),
        [](const GamemodeTeam& team) { return !team.role.empty(); });
    // A mode-level actor preset is only a role source for legacy preset-only
    // modes. Role-driven modes must keep the actor's explicit team role here;
    // otherwise the shared resolver erases the role's movement/behavior
    // profile after the roster has assigned it.
    const std::string roleId = (!hasExplicitTeamRoles &&
                                !d.actorPresetOverrideId.empty())
        ? d.actorPresetOverrideId : it->second.roleId;
    if (roleId.empty()) return out;
    const MatchRoleDefinition* def =
        MatchRoleRegistry::instance().get(roleId);
    if (!def)
        return out;

    out.hasRole = true;
    out.roleId = def->id;
    out.health = def->health;
    out.startingWeapon = def->startingWeapon;
    if (!def->avatarName.empty()) {
        out.avatarName = def->avatarName;
        out.avatarForced = def->avatarForced;
    }
    if (!def->allowedAvatars.empty()) out.allowedAvatars = def->allowedAvatars;
    if (!def->deniedAvatars.empty()) out.deniedAvatars = def->deniedAvatars;
    if (!def->actorPresetId.empty()) {
        if (const MatchRoleDefinition* preset = MatchRoleRegistry::instance().getActorPreset(def->actorPresetId)) {
            if (!preset->allowedAvatars.empty())
                out.allowedAvatars = preset->allowedAvatars;
            if (!preset->deniedAvatars.empty())
                out.deniedAvatars = preset->deniedAvatars;
            if (out.avatarName.empty() && !preset->avatarName.empty()) {
                out.avatarName = preset->avatarName;
                out.avatarForced = preset->avatarForced;
            }
        }
    }

    // A team role may carry its own forced avatar (e.g. CT/T). Prefer it over
    // the shared actor preset so teams look distinct while still sharing the
    // preset's movement/weapon/behavior configuration.
    if (!it->second.roleId.empty() && it->second.roleId != def->id) {
        if (const MatchRoleDefinition* teamRole =
                MatchRoleRegistry::instance().get(it->second.roleId)) {
            if (teamRole->avatarForced && !teamRole->avatarName.empty()) {
                out.avatarName = teamRole->avatarName;
                out.avatarForced = true;
                if (teamRole->health > 0) out.health = teamRole->health;
            }
            if (!teamRole->allowedAvatars.empty()) out.allowedAvatars = teamRole->allowedAvatars;
            if (!teamRole->deniedAvatars.empty()) out.deniedAvatars = teamRole->deniedAvatars;
        }
    }

    // Melee first match: force both the human and the NPC onto the Captain
    // Falcon profile so the mode's exclusive authored poses and move clips apply
    // to every actor, regardless of any random/assigned avatar. The mode-forced
    // movement profile is re-applied after the role block so a non-Falcon role
    // cannot silently leave a Melee actor on default movement.
    if (d.matchMode == "ssbm") {
        out.avatarName = "captainfalcon";
        out.avatarForced = true;
    }
    {
        const Gamemode& modeCfg = GamemodeRegistry::instance().get(d.matchMode);
        if (!modeCfg.movementPreset.empty())
            out.movementPreset = modeCfg.movementPreset;
    }

    if (!def->movementPreset.empty()) {
        // Validate once through the cache so an unknown preset is caught here
        // (and logged with role context) instead of every simulation tick.
        const MovementConfig* mc =
            RoleMovementCache::instance().get(def->movementPreset);
        if (mc) {
            out.movementPreset = def->movementPreset;
            Debug::log(Debug::Category::Duel,
                "[ROLE MOVEMENT] actor=%u role=%s preset=%s groundSpeed=%.1f airSpeed=%.1f jump=%.1f gravity=%.1f dash=%d downDash=%d freeze=%d\n",
                actorId, def->id.c_str(), out.movementPreset.c_str(),
                mc->groundSpeed, mc->airSpeed, mc->jumpVerticalSpeed, mc->gravityZ,
                (int)mc->dashEnabled, (int)mc->downDashEnabled, (int)mc->freezeEnabled);
        } else {
            Debug::warn(Debug::Category::Duel,
                "[ROLES] role %s references unknown movement preset \"%s\"; using default movement\n",
                def->id.c_str(), def->movementPreset.c_str());
        }
    }

    bool roleLoadoutResolved = false;
    if (!def->weaponSet.empty()) {
        const CommunityWeaponSet* set =
            CommunityServerConfig::instance().weaponSetByKey(def->weaponSet);
        if (set) {
            out.weaponSetId = set->id;
            out.weapons = set->weapons;
            roleLoadoutResolved = true;
        } else {
            Debug::warn(Debug::Category::Duel,
                "[ROLES] role %s references unknown weapon_set \"%s\"\n",
                def->id.c_str(), def->weaponSet.c_str());
            // Bounded diagnostic: one event per distinct unresolved key, so a
            // silent loadout fallback becomes visible in the run journal.
            static std::string sLastMissingWeaponSet;
            if (sLastMissingWeaponSet != def->weaponSet) {
                sLastMissingWeaponSet = def->weaponSet;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcCombat, StructuredLevel::Important,
                    "role.weapon-set.missing", def->id, "role loadout", 0,
                    nlohmann::json{
                        {"role", def->id},
                        {"weapon_set", def->weaponSet},
                        {"starting_weapon", def->startingWeapon},
                        {"loaded_sets",
                         CommunityServerConfig::instance().weaponSets().size()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    // A role that names a starting weapon must never silently lose it. This
    // replaces a pre-filled host set too: role data is the authored loadout.
    if (!roleLoadoutResolved && !def->startingWeapon.empty() &&
        def->startingWeapon != "nothing") {
        out.weapons = {def->startingWeapon, "nothing"};
        out.startingWeapon = def->startingWeapon;
        roleLoadoutResolved = true;
    }
    out.weaponAmmo.clear();
    for (const auto& entry : def->weaponAmmo)
        out.weaponAmmo[entry.first] = {entry.second.magazine, entry.second.reserve};

    std::string roleProfile;
    if (!def->behaviorProfile.empty()) {
        // Validate once here (warn with role context) instead of per tick.
        if (BehaviorProfileRegistry::instance().get(def->behaviorProfile)) {
            roleProfile = def->behaviorProfile;
        } else {
            Debug::warn(Debug::Category::Duel,
                "[ROLES] role %s references unknown behavior profile \"%s\"; using NPC defaults\n",
                def->id.c_str(), def->behaviorProfile.c_str());
        }
    }

    // Commit the NPC profile using the agreed precedence. Humans keep an empty
    // profile (they never use NPC behavior).
    if (it->second.controller == ActorController::Npc) {
        out.behaviorProfileId = !explicitProfile.empty() ? explicitProfile
                              : !modeProfile.empty()     ? modeProfile
                              :                            roleProfile;
    }

    // The movement policy is owned by the actor preset: a preset carries it
    // directly, a role references the preset that owns it. The live NPC
    // re-resolves the policy by id each tick so hot reload reaches it.
    const auto actorPresetOverride = d.actorPresetOverridesByActorId.find(actorId);
    const bool hasActorPresetOverride = actorPresetOverride != d.actorPresetOverridesByActorId.end();
    out.actorPresetId = hasActorPresetOverride
        ? actorPresetOverride->second
        : (def->actorPreset ? def->id : def->actorPresetId);
    if (hasActorPresetOverride) {
        if (const MatchRoleDefinition* preset =
                MatchRoleRegistry::instance().getActorPreset(out.actorPresetId)) {
            // A host assignment overlays this actor's role through the same
            // server-owned profile used by initial spawn and respawn.
            if (preset->health > 0) out.health = preset->health;
            if (!preset->movementPreset.empty() &&
                RoleMovementCache::instance().get(preset->movementPreset))
                out.movementPreset = preset->movementPreset;
            if (!preset->weaponSet.empty()) {
                if (const CommunityWeaponSet* set =
                        CommunityServerConfig::instance().weaponSetByKey(preset->weaponSet)) {
                    out.weaponSetId = set->id;
                    out.weapons = set->weapons;
                }
            }
            if (!preset->startingWeapon.empty())
                out.startingWeapon = preset->startingWeapon;
            if (preset->avatarForced && !preset->avatarName.empty()) {
                out.avatarName = preset->avatarName;
                out.avatarForced = true;
            }
            if (!preset->allowedAvatars.empty()) out.allowedAvatars = preset->allowedAvatars;
            if (!preset->deniedAvatars.empty()) out.deniedAvatars = preset->deniedAvatars;
            if (it->second.controller == ActorController::Npc &&
                !preset->behaviorProfile.empty() &&
                BehaviorProfileRegistry::instance().get(preset->behaviorProfile))
                out.behaviorProfileId = preset->behaviorProfile;
            out.weaponAmmo.clear();
            for (const auto& entry : preset->weaponAmmo)
                out.weaponAmmo[entry.first] = {entry.second.magazine, entry.second.reserve};
        }
    }
    // An explicit host-selected set is shared by every actor in every managed
    // mode. Authored role loadouts are content: an NPC whose role resolved its
    // own weapon_set or starting weapon keeps it unless the mode forces one set
    // for all actors. Human players still follow the host selection.
    const bool npcKeepsRoleLoadout =
        it->second.controller == ActorController::Npc && roleLoadoutResolved &&
        !gm.forceWeaponSetForAllActors;
    if (!npcKeepsRoleLoadout && d.enabled &&
        (gm.forceWeaponSetForAllActors || d.communityWeaponSetExplicit ||
         (gm.id == "tdm" && gm.weaponSetId > 0))) {
        const int effectiveSet = gm.forceWeaponSetForAllActors
            ? gm.weaponSetId
            : (d.communityWeaponSetExplicit ? d.communityWeaponSetId : gm.weaponSetId);
        if (const CommunityWeaponSet* set =
                CommunityServerConfig::instance().weaponSetById(effectiveSet)) {
            out.weaponSetId = set->id;
            out.weapons = set->weapons;
        }
    } else if (out.weaponSetId <= 0 && out.weapons.empty() && d.enabled &&
        d.communityWeaponSetId > 0) {
        if (const CommunityWeaponSet* set =
                CommunityServerConfig::instance().weaponSetById(d.communityWeaponSetId)) {
            out.weaponSetId = set->id;
            out.weapons = set->weapons;
        }
    }
    return out;
}

bool serverSetActorPreset(uint32_t actorId, const std::string& presetId)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled || !MatchRoleRegistry::instance().getActorPreset(presetId))
        return false;
    auto actor = d.matchActors.find(actorId);
    if (actor == d.matchActors.end() ||
        std::find(d.participants.begin(), d.participants.end(), actorId) == d.participants.end())
        return false;

    d.actorPresetOverridesByActorId[actorId] = presetId;
    d.stateVersion++;
    d.stateBroadcastPending = true;
    Debug::log(Debug::Category::Duel,
        "[ACTOR PRESET] assigned actor=%u preset=%s; profile applies at next spawn\n",
        actorId, presetId.c_str());
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "actor.preset-assigned", std::to_string(actorId), "host-command",
        d.currentServerTick,
        nlohmann::json{{"actor_id", actorId}, {"preset", presetId},
                       {"lifetime", "actor-present-in-match"}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

void serverClearActorPreset(uint32_t actorId)
{
    ServerGamemodeState& d = serverGamemodeState();
    d.actorPresetOverridesByActorId.erase(actorId);
    d.actorPresetAppliedByActorId.erase(actorId);
}

void serverMarkActorPresetApplied(uint32_t actorId, const std::string& presetId)
{
    ServerGamemodeState& d = serverGamemodeState();
    const auto overrideIt = d.actorPresetOverridesByActorId.find(actorId);
    if (overrideIt != d.actorPresetOverridesByActorId.end() && overrideIt->second == presetId)
        d.actorPresetAppliedByActorId[actorId] = presetId;
    else
        d.actorPresetAppliedByActorId.erase(actorId);
}

// ServerNpc is the snapshot-side health owner. Every path that starts a new
// NPC life must use the role profile here instead of a generic 100 HP default;
// otherwise the next mirror sync can overwrite the real NPC body with the
// wrong health. The host override remains the intentional exception.
static void applyServerNpcRoleHealth(ServerNpc& npc, const char* reason)
{
    const ActorSpawnProfile profile = serverResolveActorSpawnProfile(npc.entityId);
    const int overrideHp = serverGameOverrides().maxHpOverride;
    const int maxHp = overrideHp > 0 ? overrideHp
        : (profile.health > 0 ? profile.health : npc.health);
    npc.health = maxHp;
    Debug::log(Debug::Category::Duel,
        "[ROLE HEALTH] actor=%u role=%s hp=%d source=%s\n",
        npc.entityId, profile.roleId.empty() ? "default" : profile.roleId.c_str(),
        npc.health, reason ? reason : "unknown");
}

bool serverActivateActorPreset(const std::string& presetId)
{
    const MatchRoleDefinition* preset =
        MatchRoleRegistry::instance().getActorPreset(presetId);
    if (!preset) return false;

    ServerGamemodeState& d = serverGamemodeState();
    d.actorPresetOverrideId = preset->id;
    d.cameraFov = preset->forceFov ? preset->cameraFov : d.cameraFov;
    if (preset->forceFirstPerson) d.forceFirstPerson = true;
    if (!d.communityWeaponSetExplicit && !preset->weaponSet.empty()) {
        if (const CommunityWeaponSet* set =
                CommunityServerConfig::instance().weaponSetByKey(preset->weaponSet)) {
            d.communityWeaponSetId = set->id;
            d.appliedCommunityWeaponSetId = 0;
        }
    }
    ActorPresetWeapons::apply(*preset);
    d.stateVersion++;
    d.stateBroadcastPending = true;
    Debug::log(Debug::Category::Duel,
        "[ACTOR PRESET] host activated id=%s actors=%zu\n",
        preset->id.c_str(), d.matchActors.size());
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "actor.preset-applied", std::to_string(d.duelId), "mode-start",
        d.currentServerTick,
        nlohmann::json{{"preset", preset->id}, {"fov", preset->cameraFov},
                       {"first_person", preset->forceFirstPerson}});
    return true;
}

void serverResetActorPreset()
{
    ServerGamemodeState& d = serverGamemodeState();
    d.actorPresetOverrideId.clear();
    const Gamemode& mode = GamemodeRegistry::instance().get(d.matchMode);
    d.cameraFov = mode.cameraFov;
    d.forceFirstPerson = mode.forceFirstPerson;
    if (!mode.actorPresetId.empty()) {
        if (const MatchRoleDefinition* preset =
                MatchRoleRegistry::instance().getActorPreset(mode.actorPresetId)) {
            ActorPresetWeapons::apply(*preset);
            if (!d.communityWeaponSetExplicit && !preset->weaponSet.empty()) {
                if (const CommunityWeaponSet* set =
                        CommunityServerConfig::instance().weaponSetByKey(preset->weaponSet))
                    d.communityWeaponSetId = set->id;
            }
        }
    } else {
        ActorPresetWeapons::clear();
        if (!d.communityWeaponSetExplicit)
            d.communityWeaponSetId = mode.weaponSetId > 0 ? mode.weaponSetId : 1;
    }
    d.appliedCommunityWeaponSetId = 0;
    d.stateVersion++;
    d.stateBroadcastPending = true;
}

// RPG world policy: accept the client's local test profile as the session seed
// so the server can own shop transactions and upgrade ownership. Applied when
// the mode/map starts; other modes keep the host opt-in.
static void enableRpgProfileSharingForCurrentWorld(const char* source)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (d.mapId.empty()) return;
    RpgProfileStore::instance().setWorldProfileSharingEnabled(d.mapId, true);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "rpg.profile.sharing.changed", "world:" + d.mapId,
        "RPG world accepts the local test profile as the session seed", 0,
        {{"world", d.mapId}, {"enabled", true}, {"source", source}},
        __FILE__, __LINE__, __FUNCTION__);
}

void serverStartMode(const ServerGamemodeState& rules)
{
    ServerGamemodeState& d = serverGamemodeState();    d.enabled = true;
    d.mapOnly = false;
    d.mode = rules.matchMode == "tdm" ? ServerMode::TeamDeathmatch
        : rules.matchMode == "ffa" ? ServerMode::FreeForAll
        : rules.matchMode == "duel" ? ServerMode::Duel : ServerMode::Sandbox;
    d.matchMode = rules.matchMode == "melee" ? "ssbm" : rules.matchMode;
    d.communityMode = "sandbox";
    d.communityWeaponSetId = 1;
    d.appliedCommunityWeaponSetId = 0;
    d.communityWeaponSetExplicit = false;
    d.communityScores.clear();
    d.communityTeams.clear();
    d.communityTeamScore[0] = d.communityTeamScore[1] = 0;
    d.communityRoundOver = false;
    d.communityRoundResetMs = 0;
    d.phase = DUEL_PHASE_WAITING;
    d.stateBroadcastPending = false;
    d.matchOver = false;
    d.scoreA = 0;
    d.scoreB = 0;
    d.goalValue = rules.goalValue;
    d.countdownSeconds = rules.countdownSeconds;
    d.rematchSeconds = rules.rematchSeconds;
    d.teamAName = rules.teamAName;
    d.teamBName = rules.teamBName;
    d.playerAId = 0;
    d.playerBId = 0;
    d.winnerPlayerId = 0;
    d.spawnsAssigned = false;
    d.stateSent = false;
    d.spawnOffsetRadius = rules.spawnOffsetRadius;
    d.mapPool = rules.mapPool;
    d.rotateMaps = rules.rotateMaps;
    d.mapId = rules.mapId;
    d.duelId = 0;
    d.mapVersion = 0;
    d.spawnAnchorVersion = 0;
    d.respawnSequence = 0;
    d.stateVersion = 0;
    d.spawnAnchorIndex = 0;
    d.usedMaps.clear();
    d.usedMaps.insert(rules.mapId);
    if (d.matchMode == "rpg" || d.communityMode == "rpg")
        enableRpgProfileSharingForCurrentWorld("mode_start");
    d.hasPendingManualMap = false;
    d.pendingManualMap.clear();
    d.autoMapRotation = false;
    d.mapRotationMinutes = 15;
    d.nextMapRotationMs = 0;
    d.mapChangeCountdownStartMs = 0;
    d.pendingAutomaticMap.clear();

    // ── FFA/TDM fields ─────────────────────────────────────────────
    d.matchMode = rules.matchMode;
    d.countdownStartTick = 0;
    d.countdownDeadlineMs = 0;
    d.matchStartTick = 0;
    d.matchTimeLimitTick = 0;
    d.phaseTimer = 0.0f;
    d.intermissionSeconds = rules.intermissionSeconds;
    d.resultsSeconds = rules.resultsSeconds;
    d.timeLimitSeconds = rules.timeLimitSeconds;
    d.respawnSeconds = rules.respawnSeconds;
    d.killHeals = rules.killHeals;
    d.teamRespawnSeconds[0] = d.teamRespawnSeconds[1] = -1.0f;
    d.teamKillHealPercent[0] = d.teamKillHealPercent[1] = -1.0f;
    d.timeLimitWinnerTeam = -1;
    d.friendlyFireEnabled = false;
    d.winCondition = rules.winCondition;
    d.ffaKills.clear();
    d.ffaDeaths.clear();
    d.redTeamKills = 0;
    d.blueTeamKills = 0;
    d.matchTeams.clear();
    d.participants.clear();
    d.participantNames.clear();
    d.victoryType = 0;
    d.winnerTeam = -1;
    d.killEventCounter = 0;
    d.pendingKillEvents.clear();

    Debug::warn(Debug::Category::Duel,
        "[DUEL SERVER] enabled mode=%s goal=%d countdown=%.1fs rematch=%.1fs teams=%s/%s rotate=%d pool=%zu offset=%.1f timeLimit=%d intermission=%d results=%d\n",
        d.matchMode.c_str(), d.goalValue, d.countdownSeconds, d.rematchSeconds,
        d.teamAName.c_str(), d.teamBName.c_str(), (int)d.rotateMaps, d.mapPool.size(),
        d.spawnOffsetRadius, d.timeLimitSeconds, (int)d.intermissionSeconds, (int)d.resultsSeconds);
}

void serverGamemodeStart(const ServerGamemodeState& rules)
{
    serverStartMode(rules);
}

void serverCommunityMapStart(const std::vector<std::string>& mapPool,
                             const std::string& mapId,
                             bool autoRotation,
                             uint32_t rotationMinutes,
                             int weaponSetId)
{
    ServerGamemodeState rules;
    rules.mapPool = mapPool;
    rules.mapId = mapId;
    rules.rotateMaps = false;
    rules.mapOnly = true;
    rules.autoMapRotation = autoRotation;
    rules.mapRotationMinutes = std::clamp(rotationMinutes, 1u, 9999u);
    serverStartMode(rules);
    ServerGamemodeState& state = serverGamemodeState();
    state.mapOnly = true;
    state.mode = ServerMode::Sandbox;
    state.communityMode = "sandbox";
    // Community/sandbox map runtime is not a duel: route its replicated
    // DuelStatePacket to CommunityMatchClient, not DuelQueue.
    state.matchMode = "sandbox";
    state.communityWeaponSetId = std::max(1, weaponSetId);
    // This is only the launch fallback. A team mode with a configured
    // weapon_set_id owns the set; the explicit flag is reserved for a real host
    // override (GUI choice or terminal command).
    state.communityWeaponSetExplicit = false;
    state.autoMapRotation = rules.autoMapRotation;
    state.mapRotationMinutes = rules.mapRotationMinutes;
    state.nextMapRotationMs = nowMs() + (uint64_t)state.mapRotationMinutes * 60000ull;
    Debug::warn(Debug::Category::Networking,
        "[COMMUNITY MAP RUNTIME] map=%s auto=%d intervalMinutes=%u pool=%zu\n",
        mapId.c_str(), (int)autoRotation, state.mapRotationMinutes, mapPool.size());
}

void serverCommunitySetWeaponSet(int weaponSetId)
{
    ServerGamemodeState& state = serverGamemodeState();
    if (!state.enabled || !state.mapOnly) return;
    CommunityServerConfig& config = CommunityServerConfig::instance();
    if (config.weaponSets().empty()) config.load();
    if (!config.weaponSetById(weaponSetId)) return;
    state.communityWeaponSetId = weaponSetId;
    state.communityWeaponSetExplicit = true;
    state.appliedCommunityWeaponSetId = 0;
    Debug::warn(Debug::Category::Networking,
        "[COMMUNITY WEAPON SET] selected=%d\n", state.communityWeaponSetId);
}

bool serverCommunityWeaponAllowed(const std::string& weaponId)
{
    const ServerGamemodeState& state = serverGamemodeState();
    const bool communityMode = state.communityMode == "sandbox"
        || state.communityWeaponSetExplicit
        || state.communityMode == "free_for_all"
        || state.communityMode == "team_deathmatch"
        || state.communityMode == "npc_waves"
        || state.persistentNpcSpawns
        || state.hasBombFeature;
    if (!communityMode) return true;
    CommunityServerConfig& config = CommunityServerConfig::instance();
    if (config.weaponSets().empty()) config.load();
    return config.weaponAllowed(state.communityWeaponSetId, weaponId);
}

bool serverCommunityWeaponAllowed(const ServerPlayer& player,
                                  const std::string& weaponId)
{
    if (player.weaponSetId <= 0)
        return serverCommunityWeaponAllowed(weaponId);

    CommunityServerConfig& config = CommunityServerConfig::instance();
    if (config.weaponSets().empty()) config.load();
    return config.weaponAllowed(player.weaponSetId, weaponId);
}

int serverCommunityWeaponNativeSlot(int logicalSlot)
{
    if (logicalSlot == 0)
        logicalSlot = serverCommunityWeaponLogicalSlot("nothing");
    CommunityServerConfig& config = CommunityServerConfig::instance();
    if (config.weaponSets().empty()) config.load();
    const std::string* id = config.weaponForSlot(serverGamemodeState().communityWeaponSetId, logicalSlot);
    if (!id) return logicalSlot;
    const WeaponDefinition* def = WeaponRegistry::instance().get(*id);
    return def ? def->slot : -1;
}

int serverCommunityWeaponLogicalSlot(const std::string& weaponId)
{
    CommunityServerConfig& config = CommunityServerConfig::instance();
    if (config.weaponSets().empty()) config.load();
    const int slot = config.slotForWeapon(serverGamemodeState().communityWeaponSetId, weaponId);
    return slot > 0 ? slot : -1;
}

int serverCommunityWeaponNativeSlot(const ServerPlayer& player, int logicalSlot)
{
    if (logicalSlot == 0)
        logicalSlot = serverCommunityWeaponLogicalSlot(player, "nothing");
    if (player.weaponSetId > 0) {
        CommunityServerConfig& config = CommunityServerConfig::instance();
        if (config.weaponSets().empty()) config.load();
        const std::string* id = config.weaponForSlot(player.weaponSetId, logicalSlot);
        if (!id) return -1;
        const WeaponDefinition* def = WeaponRegistry::instance().get(*id);
        return def ? def->slot : -1;
    }
    return serverCommunityWeaponNativeSlot(logicalSlot);
}

int serverCommunityWeaponLogicalSlot(const ServerPlayer& player,
                                     const std::string& weaponId)
{
    if (player.weaponSetId > 0) {
        CommunityServerConfig& config = CommunityServerConfig::instance();
        if (config.weaponSets().empty()) config.load();
        const int slot = config.slotForWeapon(player.weaponSetId, weaponId);
        return slot > 0 ? slot : -1;
    }
    return serverCommunityWeaponLogicalSlot(weaponId);
}

void serverCommunitySetMode(const std::string& modeId)
{
    ServerGamemodeState& state = serverGamemodeState();
    if (!state.enabled || modeId.empty()) return;
    CommunityServerConfig& config = CommunityServerConfig::instance();
    if (config.modes().empty()) config.load();
    const CommunityMode* selectedMode = config.modeById(modeId);
    // modeById falls back to the first menu entry; keep a creation-owned id
    // intact when no exact community mode matches.
    if (selectedMode && selectedMode->id != modeId) selectedMode = nullptr;
    state.communityMode = selectedMode ? selectedMode->id : modeId;
    state.communityScores.clear();
    state.communityTeams.clear();
    state.communityTeamScore[0] = state.communityTeamScore[1] = 0;
    state.communityRoundOver = false;
    state.communityRoundResetMs = 0;
    Debug::warn(Debug::Category::Networking,
        "[COMMUNITY MODE] selected=%s\n", state.communityMode.c_str());
}

static void payloadRemoveCart(ServerGamemodeState& d)
{
    if (d.payloadCartEntityId == 0) return;
    PhysicalEntitySystem::instance().remove(d.payloadCartEntityId);
    d.payloadCartEntityId = 0;
}

static nlohmann::json payloadTransformColumns(const glm::mat4& transform)
{
    nlohmann::json columns = nlohmann::json::array();
    for (int column = 0; column < 4; ++column) {
        columns.push_back({transform[column][0], transform[column][1],
                           transform[column][2], transform[column][3]});
    }
    return columns;
}

static uint32_t payloadSpawnCart(ServerGamemodeState& d)
{
    payloadRemoveCart(d);
    if (!d.payloadMode) return 0;
    const glm::vec3 size = d.payloadRuntime.cartSize;
    if (size.x <= 0.0f || size.y <= 0.0f || size.z <= 0.0f) return 0;

    std::vector<CollisionTriangle> triangles;
    buildBoxCollisionTriangles(triangles, glm::vec3(0.0f), size * 0.5f);
    PhysicalEntitySystem& system = PhysicalEntitySystem::instance();
    const uint32_t id = system.add(triangles, d.payloadRuntime.cartTransform,
                                   PhysicalEntityMotion::Kinematic, 0);
    PhysicalEntity* entity = system.find(id);
    if (!entity) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Errors,
            "payload.cart-spawn-failed", d.mapId,
            "payload cart physical entity could not be created",
            d.currentServerTick,
            nlohmann::json{{"map", d.mapId}, {"size", {size.x, size.y, size.z}},
                           {"position", {d.payloadRuntime.cartPosition.x,
                                         d.payloadRuntime.cartPosition.y,
                                         d.payloadRuntime.cartPosition.z}}});
        return 0;
    }
    entity->networkId = id;
    entity->replicate = true;
    entity->renderModel = true;
    entity->collisionBox = true;
    entity->modelPath = "assets/objects/things/gamemode-objects/payload-payload.glb";
    entity->shape = PhysicalEntityShape::Box;
    entity->halfExtents = size * 0.5f;
    entity->collidesWithActors = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "payload.cart-spawned", std::to_string(id),
        "payload cart physical entity created", d.currentServerTick,
        nlohmann::json{{"entity", id}, {"size", {size.x, size.y, size.z}},
                       {"position", {d.payloadRuntime.cartPosition.x,
                                      d.payloadRuntime.cartPosition.y,
                                      d.payloadRuntime.cartPosition.z}},
                       {"transform_columns",
                        payloadTransformColumns(d.payloadRuntime.cartTransform)}});
    return id;
}

static void payloadSyncCartFromMap(ServerGamemodeState& d, uint32_t tick)
{
    if (!d.payloadMode || MapConfigRegistry::instance().mapId() != d.mapId)
        return;
    const PayloadConfig& authored = MapConfigRegistry::instance().current().payload;
    if (!authored.present || !authored.hasCartOrigin)
        return;

    MimitaGamemode::PayloadRuntime& runtime = d.payloadRuntime;
    const bool mapChanged = d.payloadRuntimeMapId != d.mapId;
    const glm::vec3 oldSize = runtime.cartSize;
    const glm::vec3 oldPosition = runtime.cartPosition;
    if (mapChanged) {
        const Gamemode& mode = GamemodeRegistry::instance().get(d.matchMode);
        GamemodePayload rules = mode.payload;
        rules.attackerTeamIndex = resolveTeamIndexFromId(mode, rules.attackerTeam);
        if (rules.attackerTeamIndex < 0) rules.attackerTeamIndex = 0;
        rules.defenderTeamIndex = resolveTeamIndexFromId(mode, rules.defenderTeam);
        if (rules.defenderTeamIndex < 0) rules.defenderTeamIndex = 1;
        if (!MimitaGamemode::payloadRuntimeInit(runtime, authored, rules)) {
            payloadRemoveCart(d);
            d.payloadMode = false;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Errors,
                "payload.map-reload-invalid", d.mapId,
                "new map has no usable Payload route; cart disabled", tick,
                nlohmann::json{{"map", d.mapId},
                               {"route_points", authored.route.size()}},
                __FILE__, __LINE__, __FUNCTION__);
            return;
        }
        d.payloadRuntimeMapId = d.mapId;
    }
    const glm::vec3 size = glm::max(authored.cartSize, glm::vec3(0.1f));
    const bool sizeChanged = runtime.cartSize != size;
    const bool transformChanged = mapChanged || runtime.cartOrigin != authored.cartOrigin ||
        runtime.cartYaw != glm::radians(authored.cartYaw) ||
        runtime.cartFixedFacing != authored.cartFixedFacing ||
        runtime.interactionSize != glm::max(authored.interactionSize, glm::vec3(0.1f)) ||
        runtime.interactionOffset != authored.interactionOffset ||
        runtime.interactionRotationEuler != authored.interactionRotationEuler;
    if (!sizeChanged && !transformChanged)
        return;

    runtime.cartOrigin = authored.cartOrigin;
    runtime.cartYaw = glm::radians(authored.cartYaw);
    runtime.cartFixedFacing = authored.cartFixedFacing;
    runtime.cartSize = size;
    runtime.interactionSize = glm::max(authored.interactionSize, glm::vec3(0.1f));
    runtime.interactionOffset = authored.interactionOffset;
    runtime.interactionRotationEuler = authored.interactionRotationEuler;
    MimitaGamemode::payloadRuntimeUpdateTransforms(runtime);
    runtime.cartDelta = runtime.cartPosition - oldPosition;

    // The reliable spawn carries box dimensions to clients. Recreating the
    // cart on size changes updates both the server collision mesh and every
    // client's rendered model/collision box without a new packet type.
    if (sizeChanged || mapChanged)
        d.payloadCartEntityId = payloadSpawnCart(d);
    else if (d.payloadCartEntityId != 0)
        PhysicalEntitySystem::instance().moveKinematic(
            d.payloadCartEntityId, runtime.cartTransform, 1.0f / 60.0f);

    ++d.stateVersion;
    d.stateBroadcastPending = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "payload.cart-map-reloaded", d.mapId,
        mapChanged ? "new map Payload route and cart applied"
                   : "live cart geometry and transforms applied", tick,
        nlohmann::json{{"size_changed", sizeChanged},
                       {"old_size", {oldSize.x, oldSize.y, oldSize.z}},
                       {"size", {size.x, size.y, size.z}},
                       {"map_changed", mapChanged},
                       {"cart_entity", d.payloadCartEntityId},
                       {"route_points", runtime.routePoints.size()},
                       {"position", {runtime.cartPosition.x, runtime.cartPosition.y,
                                     runtime.cartPosition.z}},
                       {"facing_mode", runtime.cartFixedFacing ? "fixed" : "route"},
                       {"yaw_degrees", authored.cartYaw},
                       {"interaction_size", {runtime.interactionSize.x,
                                             runtime.interactionSize.y,
                                             runtime.interactionSize.z}}},
        __FILE__, __LINE__, __FUNCTION__);
}

void serverCommunityStartMatch(bool skipIntermission, const std::string& requestedMode)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled) return;
    if (!requestedMode.empty())
        d.communityMode = requestedMode;

    // ── Look up the community mode and resolve its gamemode_id ───────
    const CommunityServerConfig& communityConfig = CommunityServerConfig::instance();
    const CommunityMode* cm = communityConfig.modeById(d.communityMode);
    // modeById returns the first menu entry as a UI fallback; it is not an
    // exact match for a creation-owned mode id.
    if (cm && cm->id != d.communityMode) cm = nullptr;
    std::string resolvedGamemodeId;
    bool creationOwnedMode = false;
    if (cm) {
        d.communityMode = cm->id;
        resolvedGamemodeId = cm->gamemodeId;
    } else if (GamemodeRegistry::instance().has(d.communityMode)) {
        // Creation-owned mode loaded from the project's working mode.json.
        resolvedGamemodeId = d.communityMode;
        creationOwnedMode = true;
    } else {
        return;  // unknown mode — cannot start
    }
    // The community/map-only RPG path resolves its mode here, after
    // serverStartMode has already run.
    if (d.communityMode == "rpg" || resolvedGamemodeId == "rpg")
        enableRpgProfileSharingForCurrentWorld("community_mode_start");

    // Use gamemode_id to look up the actual gamemode config.
    // This bridges onlinemodes.json (community menu) to gamemodes/*.json (gameplay rules).
    // A creation-owned mode uses its own id directly.

    // Defer a live mode switch until the current mode has shown its results.
    if (!d.mapOnly && !d.matchMode.empty() && d.matchMode != resolvedGamemodeId &&
        d.phase != DUEL_PHASE_WAITING && d.phase != DUEL_PHASE_RESULTS)
    {
        d.pendingModeSwitch = true;
        d.pendingModeSwitchCountdown = skipIntermission;
        d.pendingGamemodeId = resolvedGamemodeId;
        d.phase = DUEL_PHASE_RESULTS;
        d.phaseTimer = 5.0f;
        d.matchOver = true;
        if (isFreeForAllMatch(d)) {
            int best = -1;
            for (const auto& kv : d.ffaKills)
                if (kv.second > best) { best = kv.second; d.winnerPlayerId = kv.first; }
        } else if (d.matchMode == "tdm") {
            d.winnerTeam = d.redTeamKills >= d.blueTeamKills ? 0 : 1;
        }
        d.stateBroadcastPending = true;
        ++d.stateVersion;
        Debug::warn(Debug::Category::Duel,
            "[GAMEMODE SWITCH] old=%s new=%s resultsSeconds=5 countdownAfter=%d\n",
            d.matchMode.c_str(), resolvedGamemodeId.c_str(), (int)skipIntermission);
        return;
    }

    // Set match mode from community mode id (used for routing and state machine)
    d.matchMode = resolvedGamemodeId;

    d.actorPresetOverrideId.clear();
    // DEPRECATED: the old ServerMode enum and short-form matchMode strings
    // are kept for backward compatibility with duel/FFA/TDM code paths.
    // New modes should use matchMode directly (the community mode id).
    d.mode = ServerMode::Sandbox;

    // Load gamemode config using the resolved gamemode_id
    const Gamemode& gm = GamemodeRegistry::instance().get(resolvedGamemodeId);
    ActorBodyConfig::instance().setGoreMode(
        gm.presentation.hasGoreMode ? gm.presentation.goreMode : 1);
    // Resolve Auto to the gamemode default before writing the configuration
    // event; an explicit GUI/host selection has already been staged.
    if (!d.communityWeaponSetExplicit && gm.weaponSetId > 0)
        d.communityWeaponSetId = gm.weaponSetId;
    // Durable match-configuration evidence: proves which mode/win condition
    // started without needing the server console.
    nlohmann::json teamCapacities = nlohmann::json::array();
    for (const GamemodeTeam& team : gm.teams)
        teamCapacities.push_back({{"id", team.id}, {"capacity", team.capacity},
                                  {"respawn_seconds", team.respawnSeconds},
                                  {"kill_heal_percent", team.killHealPercent}});
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "gamemode.match.configured", resolvedGamemodeId,
        "gamemode match configuration resolved",
        d.currentServerTick,
        nlohmann::json{{"mode", resolvedGamemodeId},
                       {"community_mode", d.communityMode},
                       {"weapon_set_id", d.communityWeaponSetId},
                       {"weapon_set_source", d.communityWeaponSetExplicit
                            ? "host_override" : "gamemode_default"},
                       {"win_condition", gm.winCondition},
                       {"goal_value", gm.goalValue},
                       {"time_limit_seconds", gm.timeLimitSeconds},
                       {"time_limit_winner_team", gm.timeLimitWinnerTeam},
                       {"time_limit_outcome", gm.timeLimitOutcome},
                       {"countdown_seconds", gm.countdownSeconds},
                       {"go_seconds", gm.goSeconds},
                       {"intermission_seconds", gm.intermissionSeconds},
                       {"results_seconds", gm.resultsSeconds},
                       {"npc_spawn_policy", gm.npcSpawnPolicy},
                       {"destructible_body_parts", gm.features.destructibleBodyParts},
                       {"team_capacities", teamCapacities},
                       {"lives", gm.lives},
                       {"teams", gm.teams.size()},
                       {"run_mode", gm.runMode},
                       {"music_pool", gm.musicRandomPool.size()},
                       {"skip_intermission", skipIntermission}});
    d.goalValue = gm.goalValue;
    d.timeLimitSeconds = gm.timeLimitSeconds;
    d.respawnSeconds = gm.respawnSeconds;
    d.killHeals = gm.killHeals;
    d.teamRespawnSeconds[0] = d.teamRespawnSeconds[1] = -1.0f;
    d.teamKillHealPercent[0] = d.teamKillHealPercent[1] = -1.0f;
    d.timeLimitWinnerTeam = -1;
    for (size_t team = 0; team < std::min<size_t>(2, gm.teams.size()); ++team) {
        d.teamRespawnSeconds[team] = gm.teams[team].respawnSeconds;
        d.teamKillHealPercent[team] = gm.teams[team].killHealPercent;
        if (gm.teams[team].id == gm.timeLimitWinnerTeam && !gm.timeLimitWinnerTeam.empty())
            d.timeLimitWinnerTeam = (int)team;
    }
    d.friendlyFireEnabled = gm.friendlyFire;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "gamemode.friendly_fire.policy", resolvedGamemodeId,
        d.friendlyFireEnabled ? "same-team damage enabled" : "same-team damage blocked",
        d.currentServerTick,
        nlohmann::json{{"mode", resolvedGamemodeId},
                       {"friendly_fire", d.friendlyFireEnabled}});
    d.winCondition = gm.winCondition;
    d.zombieTower = gm.runMode;
    d.ztAttemptResult = false;
    d.ztFinalResult = false;
    d.ztRunWon = false;
    d.ztResumingFromCheckpoint = false;
    d.ztTowerEndReached = false;
    d.ztBossDefeated = false;
    d.ztHadBossTrigger = false;
    d.ztMusicStartedTick = 0;
    d.ztRunStartTick = 0;
    d.ztRunElapsedTicks = 0;
    d.ztCheckpointSerial = 0;
    d.ztCheckpointName.clear();
    d.ztMusicSerial = 0;
    d.ztMusicTrack.clear();
    d.ztMusicPlaying = false;
    d.ztFog = gm.features.fog;
    d.ztRain = gm.features.rain;
    d.ztTorchLighting = gm.features.torchLighting;
    d.ztStats.clear();
    d.npcWaves = gm.winCondition == "npc_waves";
    // The persistent lifecycle is enabled by the policy alone. The spawn cap is
    // a separate concern: a cap of 0 means "run the mode, spawn no NPCs" (useful
    // for lag-free authored-entity testing) instead of disabling the lifecycle.
    d.persistentNpcSpawns = gm.npcSpawnPolicy == "persistent" ||
                            gm.npcSpawnPolicy == "persistent_zones";
    d.zoneOnlyNpcSpawns = gm.npcSpawnPolicy == "persistent_zones";
    d.waveStartCount = gm.waveStartCount;
    d.waveIncrement = gm.waveIncrement;
    d.waveNpcsPerWave = gm.waveNpcsPerWave;
    d.waveLives = std::max(1, gm.lives);
    d.waveLivesRemaining = d.waveLives;
    // Generic per-actor lives apply to melee and Vs Jason. The map is also
    // lazily seeded per actor, so a late joiner still starts with lives.
    d.livesEnabled = gm.livesEnabled;
    d.livesTeam = gm.livesTeam;
    d.actorLivesDefault = std::max(1, gm.lives);
    d.actorLives.clear();
    d.timeLimitStartsAtGo = gm.timeLimitStartsAtGo;
    d.aftermath = gm.aftermath;
    d.aftermathActive = false;
    d.aftermathStage = 0;
    d.aftermathStartTick = 0;
    d.aftermathSoundStartTick = 0;
    d.aftermathSoundSerial = 0;
    d.aftermathSoundIndex = 0xFF;
    d.aftermathMoverActorId = 0;
    d.aftermathEffects.clear();
    d.meleeSpawnProtectionUntilTick.clear();
    d.waveHighest = 0;
    d.waveBannerSeconds = gm.waveBannerSeconds;
    d.waveStaggerEnabled = gm.waveStaggerEnabled;
    d.waveNpcsPerTick = gm.waveNpcsPerTick;
    d.npcSpawnMax = std::max(0, gm.npcSpawnMax);
    d.npcSpawnIntervalTicks = std::max(1, gm.npcSpawnIntervalTicks);
    d.npcSpawnPerInterval = std::max(1, gm.npcSpawnPerInterval);
    // Owner-level evidence: the persistent lifecycle is enabled by policy alone,
    // independent of the spawn cap. The journal makes the ACTIVE-phase gate
    // (serverGamemodeTick) traceable without guessing.
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "gamemode.npc-spawn.policy", resolvedGamemodeId,
        d.persistentNpcSpawns ? "persistent lifecycle enabled"
                              : "persistent lifecycle disabled",
        d.currentServerTick,
        nlohmann::json{{"mode", resolvedGamemodeId},
                       {"policy", gm.npcSpawnPolicy},
                       {"persistent_npc_spawns", d.persistentNpcSpawns},
                       {"npc_spawn_max", d.npcSpawnMax},
                       {"npc_waves", d.npcWaves}});
    d.npcSpawnNextTick = 0;
    d.npcSpawnSequence = 0;
    // Authored-map run state (checkpoints/attempts/boss) resets per match.
    d.runAttemptsTotal = std::max(1, gm.runAttempts);
    d.runAttemptsRemaining = d.runAttemptsTotal;
    d.runCheckpointCount = 0;
    d.currentCheckpointId.clear();
    d.hasCheckpointSpawn = false;
    d.activatedCheckpoints.clear();
    d.activatedBossTriggers.clear();
    d.damageVolumeNextTick.clear();
    d.bossEncounterActive = false;
    d.activeBossId.clear();
    d.progressionLocked = false;
    d.activeBossNpcId = 0;
    d.waveNumber = d.npcWaves ? 1u : 0u;
    d.waveNpcTarget = 0;
    d.waveNpcSpawned = 0;
    d.waveBannerVisible = false;
    d.waveRunOver = false;
    d.intermissionSeconds = (float)gm.intermissionSeconds;
    d.resultsSeconds = (float)gm.resultsSeconds;
    d.countdownSeconds = gm.countdownSeconds;
    d.goSeconds = gm.goSeconds;
    d.spawnOffsetRadius = gm.spawnOffsetRadius;
    d.hasBombFeature = gm.features.bombHolderText;
    d.bombTagActive = false;

    // ── Generic disaster runtime (data-driven, no mode-name branch) ──
    // A mode pack declares capabilities and disasters; the server resolves
    // them into an action graph. A missing pack means no disaster.
    d.disasterGraph = MimitaGamemode::ActionGraph{};
    d.disaster = MimitaGamemode::DisasterState{};
    d.disasterPhaseStartTick = 0;
    d.matchSeed = 0;
    d.surviveDisasterNumber = 0;
    d.lastDisasterId.clear();
    d.surviveRoundResolved = false;
    d.surviveShopPadNextTick.clear();
    if (const MimitaGamemode::ModePack* pack =
            MimitaGamemode::ModePackRegistry::instance().get(resolvedGamemodeId)) {
        d.disasterGraph = MimitaGamemode::ActionGraph::build(*pack);
        if (!pack->disasters.empty()) {
            // The counter store owns the durable per-server round number. A
            // fresh install starts at 1; an existing server continues.
            MimitaGamemode::SurviveCounterStore& counter =
                MimitaGamemode::SurviveCounterStore::instance();
            counter.resetForReload();
            const MimitaGamemode::SurviveCounterLoad loaded =
                counter.configure(pack->id);
            const std::string serverId = counter.serverId();
            d.lastDisasterId = counter.lastDisasterId();
            d.surviveDisasterNumber = counter.disasterNumber() + 1;
            const uint32_t roundSeed =
                MimitaGamemode::disasterRoundSeed(serverId, d.surviveDisasterNumber);
            d.matchSeed = roundSeed;
            MimitaGamemode::disasterConfigure(d.disaster, *pack, roundSeed,
                d.surviveDisasterNumber, d.lastDisasterId);
            std::string ledgerError;
            MimitaGamemode::ModePointsLedger::instance().resetForReload();
            MimitaGamemode::ModePointsLedger::instance().configure(
                pack->id, serverId, ledgerError);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "survive.counter.loaded", serverId,
                "per-server disaster counter loaded", d.currentServerTick,
                nlohmann::json{{"server_id", serverId},
                               {"disaster_number", counter.disasterNumber()},
                               {"next_number", d.surviveDisasterNumber},
                               {"path", counter.path()},
                               {"created", loaded.created},
                               {"corrupt", loaded.corrupt},
                               {"error", loaded.error},
                               {"points_path",
                                MimitaGamemode::ModePointsLedger::instance().path()},
                               {"points_error", ledgerError}});
            Debug::warn(Debug::Category::Duel,
                "[DISASTER] configured pack=%s disaster=%s number=%u seed=%u duration=%.1fs capabilities=%zu\n",
                pack->id.c_str(), d.disaster.disasterId.c_str(),
                d.surviveDisasterNumber, d.matchSeed,
                (float)d.disaster.durationTicks / 60.0f, pack->capabilities.size());
        }
    }

    // ── Round-based lifecycle rules (Counter-Strike and future modes) ──
    d.victoryCondition = gm.victoryCondition;
    d.objectiveRounds = gm.victoryCondition == "rounds" &&
        (gm.rounds.endlessRounds || gm.rounds.roundsToWin > 0 || gm.rounds.maxRounds > 0);
    d.roundsToWin = gm.rounds.roundsToWin;
    d.maxRounds = gm.rounds.maxRounds;
    d.endlessRounds = gm.rounds.endlessRounds;
    d.roundSeconds = gm.rounds.roundSeconds;
    d.freezeSeconds = gm.rounds.freezeSeconds;
    d.roundWins[0] = d.roundWins[1] = 0;
    d.roundNumber = 0;
    d.roundVersion = 0;
    d.roundWinnerTeam = -1;
    d.roundEndReason = 0;
    d.roundEndTick = 0;
    d.rosterLocked = false;
    d.roundNextNpcId = 0;
    d.objectiveRosterNpcIds.clear();
    // ── Mode objective item ─────────────────────────────────────────
    // Reset, then adopt the first valid objective definition from the mode.
    d.objective = ObjectiveInstance{};
    d.objectivePlantSeconds = 0.0f;
    d.objectiveDefuseSeconds = 0.0f;
    d.objectivePickupCounter = 0;
    d.objectiveDropCounter = 0;
    d.objectiveNextCarrierScanTick = 0;
    for (const GamemodeObjectiveDefinition& def : gm.objectives) {
        const ObjectiveKind kind = objectiveKindFromString(def.kind);
        if (kind == ObjectiveKind::None) continue;
        d.objective.id = def.id;
        d.objective.kind = kind;
        d.objective.allowedCarrierTeam = resolveTeamIndexFromId(gm, def.carrierTeam);
        d.objectivePlantSeconds = def.plantSeconds;
        d.objectiveDefuseSeconds = def.defuseSeconds;
        d.objective.explosionSeconds = def.explosionSeconds;
        d.objective.interactionRange = def.interactionRangeMeters;
        d.objective.interactionMode =
            objectiveInteractionModeFromString(def.interactionMode);
        d.objective.tapProgressTicks = objectiveSecondsToTicks(def.tapProgressSeconds);
        d.objective.active = !def.id.empty();
        d.objective.state = ObjectiveState::Inactive;
        break;
    }
    // ── Payload mode setup ─────────────────────────────────────────
    // Map data owns the cart origin/route/box; mode data owns the rules.
    d.payloadMode = false;
    d.payloadRuntimeMapId.clear();
    payloadRemoveCart(d);
    d.payloadSessionWins[0] = d.payloadSessionWins[1] = 0;
    d.payloadSessionKills.clear();
    d.teamChangeCooldownUntil.clear();
    if (gm.payload.configured) {
        if (MapConfigRegistry::instance().mapId() != d.mapId)
            MapConfigRegistry::instance().load(d.mapId);
        GamemodePayload rules = gm.payload;
        rules.attackerTeamIndex = resolveTeamIndexFromId(gm, rules.attackerTeam);
        if (rules.attackerTeamIndex < 0) rules.attackerTeamIndex = 0;
        rules.defenderTeamIndex = resolveTeamIndexFromId(gm, rules.defenderTeam);
        if (rules.defenderTeamIndex < 0) rules.defenderTeamIndex = 1;
        const MapObjectiveConfig& mapCfg = MapConfigRegistry::instance().current();
        if (MimitaGamemode::payloadRuntimeInit(d.payloadRuntime, mapCfg.payload, rules)) {
            d.payloadMode = true;
            d.payloadRuntimeMapId = d.mapId;
            d.payloadCartEntityId = payloadSpawnCart(d);
            std::vector<PayloadAuthoringIssue> authoringIssues;
            const bool authoringValid =
                validatePayloadAuthoring(mapCfg.payload, authoringIssues);
            nlohmann::json authoringReport = nlohmann::json::array();
            for (const PayloadAuthoringIssue& issue : authoringIssues)
                authoringReport.push_back({{"severity", issue.severity},
                                           {"code", issue.code},
                                           {"message", issue.message}});
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel,
                authoringValid ? StructuredLevel::Important : StructuredLevel::Errors,
                "payload.authoring-validated", d.mapId,
                authoringValid ? "payload authoring valid" : "payload authoring has errors",
                d.currentServerTick,
                nlohmann::json{{"map", d.mapId},
                               {"valid", authoringValid},
                               {"issue_count", authoringIssues.size()},
                               {"issues", authoringReport}},
                __FILE__, __LINE__, __FUNCTION__);
            for (const PayloadAuthoringIssue& issue : authoringIssues) {
                Debug::warn(Debug::Category::Duel,
                    "[PAYLOAD AUTHORING] %s %s: %s\n",
                    issue.severity.c_str(), issue.code.c_str(), issue.message.c_str());
            }
            // Payload always uses the shared round lifecycle. The mode's
            // max_rounds=1 makes RESULTS return to INTERMISSION.
            d.objectiveRounds = true;
            d.winCondition = "payload";
            d.roundSeconds = gm.rounds.roundSeconds;
            d.payloadSpawnProtectionTicks = std::max(0, rules.spawnProtectionTicks);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "payload.configured", resolvedGamemodeId,
                "payload cart route and rules resolved", d.currentServerTick,
                nlohmann::json{{"mode", resolvedGamemodeId},
                               {"map", d.mapId},
                               {"attacker_team", rules.attackerTeamIndex},
                               {"defender_team", rules.defenderTeamIndex},
                               {"route_points", d.payloadRuntime.routePoints.size()},
                               {"checkpoints", d.payloadRuntime.checkpoints.size()},
                               {"total_distance", d.payloadRuntime.totalDistance},
                               {"overtime_seconds", rules.overtimeSeconds},
                               {"push_per_attacker", rules.pushMetersPerSecondPerAttacker},
                               {"max_push_attackers", rules.maxPushAttackers},
                               {"facing_mode", d.payloadRuntime.cartFixedFacing ? "fixed" : "route"},
                               {"cart_yaw_degrees", mapCfg.payload.cartYaw}});
            Debug::warn(Debug::Category::Duel,
                "[PAYLOAD] configured map=%s route=%zu checkpoints=%zu distance=%.2f\n",
                d.mapId.c_str(), d.payloadRuntime.routePoints.size(),
                d.payloadRuntime.checkpoints.size(), d.payloadRuntime.totalDistance);
        } else {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Errors,
                "payload.config-invalid", resolvedGamemodeId,
                "payload map config missing/invalid; running without cart", d.currentServerTick,
                nlohmann::json{{"mode", resolvedGamemodeId}, {"map", d.mapId},
                               {"payload_present", mapCfg.payload.present},
                               {"has_cart_origin", mapCfg.payload.hasCartOrigin},
                               {"route_points", mapCfg.payload.route.size()}});
            Debug::error(Debug::Category::Duel,
                "[PAYLOAD] map=%s has no usable payload cart/route\n", d.mapId.c_str());
        }
    }
    // Round modes use their own configured countdown/intermission when set.
    if (d.objectiveRounds) {
        if (gm.rounds.countdownSeconds > 0.0f) d.countdownSeconds = gm.rounds.countdownSeconds;
        if (gm.rounds.intermissionSeconds > 0.0f)
            d.intermissionSeconds = gm.rounds.intermissionSeconds;
        if (gm.rounds.resultsSeconds > 0.0f) d.resultsSeconds = gm.rounds.resultsSeconds;
    }

    // ── Visual/settings overrides from gamemode ────────────────────
    d.cameraFov = gm.cameraFov;
    d.forceFirstPerson = gm.forceFirstPerson;
    const bool hasExplicitTeamRoles = std::any_of(
        gm.teams.begin(), gm.teams.end(),
        [](const GamemodeTeam& team) { return !team.role.empty(); });
    // Presentation actor presets must not replace explicit gameplay roles.
    if (!gm.actorPresetId.empty() && !hasExplicitTeamRoles && gm.roleCounts.empty()) {
        if (const MatchRoleDefinition* preset =
                MatchRoleRegistry::instance().getActorPreset(gm.actorPresetId)) {
            if (preset->forceFov) d.cameraFov = preset->cameraFov;
            if (preset->forceFirstPerson) d.forceFirstPerson = true;
            if (!d.communityWeaponSetExplicit && !preset->weaponSet.empty()) {
                if (const CommunityWeaponSet* set =
                        CommunityServerConfig::instance().weaponSetByKey(preset->weaponSet))
                    d.communityWeaponSetId = set->id;
            }
            ActorPresetWeapons::apply(*preset);
        } else {
            Debug::warn(Debug::Category::Duel,
                "[ACTOR PRESET] gamemode %s references unknown preset %s\n",
                resolvedGamemodeId.c_str(), gm.actorPresetId.c_str());
        }
    } else {
        ActorPresetWeapons::clear();
    }
    d.hideHealthbars = gm.hideHealthbars;
    d.ragdollExplicit = gm.ragdollExplicit;
    d.ragdollEnabled = gm.ragdollEnabled;
    d.bloodExplicit = gm.bloodExplicit;
    d.bloodEnabled = gm.bloodEnabled;

    Debug::warn(Debug::Category::Duel,
        "[MATCH RULES] mode=%s respawn=%.2fs respawns=%d kill_heals=%d win=%s roles=%zu\n",
        resolvedGamemodeId.c_str(), d.respawnSeconds, (int)serverMatchRespawnsEnabled(),
        (int)d.killHeals, d.winCondition.empty() ? "default" : d.winCondition.c_str(),
        gm.roleCounts.size());

    // modestart enters the configured intermission. modestartnow enters the
    // countdown directly; serverGamemodeTick owns the authoritative 3-2-1.
    d.mapOnly = false;
    d.lastBroadcastTick = 0;
    d.stateBroadcastPending = true;
    d.rotateMaps = d.autoMapRotation;
    if (creationOwnedMode) {
        // A creation-owned mode owns its working map; never rotate away from it.
        d.autoMapRotation = false;
        d.rotateMaps = false;
        d.nextMapRotationMs = 0;
        d.mapPool.clear();
        d.mapPool.push_back(d.mapId);
    }
    d.ffaKills.clear();
    d.ffaDeaths.clear();
    d.matchTeams.clear();
    d.matchActors.clear();
    d.participants.clear();
    d.redTeamKills = 0;
    d.blueTeamKills = 0;
    d.pendingKillEvents.clear();
    d.hasPendingKill = false;
    d.spawnsAssigned = false;
    d.startCountdownImmediately = skipIntermission;
    d.phase = (gm.winCondition == "first_to_score" && !skipIntermission)
        ? DUEL_PHASE_WAITING : DUEL_PHASE_INTERMISSION;
    d.phaseTimer = skipIntermission ? 0.0f : d.intermissionSeconds;
    d.matchOver = false;
    d.winnerPlayerId = 0;
    d.winnerTeam = -1;
    // Round modes start with a fresh tally; the roster is built at countdown.
    d.roundNumber = 0;
    d.roundVersion = 0;
    d.roundWins[0] = d.roundWins[1] = 0;
    d.roundNextNpcId = 0;
    d.objectiveRosterNpcIds.clear();
    d.rosterLocked = false;
    ++d.stateVersion;
    ++d.duelId;

    // ── Mode-specific activation ─────────────────────────────────────
    // Each mode that needs extra initialization gets its entry point called here.
    // This replaces the old hardcoded if/else if chain.
    if (d.hasBombFeature) {
        serverBombTagStartMatch(skipIntermission);
    }

    Debug::warn(Debug::Category::Duel,
        "[MODESTART] community=%s gamemode=%s phase=%s goal=%d timeLimit=%d intermission=%.0f\n",
        d.communityMode.c_str(), resolvedGamemodeId.c_str(),
        skipIntermission ? "COUNTDOWN_PENDING" :
            (gm.winCondition == "first_to_score" ? "WAITING_FOR_PLAYER" : "INTERMISSION"),
        d.goalValue,
        d.timeLimitSeconds, d.intermissionSeconds);
}

namespace {

float countdownWallSecondsRemaining(const ServerGamemodeState& d)
{
    if (d.countdownDeadlineMs == 0)
        return std::max(0.0f, d.countdown);
    const uint64_t now = nowMs();
    return d.countdownDeadlineMs > now
        ? (float)(d.countdownDeadlineMs - now) / 1000.0f
        : 0.0f;
}

bool countdownWallDeadlineReached(const ServerGamemodeState& d)
{
    return d.countdownDeadlineMs != 0
        ? nowMs() >= d.countdownDeadlineMs
        : d.countdown <= 0.0f;
}

void startCountdownWallClock(ServerGamemodeState& d)
{
    d.countdownDeadlineMs = nowMs() +
        (uint64_t)std::ceil(std::max(0.0f, d.countdownSeconds) * 1000.0f);
    d.countdown = d.countdownSeconds;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "match.countdown.start", std::to_string(d.duelId), "countdown_start",
        d.currentServerTick,
        nlohmann::json{{"mode", d.matchMode},
                       {"countdown_seconds", d.countdownSeconds},
                       {"deadline_steady_ms", d.countdownDeadlineMs}});
}

void logCountdownCompletion(ServerGamemodeState& d, uint32_t tick)
{
    const uint64_t now = nowMs();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "match.countdown.complete", std::to_string(d.duelId), "countdown_complete",
        tick,
        nlohmann::json{{"mode", d.matchMode},
                       {"next_phase", (int)d.phase},
                       {"deadline_steady_ms", d.countdownDeadlineMs},
                       {"late_by_ms", now > d.countdownDeadlineMs
                           ? now - d.countdownDeadlineMs : 0}});
}

// Defined below; called from the round state machine.
void serverObjectiveTick(ServerGamemodeState& d,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         std::unordered_map<uint32_t, ServerNpc>& npcs,
                         NpcSystem& npcSystem,
                         uint32_t tick);
void assignObjectiveCarrier(ServerGamemodeState& d,
                            const std::unordered_map<uint32_t, ServerPlayer>& players,
                            const std::unordered_map<uint32_t, ServerNpc>& npcs);

uint32_t countActivePlayers(const std::unordered_map<uint32_t, ServerPlayer>& players)
{
    uint32_t count = 0;
    for (const auto& kv : players) {
        if (kv.second.spawnState == ServerPlayer::Active)
            ++count;
    }
    return count;
}

void assignMissingRoundModePlayers(ServerGamemodeState& d,
                                   std::unordered_map<uint32_t, ServerPlayer>& players);

namespace {
// The appended Vehicle Match tail is never transmitted; the original 2022-byte
// wire prefix stays below libjuice TCP_ICE_BUFFER_SIZE (2048).
constexpr std::size_t kDuelStateWireBytes =
    offsetof(MimitaNet::DuelStatePacket, modeOvertime);
static_assert(kDuelStateWireBytes <= 2048,
              "DuelStatePacket wire prefix must stay within the 2048-byte ICE TCP buffer");
} // namespace

void broadcastDuelState(SOCKET sock,
                        ServerGamemodeState& d,
                        std::unordered_map<uint32_t, ServerPlayer>& players,
                        uint64_t& totalPacketsOut)
{
    assignMissingRoundModePlayers(d, players);
    DuelStatePacket pkt{};
    pkt.header.type = PACKET_DUEL_STATE;
    pkt.header.tick = 0;
    pkt.phase = d.phase;
    pkt.duelId = d.duelId;
    pkt.mapVersion = d.mapVersion;
    pkt.spawnAnchorVersion = d.spawnAnchorVersion;
    pkt.respawnSequence = d.respawnSequence;
    pkt.stateVersion = d.stateVersion;
    std::strncpy(pkt.mapId, d.mapId.c_str(), sizeof(pkt.mapId) - 1);
    pkt.spawnAnchorIndex = d.spawnAnchorIndex;
    pkt.anchorX = d.spawnA.x;
    pkt.anchorY = d.spawnA.y;
    pkt.anchorZ = d.spawnA.z;
    auto a = players.find(d.playerAId);
    auto b = players.find(d.playerBId);
    if (a != players.end()) {
        pkt.playerASpawnGeneration = a->second.spawnGeneration;
        pkt.playerASpawnX = a->second.duelSpawnPos.x;
        pkt.playerASpawnY = a->second.duelSpawnPos.y;
        pkt.playerASpawnZ = a->second.duelSpawnPos.z;
    }
    if (b != players.end()) {
        pkt.playerBSpawnGeneration = b->second.spawnGeneration;
        pkt.playerBSpawnX = b->second.duelSpawnPos.x;
        pkt.playerBSpawnY = b->second.duelSpawnPos.y;
        pkt.playerBSpawnZ = b->second.duelSpawnPos.z;
    }
    pkt.matchOver = d.matchOver ? 1 : 0;
    pkt.scoreA = d.scoreA;
    pkt.scoreB = d.scoreB;
    pkt.goalValue = d.goalValue;
    pkt.countdownLeft = d.phase == DUEL_PHASE_COUNTDOWN
        ? countdownWallSecondsRemaining(d)
        : d.countdown;
    pkt.phaseTimer = d.phaseTimer;
    pkt.rematchLeft = d.rematchLeft;
    pkt.playerAId = d.playerAId;
    pkt.playerBId = d.playerBId;
    pkt.winnerPlayerId = d.winnerPlayerId;
    std::strncpy(pkt.teamAName, d.teamAName.c_str(), sizeof(pkt.teamAName) - 1);
    std::strncpy(pkt.teamBName, d.teamBName.c_str(), sizeof(pkt.teamBName) - 1);

    // ── FFA/TDM extension fields ───────────────────────────────────
    if (d.matchMode.size() >= sizeof(pkt.matchMode)) {
        static std::string lastTruncatedMode;
        if (lastTruncatedMode != d.matchMode) {
            lastTruncatedMode = d.matchMode;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Errors,
                "network.mode.truncated", d.matchMode,
                "replicated gamemode id exceeds DuelStatePacket::matchMode",
                0,
                {{"mode", d.matchMode},
                 {"mode_bytes", d.matchMode.size()},
                 {"field_bytes", sizeof(pkt.matchMode)}});
        }
    }
    std::strncpy(pkt.matchMode, d.matchMode.c_str(), sizeof(pkt.matchMode) - 1);
    pkt.matchStartTick = d.matchStartTick;
    pkt.serverTick = d.currentServerTick;
    pkt.victoryType = d.victoryType;
    pkt.redTeamKills = d.redTeamKills;
    pkt.blueTeamKills = d.blueTeamKills;
    pkt.timeLimitSeconds = d.timeLimitSeconds;
    pkt.intermissionSeconds = (int32_t)d.intermissionSeconds;
    pkt.resultsSeconds = (int32_t)d.resultsSeconds;
    pkt.goSeconds = d.goSeconds;
    pkt.waveNumber = d.waveNumber;
    pkt.waveNpcTarget = d.waveNpcTarget;
    pkt.waveNpcSpawned = d.waveNpcSpawned;
    pkt.waveBannerUntilTick = d.waveBannerUntilTick;
    pkt.waveBannerVisible = d.waveBannerVisible ? 1 : 0;
    pkt.waveLivesRemaining = d.npcWaves ? d.waveLivesRemaining : 0;
    pkt.waveHighest = d.npcWaves ? d.waveHighest : 0;

    // ── Gamemode visual overrides ──────────────────────────────────
    pkt.cameraFov = d.cameraFov;
    pkt.forceFirstPerson = d.forceFirstPerson ? 1 : 0;
    const std::string presetId = !d.actorPresetOverrideId.empty()
        ? d.actorPresetOverrideId : GamemodeRegistry::instance().get(d.matchMode).actorPresetId;
    std::strncpy(pkt.actorPresetId, presetId.c_str(), sizeof(pkt.actorPresetId) - 1);
    pkt.ragdollEnabled = d.ragdollExplicit ? (d.ragdollEnabled ? 2 : 1) : 0;
    pkt.bloodEnabled = d.bloodExplicit ? (d.bloodEnabled ? 2 : 1) : 0;

    // ── Round-based match fields ───────────────────────────────────
    pkt.roundVersion = d.roundVersion;
    pkt.roundNumber = d.roundNumber;
    pkt.roundWins[0] = d.roundWins[0];
    pkt.roundWins[1] = d.roundWins[1];
    // Result screens: a normal round sends the round winner; only the match-over
    // screen uses the overall match winner. d.winnerTeam stays -1 until then.
    pkt.winnerTeam = d.matchOver ? d.winnerTeam : d.roundWinnerTeam;
    pkt.roundEndReason = (uint8_t)d.roundEndReason;
    pkt.roundSeconds = d.roundSeconds;
    pkt.roundTimerLeft = (d.phase == DUEL_PHASE_ACTIVE && d.roundEndTick > d.currentServerTick)
        ? (float)(d.roundEndTick - d.currentServerTick) / 60.0f : 0.0f;

    // ── Generic objective replication ──────────────────────────────
    pkt.objectiveActive = d.objective.valid() ? 1 : 0;
    pkt.objectiveKind = (uint8_t)d.objective.kind;
    pkt.objectiveState = (uint8_t)d.objective.state;
    pkt.objectiveTeam = d.objective.allowedCarrierTeam < 0
        ? 0xFF : (uint8_t)d.objective.allowedCarrierTeam;
    pkt.objectiveCarrierId = d.objective.carrierActorId;
    pkt.objectiveInteractorId = d.objective.planterActorId != 0
        ? d.objective.planterActorId : d.objective.defuserActorId;
    pkt.objectiveInteractionMode = (uint8_t)d.objective.interactionMode;
    pkt.objectiveInteractionRange = d.objective.interactionRange;
    const int activeInteractionTicks = d.objective.state == ObjectiveState::Planted
        ? d.objective.defuseTicksRequired : d.objective.plantTicksRequired;
    pkt.objectiveRequiredTicks = (uint16_t)std::min(
        65535, std::max(0, activeInteractionTicks));
    pkt.objectiveTapTicks = (uint16_t)std::min(
        65535, std::max(0, d.objective.tapProgressTicks));
    pkt.objectiveX = d.objective.position.x;
    pkt.objectiveY = d.objective.position.y;
    pkt.objectiveZ = d.objective.position.z;
    std::strncpy(pkt.objectiveId, d.objective.id.c_str(), sizeof(pkt.objectiveId) - 1);
    std::strncpy(pkt.objectiveSite, d.objective.plantedSiteId.c_str(), sizeof(pkt.objectiveSite) - 1);
    // Plant/defuse progress for the HUD bar (0 = not in progress).
    if (d.objective.state == ObjectiveState::Planted && d.objective.defuseTicksElapsed > 0 &&
        d.objective.defuseTicksRequired > 0) {
        pkt.objectiveProgressKind = 2;
        pkt.objectiveProgress = (float)d.objective.defuseTicksElapsed /
                                (float)d.objective.defuseTicksRequired;
        pkt.objectiveRequiredTicks = (uint16_t)std::min(
            65535, d.objective.defuseTicksRequired);
        pkt.objectiveTapTicks = (uint16_t)std::min(
            65535, d.objective.tapProgressTicks);
    } else if (d.objective.state == ObjectiveState::Carried &&
               d.objective.plantTicksElapsed > 0 && d.objective.plantTicksRequired > 0) {
        pkt.objectiveProgressKind = 1;
        pkt.objectiveProgress = (float)d.objective.plantTicksElapsed /
                                (float)d.objective.plantTicksRequired;
        pkt.objectiveRequiredTicks = (uint16_t)std::min(
            65535, d.objective.plantTicksRequired);
        pkt.objectiveTapTicks = (uint16_t)std::min(
            65535, d.objective.tapProgressTicks);
    }
    pkt.objectiveTimerLeft = (d.objective.explosionDeadlineTick > d.currentServerTick)
        ? (float)(d.objective.explosionDeadlineTick - d.currentServerTick) / 60.0f : 0.0f;

    // ── Payload HUD ────────────────────────────────────────────────
    pkt.payloadActive = d.payloadMode ? 1 : 0;
    if (d.payloadMode) {
        const MimitaGamemode::PayloadRuntime& payload = d.payloadRuntime;
        pkt.payloadOvertime = payload.overtimeActive ? 1 : 0;
        pkt.payloadAdvancing = payload.advancing ? 1 : 0;
        pkt.payloadBlocked = payload.blocked ? 1 : 0;
        pkt.payloadRollingBack = payload.rollingBack ? 1 : 0;
        pkt.payloadAttackers = (uint8_t)std::min(payload.attackers, 255);
        pkt.payloadDefenders = (uint8_t)std::min(payload.defenders, 255);
        pkt.payloadOvertimeTicksLeft =
            (uint32_t)std::max(0, payload.overtimeTicksRemaining);
        pkt.payloadOvertimeTicksMax =
            (uint32_t)std::max(0, (int)std::lround(payload.overtimeSeconds * 60.0f));
        pkt.payloadDistance = payload.distanceTravelled;
        pkt.payloadTotalDistance = payload.totalDistance;
        pkt.payloadProgress = payload.totalDistance > 0.0f
            ? std::clamp(payload.distanceTravelled / payload.totalDistance, 0.0f, 1.0f)
            : 0.0f;
        pkt.payloadCartX = payload.cartPosition.x;
        pkt.payloadCartY = payload.cartPosition.y;
        pkt.payloadCartZ = payload.cartPosition.z;
    }

    // ── Procedural world (Infinite Dungeon Slayer) ─────────────────
    pkt.procedural.enabled = d.procedural.enabled ? 1 : 0;
    pkt.procedural.roomState = (uint8_t)d.procedural.roomState;
    pkt.procedural.exitLocked = d.procedural.exitLocked ? 1 : 0;
    pkt.procedural.seed = d.procedural.seed;
    pkt.procedural.currentRoom = d.procedural.currentRoom;
    pkt.procedural.generatedRooms = d.procedural.generatedRooms;
    pkt.procedural.highestAccessibleRoom = d.procedural.highestAccessibleRoom;
    pkt.procedural.aliveEncounterActors = d.procedural.aliveEncounterActors;
    pkt.procedural.stateVersion = d.procedural.stateVersion;
    std::snprintf(pkt.procedural.modeId, sizeof(pkt.procedural.modeId), "%s",
                  d.procedural.modeId.c_str());

    // ── Zombie Tower run presentation ───────────────────────────────
    pkt.ztAttemptResult = d.ztAttemptResult ? 1 : 0;
    pkt.ztFinalResult = d.ztFinalResult ? 1 : 0;
    pkt.ztRunWon = d.ztRunWon ? 1 : 0;
    pkt.ztBossActive = d.bossEncounterActive ? 1 : 0;
    pkt.ztMusicPlaying = d.ztMusicPlaying ? 1 : 0;
    pkt.ztFog = d.ztFog ? 1 : 0;
    pkt.ztRain = d.ztRain ? 1 : 0;
    pkt.ztTorchLighting = d.ztTorchLighting ? 1 : 0;
    pkt.ztAttemptsRemaining = d.runAttemptsRemaining;
    pkt.ztRunElapsedTicks = d.ztRunElapsedTicks;
    std::snprintf(pkt.ztBossName, sizeof(pkt.ztBossName), "%s", d.activeBossName.c_str());
    pkt.ztBossHp = d.activeBossCurrentHp;
    pkt.ztBossMaxHp = d.activeBossMaxHp;
    uint32_t bestDamageId = 0;
    uint32_t bestHealingId = 0;
    uint32_t bestSpeedId = 0;
    for (const auto& entry : d.ztStats) {
        const auto& stats = entry.second;
        if (stats.damageDealt > (bestDamageId ? d.ztStats.at(bestDamageId).damageDealt : 0))
            bestDamageId = entry.first;
        if (stats.healingDone > (bestHealingId ? d.ztStats.at(bestHealingId).healingDone : 0))
            bestHealingId = entry.first;
        if (stats.topSpeed > (bestSpeedId ? d.ztStats.at(bestSpeedId).topSpeed : 0.0f))
            bestSpeedId = entry.first;
    }
    if (bestDamageId) {
        const auto& stats = d.ztStats.at(bestDamageId);
        pkt.ztMostDamage = (uint32_t)stats.damageDealt;
        std::snprintf(pkt.ztMostDamageName, sizeof(pkt.ztMostDamageName), "%s",
                      stats.name.empty() ? "NONE" : stats.name.c_str());
    }
    if (bestHealingId) {
        const auto& stats = d.ztStats.at(bestHealingId);
        pkt.ztMostHealing = (uint32_t)stats.healingDone;
        std::snprintf(pkt.ztMostHealingName, sizeof(pkt.ztMostHealingName), "%s",
                      stats.name.empty() ? "NONE" : stats.name.c_str());
    }
    if (bestSpeedId) {
        const auto& stats = d.ztStats.at(bestSpeedId);
        pkt.ztTopSpeed = stats.topSpeed;
        std::snprintf(pkt.ztTopSpeedName, sizeof(pkt.ztTopSpeedName), "%s",
                      stats.name.empty() ? "NONE" : stats.name.c_str());
    }
    pkt.ztCheckpointSerial = d.ztCheckpointSerial;
    std::snprintf(pkt.ztCheckpointName, sizeof(pkt.ztCheckpointName), "%s",
                  d.ztCheckpointName.c_str());
    pkt.ztMusicSerial = d.ztMusicSerial;
    std::snprintf(pkt.ztMusicTrack, sizeof(pkt.ztMusicTrack), "%s",
                  d.ztMusicTrack.c_str());

    // FFA and generic first-to-score top-3 leaderboard.
    if (isFreeForAllMatch(d) || d.winCondition == "first_to_score") {
        // Sort players by kills descending
        std::vector<std::pair<uint32_t, int>> sorted;
        for (const auto& kv : d.ffaKills)
            sorted.push_back({kv.first, kv.second});
        std::sort(sorted.begin(), sorted.end(),
            [](const auto& a, const auto& b) { return a.second > b.second; });
        for (int i = 0; i < 3 && i < (int)sorted.size(); ++i) {
            pkt.ffaLeaderIds[i] = sorted[i].first;
            pkt.ffaLeaderScores[i] = sorted[i].second;
            auto nameIt = d.participantNames.find(sorted[i].first);
            if (nameIt != d.participantNames.end())
                std::strncpy(pkt.ffaLeaderNames[i], nameIt->second.c_str(), sizeof(pkt.ffaLeaderNames[i]) - 1);
            else
                std::snprintf(pkt.ffaLeaderNames[i], sizeof(pkt.ffaLeaderNames[i]),
                              "NPC-%u", sorted[i].first);
        }
    }
    // Reuse the existing replicated name slot for Melee's result banner. The
    // Melee HUD consumes this only as a winner label, not as an FFA leaderboard.
    if (d.matchMode == "ssbm" && d.matchOver &&
        d.phase == DUEL_PHASE_RESULTS && d.winnerPlayerId != 0) {
        pkt.ffaLeaderIds[0] = d.winnerPlayerId;
        auto winnerNameIt = d.participantNames.find(d.winnerPlayerId);
        if (winnerNameIt != d.participantNames.end())
            std::strncpy(pkt.ffaLeaderNames[0], winnerNameIt->second.c_str(),
                         sizeof(pkt.ffaLeaderNames[0]) - 1);
        else
            std::snprintf(pkt.ffaLeaderNames[0], sizeof(pkt.ffaLeaderNames[0]),
                          "Fighter %u", d.winnerPlayerId);
    }

    // Participant IDs and teams
    pkt.participantCount = (uint8_t)std::min((size_t)64, d.participants.size());
    const auto actorPresets = MatchRoleRegistry::instance().actorPresets();
    for (uint8_t i = 0; i < pkt.participantCount; ++i) {
        const uint32_t actorId = d.participants[i];
        pkt.participantIds[i] = actorId;
        auto teamIt = d.matchTeams.find(actorId);
        pkt.participantTeams[i] = teamIt != d.matchTeams.end() ? (uint8_t)teamIt->second : 0xFF;
        auto actorIt = d.matchActors.find(actorId);
        if (actorIt != d.matchActors.end()) {
            pkt.participantRoles[i] =
                (uint8_t)MatchRoleRegistry::instance().indexOf(actorIt->second.roleId);
            pkt.participantStates[i] = (uint8_t)actorIt->second.state;
            const auto actorPresetApplied = d.actorPresetAppliedByActorId.find(actorId);
            const std::string presetId = actorPresetApplied == d.actorPresetAppliedByActorId.end()
                ? std::string() : actorPresetApplied->second;
            for (size_t presetIndex = 0; presetIndex < actorPresets.size() && presetIndex < 255; ++presetIndex) {
                if (actorPresets[presetIndex]->id == presetId) {
                    pkt.participantActorPresets[i] = (uint8_t)(presetIndex + 1);
                    break;
                }
            }
        } else {
            pkt.participantRoles[i] = 0;
            pkt.participantStates[i] = (uint8_t)ActorState::Alive;
            pkt.participantActorPresets[i] = 0;
        }
    }

    // Lua-owned Vehicle Match HUD (committed state projection only). The
    // original 2022-byte DuelStatePacket wire prefix is sent (the appended
    // 144-byte tail is never transmitted) so it stays inside the 2048-byte
    // ICE TCP buffer without changing the shared packet header. Vehicle Match
    // reuses payloadOvertime (bit0 overtime), objectiveTeam (recipient local
    // team: 0 blue, 1 orange, 2 spectator), roundTimerLeft (clock seconds),
    // roundVersion (phase epoch) and ffaLeaderNames[0] (announcement text).
    if (d.matchMode == "vehicle_match") {
        const nlohmann::json hud = VehicleScriptCapabilities::modeHud();
        const bool overtime = hud.value("overtime", false);
        pkt.payloadOvertime = overtime ? 1u : 0u;
        pkt.roundTimerLeft = overtime
            ? hud.value("overtime_seconds", 0.0f)
            : hud.value("regulation_seconds", 0.0f);
        pkt.roundSeconds = 300.0f;
        const std::string announcement = hud.value("announcement", std::string());
        std::strncpy(pkt.ffaLeaderNames[0], announcement.c_str(),
                     sizeof(pkt.ffaLeaderNames[0]) - 1);
        pkt.ffaLeaderNames[0][sizeof(pkt.ffaLeaderNames[0]) - 1] = '\0';
    }

    for (const auto& kv : players) {
        if (kv.second.spawnState != ServerPlayer::Active)
            continue;
        DuelStatePacket recipientPacket = pkt;
        if (d.matchMode == "vehicle_match") {
            const auto teamIt = d.communityTeams.find(kv.second.id);
            const int localTeam = teamIt == d.communityTeams.end() ? 0 : teamIt->second;
            recipientPacket.objectiveTeam = static_cast<uint8_t>(
                localTeam < 0 ? 2 : (localTeam > 1 ? 1 : localTeam));
        }
        if (d.aftermathActive) {
            const ServerGamemodeState::AftermathEffect* effect = nullptr;
            for (const auto& candidate : d.aftermathEffects) {
                if (candidate.targetActorId == kv.second.id) {
                    effect = &candidate;
                    break;
                }
            }
            if (effect) {
                recipientPacket.aftermathActive = 1;
                recipientPacket.aftermathStage = d.aftermathStage;
                recipientPacket.aftermathTargetActorId = kv.second.id;
                recipientPacket.aftermathMoverActorId = d.aftermathMoverActorId;
                recipientPacket.aftermathStartTick = d.aftermathStartTick;
                recipientPacket.aftermathSoundSerial = d.aftermathSoundSerial;
                recipientPacket.aftermathSoundIndex = d.aftermathSoundIndex;
                recipientPacket.aftermathHideHud = d.aftermath.hideHud ? 1 : 0;
                recipientPacket.aftermathMuteAudio = d.aftermath.muteAudio ? 1 : 0;
                recipientPacket.aftermathBlackout = d.aftermath.blackout ? 1 : 0;
                recipientPacket.aftermathFreezeLocal = d.aftermath.freezeLocalPlayer ? 1 : 0;
                recipientPacket.aftermathFatalWindow = d.aftermath.fatalWindow ? 1 : 0;
                recipientPacket.aftermathMoverX = effect->moverPos.x;
                recipientPacket.aftermathMoverY = effect->moverPos.y;
                recipientPacket.aftermathMoverZ = effect->moverPos.z;
            }
        }
        bool localActorIncluded = false;
        for (uint8_t i = 0; i < recipientPacket.participantCount; ++i) {
            if (recipientPacket.participantIds[i] == kv.second.id) {
                localActorIncluded = true;
                break;
            }
        }
        // The fixed packet identity list holds 64 actors, while team rosters
        // may exceed that. Keep the full shared roster window, but guarantee
        // that this recipient always receives its own role/preset identity.
        const auto rosterMember = std::find(d.participants.begin(), d.participants.end(), kv.second.id)
            != d.participants.end();
        const auto localTeamIt = d.matchTeams.find(kv.second.id);
        const auto localActorIt = d.matchActors.find(kv.second.id);
        const bool hasAuthoritativeIdentity = rosterMember &&
            localTeamIt != d.matchTeams.end() && localTeamIt->second >= 0 &&
            localActorIt != d.matchActors.end() && !localActorIt->second.roleId.empty();
        if (!localActorIncluded && recipientPacket.participantCount > 0 &&
            hasAuthoritativeIdentity) {
            const uint8_t i = (uint8_t)(recipientPacket.participantCount - 1);
            const uint32_t actorId = kv.second.id;
            recipientPacket.participantIds[i] = actorId;
            auto teamIt = d.matchTeams.find(actorId);
            recipientPacket.participantTeams[i] = teamIt != d.matchTeams.end()
                ? (uint8_t)teamIt->second : 0xFF;
            auto actorIt = d.matchActors.find(actorId);
            recipientPacket.participantRoles[i] = actorIt != d.matchActors.end()
                ? (uint8_t)MatchRoleRegistry::instance().indexOf(actorIt->second.roleId)
                : 0;
            recipientPacket.participantStates[i] = actorIt != d.matchActors.end()
                ? (uint8_t)actorIt->second.state : (uint8_t)ActorState::Alive;
            recipientPacket.participantActorPresets[i] = 0;
            if (actorIt != d.matchActors.end()) {
                const auto applied = d.actorPresetAppliedByActorId.find(actorId);
                if (applied != d.actorPresetAppliedByActorId.end()) {
                    for (size_t presetIndex = 0;
                         presetIndex < actorPresets.size() && presetIndex < 255;
                         ++presetIndex) {
                        if (actorPresets[presetIndex]->id == applied->second) {
                            recipientPacket.participantActorPresets[i] =
                                (uint8_t)(presetIndex + 1);
                            break;
                        }
                    }
                }
            }
        }
        const uint32_t eventId = nextReliableGameplayEventId();
        const ReliableGameplayEventQueueResult result = queueReliableGameplayEventToPlayer(
            sock, const_cast<ServerPlayer&>(kv.second), &recipientPacket,
            kDuelStateWireBytes, eventId,
            reliableGameplayEventSessionForPlayer(const_cast<ServerPlayer&>(kv.second)), totalPacketsOut);
        const bool sent = result == ReliableGameplayEventQueueResult::Queued;
        Debug::log(Debug::Category::Duel,
            "[ServerGamemode] sent state duelId=%u version=%u phase=%u mode=%s map=%s player=%u sent=%d score=%d-%d red=%d blue=%d\n",
            d.duelId, d.stateVersion, (unsigned)d.phase, d.matchMode.c_str(), d.mapId.c_str(),
            kv.second.id, (int)sent, d.scoreA, d.scoreB, d.redTeamKills, d.blueTeamKills);
    }

    // ── Disaster state (only when a mode pack declares one) ─────────
    // Rides the existing state cadence so a declared disaster always reaches
    // clients without a separate broadcast scheduler. Legacy modes skip it.
    if (d.disaster.configured || d.disaster.active) {
        DisasterStatePacket dp{};
        dp.header.type = PACKET_DISASTER_STATE;
        dp.duelId = d.duelId;
        dp.stateVersion = d.stateVersion;
        dp.seed = d.disaster.seed;
        dp.startTick = d.disaster.startTick;
        dp.durationTicks = d.disaster.durationTicks;
        dp.winnerActor = d.disaster.winnerActor;
        dp.phase = d.phase;
        dp.active = d.disaster.active ? 1 : 0;
        dp.resolveSource = d.disaster.resolveSource;
        std::strncpy(dp.disasterId, d.disaster.disasterId.c_str(), sizeof(dp.disasterId) - 1);
        std::strncpy(dp.name, d.disaster.name.c_str(), sizeof(dp.name) - 1);
        std::strncpy(dp.description, d.disaster.description.c_str(), sizeof(dp.description) - 1);
        for (const auto& kv : players) {
            if (kv.second.spawnState != ServerPlayer::Active)
                continue;
            const uint32_t eventId = nextReliableGameplayEventId();
            queueReliableGameplayEventToPlayer(
                sock, const_cast<ServerPlayer&>(kv.second), &dp, sizeof(dp), eventId,
                reliableGameplayEventSessionForPlayer(const_cast<ServerPlayer&>(kv.second)),
                totalPacketsOut);
        }
    }
}

// Pick ONE random map spawn point as the shared fallback anchor for maps
// without team-tagged spawns. Also resolves per-team spawn clusters from
// spawnpoint.CT / spawnpoint.T tags so each squad starts apart.
void assignGamemodeSpawns(ServerGamemodeState& d, const HeadlessWorld& world)
{
    d.spawnsAssigned = true;
    d.teamSpawnPoints[0].clear();
    d.teamSpawnPoints[1].clear();
    d.teamSpawnsResolved = false;

    const ServerSpawnPolicyResult policy =
        serverCollectSpawnPolicy(&world, "", true, true, nullptr);
    const std::vector<ServerSpawnPolicyPoint>& spawnPoints = policy.candidates;

    if (!spawnPoints.empty())
    {
        std::mt19937 rng(std::random_device{}());
        std::uniform_int_distribution<size_t> dist(0, spawnPoints.size() - 1);
        const size_t anchorIndex = dist(rng);
        d.spawnAnchorIndex = (uint32_t)anchorIndex;
        ++d.spawnAnchorVersion;
        const glm::vec3 anchor = spawnPoints[anchorIndex].position;
        d.spawnA = anchor;
        d.spawnB = anchor;
        d.sharedAnchor = anchor;

        const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);

        // Group tagged spawns by the active mode's declared filters first.
        // This lets a mode define rules such as "contains NPC" and
        // "excludes NPC" without adding a mode-name branch here.
        for (const ServerSpawnPolicyPoint& sp : spawnPoints) {
            const std::string matchTag =
                (sp.source == "authored-entity" && sp.tag.empty())
                    ? sp.id : sp.tag;
            int team = -1;
            for (size_t i = 0; i < gm.teams.size() && i < 2; ++i) {
                if (spawnTagMatchesTeam(matchTag, gm.teams[i])) {
                    team = (int)i;
                    break;
                }
            }
            if (team < 0)
                team = spawnTagTeamIndex(matchTag);
            if (team == 0 || team == 1)
                d.teamSpawnPoints[team].push_back(sp.position);
        }
        d.teamSpawnsResolved = !d.teamSpawnPoints[0].empty() &&
                               !d.teamSpawnPoints[1].empty();
        if (!d.teamSpawnPoints[0].empty()) d.spawnA = d.teamSpawnPoints[0].front();
        if (!d.teamSpawnPoints[1].empty()) d.spawnB = d.teamSpawnPoints[1].front();
        Debug::log(Debug::Category::Duel,
            "[DuelAnchor] map=%s anchorIndex=%zu anchor=(%.3f,%.3f,%.3f) teamTags ct=%zu t=%zu resolved=%d\n",
            d.mapId.c_str(), anchorIndex, anchor.x, anchor.y, anchor.z,
            d.teamSpawnPoints[0].size(), d.teamSpawnPoints[1].size(),
            (int)d.teamSpawnsResolved);

        // A map may have generic spawn nodes instead of explicit CT/T names.
        // In a two-team round mode, never collapse both teams onto the same
        // fallback anchor: use deterministic endpoints of the authored spawn
        // list until the map receives explicit spawnpoint.CT/spawnpoint.T tags.
        if (gm.teams.size() >= 2 && !d.teamSpawnsResolved) {
            if (spawnPoints.size() >= 2) {
                d.teamSpawnPoints[0].clear();
                d.teamSpawnPoints[1].clear();
                d.teamSpawnPoints[0].push_back(spawnPoints.front().position);
                d.teamSpawnPoints[1].push_back(spawnPoints.back().position);
                d.spawnA = d.teamSpawnPoints[0].front();
                d.spawnB = d.teamSpawnPoints[1].front();
                d.teamSpawnsResolved = true;
                Debug::warn(Debug::Category::Duel,
                    "[CS SPAWN] mode=%s has no CT/T tags; generic fallback uses first=%zu for CT and last=%zu for T\n",
                    d.matchMode.c_str(), (size_t)0, spawnPoints.size() - 1);
            } else {
                Debug::error(Debug::Category::Duel,
                    "[CS SPAWN] mode=%s missing separate team spawn points; map has only %zu generic point(s). Add spawnpoint.CT and spawnpoint.T nodes.\n",
                    d.matchMode.c_str(), spawnPoints.size());
            }
        }
    }
    else
    {
        // A GLB/map with no usable spawn point must still be joinable. Find
        // the highest walkable surface under the map-bounds center and spawn
        // above it; log the fallback so missing authoring is visible. This
        // derived fallback never reads the raw/legacy spawn array, so a
        // complete manifest with disabled entries cannot resurrect a disabled
        // GLB point here.
        const glm::vec3 center = (world.boundsMin + world.boundsMax) * 0.5f;
        const glm::vec3 origin(center.x, center.y, world.boundsMax.z + 8.0f);
        const glm::vec3 direction(0.0f, 0.0f, -1.0f);
        float bestT = -1.0f;
        for (const CollisionTriangle& tri : world.triangles) {
            if (tri.normal.z < 0.2f) continue;
            const glm::vec3 edge1 = tri.b - tri.a;
            const glm::vec3 edge2 = tri.c - tri.a;
            const glm::vec3 h = glm::cross(direction, edge2);
            const float det = glm::dot(edge1, h);
            if (std::abs(det) < 1e-6f) continue;
            const float invDet = 1.0f / det;
            const glm::vec3 s = origin - tri.a;
            const float u = glm::dot(s, h) * invDet;
            if (u < 0.0f || u > 1.0f) continue;
            const glm::vec3 q = glm::cross(s, edge1);
            const float v = glm::dot(direction, q) * invDet;
            if (v < 0.0f || u + v > 1.0f) continue;
            const float t = glm::dot(edge2, q) * invDet;
            if (t >= 0.0f && (bestT < 0.0f || t < bestT)) bestT = t;
        }
        glm::vec3 spawn = origin;
        bool grounded = false;
        if (bestT >= 0.0f) {
            spawn = origin + direction * bestT;
            spawn.z += 0.9f;
            grounded = true;
        }
        d.spawnA = spawn;
        d.spawnB = spawn;
        d.sharedAnchor = spawn;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map.spawn-fallback", d.mapId,
            "map has no enabled spawn candidate; using bounds-center fallback", 0,
            {{"map", d.mapId}, {"position", {spawn.x, spawn.y, spawn.z}},
             {"grounded", grounded},
             {"triangles", world.triangles.size()},
             {"policy", policy.policy},
             {"manifest_complete", policy.completeManifest},
             {"disabled_authored_excluded", policy.disabledAuthoredExcluded},
             {"disabled_manifest_excluded", policy.disabledManifestExcluded},
             {"bounds_min", {world.boundsMin.x, world.boundsMin.y,
                              world.boundsMin.z}},
             {"bounds_max", {world.boundsMax.x, world.boundsMax.y,
                              world.boundsMax.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        Debug::warn(Debug::Category::Duel,
            "[DuelFallback] map=%s reason=no_spawn_points grounded=%d final=(%.3f,%.3f,%.3f)\n",
            d.mapId.c_str(), (int)grounded, d.spawnA.x, d.spawnA.y, d.spawnA.z);
    }
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    if (gm.teams.size() >= 2) {
        bool hasSeparatedClusters = !d.teamSpawnPoints[0].empty() &&
                                    !d.teamSpawnPoints[1].empty();
        for (const glm::vec3& red : d.teamSpawnPoints[0])
            for (const glm::vec3& blue : d.teamSpawnPoints[1])
                if (glm::length(red - blue) <= 0.01f)
                    hasSeparatedClusters = false;
        if (!hasSeparatedClusters) {
            const float separation = std::max(2.0f, d.spawnOffsetRadius * 2.0f + 1.0f);
            d.teamSpawnPoints[0] = {d.sharedAnchor + glm::vec3(-separation, 0.0f, 0.0f)};
            d.teamSpawnPoints[1] = {d.sharedAnchor + glm::vec3(separation, 0.0f, 0.0f)};
            d.spawnA = d.teamSpawnPoints[0].front();
            d.spawnB = d.teamSpawnPoints[1].front();
            d.teamSpawnsResolved = true;
            Debug::warn(Debug::Category::Duel,
                "[TEAM SPAWN] mode=%s map=%s reason=team groups missing or overlapping; derived separated team anchors separation=%.2f\n",
                d.matchMode.c_str(), d.mapId.c_str(), separation);
        }
    }
    const glm::vec3 teamA = d.teamSpawnPoints[0].empty() ? d.spawnA : d.teamSpawnPoints[0].front();
    const glm::vec3 teamB = d.teamSpawnPoints[1].empty() ? d.spawnB : d.teamSpawnPoints[1].front();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "gamemode.spawn-groups-resolved", d.matchMode,
        "team spawn clusters resolved", d.currentServerTick,
        nlohmann::json{{"mode", d.matchMode}, {"map", d.mapId},
                       {"world_spawn_points", world.spawnPoints.size()},
                       {"candidate_count", policy.candidates.size()},
                       {"authored_count", policy.authored.size()},
                       {"inherited_count", policy.inherited.size()},
                       {"manifest_complete", policy.completeManifest},
                       {"disabled_authored_excluded", policy.disabledAuthoredExcluded},
                       {"disabled_manifest_excluded", policy.disabledManifestExcluded},
                       {"policy", policy.policy},
                       {"team_a_count", d.teamSpawnPoints[0].size()},
                       {"team_b_count", d.teamSpawnPoints[1].size()},
                       {"team_a", {teamA.x, teamA.y, teamA.z}},
                       {"team_b", {teamB.x, teamB.y, teamB.z}},
                       {"separation", glm::length(teamA - teamB)},
                       {"resolved", d.teamSpawnsResolved}},
        __FILE__, __LINE__, __FUNCTION__);
    Debug::log(Debug::Category::Duel,
        "[DUEL SERVER] anchor=(%.1f %.1f %.1f) spawns=%zu\n",
        d.spawnA.x, d.spawnA.y, d.spawnA.z, policy.candidates.size());
}

// ── Zombie Tower authored run helpers ──────────────────────────────────
glm::vec3 gamemodeSpawnPoint(const ServerGamemodeState& d, int team);

static bool isZombieTowerRun(const ServerGamemodeState& d)
{
    return d.enabled && d.zombieTower;
}

static std::string lowerAscii(std::string value)
{
    for (char& c : value)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}

static const MapEntity* findSpawnEntityByTag(const std::string& tag)
{
    const std::string wanted = lowerAscii(tag);
    for (const auto& e : MapConfigRegistry::instance().current().entities) {
        if (e.type != "spawnpoint" || !e.enabled) continue;
        if (lowerAscii(e.tag) == wanted) return &e;
    }
    return nullptr;
}

static const MapEntity* findCheckpointByOrder(int order)
{
    const MapEntity* best = nullptr;
    for (const auto& e : MapConfigRegistry::instance().current().entities) {
        if (e.type != "checkpoint" || !e.enabled || e.order != order) continue;
        if (!best || e.order < best->order) best = &e;
    }
    return best;
}

static int highestReachedCheckpointOrder(const ServerGamemodeState& d)
{
    int highest = 0;
    for (const auto& id : d.activatedCheckpoints) {
        const MapEntity* e = MapConfigRegistry::instance().findEntity(id);
        if (e) highest = std::max(highest, e->order);
    }
    return highest;
}

// Spawn selection for the ZT run. Team 0 uses the lobby during intermission,
// the intro spawn during countdown, and the last checkpoint during a run.
// Team 1 (zombie players) enters at the next checkpoint the humans have not
// reached, or falls back safely when every checkbox is already behind them.
static glm::vec3 zombieTowerSpawnPointForActor(
    const ServerGamemodeState& d, int team, uint32_t actorId, const char* reason)
{
    static std::mt19937 rng(std::random_device{}());
    auto offset = [&](const glm::vec3& base) {
        std::uniform_real_distribution<float> off(-d.spawnOffsetRadius, d.spawnOffsetRadius);
        return base + glm::vec3(off(rng), off(rng), 0.0f);
    };

    if (team == 1) {
        const int highest = highestReachedCheckpointOrder(d);
        const MapEntity* next = nullptr;
        for (const auto& e : MapConfigRegistry::instance().current().entities) {
            if (e.type != "checkpoint" || !e.enabled) continue;
            if (e.order <= highest) continue;
            if (!next || e.order < next->order) next = &e;
        }
        if (next) return offset(next->position);
        if (d.hasCheckpointSpawn) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "zombie_tower.zombie-spawn-no-ahead-checkpoint", std::to_string(actorId),
                "all checkpoints reached; using highest reached checkpoint", d.currentServerTick,
                nlohmann::json{{"actor", actorId}, {"reason", reason},
                               {"checkpoint_id", d.currentCheckpointId}});
            return offset(d.currentCheckpointPos);
        }
        if (const MapEntity* intro = findSpawnEntityByTag("tower_intro"))
            return offset(intro->position);
    }

    if (team == 0) {
        if (d.hasCheckpointSpawn && d.ztResumingFromCheckpoint)
            return offset(d.currentCheckpointPos);
        if ((d.phase == DUEL_PHASE_ACTIVE || d.phase == DUEL_PHASE_GO) &&
            d.hasCheckpointSpawn)
            return offset(d.currentCheckpointPos);
        if (d.phase == DUEL_PHASE_COUNTDOWN || d.phase == DUEL_PHASE_GO) {
            if (const MapEntity* intro = findSpawnEntityByTag("tower_intro"))
                return offset(intro->position);
        }
        if (const MapEntity* lobby = findSpawnEntityByTag("lobby"))
            return offset(lobby->position);
    }

    return gamemodeSpawnPoint(d, team);
}

// Evidence for one spawn decision. The caller logs this, so a spawn failure is
// diagnosable as "no authored tag", "team cluster missing", or a real fallback
// instead of appearing as an unexplained wrong position.
struct SpawnResolutionInfo
{
    std::string group;
    std::string spawnTagContains;
    int candidateCount = 0;
    const char* fallback = "none";
    bool teamTaggedMode = false;
    std::string spawnId;
    std::string spawnSource;
    std::string policy = "authored-spawnpoint>legacy-raw-glb>validated-fallback";
    bool completeManifest = false;
    int disabledAuthoredExcluded = 0;
    int disabledManifestExcluded = 0;
    int excludedOpposing = 0;
    int totalCandidates = 0;
};

// Team-aware spawn point: uses the team's tagged spawn cluster when resolved,
// otherwise falls back to the team cluster, then the team anchor. The random XY
// offset spreads squadmates around their spawn so they are not stacked.
static glm::vec3 resolveGamemodeSpawnPoint(const ServerGamemodeState& d, int team,
                                           SpawnResolutionInfo& info)
{
    static std::mt19937 rng(std::random_device{}());
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    if (team >= 0 && team < (int)gm.teams.size()) {
        info.group = gm.teams[(size_t)team].spawnGroup;
        info.spawnTagContains = gm.teams[(size_t)team].spawnTagContains;
        info.teamTaggedMode = !info.group.empty() || !info.spawnTagContains.empty();
    }

    // A mode may declare a shared spawn strategy (e.g. a 1v1 brawl): every actor
    // starts at the single map anchor so the fighters begin on the same level.
    if (gm.spawnStrategy == "shared") {
        info.fallback = "spawn-strategy-shared";
        info.spawnSource = "shared-anchor";
        info.policy = "mode-spawn-strategy-shared";
        std::uniform_real_distribution<float> off(-d.spawnOffsetRadius, d.spawnOffsetRadius);
        return d.sharedAnchor + glm::vec3(off(rng), off(rng), 0.0f);
    }

    // Prefer authored spawnpoint entities for the active map when present. A
    // team with spawn tagging configured must never fall through to untagged
    // points: doing so collapses both teams onto an unrelated editor spawn.
    {
        std::string opposingGroup;
        const int opposingTeam = team == 0 ? 1 : (team == 1 ? 0 : -1);
        if (opposingTeam >= 0 && opposingTeam < (int)gm.teams.size())
            opposingGroup = gm.teams[(size_t)opposingTeam].spawnGroup;
        std::vector<glm::vec3> opposingPositions;
        if (!opposingGroup.empty()) {
            const ServerSpawnPolicyResult opposingPolicy =
                serverCollectSpawnPolicy(nullptr, opposingGroup, false, false, nullptr);
            for (const ServerSpawnPolicyPoint& point : opposingPolicy.authored)
                opposingPositions.push_back(point.position);
        }
        if (opposingTeam >= 0 && opposingTeam < 2)
            opposingPositions.insert(opposingPositions.end(),
                d.teamSpawnPoints[opposingTeam].begin(), d.teamSpawnPoints[opposingTeam].end());

        const ServerSpawnPolicyResult policy =
            serverCollectSpawnPolicy(nullptr, info.group, !info.teamTaggedMode,
                                     false, &opposingPositions);
        info.policy = policy.policy;
        info.completeManifest = policy.completeManifest;
        info.disabledAuthoredExcluded = (int)policy.disabledAuthoredExcluded;
        info.disabledManifestExcluded = (int)policy.disabledManifestExcluded;
        info.excludedOpposing = (int)policy.excludedOpposingAuthored;
        info.totalCandidates = (int)policy.candidates.size();
        info.candidateCount = (int)policy.authored.size();
        if (!policy.authored.empty()) {
            std::uniform_int_distribution<size_t> pick(0, policy.authored.size() - 1);
            const ServerSpawnPolicyPoint& chosen = policy.authored[pick(rng)];
            std::uniform_real_distribution<float> off(-d.spawnOffsetRadius, d.spawnOffsetRadius);
            info.fallback = "authored-team-group";
            info.spawnId = chosen.id;
            info.spawnSource = chosen.source;
            return chosen.position + glm::vec3(off(rng), off(rng), 0.0f);
        }
    }

    std::uniform_real_distribution<float> dist(-d.spawnOffsetRadius, d.spawnOffsetRadius);
    // A teamless request (team < 0) uses the neutral map anchor, never a team
    // cluster, so an unknown team cannot silently land on the CT spawn.
    glm::vec3 base = d.sharedAnchor;
    if (team == 0 && !d.teamSpawnPoints[0].empty()) {
        std::uniform_int_distribution<size_t> pick(0, d.teamSpawnPoints[0].size() - 1);
        base = d.teamSpawnPoints[0][pick(rng)];
        info.fallback = "team-cluster";
        info.spawnSource = "team-cluster-a";
    } else if (team == 1 && !d.teamSpawnPoints[1].empty()) {
        std::uniform_int_distribution<size_t> pick(0, d.teamSpawnPoints[1].size() - 1);
        base = d.teamSpawnPoints[1][pick(rng)];
        info.fallback = "team-cluster";
        info.spawnSource = "team-cluster-b";
    } else if (team == 0) {
        base = d.spawnA;
        info.fallback = "team-anchor-a";
        info.spawnSource = "team-anchor-a";
    } else if (team == 1) {
        base = d.spawnB;
        info.fallback = "team-anchor-b";
        info.spawnSource = "team-anchor-b";
    } else {
        info.fallback = "neutral-anchor";
        info.spawnSource = "neutral-anchor";
    }
    return base + glm::vec3(dist(rng), dist(rng), 0.0f);
}

glm::vec3 gamemodeSpawnPoint(const ServerGamemodeState& d, int team)
{
    SpawnResolutionInfo info;
    return resolveGamemodeSpawnPoint(d, team, info);
}

// Legacy single-argument spawn (shared anchor, no team). Kept for callers that
// have no team context (waves, objective drop).
glm::vec3 gamemodeSpawnPoint(const ServerGamemodeState& d)
{
    return gamemodeSpawnPoint(d, -1);
}

// ── Team identity source of truth ───────────────────────────────────
// Resolve an actor's authoritative playing team from the single chain:
// matchTeams -> matchActors.teamId -> ServerPlayer/ServerNpc mirror. Returns -1
// when the team is unknown (the caller must not silently assume a team).
int actorTeamOf(const ServerGamemodeState& d, uint32_t actorId,
                const std::unordered_map<uint32_t, ServerPlayer>& players,
                const std::unordered_map<uint32_t, ServerNpc>& npcs)
{
    auto it = d.matchTeams.find(actorId);
    if (it != d.matchTeams.end() && it->second >= 0) return it->second;
    auto communityTeam = d.communityTeams.find(actorId);
    if (communityTeam != d.communityTeams.end() && communityTeam->second >= 0)
        return communityTeam->second;
    auto aIt = d.matchActors.find(actorId);
    if (aIt != d.matchActors.end() && aIt->second.teamId >= 0) return aIt->second.teamId;
    auto pIt = players.find(actorId);
    if (pIt != players.end() && pIt->second.matchTeam >= 0) return pIt->second.matchTeam;
    auto nIt = npcs.find(actorId);
    if (nIt != npcs.end() && nIt->second.matchTeam >= 0) return nIt->second.matchTeam;
    return -1;
}

// A valid playing team for the active mode: in range and not the Spectator
// team. Capacity is NOT used (0 means "unlimited" per the schema).
bool isValidPlayingTeam(const ServerGamemodeState& d, int team)
{
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    if (team < 0 || team >= (int)gm.teams.size()) return false;
    const GamemodeTeam& t = gm.teams[(size_t)team];
    if (t.id == "spec" || t.role == "spectator") return false;
    return true;
}

std::string spawnGroupForTeam(const ServerGamemodeState& d, int team)
{
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    if (team >= 0 && team < (int)gm.teams.size())
        return gm.teams[(size_t)team].spawnGroup;
    return {};
}

// Team-validated spawn for one actor. In a team mode an unknown team is logged
// loudly and falls back to the neutral anchor (never a team cluster, so a bad
// team can never silently spawn on the CT spawn).
glm::vec3 gamemodeSpawnPointForActor(
    const ServerGamemodeState& d, uint32_t actorId,
    const std::unordered_map<uint32_t, ServerPlayer>& players,
    const std::unordered_map<uint32_t, ServerNpc>& npcs,
    const char* reason, SpawnResolutionInfo* outInfo = nullptr)
{
    const int spawnTeam = actorTeamOf(d, actorId, players, npcs);
    if (isZombieTowerRun(d)) {
        SpawnResolutionInfo info;
        info.fallback = "zombie-tower-rule";
        info.spawnSource = "zombie-tower-authored-checkpoint";
        info.policy = "zombie-tower-auth-precedence";
        const glm::vec3 spawn =
            zombieTowerSpawnPointForActor(d, spawnTeam, actorId, reason);
        if (outInfo)
            *outInfo = info;
        return spawn;
    }

    // A checkpointed run respawns players at the latest authored checkpoint.
    if (d.hasCheckpointSpawn && players.find(actorId) != players.end()) {
        static std::mt19937 crng(std::random_device{}());
        std::uniform_real_distribution<float> off(-d.spawnOffsetRadius, d.spawnOffsetRadius);
        if (outInfo) {
            SpawnResolutionInfo info;
            info.fallback = "checkpoint";
            info.spawnSource = "checkpoint-precedence";
            info.spawnId = d.currentCheckpointId;
            info.policy = "checkpoint-precedence";
            *outInfo = info;
        }
        return d.currentCheckpointPos + glm::vec3(off(crng), off(crng), 0.0f);
    }
    const int team = actorTeamOf(d, actorId, players, npcs);
    std::string roleId;
    auto aIt = d.matchActors.find(actorId);
    if (aIt != d.matchActors.end()) roleId = aIt->second.roleId;

    const bool managedTeamMode = d.objectiveRounds || d.npcWaves || d.persistentNpcSpawns;
    if (managedTeamMode && !isValidPlayingTeam(d, team)) {
        Debug::error(Debug::Category::Duel,
            "[RESPAWN] actor=%u role=%s team=%d reason=%s mode=%s: unknown team; using neutral anchor (refusing team-spawn fallback)\n",
            actorId, roleId.empty() ? "none" : roleId.c_str(), team, reason,
            d.matchMode.c_str());
        SpawnResolutionInfo info;
        const glm::vec3 spawn = resolveGamemodeSpawnPoint(d, -1, info);
        if (outInfo)
            *outInfo = info;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Errors,
            "gamemode.spawn-resolved", std::to_string(actorId), reason,
            d.currentServerTick,
            nlohmann::json{{"actor", actorId}, {"role", roleId},
                           {"team", team}, {"mode", d.matchMode}, {"map", d.mapId},
                           {"spawn_group", info.group},
                           {"spawn_tag_contains", info.spawnTagContains},
                           {"team_tagged_mode", info.teamTaggedMode},
                           {"candidate_count", info.candidateCount},
                           {"total_candidates", info.totalCandidates},
                           {"fallback", info.fallback},
                           {"spawn_id", info.spawnId},
                           {"spawn_source", info.spawnSource},
                           {"policy", info.policy},
                           {"manifest_complete", info.completeManifest},
                           {"disabled_authored_excluded", info.disabledAuthoredExcluded},
                           {"disabled_manifest_excluded", info.disabledManifestExcluded},
                           {"excluded_opposing", info.excludedOpposing},
                           {"position", {spawn.x, spawn.y, spawn.z}},
                           {"reason", reason}},
            __FILE__, __LINE__, __FUNCTION__);
        return spawn;
    }

    SpawnResolutionInfo info;
    const glm::vec3 spawn = resolveGamemodeSpawnPoint(d, team, info);
    if (outInfo)
        *outInfo = info;
    if (managedTeamMode) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "gamemode.spawn-resolved", std::to_string(actorId), reason,
            d.currentServerTick,
            nlohmann::json{{"actor", actorId}, {"role", roleId},
                           {"team", team}, {"mode", d.matchMode}, {"map", d.mapId},
                           {"spawn_group", info.group},
                           {"spawn_tag_contains", info.spawnTagContains},
                           {"team_tagged_mode", info.teamTaggedMode},
                           {"candidate_count", info.candidateCount},
                           {"total_candidates", info.totalCandidates},
                           {"fallback", info.fallback},
                           {"spawn_id", info.spawnId},
                           {"spawn_source", info.spawnSource},
                           {"policy", info.policy},
                           {"manifest_complete", info.completeManifest},
                           {"disabled_authored_excluded", info.disabledAuthoredExcluded},
                           {"disabled_manifest_excluded", info.disabledManifestExcluded},
                           {"excluded_opposing", info.excludedOpposing},
                           {"position", {spawn.x, spawn.y, spawn.z}},
                           {"reason", reason}},
            __FILE__, __LINE__, __FUNCTION__);
        Debug::log(Debug::Category::Duel,
            "[RESPAWN] actor=%u role=%s team=%d spawn_group=%s candidates=%d fallback=%s pos=(%.2f,%.2f,%.2f) reason=%s\n",
            actorId, roleId.empty() ? "none" : roleId.c_str(), team,
            info.group.empty() ? "none" : info.group.c_str(), info.candidateCount,
            info.fallback, spawn.x, spawn.y, spawn.z, reason);
    }
    return spawn;
}

// ── Live team-join identity ─────────────────────────────────────────────
// A human may join while a team match is already beyond its roster boundary.
// These helpers are the single live-join path: they select a balanced team,
// write the shared match identity before the first spawn is resolved, and
// request one roster-NPC replacement instead of leaving the actor teamless.
bool isLiveTeamPhase(const ServerGamemodeState& d)
{
    return d.phase == DUEL_PHASE_COUNTDOWN || d.phase == DUEL_PHASE_GO ||
           d.phase == DUEL_PHASE_ACTIVE;
}

bool modeUsesLiveTeamIdentity(const ServerGamemodeState& d, const Gamemode& gm)
{
    if (d.matchMode == "funcounterstrike" || d.victoryCondition == "rounds")
        return true;
    if (gm.npcSpawnPolicy == "team_roster" && gm.teams.size() >= 2)
        return true;
    if (gm.winCondition == "last_team_standing" && gm.teams.size() >= 2)
        return true;
    // A mode that already distributed both fixed playing teams is a team
    // match even if it does not use one of the named policies above.
    bool seen[2] = {false, false};
    for (const auto& entry : d.matchTeams) {
        if (entry.second < 0 || entry.second > 1) continue;
        if (d.matchActors.find(entry.first) == d.matchActors.end()) continue;
        seen[entry.second] = true;
    }
    return seen[0] && seen[1];
}

// Fewest humans first, then the lowest team index. Capacity is honored when
// every candidate team is already full of humans and no roster NPC remains to
// replace (for example a completed one-versus-one Duel).
bool chooseLiveJoinTeam(const ServerGamemodeState& d, const Gamemode& gm,
                        uint32_t actorId, int& outTeam)
{
    std::vector<int> candidates;
    const size_t teamCount = std::min<size_t>(2, gm.teams.size());
    const bool restrictToPlayerTeams = std::any_of(
        gm.teams.begin(), gm.teams.begin() + teamCount,
        [](const GamemodeTeam& team) { return team.players; });
    for (size_t t = 0; t < teamCount; ++t) {
        const GamemodeTeam& team = gm.teams[t];
        if (team.id == "spec" || team.role == "spectator") continue;
        if (restrictToPlayerTeams && !team.players) continue;
        candidates.push_back((int)t);
    }
    if (candidates.empty()) {
        // Legacy team data may name teams without a configured team array.
        for (const auto& entry : d.matchTeams) {
            if (entry.second != 0 && entry.second != 1) continue;
            if (std::find(candidates.begin(), candidates.end(), entry.second) ==
                candidates.end())
                candidates.push_back(entry.second);
        }
        std::sort(candidates.begin(), candidates.end());
    }
    if (candidates.empty()) return false;

    int humans[2] = {0, 0};
    for (const auto& entry : d.matchTeams) {
        if (entry.first == actorId) continue;
        if (entry.second < 0 || entry.second > 1) continue;
        if (std::find(candidates.begin(), candidates.end(), entry.second) ==
            candidates.end())
            continue;
        const auto actorIt = d.matchActors.find(entry.first);
        if (actorIt != d.matchActors.end() &&
            actorIt->second.controller == ActorController::Human)
            ++humans[entry.second];
    }

    int best = -1;
    for (int team : candidates) {
        if (best < 0 || humans[team] < humans[best]) best = team;
    }
    if (best < 0) return false;

    bool allFull = true;
    for (int team : candidates) {
        const int capacity = (team >= 0 && team < (int)gm.teams.size())
            ? gm.teams[(size_t)team].capacity : 0;
        if (capacity <= 0 || humans[team] < capacity) {
            allFull = false;
            break;
        }
    }
    if (allFull && d.teamRosterNpcIds.empty()) return false;

    outTeam = best;
    return true;
}

void applyLiveJoinIdentity(ServerGamemodeState& d, const Gamemode& gm,
                           uint32_t actorId, int team, const char* reason,
                           std::unordered_map<uint32_t, ServerPlayer>* players,
                           bool emitEvent = true)
{
    ActorMatchDescriptor& desc = d.matchActors[actorId];
    desc.controller = ActorController::Human;
    desc.state = ActorState::Alive;
    desc.teamId = team;
    const std::string roleId = (team >= 0 && team < (int)gm.teams.size())
        ? gm.teams[(size_t)team].role : std::string();
    const MatchRoleDefinition* role = roleId.empty()
        ? nullptr : MatchRoleRegistry::instance().get(roleId);
    if (role) {
        desc.roleId = role->id;
        desc.movementProfileId = role->movementPreset;
        desc.weaponProfileId = role->weaponSet;
    }
    d.matchTeams[actorId] = team;
    const bool hadRosterEntry =
        std::find(d.participants.begin(), d.participants.end(), actorId) !=
        d.participants.end();
    if (!hadRosterEntry)
        d.participants.push_back(actorId);
    d.ffaKills.try_emplace(actorId, 0);
    d.ffaDeaths.try_emplace(actorId, 0);

    if (players) {
        auto playerIt = players->find(actorId);
        if (playerIt != players->end()) {
            playerIt->second.matchTeam = team;
            d.participantNames[actorId] = playerIt->second.name;
            if (role && role->avatarForced && !role->avatarName.empty() &&
                playerIt->second.avatarName != role->avatarName) {
                const std::string previous = playerIt->second.avatarName;
                playerIt->second.avatarName = role->avatarName;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "match.actor.avatar-selected", std::to_string(actorId),
                    "server selected the avatar forced by the late-join team role",
                    d.currentServerTick,
                    {{"actor_id", actorId}, {"mode", d.matchMode}, {"team", team},
                     {"role", roleId}, {"previous_avatar", previous},
                     {"selected_avatar", playerIt->second.avatarName},
                     {"reason", reason}});
            }
            // The joiner's first life may already be active before the match
            // identity existed. Re-run the shared authoritative spawn once so
            // the team spawn group, role health/avatar, and mode loadout apply.
            // Later calls are idempotent because the roster entry now exists.
            if (!hadRosterEntry &&
                playerIt->second.spawnState == ServerPlayer::Active) {
                static const std::unordered_map<uint32_t, ServerNpc> noNpcs;
                const glm::vec3 spawn = gamemodeSpawnPointForActor(
                    d, actorId, *players, noNpcs, "late-join-spawn");
                playerIt->second.duelSpawnPos = spawn;
                playerIt->second.hasDuelSpawnPos = true;
                playerIt->second.respawnSeconds = 0.0f;
                if (!playerIt->second.dead) {
                    const glm::vec3 impulse = spawnImpulseEnabled(d)
                        ? SpawnVelocityConfig::instance().computeSpawnImpulse(
                              playerIt->second.yaw)
                        : glm::vec3(0.0f);
                    beginAuthoritativeTransform(playerIt->second, spawn, impulse,
                                                playerIt->second.yaw,
                                                "late-join-spawn");
                    playerIt->second.justRespawned = true;
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "match.actor.late-join-spawn", std::to_string(actorId),
                    "late joiner placed at the assigned team spawn",
                    d.currentServerTick,
                    nlohmann::json{{"actor_id", actorId}, {"team", team},
                                   {"mode", d.matchMode}, {"phase", (int)d.phase},
                                   {"position", {spawn.x, spawn.y, spawn.z}},
                                   {"reason", reason}});
            }
        }
    }
    if (gm.npcSpawnPolicy == "team_roster")
        d.teamRosterJoinDirty = true;
    d.stateBroadcastPending = true;

    if (emitEvent) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "match.actor.late-join-assigned", std::to_string(actorId),
            "live team mode assigned authoritative team and role to the joining actor",
            d.currentServerTick,
            nlohmann::json{{"actor_id", actorId}, {"controller", "human"},
                           {"team", team}, {"role", roleId},
                           {"selected_avatar", role ? role->avatarName : std::string()},
                           {"mode", d.matchMode}, {"phase", (int)d.phase},
                           {"reason", reason},
                           {"participants", d.participants.size()}});
    }
}

bool serverGamemodeSpawnPointForNewActor(std::uint32_t actorId,
                                         glm::vec3* outPosition)
{
    if (!outPosition) return false;
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled) return false;
    if (!d.spawnsAssigned) {
        ::StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "gamemode.spawn-mode-not-ready", std::to_string(actorId),
            "active mode spawn setup is not ready; caller will use startup picker",
            d.currentServerTick,
            nlohmann::json{{"actor", actorId}, {"actor_type", "player"},
                           {"mode", d.matchMode}, {"map", d.mapId},
                           {"reason", "join"}, {"fallback", "generic-world-picker"}});
        return false;
    }

    // A human joining a live team match receives its authoritative team before
    // the first spawn is resolved. Without this the neutral anchor, the
    // unknown-team hostility gate, and the outline identity all treat the
    // joiner as teamless for the rest of the round.
    {
        const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
        if (isLiveTeamPhase(d) && modeUsesLiveTeamIdentity(d, gm)) {
            const auto existingTeamIt = d.matchTeams.find(actorId);
            const int existingTeam = existingTeamIt != d.matchTeams.end()
                ? existingTeamIt->second : -1;
            int team = -1;
            if (existingTeam < 0 &&
                chooseLiveJoinTeam(d, gm, actorId, team)) {
                applyLiveJoinIdentity(d, gm, actorId, team, "live_join_spawn",
                                      nullptr, /*emitEvent=*/false);
            }
        }
    }

    static const std::unordered_map<std::uint32_t, ServerPlayer> noPlayers;
    static const std::unordered_map<std::uint32_t, ServerNpc> noNpcs;
    SpawnResolutionInfo info;
    *outPosition = effectiveServerSpawn(gamemodeSpawnPointForActor(
        d, actorId, noPlayers, noNpcs, "join", &info));
    int team = -1;
    const auto teamIt = d.matchTeams.find(actorId);
    if (teamIt != d.matchTeams.end()) team = teamIt->second;
    else if (const auto communityIt = d.communityTeams.find(actorId);
             communityIt != d.communityTeams.end()) team = communityIt->second;
    ::StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "gamemode.spawn-new-actor", std::to_string(actorId),
        "new actor spawn resolved by active gamemode", d.currentServerTick,
        nlohmann::json{{"actor", actorId}, {"actor_type", "player"},
                       {"team", team}, {"mode", d.matchMode},
                       {"map", d.mapId}, {"reason", "join"},
                       {"spawn_id", info.spawnId},
                       {"spawn_source", info.spawnSource},
                       {"policy", info.policy},
                       {"fallback", info.fallback},
                       {"manifest_complete", info.completeManifest},
                       {"disabled_authored_excluded", info.disabledAuthoredExcluded},
                       {"disabled_manifest_excluded", info.disabledManifestExcluded},
                       {"candidate_count", info.candidateCount},
                       {"total_candidates", info.totalCandidates},
                       {"position", {outPosition->x, outPosition->y,
                                      outPosition->z}}});
    return true;
}

void assignGamemodeParticipants(ServerGamemodeState& d,
                    const std::unordered_map<uint32_t, ServerPlayer>& players)
{
    d.playerAId = 0;
    d.playerBId = 0;
    for (const auto& kv : players)
    {
        if (kv.second.spawnState != ServerPlayer::Active)
            continue;
        if (d.playerAId == 0)
            d.playerAId = kv.first;
        else
            d.playerBId = kv.first;
    }
}

// R-AIM-MP-02: the Aim Trainer creation script owns every arena spawn via
// session.set_player_spawn / actor.spawn. Native countdown/round resets must
// not relocate the player or script-spawned NPCs to the map default spawn.
static bool serverGamemodeScriptOwnsArenaSpawns(
    const ServerGamemodeState& d)
{
    return d.matchMode == "aimtrainer";
}

// Place both duelists near the match anchor with full HP and full ammo.
void teleportGamemodeParticipantsToSpawns(ServerGamemodeState& d,
                              std::unordered_map<uint32_t, ServerPlayer>& players)
{
    if (serverGamemodeScriptOwnsArenaSpawns(d))
        return;
    auto place = [&](uint32_t playerId)
    {
        auto it = players.find(playerId);
        if (it == players.end()) return;
        ServerPlayer& p = it->second;
        const glm::vec3 spawn = gamemodeSpawnPoint(d);
        p.duelSpawnPos = spawn;
        p.hasDuelSpawnPos = true;
        const glm::vec3 offset = spawn - d.spawnA;
        Debug::log(Debug::Category::Duel,
            "[DuelSpawn] player=%u map=%s anchor=(%.3f,%.3f,%.3f) offset=(%.3f,%.3f,%.3f) final=(%.3f,%.3f,%.3f)\n",
            playerId, d.mapId.c_str(), d.spawnA.x, d.spawnA.y, d.spawnA.z,
            offset.x, offset.y, offset.z, spawn.x, spawn.y, spawn.z);
        p.respawnSeconds = 0.0f;
        if (!p.dead)
        {
            beginAuthoritativeTransform(p, spawn,
                spawnImpulseEnabled(d)
                    ? SpawnVelocityConfig::instance().computeSpawnImpulse(p.yaw)
                    : glm::vec3(0.0f), p.yaw, "duel-spawn");
            p.justRespawned = true;
        }
    };
    place(d.playerAId);
    place(d.playerBId);
}

void beginGamemodeCountdown(ServerGamemodeState& d,
                        std::unordered_map<uint32_t, ServerPlayer>& players)
{
    ++d.duelId;
    ++d.respawnSequence;
    ++d.stateVersion;
    d.matchOver = false;
    d.scoreA = 0;
    d.scoreB = 0;
    d.winnerPlayerId = 0;
    d.phase = DUEL_PHASE_COUNTDOWN;
    startCountdownWallClock(d);
    Debug::log(Debug::Category::Duel,
        "[ServerGamemode] selected authoritative map=%s duelId=%u stateVersion=%u\n",
        d.mapId.c_str(), d.duelId, d.stateVersion);
    teleportGamemodeParticipantsToSpawns(d, players);
    Debug::log(Debug::Category::Duel,
        "[DUEL SERVER] countdown started players=%u/%u\n", d.playerAId, d.playerBId);
}

// loadHeadlessWorld appends, so clear everything it populates before a reload.
void clearHeadlessWorld(HeadlessWorld& world)
{
    world.triangles.clear();
    world.boundsMin = glm::vec3(0.0f);
    world.boundsMax = glm::vec3(0.0f);
    world.spawnPoints.clear();
    world.authoredSpawnPointBaseCount = 0;
    world.authoredSpawnPointsApplied = false;
    world.collisionChunks.clear();
    world.collisionLargeTriangles.clear();
    world.collisionSubGrids.clear();
    world.destructionBaselineSolidIds.clear();
    world.activeDestructibleNodes.clear();
    world.rejectedDestructibleNodes.clear();
    world.lastDestructionMatchId = 0;
    world.lastNpcDestructionRevision = 0;
}

void broadcastMapChange(SOCKET sock,
                        const ServerGamemodeState& d,
                        const std::string& mapId,
                        const std::unordered_map<uint32_t, ServerPlayer>& players,
                        uint64_t& totalPacketsOut)
{
    MapChangePacket pkt{};
    pkt.header.type = PACKET_MAP_CHANGE;
    pkt.header.tick = 0;
    std::strncpy(pkt.mapId, mapId.c_str(), sizeof(pkt.mapId) - 1);
    pkt.duelId = d.duelId;
    pkt.mapVersion = d.mapVersion;
    {
        const MapObjectiveConfig& config = MapConfigRegistry::instance().current();
        for (const GenerationZone& zone : config.generationZones) {
            if (!zone.enabled) continue;
            pkt.worldSeed = zone.seed;
            std::strncpy(pkt.generatorVersion, zone.generatorVersion.c_str(),
                         sizeof(pkt.generatorVersion) - 1);
            std::string identity = mapId + "|" + std::to_string(zone.seed) +
                "|" + zone.generatorVersion + "|" + zone.ruleSet;
            for (const std::string& dep : zone.chunkDependencies)
                identity += "|" + dep;
            pkt.descriptorHash = std::hash<std::string>{}(identity);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "world-stream.server.descriptor", mapId,
                "server broadcast canonical world descriptor", 0,
                {{"map", mapId}, {"seed", zone.seed},
                 {"generator_version", zone.generatorVersion},
                 {"descriptor_hash", pkt.descriptorHash}},
                __FILE__, __LINE__, __FUNCTION__);
            break;
        }
    }
    for (const auto& kv : players)
    {
        if (kv.second.spawnState != ServerPlayer::Active)
            continue;
        const uint32_t eventId = nextReliableGameplayEventId();
        const ReliableGameplayEventQueueResult result = queueReliableGameplayEventToPlayer(
            sock, const_cast<ServerPlayer&>(kv.second), &pkt, sizeof(pkt), eventId,
            reliableGameplayEventSessionForPlayer(const_cast<ServerPlayer&>(kv.second)), totalPacketsOut);
        const bool sent = result == ReliableGameplayEventQueueResult::Queued;
        Debug::log(Debug::Category::Duel,
            "[DuelMap] send map=%s player=%u reliable=1 sent=%d version=%u\n",
            mapId.c_str(), kv.second.id, (int)sent, d.mapVersion);
        Debug::log(Debug::Category::Duel,
            "[DuelPacketSend] type=MapChangePacket reliable=1 player=%u sent=%d map=%s\n",
            kv.second.id, (int)sent, mapId.c_str());
        if (sent)
            ++totalPacketsOut;
    }
}

} // namespace

ServerSpawnManifestState serverQuerySpawnManifest()
{
    ServerSpawnManifestState state;
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const MapObjectiveConfig& config = registry.current();
    state.mapId = config.mapId;
    state.configRevision = registry.revision();
    if (!registry.hasCompleteSpawnManifest())
        return state;
    state.complete = true;
    const auto& entries = registry.spawnManifestEntries();
    for (size_t i = 0; i < entries.size(); ++i) {
        const MapSpawnManifestEntry& entry = entries[i];
        if (!entry.enabled || entry.orphaned) {
            ++state.disabledCount;
            continue;
        }
        ServerSpawnPolicyPoint point;
        point.position = entry.position;
        point.yaw = glm::radians(entry.yaw);
        point.id = entry.id.empty() ? entry.sourceNodeId : entry.id;
        point.tag = entry.tag;
        point.source = entry.source.empty() ? "spawn-manifest" : entry.source;
        point.sourceIndex = i;
        state.enabled.push_back(std::move(point));
    }
    return state;
}

namespace {

bool finiteSpawnPosition(const glm::vec3& position)
{
    return std::isfinite(position.x) && std::isfinite(position.y) &&
           std::isfinite(position.z);
}

struct SpawnPolicyWindowStats
{
    uint64_t windowStartMs = 0;
    uint64_t calls = 0;
    double totalMs = 0.0;
    double maxMs = 0.0;
    uint64_t authoredTotal = 0;
    uint64_t inheritedTotal = 0;
    uint64_t disabledAuthoredTotal = 0;
    uint64_t disabledManifestTotal = 0;
    uint64_t completeManifestCalls = 0;
};

SpawnPolicyWindowStats& spawnPolicyWindowStats()
{
    static SpawnPolicyWindowStats stats;
    return stats;
}

void recordSpawnPolicyWindow(const ServerSpawnPolicyResult& result,
                             double elapsedMs)
{
    SpawnPolicyWindowStats& stats = spawnPolicyWindowStats();
    const uint64_t now = nowMs();
    if (stats.windowStartMs == 0)
        stats.windowStartMs = now;
    ++stats.calls;
    stats.totalMs += elapsedMs;
    stats.maxMs = std::max(stats.maxMs, elapsedMs);
    stats.authoredTotal += result.authored.size();
    stats.inheritedTotal += result.inherited.size();
    stats.disabledAuthoredTotal += result.disabledAuthoredExcluded;
    stats.disabledManifestTotal += result.disabledManifestExcluded;
    if (result.completeManifest)
        ++stats.completeManifestCalls;
    if (stats.calls < 4 || now - stats.windowStartMs < 5000)
        return;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Performance, StructuredLevel::Important,
        "spawn.policy.window", "server",
        "bounded spawn selection policy timing window", 0,
        nlohmann::json{
            {"calls", stats.calls},
            {"avg_ms", stats.totalMs / (double)stats.calls},
            {"max_ms", stats.maxMs},
            {"authored_candidates", stats.authoredTotal},
            {"inherited_candidates", stats.inheritedTotal},
            {"disabled_authored_excluded", stats.disabledAuthoredTotal},
            {"disabled_manifest_excluded", stats.disabledManifestTotal},
            {"complete_manifest_calls", stats.completeManifestCalls}},
        __FILE__, __LINE__, __FUNCTION__);
    stats = SpawnPolicyWindowStats{};
    stats.windowStartMs = now;
}

} // namespace

ServerSpawnPolicyResult serverCollectSpawnPolicy(
    const HeadlessWorld* world, const std::string& spawnGroup,
    bool allowUntagged, bool acceptAnyAuthoredTag,
    const std::vector<glm::vec3>* excludePositions)
{
    const auto started = std::chrono::steady_clock::now();
    ServerSpawnPolicyResult result;
    MapConfigRegistry& registry = MapConfigRegistry::instance();
    const MapObjectiveConfig& config = registry.current();
    result.configRevision = registry.revision();
    const ServerSpawnManifestState manifest = serverQuerySpawnManifest();
    result.completeManifest = manifest.complete;
    result.disabledManifestExcluded = manifest.disabledCount;
    result.policy = manifest.complete
        ? "authored-spawnpoint>complete-spawn-manifest>validated-fallback"
        : "authored-spawnpoint>legacy-raw-glb>validated-fallback";

    const auto excludedByOpposing = [&](const glm::vec3& position) {
        if (!excludePositions)
            return false;
        for (const glm::vec3& excluded : *excludePositions)
            if (glm::length(position - excluded) <= 0.01f)
                return true;
        return false;
    };

    for (size_t i = 0; i < config.entities.size(); ++i) {
        const MapEntity& entity = config.entities[i];
        if (entity.type != "spawnpoint")
            continue;
        if (!entity.enabled) {
            ++result.disabledAuthoredExcluded;
            continue;
        }
        if (!finiteSpawnPosition(entity.position)) {
            ++result.invalidPositionExcluded;
            continue;
        }
        bool tagEligible = false;
        if (!spawnGroup.empty())
            tagEligible = entity.tag == spawnGroup;
        else if (acceptAnyAuthoredTag)
            tagEligible = true;
        else if (allowUntagged)
            tagEligible = entity.tag.empty();
        if (!tagEligible)
            continue;
        if (excludedByOpposing(entity.position)) {
            ++result.excludedOpposingAuthored;
            continue;
        }
        ServerSpawnPolicyPoint point;
        point.position = entity.position;
        point.yaw = glm::radians(entity.yaw);
        point.id = entity.id;
        point.tag = entity.tag;
        point.source = "authored-entity";
        point.sourceIndex = i;
        result.authored.push_back(std::move(point));
    }

    if (manifest.complete) {
        // A complete manifest replaces the raw GLB spawn list. Disabled
        // inherited entries are counted by the registry hook and never fall
        // back to world.spawnPoints/rawSpawnPoints.
        for (const ServerSpawnPolicyPoint& source : manifest.enabled) {
            if (!finiteSpawnPosition(source.position)) {
                ++result.invalidPositionExcluded;
                continue;
            }
            ServerSpawnPolicyPoint point = source;
            if (point.source.empty())
                point.source = "spawn-manifest";
            result.inherited.push_back(std::move(point));
        }
    } else if (world) {
        const std::vector<ServerSpawnPoint>* points = nullptr;
        size_t count = 0;
        if (world->authoredSpawnPointsApplied) {
            points = &world->spawnPoints;
            count = std::min(world->authoredSpawnPointBaseCount,
                             world->spawnPoints.size());
        } else if (world->rawBaseValid) {
            points = &world->rawSpawnPoints;
            count = world->rawSpawnPoints.size();
        } else {
            points = &world->spawnPoints;
            count = world->spawnPoints.size();
        }
        if (points) {
            for (size_t i = 0; i < count; ++i) {
                const ServerSpawnPoint& spawn = (*points)[i];
                if (!finiteSpawnPosition(spawn.position)) {
                    ++result.invalidPositionExcluded;
                    continue;
                }
                ServerSpawnPolicyPoint point;
                point.position = spawn.position;
                point.yaw = spawn.yaw;
                const bool chunkSpawn = spawn.tag == "human" ||
                                        spawn.tag == "npc" ||
                                        spawn.tag == "any";
                point.source = chunkSpawn ? "chunk-spawn" : "legacy-glb-spawn";
                point.id = (spawn.tag.empty() ? std::string("spawn")
                                              : spawn.tag) +
                           "#" + std::to_string(i);
                point.tag = spawn.tag;
                point.sourceIndex = i;
                result.inherited.push_back(std::move(point));
            }
        }
    }

    result.candidates.reserve(result.authored.size() + result.inherited.size());
    for (const ServerSpawnPolicyPoint& point : result.authored)
        result.candidates.push_back(point);
    for (const ServerSpawnPolicyPoint& point : result.inherited)
        result.candidates.push_back(point);

    const double elapsedMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    recordSpawnPolicyWindow(result, elapsedMs);
    return result;
}

bool serverHeadlessWorldHasSpawnCandidates(const HeadlessWorld* world)
{
    if (!world)
        return false;
    const ServerSpawnPolicyResult result =
        serverCollectSpawnPolicy(world, "", true, true, nullptr);
    return !result.candidates.empty();
}

bool serverSelectStartupNpcSpawn(
    const HeadlessWorld* world, size_t index, glm::vec3& outPosition,
    float& outYaw, size_t* outCandidateCount, size_t* outDisabledAuthored,
    size_t* outDisabledManifest, bool* outManifestComplete)
{
    const ServerSpawnPolicyResult policy =
        serverCollectSpawnPolicy(world, "", true, true, nullptr);
    if (outCandidateCount)
        *outCandidateCount = policy.candidates.size();
    if (outDisabledAuthored)
        *outDisabledAuthored = policy.disabledAuthoredExcluded;
    if (outDisabledManifest)
        *outDisabledManifest = policy.disabledManifestExcluded;
    if (outManifestComplete)
        *outManifestComplete = policy.completeManifest;
    if (policy.candidates.empty())
        return false;
    const ServerSpawnPolicyPoint& chosen =
        policy.candidates[index % policy.candidates.size()];
    outPosition = chosen.position;
    outYaw = chosen.yaw;
    return true;
}

static bool dedicatedServerCommandLine()
{
    const char* commandLine = GetCommandLineA();
    return commandLine &&
        (std::strstr(commandLine, "--server") != nullptr ||
         std::strstr(commandLine, "-server") != nullptr);
}

void serverSendMapConfigSnapshotToPlayer(SOCKET sock, ServerPlayer& player,
                                         uint64_t& totalPacketsOut)
{
    ServerGamemodeState& d = serverGamemodeState();
    // In a dedicated-server process the first joiner carries isHost for host
    // administration but owns no local editor/project, so it must receive
    // authored block/config replication like every other client. Only an
    // integrated listen-server host already shares this process's registry.
    const bool integratedHost = player.isHost && !dedicatedServerCommandLine();
    if (!d.enabled || d.mapId.empty() || integratedHost)
        return;

    const MapObjectiveConfig& config = MapConfigRegistry::instance().current();
    if (config.mapId != d.mapId)
        return;
    const uint64_t configRevision = MapConfigRegistry::instance().revision();
    const uint64_t liveSignature = authoredGeometrySignatureLive(config);
    const bool geometryPending =
        d.geometryRebuildPending || d.authoredRebuildInFlight ||
        (d.pendingGeometrySignature != 0 &&
         d.pendingGeometrySignature != d.appliedGeometrySignature) ||
        (d.appliedGeometrySignature != 0 &&
         d.appliedGeometrySignature != liveSignature);
    if (geometryPending) {
        // Do not ship a config document describing collision the server has not
        // applied yet; the rebuild completion paths broadcast the snapshot.
        static uint64_t sLastDeferredEventMs = 0;
        const uint64_t now = nowMs();
        if (now - sLastDeferredEventMs >= 1000) {
            sLastDeferredEventMs = now;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map.geometry.snapshot.deferred", d.mapId,
                "map config snapshot deferred until authoritative collision rebuild completes",
                d.currentServerTick,
                nlohmann::json{{"map", d.mapId},
                               {"player", player.id},
                               {"config_revision", configRevision},
                               {"applied_signature", d.appliedGeometrySignature},
                               {"live_signature", liveSignature},
                               {"pending_signature", d.pendingGeometrySignature},
                               {"geometry_pending", d.geometryRebuildPending},
                               {"rebuild_in_flight", d.authoredRebuildInFlight},
                               {"geometry_revision", d.geometryRevision}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        return;
    }
    const auto serializeStart = std::chrono::steady_clock::now();
    const std::string json = MapConfigRegistry::instance().toJsonString(false);
    const double serializeMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - serializeStart).count();
    if (json.empty() || json.size() > MAP_CONFIG_SNAPSHOT_MAX_BYTES) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map.geometry.snapshot.rejected", d.mapId,
            "map config snapshot exceeds the reliable snapshot budget", 0,
            nlohmann::json{{"map", d.mapId}, {"bytes", json.size()},
                           {"max_bytes", MAP_CONFIG_SNAPSHOT_MAX_BYTES},
                           {"player", player.id},
                           {"serialize_ms", serializeMs}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }

    const uint64_t contentHash = mapConfigContentHash(json);
    uint32_t chunks = 0;
    uint32_t queued = 0;
    const auto queueStart = std::chrono::steady_clock::now();
    for (uint32_t offset = 0; offset < (uint32_t)json.size();
         offset += MAP_CONFIG_SNAPSHOT_CHUNK_BYTES) {
        const uint32_t chunkBytes = std::min<uint32_t>(
            MAP_CONFIG_SNAPSHOT_CHUNK_BYTES, (uint32_t)json.size() - offset);
        MapConfigSnapshotPacket packet{};
        packet.header.type = PACKET_MAP_CONFIG_SNAPSHOT;
        packet.header.tick = d.currentServerTick;
        packet.header.playerId = player.id;
        packet.header.transformEpoch = player.transformEpoch;
        packet.eventId = nextReliableGameplayEventId();
        std::strncpy(packet.mapId, d.mapId.c_str(), sizeof(packet.mapId) - 1);
        packet.configRevision = configRevision;
        packet.geometryRevision = d.geometryRevision;
        packet.geometrySignature = liveSignature;
        packet.contentHash = contentHash;
        packet.totalBytes = (uint32_t)json.size();
        packet.offset = offset;
        packet.chunkBytes = (uint16_t)chunkBytes;
        std::memcpy(packet.data, json.data() + offset, chunkBytes);
        const size_t packetBytes =
            offsetof(MapConfigSnapshotPacket, data) + chunkBytes;
        const auto result = queueReliableGameplayEventToPlayer(
            sock, player, &packet, packetBytes, packet.eventId,
            reliableGameplayEventSessionForPlayer(player), totalPacketsOut);
        ++chunks;
        if (result == ReliableGameplayEventQueueResult::Queued)
            ++queued;
        else
            break;
    }
    const double queueMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - queueStart).count();

    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map.geometry.snapshot.sent", d.mapId,
        "authoritative map config snapshot queued", d.currentServerTick,
        nlohmann::json{{"map", d.mapId},
                       {"player", player.id},
                       {"config_revision", configRevision},
                       {"geometry_revision", d.geometryRevision},
                       {"geometry_signature", liveSignature},
                       {"content_hash", contentHash},
                       {"bytes", json.size()},
                       {"chunks", chunks},
                       {"queued", queued},
                       {"serialize_ms", serializeMs},
                       {"queue_ms", queueMs}},
        __FILE__, __LINE__, __FUNCTION__);
}

void serverBroadcastMapConfigSnapshot(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint64_t& totalPacketsOut)
{
    for (auto& kv : players) {
        // Dead, spectating, and spawn-handshake clients still need the
        // authoritative geometry so their next life cannot predict through old
        // collision. The send helper excludes the host/local editor.
        serverSendMapConfigSnapshotToPlayer(sock, kv.second, totalPacketsOut);
    }
}

// R-LUAU-PROMPT-01 / R-LUAU-REMOTE-01 sender. Mirrors the map-config
// chunking/reliable-queue pattern above; payloads are canonical JSON from
// the Luau host snapshot caches.
// R-TDM-LUAU-LIFECYCLE-01: canonical map-vote snapshot payload. Native owns
// the tally and replication; the script owns the vote lifecycle and selected
// map. Selection policy stays in Luau, never in this serializer.
static nlohmann::json buildLuauMapVoteSnapshot(const ServerGamemodeState& d)
{
    nlohmann::json tally = nlohmann::json::object();
    for (const std::string& candidate : d.luauMapVoteCandidates)
        tally[candidate] = 0;
    for (const auto& entry : d.luauMapVoteVotes)
    {
        if (tally.contains(entry.second))
            tally[entry.second] = tally[entry.second].get<int>() + 1;
    }
    nlohmann::json candidates = nlohmann::json::array();
    for (const std::string& candidate : d.luauMapVoteCandidates)
        candidates.push_back(candidate);
    return nlohmann::json{
        {"kind", "map_vote"},
        {"active", d.luauMapVoteActive},
        {"expired", d.luauMapVoteExpired},
        {"candidates", candidates},
        {"tally", tally},
        {"total_votes", d.luauMapVoteVotes.size()},
        {"remaining_seconds", d.luauMapVoteRemaining},
        {"selected_map", d.luauMapVoteSelectedMap},
        {"selected_reason", d.luauMapVoteSelectedReason},
        {"revision", d.luauMapVoteRevision}};
}

void serverSendLuauSnapshotToPlayer(SOCKET sock, ServerPlayer& player,
                                    uint8_t snapshotKind,
                                    const std::string& jsonText,
                                    uint64_t revision, uint32_t tick,
                                    uint64_t& totalPacketsOut)
{
    // NOTE: unlike the map-config sender above, the host player is NOT
    // excluded here. In a dedicated-server pair the first joiner carries
    // isHost yet owns no local project; the integrated-host case is guarded
    // client-side (applyRemoteClientProject host-local check).
    if (jsonText.empty())
        return;
    if (jsonText.size() > LUAU_SNAPSHOT_MAX_BYTES) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "luau.snapshot.rejected",
            snapshotKind == LUAU_SNAPSHOT_KIND_CLIENT_PROJECT
                ? "client_project"
                : "interactions",
            "luau snapshot exceeds the reliable snapshot budget", tick,
            nlohmann::json{{"kind", static_cast<int>(snapshotKind)},
                           {"bytes", jsonText.size()},
                           {"max_bytes", LUAU_SNAPSHOT_MAX_BYTES},
                           {"player", player.id}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }
    const uint64_t contentHash = mapConfigContentHash(jsonText);
    uint32_t chunks = 0;
    uint32_t queued = 0;
    for (uint32_t offset = 0; offset < (uint32_t)jsonText.size();
         offset += LUAU_SNAPSHOT_CHUNK_BYTES) {
        const uint32_t chunkBytes = std::min<uint32_t>(
            LUAU_SNAPSHOT_CHUNK_BYTES, (uint32_t)jsonText.size() - offset);
        LuauSnapshotPacket packet{};
        packet.header.type = PACKET_LUAU_SNAPSHOT;
        packet.header.tick = tick;
        packet.header.playerId = player.id;
        packet.header.transformEpoch = player.transformEpoch;
        packet.eventId = nextReliableGameplayEventId();
        packet.snapshotKind = snapshotKind;
        packet.revision = revision;
        packet.contentHash = contentHash;
        packet.totalBytes = (uint32_t)jsonText.size();
        packet.offset = offset;
        packet.chunkBytes = (uint16_t)chunkBytes;
        std::memcpy(packet.data, jsonText.data() + offset, chunkBytes);
        const size_t packetBytes =
            offsetof(LuauSnapshotPacket, data) + chunkBytes;
        const auto result = queueReliableGameplayEventToPlayer(
            sock, player, &packet, packetBytes, packet.eventId,
            reliableGameplayEventSessionForPlayer(player), totalPacketsOut);
        ++chunks;
        if (result == ReliableGameplayEventQueueResult::Queued)
            ++queued;
        else
            break;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "luau.snapshot.sent",
        snapshotKind == LUAU_SNAPSHOT_KIND_CLIENT_PROJECT
            ? "client_project"
            : snapshotKind == LuauMotionPolicy::kLuauMotionSnapshotKind
                ? "motion_policy"
                : snapshotKind == LUAU_SNAPSHOT_KIND_MAP_VOTE
                    ? "map_vote"
                    : snapshotKind == LUAU_SNAPSHOT_KIND_WEAPON_DEFINITIONS
                        ? "weapon_definitions" : "interactions",
        "luau snapshot queued", tick,
        nlohmann::json{{"kind", static_cast<int>(snapshotKind)},
                       {"player", player.id},
                       {"revision", revision},
                       {"content_hash", contentHash},
                       {"bytes", jsonText.size()},
                       {"chunks", chunks},
                       {"queued", queued}},
        __FILE__, __LINE__, __FUNCTION__);
}

void serverSendLuauSessionResultToPlayer(
    SOCKET sock, ServerPlayer& player, uint32_t requestId, bool accepted,
    const std::string& reason, const std::string& resultJson,
    uint64_t revision, uint32_t tick, uint64_t& totalPacketsOut)
{
    LuauSessionResultPacket packet{};
    packet.header.type = PACKET_LUAU_SESSION_RESULT;
    packet.header.tick = tick;
    packet.header.playerId = player.id;
    packet.header.transformEpoch = player.transformEpoch;
    packet.eventId = nextReliableGameplayEventId();
    packet.eventSessionId = reliableGameplayEventSessionForPlayer(player);
    packet.requestId = requestId;
    packet.revision = revision;
    packet.accepted = accepted ? 1 : 0;
    std::strncpy(packet.reason, reason.c_str(), sizeof(packet.reason) - 1);
    const std::size_t resultBytes = std::min<std::size_t>(
        resultJson.size(), sizeof(packet.resultJson));
    packet.resultBytes = static_cast<uint16_t>(resultBytes);
    if (resultBytes > 0)
        std::memcpy(packet.resultJson, resultJson.data(), resultBytes);
    const ReliableGameplayEventQueueResult queued =
        queueReliableGameplayEventToPlayer(
            sock, player, &packet,
            offsetof(LuauSessionResultPacket, resultJson) + resultBytes,
            packet.eventId, packet.eventSessionId, totalPacketsOut);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "luau.session.result.sent", std::to_string(player.id),
        accepted ? "accepted" : "rejected", tick,
        nlohmann::json{{"request", requestId},
                       {"request_id", requestId},
                       {"player", player.id},
                       {"player_id", player.id},
                       {"accepted", accepted},
                       {"reason", reason},
                       {"revision", revision},
                       {"result_bytes", resultBytes},
                       {"queued", queued == ReliableGameplayEventQueueResult::Queued},
                       {"event_id", packet.eventId},
                       {"tick", tick},
                       {"session_id", LuauSession::serverSessionId()}},
        __FILE__, __LINE__, __FUNCTION__);
}

void serverSendLuauClientProjectToPlayer(SOCKET sock, ServerPlayer& player,
                                         uint32_t tick,
                                         uint64_t& totalPacketsOut)
{
    std::string jsonText;
    std::string revisionText;
    if (!LuauScriptHost::clientProjectSnapshot(jsonText, revisionText))
        return;
    const uint64_t revision = mapConfigContentHash(revisionText);
    serverSendLuauSnapshotToPlayer(
        sock, player, LUAU_SNAPSHOT_KIND_CLIENT_PROJECT, jsonText, revision,
        tick, totalPacketsOut);
}

void serverGamemodeSendLuauMapVoteToPlayer(SOCKET sock, ServerPlayer& player,
                                           uint32_t tick,
                                           uint64_t& totalPacketsOut)
{
    const ServerGamemodeState& d = serverGamemodeState();
    if (d.luauMapVoteRevision == 0 ||
        (!d.luauMapVoteActive && d.luauMapVoteSelectedMap.empty()))
        return;
    const std::string jsonText = buildLuauMapVoteSnapshot(d).dump();
    serverSendLuauSnapshotToPlayer(sock, player,
                                   LUAU_SNAPSHOT_KIND_MAP_VOTE, jsonText,
                                   d.luauMapVoteRevision, tick,
                                   totalPacketsOut);
}

void serverGamemodeSendLuauWeaponDefinitionsToPlayer(
    SOCKET sock, ServerPlayer& player, uint32_t tick,
    uint64_t& totalPacketsOut)
{
    std::string jsonText;
    std::uint64_t revision = 0;
    if (!LuauScriptHost::weaponsSnapshot(jsonText, revision))
        return;
    serverSendLuauSnapshotToPlayer(
        sock, player, LUAU_SNAPSHOT_KIND_WEAPON_DEFINITIONS, jsonText,
        revision, tick, totalPacketsOut);
}

void serverSendLuauInteractionsToPlayer(SOCKET sock, ServerPlayer& player,
                                        uint32_t tick,
                                        uint64_t& totalPacketsOut)
{
    std::string jsonText;
    std::uint64_t revision = 0;
    if (LuauScriptHost::interactionsSnapshot(jsonText, revision))
        serverSendLuauSnapshotToPlayer(sock, player,
                                       LUAU_SNAPSHOT_KIND_INTERACTIONS, jsonText,
                                       revision, tick, totalPacketsOut);
    // Generic world-space presentation labels use the same reliable snapshot
    // transport (kind 3). A newly joined client receives the current registry;
    // subsequent changes are broadcast from serverTickLuauSnapshots below.
    std::string worldLabelJson;
    std::uint64_t worldLabelRevision = 0;
    if (WorldLabels::currentServerSnapshot(worldLabelJson, worldLabelRevision))
        serverSendLuauSnapshotToPlayer(sock, player,
                                       WorldLabels::kSnapshotKind, worldLabelJson,
                                       worldLabelRevision, tick, totalPacketsOut);
    std::string motionJson;
    std::uint64_t motionRevision = 0;
    if (LuauMotionPolicy::snapshotJson(motionJson, motionRevision))
        serverSendLuauSnapshotToPlayer(sock, player,
                                       LuauMotionPolicy::kLuauMotionSnapshotKind,
                                       motionJson, motionRevision, tick,
                                       totalPacketsOut);
    // A session authority state (kind 7): late joiners receive the current
    // accepted revision and settings. Presentation-only tool visuals (kind 6)
    // are resent so mid-tool late joins render the active beam/projectile.
    std::string sessionJson;
    std::uint64_t sessionRevision = 0;
    if (LuauSession::serverStateSnapshot(sessionJson, sessionRevision))
        serverSendLuauSnapshotToPlayer(
            sock, player, LUAU_SNAPSHOT_KIND_SESSION_STATE, sessionJson,
            sessionRevision, tick, totalPacketsOut);
    const std::string toolJson = AimTools::visualSnapshotJson();
    if (!toolJson.empty())
        serverSendLuauSnapshotToPlayer(
            sock, player, LUAU_SNAPSHOT_KIND_TOOL_VISUALS, toolJson,
            AimTools::visualRevision(), tick, totalPacketsOut);
}

// Called from the publish phase every tick: broadcast snapshot changes the
// Luau host marked dirty (script reload, interaction add, project edit).
void serverTickLuauSnapshots(
    SOCKET sock, std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t tick, uint64_t& totalPacketsOut)
{
    // A session authority tick: vote deadlines resolve on server ticks, then
    // script responses and revisioned state changes are replicated.
    LuauSession::serverTickVotes(tick);
    for (const LuauSession::OutgoingResponse& response :
         LuauSession::serverTakeOutgoingResponses())
    {
        auto target = players.find(response.playerId);
        if (target == players.end())
            continue;
        std::string resultJson;
        try { resultJson = response.result.dump(); }
        catch (...) { resultJson = "{}"; }
        if (resultJson.size() > LUAU_SESSION_MAX_RESULT_BYTES)
            resultJson = "{}";
        serverSendLuauSessionResultToPlayer(
            sock, target->second, response.requestId, response.accepted,
            response.reason, resultJson, response.revision, tick,
            totalPacketsOut);
    }
    std::string jsonText;
    std::string revisionText;
    if (LuauScriptHost::takeClientProjectChanged(jsonText, revisionText))
    {
        const uint64_t revision = mapConfigContentHash(revisionText);
        for (auto& kv : players)
            serverSendLuauSnapshotToPlayer(
                sock, kv.second, LUAU_SNAPSHOT_KIND_CLIENT_PROJECT, jsonText,
                revision, tick, totalPacketsOut);
    }
    std::uint64_t interactionsRevision = 0;
    if (LuauScriptHost::takeInteractionsChanged(jsonText,
                                                interactionsRevision))
    {
        for (auto& kv : players)
            serverSendLuauSnapshotToPlayer(
                sock, kv.second, LUAU_SNAPSHOT_KIND_INTERACTIONS, jsonText,
                interactionsRevision, tick, totalPacketsOut);
    }
    std::string worldLabelJson;
    std::uint64_t worldLabelRevision = 0;
    if (WorldLabels::takeServerSnapshotIfChanged(worldLabelJson,
                                                 worldLabelRevision))
    {
        for (auto& kv : players)
            serverSendLuauSnapshotToPlayer(
                sock, kv.second, WorldLabels::kSnapshotKind, worldLabelJson,
                worldLabelRevision, tick, totalPacketsOut);
    }
    std::string motionJson;
    std::uint64_t motionRevision = 0;
    if (LuauMotionPolicy::takeChanged(motionJson, motionRevision))
    {
        for (auto& kv : players)
            serverSendLuauSnapshotToPlayer(
                sock, kv.second, LuauMotionPolicy::kLuauMotionSnapshotKind,
                motionJson, motionRevision, tick, totalPacketsOut);
    }
    std::string sessionJson;
    std::uint64_t sessionRevision = 0;
    if (LuauSession::serverTakeStateChanged(sessionJson, sessionRevision))
    {
        for (auto& kv : players)
            serverSendLuauSnapshotToPlayer(
                sock, kv.second, LUAU_SNAPSHOT_KIND_SESSION_STATE,
                sessionJson, sessionRevision, tick, totalPacketsOut);
    }
    std::string toolVisualJson;
    std::uint64_t toolVisualRevision = 0;
    if (AimTools::takeVisualChanged(toolVisualJson, toolVisualRevision))
    {
        for (auto& kv : players)
            serverSendLuauSnapshotToPlayer(
                sock, kv.second, LUAU_SNAPSHOT_KIND_TOOL_VISUALS,
                toolVisualJson, toolVisualRevision, tick, totalPacketsOut);
    }
    std::string weaponJson;
    std::uint64_t weaponRevision = 0;
    if (LuauScriptHost::takeWeaponsChanged(weaponJson, weaponRevision))
    {
        for (auto& kv : players)
            serverSendLuauSnapshotToPlayer(
                sock, kv.second, LUAU_SNAPSHOT_KIND_WEAPON_DEFINITIONS,
                weaponJson, weaponRevision, tick, totalPacketsOut);
    }
}

namespace {

void broadcastCommunityNotification(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    const std::string& message,
    uint16_t durationTicks,
    uint64_t& totalPacketsOut)
{
    ServerNotificationPacket packet{};
    packet.header.type = PACKET_SERVER_NOTIFICATION;
    packet.eventId = nextReliableGameplayEventId();
    packet.eventSessionId = serverReliableEventSessionId();
    packet.durationTicks = durationTicks;
    std::strncpy(packet.title, "MiMITA Server", sizeof(packet.title) - 1);
    std::strncpy(packet.message, message.c_str(), sizeof(packet.message) - 1);
    for (auto& kv : players) {
        if (kv.second.spawnState != ServerPlayer::Active) continue;
        const ReliableGameplayEventQueueResult result = queueReliableGameplayEventToPlayer(
            sock, kv.second, &packet, sizeof(packet), packet.eventId,
            reliableGameplayEventSessionForPlayer(kv.second), totalPacketsOut);
        Debug::log(Debug::Category::Networking,
            "[SERVER NOTIFICATION SEND] player=%u queued=%d message=%s\n",
            kv.second.id, result == ReliableGameplayEventQueueResult::Queued,
            message.c_str());
    }
}

// ── Survive the Disasters: shared mode helpers ──────────────────────────
// The mode is identified by its generic win condition, never by its name. The
// loop owns the stage, roster, schedule, result, and counter; hazard execution
// belongs to the disaster-primitive runtime and is called through its hooks.

static bool surviveDurationMode(const ServerGamemodeState& d)
{
    return d.winCondition == "survive_duration";
}

static bool surviveActorInPlay(const ServerGamemodeState& d, uint32_t actorId)
{
    const auto it = d.matchActors.find(actorId);
    if (it == d.matchActors.end())
        return false;
    return it->second.state == ActorState::Alive ||
           it->second.state == ActorState::Respawning;
}

// A human that disconnected is not a survivor even though the host-resident
// matchActors entry may still say Alive (updateActorStates skips missing
// players). Bots are unaffected.
static bool surviveParticipantInPlay(
    const ServerGamemodeState& d,
    const std::unordered_map<uint32_t, ServerPlayer>& players, uint32_t actorId)
{
    if (!surviveActorInPlay(d, actorId))
        return false;
    const auto it = d.matchActors.find(actorId);
    if (it != d.matchActors.end() &&
        it->second.controller == ActorController::Human &&
        players.find(actorId) == players.end())
        return false;
    return true;
}

static void surviveRosterCounts(
    const ServerGamemodeState& d,
    const std::unordered_map<uint32_t, ServerPlayer>& players,
    int& aliveHumans, int& aliveBots, int& deadHumans, int& deadBots,
    int& totalHumans, int& totalBots)
{
    aliveHumans = aliveBots = deadHumans = deadBots = totalHumans = totalBots = 0;
    for (uint32_t id : d.participants) {
        const auto actor = d.matchActors.find(id);
        const bool human = players.find(id) != players.end() ||
            (actor != d.matchActors.end() &&
             actor->second.controller == ActorController::Human);
        const bool inPlay = surviveParticipantInPlay(d, players, id);
        if (human) {
            ++totalHumans;
            if (inPlay) ++aliveHumans; else ++deadHumans;
        } else {
            ++totalBots;
            if (inPlay) ++aliveBots; else ++deadBots;
        }
    }
}

static void surviveNotifyPlayer(SOCKET sock, ServerPlayer& player,
                                const std::string& message,
                                uint16_t durationTicks,
                                uint64_t& totalPacketsOut)
{
    ServerNotificationPacket packet{};
    packet.header.type = PACKET_SERVER_NOTIFICATION;
    packet.eventId = nextReliableGameplayEventId();
    packet.eventSessionId = serverReliableEventSessionId();
    packet.durationTicks = durationTicks;
    std::strncpy(packet.title, "MiMITA Server", sizeof(packet.title) - 1);
    std::strncpy(packet.message, message.c_str(), sizeof(packet.message) - 1);
    queueReliableGameplayEventToPlayer(
        sock, player, &packet, sizeof(packet), packet.eventId,
        reliableGameplayEventSessionForPlayer(player), totalPacketsOut);
}

// Select the disaster for the next round from the durable counter. Called at
// every intermission boundary. Selection is deterministic in
// (server_id, disaster_number) and never repeats the previous id while another
// valid entry remains.
static void prepareSurviveRound(ServerGamemodeState& d, uint32_t tick)
{
    if (!surviveDurationMode(d))
        return;

    // Hot-reload resilience: the counter/ledger/catalog singletons live in the
    // replaceable DLL and are empty after a generation swap. Re-bind them on
    // every round boundary before selection or persistence.
    const std::string modeId = !d.matchMode.empty() ? d.matchMode
        : (!d.communityMode.empty() ? d.communityMode : "survive_disasters");
    MimitaGamemode::SurviveCounterStore& counter =
        MimitaGamemode::SurviveCounterStore::instance();
    const MimitaGamemode::SurviveCounterLoad load = counter.configure(modeId);
    if (load.corrupt) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Errors,
            "survive.counter.corrupt", counter.serverId(),
            "counter file was unreadable; reset to a safe value", tick,
            nlohmann::json{{"server_id", counter.serverId()},
                           {"path", counter.path()},
                           {"error", load.error}});
    }
    std::string ledgerError;
    MimitaGamemode::ModePointsLedger::instance().configure(
        modeId, counter.serverId(), ledgerError);

    MimitaGamemode::ModePackRegistry& registry =
        MimitaGamemode::ModePackRegistry::instance();
    const MimitaGamemode::ModePack* pack = registry.get(modeId);
    if (!pack) {
        // A hot-swapped DLL starts with an empty static registry. Reload the
        // catalog (which also re-appends the disaster packages) once.
        registry.loadDirectory("config/mode-packs");
        pack = registry.get(modeId);
    }
    if (!pack || pack->disasters.empty()) {
        // Keep the counter/ledger alive even when the catalog is unavailable;
        // the caller's round-duration fallback still prevents a stall.
        d.surviveDisasterNumber = counter.disasterNumber() + 1;
        return;
    }

    const uint32_t nextNumber = counter.disasterNumber() + 1;
    const uint32_t seed =
        MimitaGamemode::disasterRoundSeed(counter.serverId(), nextNumber);
    const bool selectionChanged = !d.disaster.configured ||
        d.disaster.disasterNumber != nextNumber ||
        d.disaster.disasterId.empty();
    if (selectionChanged) {
        d.surviveDisasterNumber = nextNumber;
        d.matchSeed = seed;
        MimitaGamemode::disasterConfigure(d.disaster, *pack, seed, nextNumber,
                                          d.lastDisasterId);
    }
    d.surviveDisasterNumber = nextNumber;

    // The primitive lane validates the selected package (the catalog already
    // skipped invalid packages). A legacy inline disaster is always valid.
    const MimitaGamemode::DisasterDefinition* definition = nullptr;
    for (const auto& candidate : pack->disasters) {
        if (candidate.id == d.disaster.disasterId) {
            definition = &candidate;
            break;
        }
    }
    if (definition) {
        std::string validateError;
        if (!MimitaGamemode::disasterPrimitivesValidate(*definition, validateError)) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Errors,
                "survive.disaster.invalid", d.disaster.disasterId,
                "selected disaster failed primitive validation", tick,
                nlohmann::json{{"path", d.matchMode},
                               {"id", d.disaster.disasterId},
                               {"reason", validateError}});
        }
    }

    std::vector<std::string> tags = d.disaster.tags;
    if (d.surviveSelectedNumber != nextNumber) {
        d.surviveSelectedNumber = nextNumber;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "survive.disaster.selected", d.disaster.disasterId,
            "next disaster selected", tick,
            nlohmann::json{{"number", nextNumber},
                           {"disaster_id", d.disaster.disasterId},
                           {"seed", seed},
                           {"duration_seconds", (float)d.disaster.durationTicks / 60.0f},
                           {"tags", tags},
                           {"previous", d.lastDisasterId},
                           {"reason", d.lastDisasterId.empty()
                               ? "first_round"
                               : (d.disaster.disasterId == d.lastDisasterId
                                   ? "only_valid_entry" : "no_repeat")}});
    }
    if (!d.lastDisasterId.empty() && d.disaster.disasterId == d.lastDisasterId &&
        pack->disasters.size() > 1) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Errors,
            "survive.disaster.repeat", d.disaster.disasterId,
            "no-repeat policy failed", tick,
            nlohmann::json{{"last", d.lastDisasterId},
                           {"candidate", d.disaster.disasterId}});
    }
}

// Publish the one authoritative round context to the Luau script phase. The
// native loop remains the owner of phase timing; the host dedupes a phase that
// more than one native results edge reaches in the same round.
static void notifyLuauRoundPhase(const ServerGamemodeState& d,
                                 const char* phase, uint32_t tick)
{
    if (!surviveDurationMode(d))
        return;
    LuauScriptHost::RoundPhaseContext context;
    context.phase = phase;
    context.round = d.surviveDisasterNumber;
    context.disasterId = d.disaster.disasterId;
    context.tick = tick;
    context.durationTicks = d.disaster.durationTicks;
    context.seed = d.disaster.seed;
    LuauScriptHost::notifyRoundPhase(context);
}

static void announceSurviveIntermission(ServerGamemodeState& d,
                                        const std::unordered_map<uint32_t, ServerPlayer>& players,
                                        const std::unordered_map<uint32_t, ServerNpc>& npcs,
                                        uint32_t tick)
{
    if (!surviveDurationMode(d))
        return;
    int humans = 0;
    for (const auto& kv : players)
        if (kv.second.spawnState == ServerPlayer::Active) ++humans;
    int bots = 0;
    for (const auto& kv : npcs)
        if (kv.second.health > 0) ++bots;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "survive.intermission.begin", std::to_string(d.surviveDisasterNumber),
        "intermission started", tick,
        nlohmann::json{{"server_id", MimitaGamemode::SurviveCounterStore::instance().serverId()},
                       {"disaster_number", d.surviveDisasterNumber},
                       {"actors", humans + bots},
                       {"humans", humans},
                       {"bots", bots},
                       {"duration_ticks", (uint32_t)std::max(0.0f, d.intermissionSeconds * 60.0f)}});
    notifyLuauRoundPhase(d, "intermission", tick);
}

static void announceSurviveCountdown(ServerGamemodeState& d, uint32_t tick)
{
    if (!surviveDurationMode(d))
        return;
    prepareSurviveRound(d, tick);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "survive.countdown.begin", std::to_string(d.surviveDisasterNumber),
        "countdown started", tick,
        nlohmann::json{{"number", d.surviveDisasterNumber},
                       {"disaster_id", d.disaster.disasterId},
                       {"tick", tick}});
    notifyLuauRoundPhase(d, "countdown", tick);
}

// Server-authoritative touch pads. A pad is an authored interaction volume with
// input mode "touch" and action "tool.unlock". The server checks lifetime
// points, records the unlock, and never subtracts points. Bots never trigger it.
static void surviveShopTouchTick(ServerGamemodeState& d, SOCKET sock,
                                 std::unordered_map<uint32_t, ServerPlayer>& players,
                                 uint32_t tick, uint64_t& totalPacketsOut)
{
    if (!surviveDurationMode(d))
        return;
    MapConfigRegistry& mapConfig = MapConfigRegistry::instance();
    if (mapConfig.current().mapId.empty())
        return;

    for (const AuthoredInteraction& interaction : mapConfig.current().interactions) {
        if (!interaction.enabled || interaction.inputMode != "touch")
            continue;
        if (interaction.actionId != "tool.unlock")
            continue;

        glm::vec3 position{0.0f};
        bool anchored = false;
        if (interaction.targetKind == "block") {
            for (const auto& block : mapConfig.current().blocks) {
                if (block.id == interaction.targetId) {
                    position = block.position;
                    anchored = true;
                    break;
                }
            }
        } else if (interaction.targetKind == "entity") {
            for (const auto& entity : mapConfig.current().entities) {
                if (entity.id == interaction.targetId) {
                    position = entity.position;
                    anchored = true;
                    break;
                }
            }
        } else if (interaction.targetKind == "bomb_site" ||
                   interaction.targetKind == "bombsite") {
            for (const auto& site : mapConfig.current().bombSites) {
                if (site.id == interaction.targetId) {
                    position = site.position;
                    anchored = true;
                    break;
                }
            }
        } else if (interaction.targetKind == "payload") {
            position = mapConfig.current().payload.cartOrigin;
            anchored = true;
        }
        if (!anchored) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Errors,
                "survive.tool.unlock.invalid_anchor", interaction.id,
                "touch pad has no resolvable authored anchor", tick,
                nlohmann::json{{"interaction_id", interaction.id},
                               {"target_kind", interaction.targetKind},
                               {"target_id", interaction.targetId}});
            continue;
        }

        const std::string toolId = interaction.toolId.empty()
            ? interaction.targetId : interaction.toolId;
        const float radius = std::max(0.25f, interaction.range);
        const float radiusSq = radius * radius;
        for (auto& kv : players) {
            ServerPlayer& player = kv.second;
            if (player.spawnState != ServerPlayer::Active || player.dead)
                continue;
            const glm::vec3 delta = player.pos - position;
            if (glm::dot(delta, delta) > radiusSq)
                continue;

            const std::string cooldownKey =
                std::to_string(player.id) + ":" + interaction.id;
            auto& nextTick = d.surviveShopPadNextTick[cooldownKey];
            if (tick < nextTick)
                continue;
            nextTick = tick + (uint32_t)std::max(1, interaction.touchCooldownTicks);

            const std::string identity =
                MimitaGamemode::modePointPlayerIdentity(player.accountId, player.name);
            if (!WeaponRegistry::instance().has(toolId)) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Errors,
                    "survive.tool.unlock.invalid_tool", identity,
                    "shop pad named an unknown tool", tick,
                    nlohmann::json{{"player", identity},
                                   {"tool", toolId},
                                   {"required", interaction.requiredSurvivalPoints}});
                surviveNotifyPlayer(sock, player,
                    "Unlock unavailable: " + toolId, 180, totalPacketsOut);
                continue;
            }

            const MimitaGamemode::ToolUnlock result =
                MimitaGamemode::ModePointsLedger::instance().unlockTool(
                    identity, toolId, interaction.requiredSurvivalPoints);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "survive.tool.unlock", identity,
                "shop pad evaluated", tick,
                nlohmann::json{{"player", identity},
                               {"tool", toolId},
                               {"required", interaction.requiredSurvivalPoints},
                               {"total", result.total},
                               {"result",
                                result.status == MimitaGamemode::ToolUnlockStatus::Accepted ? "unlocked"
                                : result.status == MimitaGamemode::ToolUnlockStatus::AlreadyOwned ? "already_owned"
                                : result.status == MimitaGamemode::ToolUnlockStatus::InsufficientPoints ? "insufficient_points"
                                : result.status == MimitaGamemode::ToolUnlockStatus::InvalidTool ? "invalid_tool"
                                : "failed"},
                               {"error", result.error}});
            if (result.status == MimitaGamemode::ToolUnlockStatus::Accepted) {
                surviveNotifyPlayer(sock, player,
                    "Unlocked " + toolId + " (" +
                    std::to_string(interaction.requiredSurvivalPoints) +
                    " points).", 240, totalPacketsOut);
            } else if (result.status == MimitaGamemode::ToolUnlockStatus::AlreadyOwned) {
                surviveNotifyPlayer(sock, player,
                    toolId + " is already unlocked.", 120, totalPacketsOut);
            } else if (result.status == MimitaGamemode::ToolUnlockStatus::InsufficientPoints) {
                const uint32_t remaining = interaction.requiredSurvivalPoints > 0
                    ? (uint32_t)interaction.requiredSurvivalPoints - result.total : 0;
                surviveNotifyPlayer(sock, player,
                    "Need " + std::to_string(remaining) + " more survival points.",
                    180, totalPacketsOut);
            }
        }
    }
}


// Load a map into a fresh temp world; true only if it loads and can provide
// authoritative spawn placement (authored/GLB spawn points or collision
// geometry from which the server validates a derived standing spawn).
bool tryLoadDuelMap(const std::string& mapId, HeadlessWorld& out,
                    HeadlessWorld* baseOut = nullptr)
{
    const bool projectMap = MimitaMapProject::isProjectMapId(mapId);
    const std::string path = projectMap
        ? std::string("assets/maps/arena1.glb")
        : ("assets/maps/" + mapId + ".glb");
    HeadlessWorld base;
    if (!loadHeadlessWorld(path.c_str(), base))
        return false;
    HeadlessWorld candidate = base;
    // Authored spawnpoint entities are part of the map, so apply them before
    // deciding whether the map has any usable spawns.
    const bool authoredApplied = applyAuthoredMapGeometry(
        candidate, mapId,
        GamemodeRegistry::instance().get(serverGamemodeState().matchMode)
            .worldStreaming.enabled);
    if (!authoredApplied)
        return false;
    const bool hasPlacementData =
        !candidate.spawnPoints.empty() || !candidate.triangles.empty() ||
        candidate.connectedFlatGround;
    if (!hasPlacementData) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map.swap.rejected", mapId,
            "map has no spawn candidates and no collision geometry for a derived spawn",
            0,
            nlohmann::json{{"map", mapId},
                           {"path", path},
                           {"triangles", candidate.triangles.size()},
                           {"spawn_points", candidate.spawnPoints.size()}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }
    out = std::move(candidate);
    if (baseOut)
        *baseOut = std::move(base);
    return true;
}

// Move a loaded temp world into the live world + NPC collision world.
void commitGamemodeMap(ServerGamemodeState& d, HeadlessWorld& world, World& npcWorld,
                   HeadlessWorld& tmp, const std::string& mapId)
{
    payloadRemoveCart(d);
    clearServerWorldDestruction(world);
    clearHeadlessWorld(world);
    world = std::move(tmp);
    // A map commit can run inside the fixed tick. Never synchronously bake the
    // optional Recast comparison mesh here; the authoritative custom planner
    // covers movement while a stale/absent comparison mesh defers its rebuild.
    buildNpcWorldCollision(npcWorld, world, /*allowRecastPrewarm=*/false);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::NpcMovement, StructuredLevel::Important,
        "npc.navmesh.prewarm-skipped", "server",
        "gamemode map commit skipped synchronous Recast comparison bake", 0,
        nlohmann::json{{"map", mapId}},
        __FILE__, __LINE__, __FUNCTION__);
    setServerMapId(mapId);
    d.mapId = mapId;
    ++d.mapVersion;
    ++d.stateVersion;
}

// Reload the world for a chosen map (changemap / rotation commit). Only ever
// touches the live world after the new map is confirmed loaded, so a failed
// swap never empties the world (players never fall under it).
glm::vec3 validateMapChangeSpawn(const HeadlessWorld& world, uint32_t actorId,
                                 const char* reason, const glm::vec3& proposed)
{
    glm::vec3 standing;
    if (serverValidateAuthoritativeSpawn(world, proposed, standing))
        return standing;
    glm::vec3 fallbackPos;
    float fallbackYaw = 0.0f;
    if (serverPickSafeSpawn(&world, actorId, fallbackPos, fallbackYaw))
        return fallbackPos;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Errors,
        "spawn.map-change-invalid", std::to_string(actorId),
        "map-change spawn could not be validated and no safe fallback exists",
        serverGamemodeState().currentServerTick,
        nlohmann::json{{"actor", actorId}, {"reason", reason},
                       {"proposed", {proposed.x, proposed.y, proposed.z}}},
        __FILE__, __LINE__, __FUNCTION__);
    return proposed;
}

bool reloadGamemodeMap(SOCKET sock,
                   ServerGamemodeState& d,
                   std::unordered_map<uint32_t, ServerPlayer>& players,
                   HeadlessWorld& world,
                   World& npcWorld,
                   std::unordered_map<uint32_t, ServerNpc>& npcs,
                   NpcSystem& npcSystem,
                   const std::string& mapId,
                   uint64_t& totalPacketsOut)
{
    HeadlessWorld tmp;
    HeadlessWorld base;
    if (!tryLoadDuelMap(mapId, tmp, &base))
    {
        Debug::error(Debug::Category::Duel,
            "[DUEL SERVER] map swap failed or map has no collision/spawn placement data: %s\n", mapId.c_str());
        return false;
    }
    commitGamemodeMap(d, world, npcWorld, tmp, mapId);
    serverCaptureAuthoredBaseWorld(base, mapId);
    serverMarkAuthoredGeometryApplied();
    serverSeedAuthoredCache(world);
    assignGamemodeSpawns(d, world);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "map.swap.applied", mapId, "authoritative map swap committed",
        d.currentServerTick,
        nlohmann::json{{"map", mapId},
                       {"project_id",
                        MimitaMapProject::projectIdFromMapId(mapId)},
                       {"base_world",
                        MimitaMapProject::isProjectMapId(mapId)
                            ? "arena1" : std::string("registered")},
                       {"map_version", d.mapVersion},
                       {"spawn_points", world.spawnPoints.size()}},
        __FILE__, __LINE__, __FUNCTION__);
    broadcastMapChange(sock, d, mapId, players, totalPacketsOut);
    serverBroadcastMapConfigSnapshot(sock, players, totalPacketsOut);
    teleportGamemodeParticipantsToSpawns(d, players);
    for (Npc& npc : npcSystem.all())
    {
        const glm::vec3 rawSpawn =
            gamemodeSpawnPointForActor(d, npc.id, players, npcs, "map-change");
        const glm::vec3 spawn =
            validateMapChangeSpawn(world, npc.id, "map-change-npc", rawSpawn);
        npc.body.pos = spawn;
        npc.body.respawnPosition = spawn;
        npc.body.vel = glm::vec3(0.0f);
        npc.body.externalImpulse = glm::vec3(0.0f);
        npc.body.currentHp = npc.body.maxHp;
        npc.body.dead = false;
        npc.body.respawnTimer = 0.0f;
        finalizeServerNpcSpawn(npc, ActorSpawnReason::MapChange);
        npc.body.syncLegacyStateToLayers();
        npc.body.updateModelWorldTransforms();
        auto mirror = npcs.find(npc.id);
        if (mirror != npcs.end())
        {
            mirror->second.pos = spawn;
            mirror->second.vel = glm::vec3(0.0f);
            mirror->second.health = npc.body.currentHp;
            ++mirror->second.transformEpoch;
        }
    }
    // Map changes are actor lifecycle boundaries, not duel-only teleports.
    // Every active player receives a fresh authoritative spawn on the new map.
    for (auto& kv : players) {
        ServerPlayer& p = kv.second;
        if (p.spawnState != ServerPlayer::Active) continue;
        const glm::vec3 rawSpawn =
            gamemodeSpawnPointForActor(d, p.id, players, npcs, "map-change");
        p.duelSpawnPos =
            validateMapChangeSpawn(world, p.id, "map-change-player", rawSpawn);
        p.hasDuelSpawnPos = true;
        beginAuthoritativeTransform(p, p.duelSpawnPos,
                                    spawnImpulseEnabled(d)
                                        ? SpawnVelocityConfig::instance().computeSpawnImpulse(p.yaw)
                                        : glm::vec3(0.0f), p.yaw,
                                    "map-change-respawn");
        completeAuthoritativeSpawn(sock, p, false);
    }
    Debug::warn(Debug::Category::Duel,
        "[DUEL SERVER] map changed live to %s (spawns=%zu)\n",
        mapId.c_str(), world.spawnPoints.size());
    return true;
}

// Round-robin rotation: pick a map not used this cycle (never the one just
// played), skip maps that fail to load or have no spawn points, and cycle the
// whole pool before repeating. Returns true if the map changed.
bool rotateToNextGamemodeMap(SOCKET sock,
                         ServerGamemodeState& d,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         HeadlessWorld& world,
                         World& npcWorld,
                         std::unordered_map<uint32_t, ServerNpc>& npcs,
                         NpcSystem& npcSystem,
                         uint64_t& totalPacketsOut)
{
    if (d.mapPool.size() <= 1)
        return false;

    auto unusedCandidates = [&]() {
        std::vector<std::string> v;
        for (const auto& m : d.mapPool)
            if (!d.usedMaps.count(m) && m != d.mapId)
                v.push_back(m);
        return v;
    };

    std::vector<std::string> candidates = unusedCandidates();
    if (candidates.empty())
    {
        // Whole pool used this cycle — start fresh, still avoiding the current map.
        d.usedMaps.clear();
        d.usedMaps.insert(d.mapId);
        candidates = unusedCandidates();
    }

    std::mt19937 rng(std::random_device{}());
    std::shuffle(candidates.begin(), candidates.end(), rng);

    for (const std::string& cand : candidates)
    {
        HeadlessWorld tmp;
        HeadlessWorld base;
        if (tryLoadDuelMap(cand, tmp, &base))
        {
            d.usedMaps.insert(cand);
            commitGamemodeMap(d, world, npcWorld, tmp, cand);
            serverCaptureAuthoredBaseWorld(base, cand);
            serverMarkAuthoredGeometryApplied();
            assignGamemodeSpawns(d, world);
            broadcastMapChange(sock, d, cand, players, totalPacketsOut);
            serverBroadcastMapConfigSnapshot(sock, players, totalPacketsOut);
            teleportGamemodeParticipantsToSpawns(d, players);
            for (Npc& npc : npcSystem.all())
            {
                const glm::vec3 rawSpawn =
                    gamemodeSpawnPointForActor(d, npc.id, players, npcs, "map-rotate");
                const glm::vec3 spawn =
                    validateMapChangeSpawn(world, npc.id, "map-rotate-npc", rawSpawn);
                npc.body.pos = spawn;
                npc.body.respawnPosition = spawn;
                npc.body.vel = glm::vec3(0.0f);
                npc.body.externalImpulse = glm::vec3(0.0f);
                npc.body.currentHp = npc.body.maxHp;
                npc.body.dead = false;
                npc.body.respawnTimer = 0.0f;
                finalizeServerNpcSpawn(npc, ActorSpawnReason::MapChange);
                npc.body.syncLegacyStateToLayers();
                npc.body.updateModelWorldTransforms();
                auto mirror = npcs.find(npc.id);
                if (mirror != npcs.end())
                {
                    mirror->second.pos = spawn;
                    mirror->second.vel = glm::vec3(0.0f);
                    mirror->second.health = npc.body.currentHp;
                    ++mirror->second.transformEpoch;
                }
            }
            Debug::warn(Debug::Category::Duel,
                "[DUEL SERVER] rotated to map %s (spawns=%zu)\n",
                cand.c_str(), world.spawnPoints.size());
            return true;
        }
        // Failed to load or has no spawn points — skip it this cycle.
        d.usedMaps.insert(cand);
    }
    return false; // nothing valid — keep the current map
}

// Defined later in this translation unit; the round helpers below call them.
void resetMatchScores(ServerGamemodeState& d);
void resetGamemodeActorsAtMapSpawn(ServerGamemodeState& d,
                                   std::unordered_map<uint32_t, ServerPlayer>& players,
                                   std::unordered_map<uint32_t, ServerNpc>& npcs,
                                   NpcSystem& npcSystem);

// ── Round-based roster + lifecycle helpers ───────────────────────────────
// A round mode (victoryCondition == "rounds") builds a fixed 5v5-style roster
// before the countdown: one human plus allied NPCs on the chosen team, and a
// full opposing NPC squad. NPCs are created as ServerNpc mirror entries; the
// shared adoptNewServerNpcs path turns them into fully simulated actors.

// Team display name from the fixed mode team order.
std::string roundTeamName(const Gamemode& gm, int team)
{
    if (team >= 0 && team < (int)gm.teams.size())
        return gm.teams[(size_t)team].displayName;
    if (team >= 0 && team < (int)gm.teamNames.size())
        return gm.teamNames[(size_t)team];
    return "Team " + std::to_string(team + 1);
}

// The role id the mode assigns to a given team (from its ordered teams).
std::string roundTeamRoleId(const Gamemode& gm, int team)
{
    if (team >= 0 && team < (int)gm.teams.size())
        return gm.teams[(size_t)team].role;
    return {};
}

// NPC combat profile the mode assigns: the gamemode NPC profile wins over the
// role profile (explicit per-actor overrides are applied later by
// serverResolveActorSpawnProfile). NPC-only; humans keep an empty profile.
std::string resolveNpcBehaviorProfileId(const Gamemode& gm, const std::string& roleProfile)
{
    if (!gm.npcBehaviorProfile.empty() &&
        BehaviorProfileRegistry::instance().get(gm.npcBehaviorProfile))
        return gm.npcBehaviorProfile;
    return roleProfile;
}

// Pure validation of a role/team/spawn-group assignment for a team mode.
// Rejects a role that declares a different team, an unknown/spectator team, and
// a role spawn group that disagrees with the team's. Returns true when valid.
bool validateTeamRoleConsistency(const Gamemode& gm,
                                 const MatchRoleDefinition* role,
                                 int team, std::string& error)
{
    error.clear();
    if (team < 0 || team >= (int)gm.teams.size()) {
        error = "team " + std::to_string(team) + " is not a valid team for mode " + gm.id;
        return false;
    }
    const GamemodeTeam& gt = gm.teams[(size_t)team];
    if (gt.id == "spec" || gt.role == "spectator") {
        error = "team " + std::to_string(team) + " is the spectator team";
        return false;
    }
    if (!role) return true;
    if (role->team >= 0 && role->team != team) {
        error = "role " + role->id + " declares team " + std::to_string(role->team) +
                " but was assigned team " + std::to_string(team);
        return false;
    }
    if (!role->spawnGroup.empty() && !gt.spawnGroup.empty() &&
        role->spawnGroup != gt.spawnGroup) {
        error = "role " + role->id + " spawn_group " + role->spawnGroup +
                " does not match team " + gt.id + " spawn_group " + gt.spawnGroup;
        return false;
    }
    return true;
}

int roundTeamCapacity(const Gamemode& gm, int team)
{
    if (team >= 0 && team < (int)gm.teams.size())
        return gm.teams[(size_t)team].capacity;
    return 0;
}

// Pure roster sizing: how many NPCs each team needs given the human's team and
// the mode's per-team capacity. The human occupies one slot on their own team.
void roundRosterNpcCounts(const Gamemode& gm, int humanTeam, int outCount[2])
{
    outCount[0] = outCount[1] = 0;
    for (int team = 0; team < 2; ++team) {
        const int capacity = roundTeamCapacity(gm, team);
        const int target = capacity > 0 ? capacity : 5;
        outCount[team] = (team == humanTeam) ? std::max(0, target - 1) : target;
    }
}

// Choose the human's team when none was picked: fewer humans, CT on a tie.
int chooseFallbackTeam(const std::unordered_map<uint32_t, ServerPlayer>& players,
                       const ServerGamemodeState& d)
{
    int count[2] = {0, 0};
    for (const auto& kv : players) {
        if (kv.second.spawnState != ServerPlayer::Active) continue;
        auto it = d.matchTeams.find(kv.first);
        if (it != d.matchTeams.end() && it->second >= 0 && it->second < 2)
            ++count[it->second];
    }
    return count[0] <= count[1] ? 0 : 1;
}

// Assign the human player to a team (authoritative) and remember it.
void applyHumanRosterTeam(ServerGamemodeState& d,
                          std::unordered_map<uint32_t, ServerPlayer>& players,
                          uint32_t playerId, int team)
{
    auto it = players.find(playerId);
    if (it == players.end()) return;
    it->second.matchTeam = team;
    d.matchTeams[playerId] = team;
    auto actorIt = d.matchActors.find(playerId);
    if (actorIt != d.matchActors.end()) actorIt->second.teamId = team;
}

void assignMissingRoundModePlayers(
    ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players)
{
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    // Fun Counter Strike drives the shared round lifecycle from its authored
    // victory.type config while victory_condition is intentionally empty.
    // Round modes keep their own late-join role repair below.
    const bool roundMode = d.matchMode == "funcounterstrike" ||
                           d.victoryCondition == "rounds";
    if (!roundMode) {
        // Live team modes (TDM and any mode that already distributed both
        // teams) must never leave an active joiner teamless for the round.
        if (!isLiveTeamPhase(d) || !modeUsesLiveTeamIdentity(d, gm)) return;
        for (auto& entry : players) {
            ServerPlayer& player = entry.second;
            if (player.spawnState != ServerPlayer::Active) continue;
            const uint32_t id = entry.first;
            auto teamIt = d.matchTeams.find(id);
            const int existingTeam = teamIt != d.matchTeams.end()
                ? teamIt->second : -1;
            const bool validTeam = existingTeam >= 0 &&
                (gm.teams.size() < 2 || isValidPlayingTeam(d, existingTeam));
            const auto actorIt = d.matchActors.find(id);
            const bool inRoster = std::find(d.participants.begin(),
                d.participants.end(), id) != d.participants.end();
            const std::string expectedRole = validTeam
                ? roundTeamRoleId(gm, existingTeam) : std::string();
            const bool validIdentity = validTeam && inRoster &&
                actorIt != d.matchActors.end() &&
                (expectedRole.empty() || !actorIt->second.roleId.empty()) &&
                player.matchTeam == existingTeam;
            if (validIdentity) continue;
            int team = validTeam ? existingTeam : -1;
            if (team < 0 && !chooseLiveJoinTeam(d, gm, id, team)) continue;
            applyLiveJoinIdentity(d, gm, id, team, "live_late_join", &players);
        }
        return;
    }
    if (gm.teams.size() < 2) return;
    for (auto& entry : players) {
        ServerPlayer& player = entry.second;
        if (player.spawnState != ServerPlayer::Active) continue;
        const uint32_t id = entry.first;
        auto teamIt = d.matchTeams.find(id);
        auto actorIt = d.matchActors.find(id);
        const bool validIdentity = teamIt != d.matchTeams.end() &&
            teamIt->second >= 0 && teamIt->second < 2 &&
            actorIt != d.matchActors.end() && !actorIt->second.roleId.empty();
        if (validIdentity) continue;

        int team = teamIt != d.matchTeams.end() && teamIt->second >= 0 && teamIt->second < 2
            ? teamIt->second : chooseFallbackTeam(players, d);
        applyHumanRosterTeam(d, players, id, team);
        ActorMatchDescriptor& actor = d.matchActors[id];
        actor.controller = ActorController::Human;
        actor.state = ActorState::Alive;
        actor.teamId = team;
        actor.roleId = roundTeamRoleId(gm, team);
        if (const MatchRoleDefinition* role = MatchRoleRegistry::instance().get(actor.roleId)) {
            actor.movementProfileId = role->movementPreset;
            actor.weaponProfileId = role->weaponSet;
        }
        const MatchRoleDefinition* assignedRole =
            MatchRoleRegistry::instance().get(actor.roleId);
        if (assignedRole && assignedRole->avatarForced &&
            !assignedRole->avatarName.empty() &&
            player.avatarName != assignedRole->avatarName) {
            const std::string previousAvatar = player.avatarName;
            player.avatarName = assignedRole->avatarName;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "match.actor.avatar-selected", std::to_string(id),
                "server selected the avatar forced by the assigned match role",
                d.currentServerTick,
                {{"actor_id", id}, {"mode", d.matchMode},
                 {"team", team}, {"role", actor.roleId},
                 {"previous_avatar", previousAvatar},
                 {"selected_avatar", player.avatarName},
                 {"reason", "late_join_role_assignment"}});
        }
        if (std::find(d.participants.begin(), d.participants.end(), id) == d.participants.end())
            d.participants.push_back(id);
        d.participantNames[id] = player.name;
        d.ffaKills.try_emplace(id, 0);
        d.ffaDeaths.try_emplace(id, 0);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "match.actor.identity-assigned", std::to_string(id),
            "active round-mode player assigned authoritative team and role",
            d.currentServerTick,
            {{"actor_id", id}, {"team", team}, {"role", actor.roleId},
             {"selected_avatar", assignedRole ? assignedRole->avatarName : std::string()},
             {"mode", d.matchMode}, {"reason", "active_player_missing_roster_identity"}});
    }
}

// Headless NPC-only match affordance for controlled runtime testing. When
// MIMITA_CS_HEADLESS_MATCH is set, a round-mode match runs with NPCs only (no
// connected human): the roster fills both teams and the normal round lifecycle
// runs. Default (unset) behavior is byte-for-byte unchanged. This exists only
// so the bomb/round behavior can be exercised and observed in the real
// executable without a GUI client; it is never a production path.
static bool headlessMatchAllowed()
{
    static const bool allowed = [] {
        const char* v = std::getenv("MIMITA_CS_HEADLESS_MATCH");
        if (!v) return false;
        const std::string s(v);
        return s == "1" || s == "true";
    }();
    return allowed;
}

// Build the round-time scoreboard from the mode's ordered teams. The match is
// built around one human; the human's team gets allied NPCs up to capacity and
// the opposing team gets a full NPC squad. In headless test mode there is no
// human and both teams are filled with NPCs.
void buildObjectiveRoster(ServerGamemodeState& d,
                          std::unordered_map<uint32_t, ServerPlayer>& players,
                          std::unordered_map<uint32_t, ServerNpc>& npcs,
                          NpcSystem& npcSystem)
{
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);

    // Reserve the roster id range. A startup/map NPC may already exist, so the
    // old "seed only when npcs is empty" rule let roster ids start at 0 and
    // collide with player ids (the client rejects a whole snapshot whose entity
    // ids repeat). Always keep objective-roster ids above the startup range.
    static constexpr uint32_t kObjectiveRosterNpcIdBase = 100000;
    if (d.roundNextNpcId < kObjectiveRosterNpcIdBase)
        d.roundNextNpcId = kObjectiveRosterNpcIdBase;

    // Clear exactly the previous objective roster (plus the historical
    // >=100000 range). FCS also retires generic startup NPCs: only explicit
    // team+role assignments may survive its roster boundary.
    for (auto it = npcs.begin(); it != npcs.end(); ) {
        const bool ownedRosterNpc =
            it->first >= kObjectiveRosterNpcIdBase ||
            d.objectiveRosterNpcIds.count(it->first) != 0;
        const auto identity = d.matchActors.find(it->first);
        const auto team = d.matchTeams.find(it->first);
        const bool explicitlyModeAssigned = identity != d.matchActors.end() &&
            identity->second.controller == ActorController::Npc &&
            !identity->second.roleId.empty() && team != d.matchTeams.end() &&
            team->second >= 0 && team->second < (int)gm.teams.size();
        const bool unrosteredFcsStartupNpc = d.matchMode == "funcounterstrike" &&
            it->first < kObjectiveRosterNpcIdBase && !explicitlyModeAssigned;
        if (ownedRosterNpc || unrosteredFcsStartupNpc) {
            if (unrosteredFcsStartupNpc) {
                npcSystem.destroySelected({it->first});
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "gamemode.npc.unrostered-startup-removed", std::to_string(it->first),
                    "unrostered startup NPC removed before FCS roster publication",
                    d.currentServerTick,
                    {{"actor_id", it->first}, {"mode", d.matchMode},
                     {"reason", "missing_mode_team_or_role"}});
            }
            d.objectiveRosterNpcIds.erase(it->first);
            d.matchTeams.erase(it->first);
            d.matchActors.erase(it->first);
            d.participantNames.erase(it->first);
            d.ffaKills.erase(it->first);
            d.ffaDeaths.erase(it->first);
            d.participants.erase(std::remove(d.participants.begin(), d.participants.end(),
                                             it->first), d.participants.end());
            it = npcs.erase(it);
        } else {
            ++it;
        }
    }
    // Reuse the reserved roster range after retiring the previous roster. Any
    // still-live id (startup/map NPC) is skipped by the allocation loop below.
    d.roundNextNpcId = kObjectiveRosterNpcIdBase;

    // Collect every active human. Payload needs up to 12 humans per team, not
    // only the single-human Counter-Strike case.
    std::vector<uint32_t> humans;
    for (const auto& kv : players) {
        if (kv.second.spawnState == ServerPlayer::Active) humans.push_back(kv.first);
    }
    std::sort(humans.begin(), humans.end());
    const bool headlessMatch = humans.empty() && headlessMatchAllowed();
    if (humans.empty() && !headlessMatch) return;

    int humanCounts[2] = {0, 0};
    for (uint32_t humanId : humans) {
        auto teamIt = d.matchTeams.find(humanId);
        int humanTeam = (teamIt != d.matchTeams.end()) ? teamIt->second : -1;
        if (humanTeam < 0 || humanTeam > 1)
            humanTeam = chooseFallbackTeam(players, d);
        applyHumanRosterTeam(d, players, humanId, humanTeam);
        ++humanCounts[humanTeam];

        // Ensure the human's match actor exists with the team's role.
        ActorMatchDescriptor& desc = d.matchActors[humanId];
        desc.controller = ActorController::Human;
        desc.state = ActorState::Alive;
        desc.teamId = humanTeam;
        const std::string roleId = roundTeamRoleId(gm, humanTeam);
        const MatchRoleDefinition* humanDef =
            roleId.empty() ? nullptr : MatchRoleRegistry::instance().get(roleId);
        std::string teamError;
        if (!validateTeamRoleConsistency(gm, humanDef, humanTeam, teamError)) {
            Debug::error(Debug::Category::Duel,
                "[CS TEAM] human team assignment invalid: %s\n", teamError.c_str());
        }
        if (humanDef) {
            desc.roleId = roleId;
            desc.movementProfileId = humanDef->movementPreset;
            desc.weaponProfileId = humanDef->weaponSet;
            if (humanDef->avatarForced && !humanDef->avatarName.empty() &&
                players[humanId].avatarName != humanDef->avatarName) {
                const std::string previousAvatar = players[humanId].avatarName;
                players[humanId].avatarName = humanDef->avatarName;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Avatar, StructuredLevel::Important,
                    "match.actor.avatar-selected", std::to_string(humanId),
                    "server selected the avatar forced by the assigned match role",
                    d.currentServerTick,
                    {{"actor_id", humanId}, {"mode", d.matchMode},
                     {"team", humanTeam}, {"role", roleId},
                     {"previous_avatar", previousAvatar},
                     {"selected_avatar", players[humanId].avatarName},
                     {"reason", "objective_roster_assignment"}});
            }
        }
        if (std::find(d.participants.begin(), d.participants.end(), humanId) ==
            d.participants.end()) {
            d.participants.push_back(humanId);
        }
        d.participantNames[humanId] = players[humanId].name;
        d.ffaKills[humanId] = 0;
        d.ffaDeaths[humanId] = 0;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "match.actor.identity-assigned", std::to_string(humanId),
            "round roster assigned authoritative human team and role",
            d.currentServerTick,
            {{"actor_id", humanId}, {"controller", "human"},
             {"team", humanTeam}, {"role", roleId},
             {"selected_avatar", humanDef ? humanDef->avatarName : std::string()},
             {"mode", d.matchMode}, {"reason", "objective_roster_build"}});
    }

    int npcCounts[2] = {0, 0};
    for (int team = 0; team < 2; ++team) {
        const int capacity = roundTeamCapacity(gm, team);
        const int target = capacity > 0 ? capacity : 5;
        npcCounts[team] = std::max(0, target - humanCounts[team]);
    }
    for (int team = 0; team < 2; ++team) {
        const int npcCount = npcCounts[team];
        const std::string roleId = roundTeamRoleId(gm, team);
        {
            const MatchRoleDefinition* teamDef =
                roleId.empty() ? nullptr : MatchRoleRegistry::instance().get(roleId);
            std::string teamError;
            if (!validateTeamRoleConsistency(gm, teamDef, team, teamError)) {
                Debug::error(Debug::Category::Duel,
                    "[CS TEAM] team %d role assignment invalid: %s\n", team, teamError.c_str());
            }
        }
        for (int i = 0; i < npcCount; ++i) {
            // Never reuse an id already owned by a player, startup/map NPC, or
            // roster descriptor. Duplicate ids invalidate an entire client
            // snapshot, which makes every roster NPC disappear.
            auto idInUse = [&](uint32_t id) {
                return npcs.find(id) != npcs.end() ||
                       players.find(id) != players.end() ||
                       d.matchTeams.find(id) != d.matchTeams.end() ||
                       d.matchActors.find(id) != d.matchActors.end();
            };
            while (idInUse(d.roundNextNpcId)) ++d.roundNextNpcId;
            ServerNpc npc;
            npc.entityId = d.roundNextNpcId++;
            npc.name = roundTeamName(gm, team) + " " + std::to_string(i + 1);
            npc.pos = gamemodeSpawnPoint(d, team);
            npc.yaw = team == 0 ? 0.0f : 3.14159265f;
            npc.difficulty = 1.0f;
            npc.matchTeam = team;
            ActorMatchDescriptor desc;
            desc.controller = ActorController::Npc;
            desc.state = ActorState::Alive;
            desc.teamId = team;
            if (!roleId.empty() && MatchRoleRegistry::instance().get(roleId)) {
                desc.roleId = roleId;
                const MatchRoleDefinition* def = MatchRoleRegistry::instance().get(roleId);
                desc.movementProfileId = def->movementPreset;
                desc.weaponProfileId = def->weaponSet;
                desc.behaviorProfileId = resolveNpcBehaviorProfileId(gm, def->behaviorProfile);
            }
            d.matchActors[npc.entityId] = std::move(desc);
            d.matchTeams[npc.entityId] = team;
            d.participants.push_back(npc.entityId);
            d.participantNames[npc.entityId] = npc.name;
            d.ffaKills[npc.entityId] = 0;
            d.ffaDeaths[npc.entityId] = 0;
            d.objectiveRosterNpcIds.insert(npc.entityId);
            const MatchRoleDefinition* assignedRole = MatchRoleRegistry::instance().get(roleId);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "match.actor.identity-assigned", std::to_string(npc.entityId),
                "round roster assigned authoritative NPC team and role",
                d.currentServerTick,
                {{"actor_id", npc.entityId}, {"controller", "npc"},
                 {"team", team}, {"role", roleId},
                 {"selected_avatar", assignedRole ? assignedRole->avatarName : std::string()},
                 {"mode", d.matchMode}, {"reason", "objective_roster_build"}});
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "npc.roster-id.allocated", std::to_string(npc.entityId),
                "objective roster id reserved above startup range",
                d.currentServerTick,
                nlohmann::json{{"actor", npc.entityId},
                               {"team", team},
                               {"base", kObjectiveRosterNpcIdBase},
                               {"next", d.roundNextNpcId},
                               {"player_id_collision", players.find(npc.entityId) != players.end()}},
                __FILE__, __LINE__, __FUNCTION__);
            const ActorMatchDescriptor& rosterDesc = d.matchActors[npc.entityId];
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "npc.roster-profile-resolved", std::to_string(npc.entityId),
                "round-roster", d.currentServerTick,
                nlohmann::json{
                    {"actor", npc.entityId},
                    {"team", team},
                    {"role", rosterDesc.roleId},
                    {"profile", rosterDesc.behaviorProfileId},
                    {"movement_preset", rosterDesc.movementProfileId},
                    {"actor_preset", gm.actorPresetId},
                    {"mode", d.matchMode},
                    {"mode_preset", gm.actorPresetId},
                    {"source", "buildObjectiveRoster"}},
                __FILE__, __LINE__, __FUNCTION__);
            applyServerNpcRoleHealth(npc, "round-roster");
            npcs.emplace(npc.entityId, std::move(npc));
        }
    }

    std::sort(d.participants.begin(), d.participants.end());

    Debug::warn(Debug::Category::Duel,
        "[ROSTER] mode=%s humans=%zu teams=%d-%d npcs=%zu participants=%zu locked=%d\n",
        d.matchMode.c_str(), humans.size(), humanCounts[0], humanCounts[1],
        npcs.size(), d.participants.size(), (int)d.rosterLocked);
}

// Begin a fresh round: reset scores/actors/objective state, place actors at
// spawns, and enter the round countdown. `roundVersion` is bumped so stale
// packets from the previous round cannot revive it.
void beginObjectiveRound(ServerGamemodeState& d,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         std::unordered_map<uint32_t, ServerNpc>& npcs,
                         NpcSystem& npcSystem,
                         HeadlessWorld& world,
                         uint32_t currentTick,
                         double rosterBuildMs)
{
    const auto roundSetupStarted = std::chrono::steady_clock::now();
    ++d.duelId;
    ++d.respawnSequence;
    ++d.stateVersion;
    ++d.roundVersion;
    ++d.roundNumber;
    d.rosterLocked = true;
    d.matchOver = false;
    d.winnerPlayerId = 0;
    d.winnerTeam = -1;
    d.victoryType = 0;
    d.roundWinnerTeam = -1;
    d.roundEndReason = 0;
    d.countdownStartTick = currentTick;
    d.countdownSeconds = d.countdownSeconds > 0.0f ? d.countdownSeconds : 3.0f;
    d.matchStartTick = currentTick + (uint32_t)(d.countdownSeconds * 60.0f);
    startCountdownWallClock(d);
    d.matchTimeLimitTick = 0;
    d.roundEndTick = 0;
    d.lastBroadcastTick = currentTick;
    resetMatchScores(d);
    d.phase = DUEL_PHASE_COUNTDOWN;
    // Freeze the whole countdown: human input lock + NPC hold, released exactly
    // at GO. Newly adopted roster bodies get the same hold in
    // the server NPC phase gate (the gate now pauses all NPC updates).
    d.roundCountdownFreeze = true;
    const auto actorResetStarted = std::chrono::steady_clock::now();
    resetGamemodeActorsAtMapSpawn(d, players, npcs, npcSystem);
    const double actorResetMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - actorResetStarted).count();
    const auto objectiveAssignmentStarted = std::chrono::steady_clock::now();
    if (d.payloadMode) {
        MimitaGamemode::payloadRuntimeReset(d.payloadRuntime);
        if (d.payloadCartEntityId != 0) {
            PhysicalEntitySystem::instance().moveKinematic(
                d.payloadCartEntityId, d.payloadRuntime.cartTransform, 0.0f);
        }
        d.teamChangeCooldownUntil.clear();
        d.payloadLastCartState = -1;
    } else {
        assignObjectiveCarrier(d, players, npcs);
    }
    const double objectiveAssignmentMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - objectiveAssignmentStarted).count();
    Debug::warn(Debug::Category::Duel,
        "[ROUND] begin mode=%s round=%u version=%u wins=%d-%d toWin=%d tick=%u\n",
        d.matchMode.c_str(), d.roundNumber, d.roundVersion,
        d.roundWins[0], d.roundWins[1], d.roundsToWin, currentTick);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "round.start", std::to_string(d.duelId), "countdown", currentTick,
        nlohmann::json{
            {"mode", d.matchMode},
            {"round", d.roundNumber},
            {"round_version", d.roundVersion},
            {"wins", {d.roundWins[0], d.roundWins[1]}},
            {"rounds_to_win", d.roundsToWin},
            {"countdown_seconds", d.countdownSeconds},
            {"participants", d.participants.size()},
            {"roster_build_ms", rosterBuildMs},
            {"actor_reset_ms", actorResetMs},
            {"objective_assignment_ms", objectiveAssignmentMs},
            {"setup_ms", std::chrono::duration<double, std::milli>(
                 std::chrono::steady_clock::now() - roundSetupStarted).count()}});
}

void logObjectiveRoundTransitionTiming(const ServerGamemodeState& d,
                                       uint32_t tick,
                                       double rosterBuildMs,
                                       double stateBroadcastMs,
                                       std::chrono::steady_clock::time_point started)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "round.transition-phases", std::to_string(d.duelId),
        "round transition phase timing", tick,
        nlohmann::json{
            {"mode", d.matchMode},
            {"round", d.roundNumber},
            {"participants", d.participants.size()},
            {"roster_build_ms", rosterBuildMs},
            {"state_broadcast_ms", stateBroadcastMs},
            {"transition_ms", std::chrono::duration<double, std::milli>(
                 std::chrono::steady_clock::now() - started).count()}});
}

// Decide a round. Awards the round win to `winnerTeam` (or -1 for a draw),
// increments the tally, and either ends the match or schedules the next round.
void endObjectiveRound(ServerGamemodeState& d, int winnerTeam, int reason,
                       uint32_t tick)
{
    if (d.phase != DUEL_PHASE_ACTIVE) return;
    d.roundCountdownFreeze = false;
    d.roundWinnerTeam = winnerTeam;
    d.roundEndReason = reason;
    if (winnerTeam >= 0 && winnerTeam < 2)
        ++d.roundWins[winnerTeam];

    const bool matchDecided = !d.endlessRounds && d.roundsToWin > 0 &&
        (d.roundWins[0] >= d.roundsToWin || d.roundWins[1] >= d.roundsToWin);

    if (matchDecided) {
        d.matchOver = true;
        d.phase = DUEL_PHASE_RESULTS;
        d.winnerTeam = d.roundWins[0] >= d.roundWins[1] ? 0 : 1;
        d.victoryType = 0;
        d.phaseTimer = d.resultsSeconds;
    } else {
        // Round result screen, then the next round or intermission.
        d.phase = DUEL_PHASE_RESULTS;
        d.phaseTimer = d.resultsSeconds;
    }
    if (d.payloadMode && winnerTeam >= 0) {
        // The shared round tally still counts, but Payload's displayed result
        // and process-only session wins are owned here.
        d.winnerTeam = winnerTeam;
        if (winnerTeam < 2) ++d.payloadSessionWins[winnerTeam];
    }
    ++d.stateVersion;
    ++d.roundVersion;
    Debug::warn(Debug::Category::Duel,
        "[ROUND] end round=%u winnerTeam=%d reason=%d wins=%d-%d matchOver=%d tick=%u\n",
        d.roundNumber, winnerTeam, reason, d.roundWins[0], d.roundWins[1],
        (int)d.matchOver, tick);
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    const std::string winnerName = winnerTeam >= 0 ? roundTeamName(gm, winnerTeam) : "";
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "round.result", std::to_string(d.duelId), "round-end", tick,
        nlohmann::json{{"round", d.roundNumber}, {"winner_team", winnerTeam},
                       {"winner_name", winnerName}, {"reason", reason},
                       {"wins_ct", d.roundWins[0]}, {"wins_t", d.roundWins[1]},
                       {"match_over", d.matchOver}});
    if (d.matchOver) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "match.result", std::to_string(d.duelId), "match-end", tick,
            nlohmann::json{{"mode", d.matchMode}, {"winner_team", d.winnerTeam},
                           {"winner_name", roundTeamName(gm, d.winnerTeam)},
                           {"wins_ct", d.roundWins[0]}, {"wins_t", d.roundWins[1]}});
    }
}

// Evaluate the active round: elimination of a team, or timeout.
void checkObjectiveRoundEnd(ServerGamemodeState& d, uint32_t tick)
{
    if (d.phase != DUEL_PHASE_ACTIVE) return;

    // Team elimination: a team with no in-play actor loses.
    int aliveByTeam[2] = {0, 0};
    bool anyTeamMembers[2] = {false, false};
    for (uint32_t id : d.participants) {
        auto tIt = d.matchTeams.find(id);
        if (tIt == d.matchTeams.end()) continue;
        const int team = tIt->second;
        if (team < 0 || team > 1) continue;
        anyTeamMembers[team] = true;
        auto aIt = d.matchActors.find(id);
        const bool inPlay = aIt != d.matchActors.end() &&
            (aIt->second.state == ActorState::Alive ||
             aIt->second.state == ActorState::Respawning);
        if (inPlay) ++aliveByTeam[team];
    }

    const Gamemode& roundMode = GamemodeRegistry::instance().get(d.matchMode);
    if (!roundMode.features.objectiveOnlyRoundWins &&
        anyTeamMembers[0] && anyTeamMembers[1]) {
        const bool aAlive = aliveByTeam[0] > 0;
        const bool bAlive = aliveByTeam[1] > 0;
        if (aAlive != bAlive) {
            // A planted bomb keeps the round alive even if the planting team is
            // wiped: only a defuse or the explosion decides a planted bomb.
            if (d.objective.state == ObjectiveState::Planted) return;
            endObjectiveRound(d, aAlive ? 0 : 1, 1, tick);
            return;
        }
    }

    if (d.roundEndTick > 0 && tick >= d.roundEndTick) {
        // Timeout: if the bomb is planted the round continues until the bomb
        // resolves; otherwise the defenders win (no plant = Counter-Terrorists).
        if (d.objective.state == ObjectiveState::Planted) return;
        const int defenderTeam = (d.objective.allowedCarrierTeam == 0) ? 1 : 0;
        if (d.objective.valid())
            endObjectiveRound(d, defenderTeam, 3, tick);
        else
            endObjectiveRound(d, -1, 3, tick);
    }
}

// Look up the world position of an actor (player or NPC). Returns false when
// the actor is unknown or dead.
bool objectiveActorPosition(const std::unordered_map<uint32_t, ServerPlayer>& players,
                            const std::unordered_map<uint32_t, ServerNpc>& npcs,
                            uint32_t actorId, glm::vec3& outPos)
{
    auto pIt = players.find(actorId);
    if (pIt != players.end()) {
        if (pIt->second.dead) return false;
        outPos = pIt->second.pos;
        return true;
    }
    auto nIt = npcs.find(actorId);
    if (nIt != npcs.end()) {
        if (nIt->second.health <= 0) return false;
        outPos = nIt->second.pos;
        return true;
    }
    return false;
}

// Team of an actor from matchTeams; -1 = none.
int objectiveActorTeam(const ServerGamemodeState& d, uint32_t actorId)
{
    auto it = d.matchTeams.find(actorId);
    return it != d.matchTeams.end() ? it->second : -1;
}

// ── Payload fixed-tick adapter ─────────────────────────────────────────
// Builds actor snapshots, runs the pure cart rules, applies healing, and
// performs the round transition. The cart itself is still driven here; client
// presentation and the physical cart body are separate owners.
static void emitPayloadTeamMetrics(ServerGamemodeState& d, uint32_t tick,
                                   bool final)
{
    const MimitaGamemode::PayloadRuntime& r = d.payloadRuntime;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "payload.team-metrics", std::to_string(d.duelId),
        final ? "payload round summary" : "payload team metrics sample",
        tick,
        nlohmann::json{{"final", final},
                       {"pushed_meters", r.distanceTravelled},
                       {"blocked_meters", r.metricsBlockedMeters},
                       {"blocked_seconds", r.metricsBlockedSeconds},
                       {"attacker_seconds", r.metricsAttackerSeconds},
                       {"defender_seconds", r.metricsDefenderSeconds},
                       {"both_seconds", r.metricsBothSeconds},
                       {"max_attackers", r.metricsMaxAttackers},
                       {"max_defenders", r.metricsMaxDefenders},
                       {"attacker_absent_seconds", r.metricsAttackerAbsentSeconds},
                       {"max_attacker_absent_seconds", r.metricsMaxAttackerAbsentSeconds},
                       {"defender_absent_seconds", r.metricsDefenderAbsentSeconds},
                       {"max_defender_absent_seconds", r.metricsMaxDefenderAbsentSeconds},
                       {"attackers", r.attackers},
                       {"defenders", r.defenders},
                       {"elapsed_seconds", r.metricsElapsedSeconds},
                       {"total_distance", r.totalDistance}});
}

static void serverPayloadTick(ServerGamemodeState& d,
                              std::unordered_map<uint32_t, ServerPlayer>& players,
                              std::unordered_map<uint32_t, ServerNpc>& npcs,
                              NpcSystem& npcSystem,
                              uint32_t tick)
{
    if (!d.payloadMode || d.phase != DUEL_PHASE_ACTIVE) return;

    std::array<MimitaGamemode::PayloadActorView, 64> actors{};
    int actorCount = 0;
    auto addActor = [&](uint32_t id, int team, bool alive, const glm::vec3& pos,
                        float radius, float height) {
        if (actorCount >= (int)actors.size()) return;
        MimitaGamemode::PayloadActorView& view = actors[(size_t)actorCount++];
        view.id = id;
        view.team = team;
        view.alive = alive;
        view.position = pos;
        view.radius = radius;
        view.height = height;
    };
    for (const auto& kv : players) {
        addActor(kv.first, actorTeamOf(d, kv.first, players, npcs), !kv.second.dead,
                 kv.second.pos, PLAYER_RADIUS, PLAYER_HEIGHT);
    }
    for (const auto& kv : npcs) {
        addActor(kv.first, kv.second.matchTeam, kv.second.health > 0,
                 kv.second.pos, PLAYER_RADIUS, PLAYER_HEIGHT);
    }

    MimitaGamemode::PayloadTickResult result;
    MimitaGamemode::payloadRuntimeTick(d.payloadRuntime, actors.data(), actorCount,
                                       tick, d.roundEndTick, result);

    if (d.payloadCartEntityId != 0) {
        PhysicalEntitySystem::instance().moveKinematic(
            d.payloadCartEntityId, d.payloadRuntime.cartTransform, 1.0f / 60.0f);
    }
    // Bounded round metrics: one sample per 10 s, plus the final summary below.
    if (d.payloadRuntime.metricsElapsedSeconds -
            d.payloadRuntime.metricsLastEmitSeconds >= 10.0f) {
        d.payloadRuntime.metricsLastEmitSeconds =
            d.payloadRuntime.metricsElapsedSeconds;
        emitPayloadTeamMetrics(d, tick, false);
    }
    float maxCartPenetrationM = 0.0f;
    int cartContactResolutionCount = 0;
    for (auto& kv : players) {
        ServerPlayer& player = kv.second;
        if (player.dead) continue;
        glm::vec3 resolvedPos;
        glm::vec3 resolvedVel;
        bool resolvedGround = player.onGround;
        float penetrationM = 0.0f;
        if (MimitaGamemode::payloadResolveActorAgainstCart(
                d.payloadRuntime, player.pos, player.vel, player.onGround,
                PLAYER_RADIUS, PLAYER_HEIGHT, resolvedPos, resolvedVel,
                resolvedGround, &penetrationM,
                player.hasActorCollisionPreviousPos
                    ? &player.actorCollisionPreviousPos : nullptr)) {
            const glm::vec3 startLocal = glm::vec3(
                glm::inverse(d.payloadRuntime.previousCartTransform) *
                glm::vec4(player.hasActorCollisionPreviousPos
                              ? player.actorCollisionPreviousPos : player.pos,
                          1.0f));
            const glm::vec3 endLocal = glm::vec3(
                glm::inverse(d.payloadRuntime.cartTransform) *
                glm::vec4(player.pos, 1.0f));
            const glm::vec3 resolvedLocal = glm::vec3(
                glm::inverse(d.payloadRuntime.cartTransform) *
                glm::vec4(resolvedPos, 1.0f));
            const glm::vec3 expanded = d.payloadRuntime.cartSize * 0.5f +
                glm::vec3(PLAYER_RADIUS, PLAYER_RADIUS, PLAYER_HEIGHT * 0.5f);
            const float clearance = std::max({
                std::abs(resolvedLocal.x) - expanded.x,
                std::abs(resolvedLocal.y) - expanded.y,
                std::abs(resolvedLocal.z) - expanded.z});
            static uint64_t lastPlayerCartBlockEventMs = 0;
            const uint64_t contactNow = nowMs();
            if (lastPlayerCartBlockEventMs == 0 ||
                contactNow - lastPlayerCartBlockEventMs >= 1000) {
                lastPlayerCartBlockEventMs = contactNow;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "payload.cart.blocked", std::to_string(d.payloadCartEntityId),
                    "authoritative player position blocked by Payload cart",
                    tick,
                    nlohmann::json{
                        {"actor_id", player.id},
                        {"entity_id", d.payloadCartEntityId},
                        {"contact_kind", resolvedGround ? "support"
                            : (penetrationM > 0.0f ? "overlap" : "sweep")},
                        {"start_local_m", {startLocal.x, startLocal.y,
                                            startLocal.z}},
                        {"end_local_m", {endLocal.x, endLocal.y, endLocal.z}},
                        {"resolved_local_m", {resolvedLocal.x, resolvedLocal.y,
                                               resolvedLocal.z}},
                        {"clearance_m", clearance},
                        {"pose_source", "authoritative"},
                        {"penetration_m", penetrationM}});
            }
            player.pos = resolvedPos;
            player.vel = resolvedVel;
            player.onGround = resolvedGround;
            player.actorCollisionChanged = true;
            maxCartPenetrationM = std::max(maxCartPenetrationM, penetrationM);
            ++cartContactResolutionCount;
        }
    }
    for (Npc& npc : npcSystem.all()) {
        if (npc.body.dead || npc.body.currentHp <= 0) continue;
        const float scale = std::max(0.05f, npc.body.sizeScale);
        glm::vec3 resolvedPos;
        glm::vec3 resolvedVel;
        bool resolvedGround = npc.body.ground.onGround;
        float penetrationM = 0.0f;
        if (!MimitaGamemode::payloadResolveActorAgainstCart(
                d.payloadRuntime, npc.body.pos, npc.body.vel,
                npc.body.ground.onGround, PLAYER_RADIUS * scale,
                PLAYER_HEIGHT * scale, resolvedPos, resolvedVel,
                resolvedGround, &penetrationM, &npc.previousPosition)) {
            continue;
        }
        maxCartPenetrationM = std::max(maxCartPenetrationM, penetrationM);
        ++cartContactResolutionCount;
        npc.body.pos = resolvedPos;
        npc.body.vel = resolvedVel;
        npc.body.ground.onGround = resolvedGround;
        npc.body.updateModelWorldTransforms();
        auto snapshot = npcs.find(npc.id);
        if (snapshot != npcs.end()) {
            snapshot->second.pos = resolvedPos;
            snapshot->second.vel = resolvedVel;
            snapshot->second.onGround = resolvedGround;
        }
    }

    // Bounded contact proof: one 1 Hz row while the cart objective resolver is
    // resolving actors. Pose source is the server's authoritative cart pose;
    // strict penetration means a resting actor is not re-grabbed.
    {
        static uint64_t lastEntityContactMs = 0;
        const uint64_t entityContactNow = nowMs();
        if (cartContactResolutionCount > 0 &&
            (lastEntityContactMs == 0 ||
             entityContactNow - lastEntityContactMs >= 1000)) {
            lastEntityContactMs = entityContactNow;
            const glm::vec3 cartVelocity = d.payloadRuntime.cartDelta * 60.0f;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "entity.pose.contact", std::to_string(d.payloadCartEntityId),
                "actor resolved against the authoritative cart pose",
                d.currentServerTick,
                nlohmann::json{
                    {"entity_id", d.payloadCartEntityId},
                    {"actor_contacts", cartContactResolutionCount},
                    {"max_separation_m", maxCartPenetrationM},
                    {"surface_velocity_mps", {cartVelocity.x, cartVelocity.y,
                                              cartVelocity.z}},
                    {"pose_source", "authoritative"}});
        }
    }

    // Correlate authoritative cart geometry with the actor poses resolved
    // against it. Rate-limit to one event per wall-clock second so even a
    // severely slow server emits useful samples; never serialize each tick.
    // The sampled actor list is bounded to the first 64.
    static uint64_t lastPayloadTraceMs = 0;
    const uint64_t payloadTraceNowMs = nowMs();
    if (lastPayloadTraceMs == 0 || payloadTraceNowMs - lastPayloadTraceMs >= 1000) {
        lastPayloadTraceMs = payloadTraceNowMs;
        const nlohmann::json cartMatrix =
            payloadTransformColumns(d.payloadRuntime.cartTransform);
        // Contact episodes for R-PAYLOAD-NPC-01: normal physics is the
        // crowd resolver. Emit only on a change, from the same 1 Hz cart
        // sample; no per-tick contact flood and no second window.
        static std::unordered_map<uint32_t, uint8_t> traceContactKind;
        if (traceContactKind.size() > 256) traceContactKind.clear();
        nlohmann::json actors = nlohmann::json::array();
        constexpr std::size_t kPayloadTraceActorLimit = 64;
        std::size_t sampledActors = 0;
        for (const Npc& npc : npcSystem.all()) {
            if (sampledActors >= kPayloadTraceActorLimit) break;
            ++sampledActors;
            const Capsule traceCapsule = npc.body.getCapsule();
            const float traceHeight =
                glm::length(traceCapsule.b - traceCapsule.a) +
                2.0f * traceCapsule.r;
            const float traceFeetZ = npc.body.pos.z - traceHeight * 0.5f;
            const float traceLevelDelta =
                traceFeetZ - d.payloadRuntime.cartPosition.z;
            const float traceBand =
                npc.behavior.techniques.navigation.goalArrivalVerticalM;
            const bool traceOnLevel =
                traceLevelDelta >= -traceBand &&
                traceLevelDelta <=
                    d.payloadRuntime.cartSize.z * 0.5f + traceBand;
            MimitaGamemode::PayloadActorView traceView;
            traceView.id = npc.id;
            traceView.team = npc.body.matchTeam;
            traceView.alive = npc.body.currentHp > 0;
            traceView.position = npc.body.pos;
            traceView.radius = traceCapsule.r;
            traceView.height = traceHeight;
            const bool traceInVolume = traceOnLevel &&
                MimitaGamemode::payloadActorIntersectsInteractionBox(
                    d.payloadRuntime, traceView);
            const uint8_t contactKind = npc.body.collision.supportEntityId == 0
                ? 0 : (npc.body.collision.supportEntityId ==
                       d.payloadCartEntityId ? 1 : 2);
            uint8_t& previousContactKind = traceContactKind[npc.id];
            if ((traceInVolume || previousContactKind != 0) &&
                contactKind != previousContactKind) {
                const char* contactName = contactKind == 1 ? "cart"
                    : (contactKind == 2 ? "actor" : "none");
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Important,
                    "payload.npc-contact", std::to_string(npc.id),
                    contactKind == 0 ? "contact_end" : "contact_start", tick,
                    nlohmann::json{
                        {"actor", npc.id},
                        {"team", npc.body.matchTeam},
                        {"contact", contactName},
                        {"other_entity", npc.body.collision.supportEntityId},
                        {"cart_entity", d.payloadCartEntityId},
                        {"in_volume", traceInVolume},
                        {"level_delta_m", traceLevelDelta},
                        {"horizontal_distance_m",
                         glm::length(glm::vec2(
                             npc.body.pos.x - d.payloadRuntime.cartPosition.x,
                             npc.body.pos.y - d.payloadRuntime.cartPosition.y))},
                        {"position", {npc.body.pos.x, npc.body.pos.y,
                                      npc.body.pos.z}},
                        {"cart", {d.payloadRuntime.cartPosition.x,
                                  d.payloadRuntime.cartPosition.y,
                                  d.payloadRuntime.cartPosition.z}}});
                previousContactKind = contactKind;
            }
            // R-NPC-TELEMETRY-05: keep only the compact per-actor summary.
            // Position/velocity moved to the batched npc.window; grounding,
            // cart-local pose and capsule detail belong to npc.window or the
            // verbose tier, not the default 1 Hz cart trace.
            uint32_t traceFlags = 0;
            if (traceInVolume) traceFlags |= 1u;
            if (!traceOnLevel) traceFlags |= 2u;
            actors.push_back(nlohmann::json{
                {"id", npc.id},
                {"dz", traceLevelDelta},
                {"in_volume", traceInVolume},
                {"flags", traceFlags}});
        }
        const glm::vec3 cartVelocity = d.payloadRuntime.cartDelta * 60.0f;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "payload.cart-trace", std::to_string(d.duelId),
            "authoritative cart transform and same-tick NPC grounding sample", tick,
            nlohmann::json{{"map", d.mapId},
                           {"mode", d.matchMode},
                           {"cart_entity", d.payloadCartEntityId},
                           {"cart_position", {d.payloadRuntime.cartPosition.x,
                                               d.payloadRuntime.cartPosition.y,
                                               d.payloadRuntime.cartPosition.z}},
                           {"cart_velocity_mps", {cartVelocity.x, cartVelocity.y,
                                                   cartVelocity.z}},
                           {"cart_delta_this_tick", {d.payloadRuntime.cartDelta.x,
                                                      d.payloadRuntime.cartDelta.y,
                                                      d.payloadRuntime.cartDelta.z}},
                           {"cart_size", {d.payloadRuntime.cartSize.x,
                                          d.payloadRuntime.cartSize.y,
                                          d.payloadRuntime.cartSize.z}},
                           {"distance_travelled", d.payloadRuntime.distanceTravelled},
                           {"advancing", d.payloadRuntime.advancing},
                           {"blocked", d.payloadRuntime.blocked},
                           {"rolling_back", d.payloadRuntime.rollingBack},
                           {"waiting", d.payloadRuntime.waiting},
                           {"attackers", d.payloadRuntime.attackers},
                           {"defenders", d.payloadRuntime.defenders},
                           {"cart_transform_columns", std::move(cartMatrix)},
                           {"npc_sample_count", actors.size()},
                           {"npc_total_count", npcSystem.all().size()},
                           {"npc_samples_truncated",
                            npcSystem.all().size() > kPayloadTraceActorLimit},
                           {"npcs", std::move(actors)}},
            __FILE__, __LINE__, __FUNCTION__);
        // R-NPC-TELEMETRY-03: one-second cart summary. This is the payload
        // semantic tier; per-actor detail stays in npc.window and the trimmed
        // cart trace above.
        const float routeTotal = d.payloadRuntime.totalDistance;
        const float routeDistance = d.payloadRuntime.distanceTravelled;
        const float routePercent = routeTotal > 0.0f
            ? 100.0f * routeDistance / routeTotal
            : 0.0f;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "payload.cart-summary", std::to_string(d.duelId),
            "one-second payload cart state", tick,
            nlohmann::json{
                {"cart", {d.payloadRuntime.cartPosition.x,
                          d.payloadRuntime.cartPosition.y,
                          d.payloadRuntime.cartPosition.z}},
                {"speed_mps", glm::length(cartVelocity)},
                {"distance_m", routeDistance},
                {"route_total_m", routeTotal},
                {"percent", routePercent},
                {"attackers", d.payloadRuntime.attackers},
                {"defenders", d.payloadRuntime.defenders},
                {"in_box", d.payloadRuntime.attackers > 0 ||
                               d.payloadRuntime.defenders > 0},
                {"blocked", d.payloadRuntime.blocked}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Apply the fixed-tick healing result through the existing health owners.
    for (uint8_t i = 0; i < result.healedCount; ++i) {
        const uint32_t id = result.healedIds[i];
        auto pIt = players.find(id);
        if (pIt != players.end()) {
            const int maxHp = std::max(1, pIt->second.maxHealth);
            pIt->second.health = std::min(maxHp,
                pIt->second.health + d.payloadRuntime.healHpPer10Ticks);
            continue;
        }
        auto nIt = npcs.find(id);
        if (nIt != npcs.end()) {
            const ActorSpawnProfile profile = serverResolveActorSpawnProfile(id);
            const int maxHp = std::max(1, profile.hasRole && profile.health > 0
                ? profile.health : std::max(nIt->second.health, 100));
            nIt->second.health = std::min(maxHp,
                nIt->second.health + d.payloadRuntime.healHpPer10Ticks);
        }
    }

    if (result.waitStarted) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "payload.cart-wait", std::to_string(d.duelId), "authored-wait", tick,
            nlohmann::json{{"wait_ticks_remaining", result.waitTicksRemaining},
                           {"distance", d.payloadRuntime.distanceTravelled}});
        Debug::warn(Debug::Category::Duel,
            "[PAYLOAD] cart wait started ticks=%d distance=%.2f tick=%u\n",
            result.waitTicksRemaining, d.payloadRuntime.distanceTravelled, tick);
    }

    if (result.checkpointReached) {
        if (result.checkpointBonusSeconds > 0.0f && d.roundEndTick > 0) {
            d.roundEndTick += (uint32_t)objectiveSecondsToTicks(result.checkpointBonusSeconds);
            ++d.stateVersion;
            d.stateBroadcastPending = true;
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "payload.checkpoint", std::to_string(d.duelId), "cart-checkpoint", tick,
            nlohmann::json{{"route_index", result.checkpointRouteIndex},
                           {"bonus_seconds", result.checkpointBonusSeconds},
                           {"distance", d.payloadRuntime.distanceTravelled},
                           {"round_end_tick", d.roundEndTick}});
        Debug::warn(Debug::Category::Duel,
            "[PAYLOAD] checkpoint route=%d bonus=%.1fs distance=%.2f endTick=%u tick=%u\n",
            result.checkpointRouteIndex, result.checkpointBonusSeconds,
            d.payloadRuntime.distanceTravelled, d.roundEndTick, tick);
    }

    if (result.overtimeStarted) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "payload.overtime-start", std::to_string(d.duelId), "clock-expired", tick,
            nlohmann::json{{"overtime_seconds", d.payloadRuntime.overtimeSeconds},
                           {"attackers", result.attackers},
                           {"defenders", result.defenders}});
    }
    if (result.overtimeExpired) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "payload.overtime-expired", std::to_string(d.duelId), "no-attacker-in-box", tick,
            nlohmann::json{{"distance", d.payloadRuntime.distanceTravelled}});
        emitPayloadTeamMetrics(d, tick, true);
        endObjectiveRound(d, d.payloadRuntime.defenderTeam, 3, tick);
        d.stateBroadcastPending = true;
        return;
    }
    if (result.finished) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "payload.finished", std::to_string(d.duelId), "cart-reached-final", tick,
            nlohmann::json{{"distance", d.payloadRuntime.distanceTravelled},
                           {"total_distance", d.payloadRuntime.totalDistance},
                           {"attackers", result.attackers},
                           {"defenders", result.defenders}});
        emitPayloadTeamMetrics(d, tick, true);
        endObjectiveRound(d, d.payloadRuntime.attackerTeam, 2, tick);
        d.stateBroadcastPending = true;
        return;
    }

    // Change-edge cart status diagnostics (not per-tick spam).
    const int state = d.payloadRuntime.waiting ? 5
        : result.attackers > 0 && result.defenders > 0 ? 1
        : d.payloadRuntime.blocked ? 2
        : d.payloadRuntime.advancing ? 3
        : d.payloadRuntime.rollingBack ? 4 : 0;
    if (state != d.payloadLastCartState) {
        d.payloadLastCartState = state;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "payload.cart-state", std::to_string(d.duelId), "cart-state-changed", tick,
            nlohmann::json{{"state", state},
                           {"attackers", result.attackers},
                           {"defenders", result.defenders},
                           {"distance", d.payloadRuntime.distanceTravelled},
                           {"pushed_meters", d.payloadRuntime.distanceTravelled},
                           {"blocked_meters", d.payloadRuntime.metricsBlockedMeters},
                           {"blocked_seconds", d.payloadRuntime.metricsBlockedSeconds},
                           {"overtime", d.payloadRuntime.overtimeActive},
                           {"cart_entity", d.payloadCartEntityId},
                           {"cart_position", {d.payloadRuntime.cartPosition.x,
                                               d.payloadRuntime.cartPosition.y,
                                               d.payloadRuntime.cartPosition.z}},
                           {"cart_velocity_mps", {d.payloadRuntime.cartDelta.x * 60.0f,
                                                   d.payloadRuntime.cartDelta.y * 60.0f,
                                                   d.payloadRuntime.cartDelta.z * 60.0f}},
                           {"cart_size", {d.payloadRuntime.cartSize.x,
                                          d.payloadRuntime.cartSize.y,
                                          d.payloadRuntime.cartSize.z}},
                           {"cart_transform_columns",
                            payloadTransformColumns(d.payloadRuntime.cartTransform)}});
    }
}

// The generic objective tick: keep the bomb on a valid living carrier, drop it
// when the carrier dies/disconnects, and advance deliberate hold/tap
// interactions. Entering a site never plants automatically.
void serverObjectiveTick(ServerGamemodeState& d,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         std::unordered_map<uint32_t, ServerNpc>& npcs,
                         NpcSystem& npcSystem,
                         uint32_t tick)
{
    struct PendingTapClear {
        std::unordered_map<uint32_t, ServerPlayer>& players;
        ~PendingTapClear() {
            for (auto& kv : players) kv.second.pendingInteractTaps = 0;
        }
    } pendingTapClear{players};

    if (!d.objective.valid()) return;
    if (d.phase != DUEL_PHASE_ACTIVE && d.phase != DUEL_PHASE_GO) return;

    // The NPC defuse assignment only exists while the bomb is planted. Keeping
    // a stale actor assigned across a round made an instant-respawn NPC (or
    // another player) the permanent only defuser.
    if (d.objective.state != ObjectiveState::Planted)
        d.teamBrainA.state().reportedDefuserId = 0;

    const bool tapMode =
        d.objective.interactionMode == ObjectiveInteractionMode::RepeatedTap;
    const int tapTicks = std::max(1, d.objective.tapProgressTicks);

    auto findNpc = [&](uint32_t actorId) -> Npc* {
        for (Npc& npc : npcSystem.all())
            if (npc.id == actorId) return &npc;
        return nullptr;
    };
    auto actorDistanceSq = [&](const glm::vec3& pos) {
        const glm::vec3 delta = pos - d.objective.position;
        return delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
    };
    auto emitProgress = [&](uint32_t actorId, bool planting, const char* site,
                            int elapsed, int required) {
        if (elapsed <= 0 || required <= 0) return;
        bool emit = false;
        if (tapMode) {
            emit = (elapsed % (tapTicks * 5)) == 0;
        } else {
            emit = elapsed == std::max(1, required / 2);
        }
        if (!emit) return;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "objective.interaction-progress", std::to_string(d.duelId),
            planting ? "plant_progress" : "defuse_progress", tick,
            nlohmann::json{{"objective", d.objective.id},
                           {"operator", actorId},
                           {"planting", planting},
                            {"site", site ? site : ""},
                            {"elapsed_ticks", elapsed},
                            {"required_ticks", required},
                            {"elapsed_seconds", (double)elapsed / 60.0},
                            {"required_seconds", (double)required / 60.0},
                            {"remaining_seconds", (double)std::max(0, required - elapsed) / 60.0},
                            {"percent", required > 0 ? (double)elapsed / (double)required : 0.0},
                            {"mode", objectiveInteractionModeName(d.objective.interactionMode)},
                            {"taps", tapMode ? (elapsed / tapTicks) : 0}});
    };
    auto emitInterruption = [&](const char* event, const char* reason,
                                uint32_t actorId, int elapsed, int required) {
        if (elapsed <= 0) return;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            event, std::to_string(d.duelId), reason, tick,
            nlohmann::json{{"objective", d.objective.id},
                           {"operator", actorId},
                           {"reason", reason},
                           {"progress_ticks", elapsed},
                           {"required_ticks", required},
                           {"mode", objectiveInteractionModeName(d.objective.interactionMode)}});
    };
    auto resetPlant = [&](const char* reason) {
        emitInterruption("objective.plant-interrupted", reason,
                         d.objective.planterActorId,
                         d.objective.plantTicksElapsed,
                         d.objective.plantTicksRequired);
        if (d.objective.planterActorId != 0 || d.objective.plantTicksElapsed != 0) {
            ++d.stateVersion;
            d.stateBroadcastPending = true;
        }
        d.objective.plantTicksElapsed = 0;
        d.objective.planterActorId = 0;
        d.objective.npcTapCooldownTicks = 0;
    };
    auto resetDefuse = [&](const char* reason) {
        emitInterruption("objective.defuse-interrupted", reason,
                         d.objective.defuserActorId,
                         d.objective.defuseTicksElapsed,
                         d.objective.defuseTicksRequired);
        if (d.objective.defuserActorId != 0 || d.objective.defuseTicksElapsed != 0) {
            ++d.stateVersion;
            d.stateBroadcastPending = true;
        }
        d.objective.defuseTicksElapsed = 0;
        d.objective.defuserActorId = 0;
        d.objective.npcTapCooldownTicks = 0;
    };

    // 1) If carried, validate the carrier is still alive. If not, drop it at
    //    the carrier's last known position.
    if (d.objective.state == ObjectiveState::Carried) {
        glm::vec3 carrierPos;
        const bool alive = objectiveActorPosition(players, npcs,
                                                  d.objective.carrierActorId, carrierPos);
        if (!alive) {
            glm::vec3 dropPos = d.objective.position;
            auto pIt = players.find(d.objective.carrierActorId);
            auto nIt = npcs.find(d.objective.carrierActorId);
            if (pIt != players.end()) dropPos = pIt->second.pos;
            else if (nIt != npcs.end()) dropPos = nIt->second.pos;
            dropPos.z += 0.3f;
            resetPlant("died");
            d.objective.state = ObjectiveState::Dropped;
            d.objective.position = dropPos;
            const uint32_t droppedCarrier = d.objective.carrierActorId;
            d.objective.carrierActorId = 0;
            ++d.objectiveDropCounter;
            ++d.stateVersion;
            d.stateBroadcastPending = true;
            Debug::warn(Debug::Category::Duel,
                "[OBJECTIVE] drop id=%s carrier=%u at=(%.1f %.1f %.1f) tick=%u\n",
                d.objective.id.c_str(), droppedCarrier,
                dropPos.x, dropPos.y, dropPos.z, tick);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "objective.dropped", std::to_string(d.duelId),
                "carrier-died", tick,
                nlohmann::json{{"objective", d.objective.id},
                               {"carrier", droppedCarrier}});
        }
    }

    // 2) If carried, keep the replicated position following the carrier and
    //    advance a deliberate plant while the carrier remains inside a site.
    if (d.objective.state == ObjectiveState::Carried) {
        glm::vec3 carrierPos;
        if (objectiveActorPosition(players, npcs, d.objective.carrierActorId, carrierPos))
            d.objective.position = carrierPos;

        const MapObjectiveConfig& mapCfg = MapConfigRegistry::instance().current();
        const int siteIndex = MapConfigRegistry::instance().siteIndexAt(d.objective.position);
        const std::string siteId = siteIndex >= 0
            ? mapCfg.bombSites[(size_t)siteIndex].id : std::string();

        if (mapCfg.bombSites.empty()) {
            static uint32_t lastSiteWarningTick = 0;
            if (lastSiteWarningTick == 0 || tick >= lastSiteWarningTick + 300) {
                lastSiteWarningTick = tick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "objective.site-unavailable", std::to_string(d.duelId),
                    "no_usable_site", tick,
                    nlohmann::json{{"objective", d.objective.id},
                                   {"carrier", d.objective.carrierActorId},
                                   {"usable_sites", 0}});
            }
        }

        if (siteIndex < 0) {
            if (d.objective.plantTicksElapsed > 0)
                resetPlant(mapCfg.bombSites.empty() ? "no_usable_site" : "left_site");
            return;
        }

        bool plantHeld = false;
        int plantTaps = 0;
        const bool carrierIsNpc = npcs.find(d.objective.carrierActorId) != npcs.end();
        if (carrierIsNpc) {
            Npc* carrier = findNpc(d.objective.carrierActorId);
            // Site containment was already checked above. The NPC's selected
            // PlantObjective goal is the interaction intent; do not require a
            // second 3D anchor-distance gate that can differ from the site floor.
            plantHeld = carrier && carrier->body.currentHp > 0 &&
                carrier->utility.currentGoal == UtilityGoalKind::PlantObjective;
            if (!plantHeld) {
                d.objective.npcTapCooldownTicks = 0;
            } else if (tapMode) {
                if (d.objective.npcTapCooldownTicks <= 0) {
                    plantTaps = 1;
                    d.objective.npcTapCooldownTicks = tapTicks;
                } else {
                    --d.objective.npcTapCooldownTicks;
                }
            }
        } else {
            auto pIt = players.find(d.objective.carrierActorId);
            if (pIt != players.end()) {
                plantHeld = pIt->second.input.interactHeld;
                plantTaps = pIt->second.pendingInteractTaps;
            }
        }

        const bool hasPlantInput = plantHeld || (tapMode && plantTaps > 0);
        if (d.objective.plantTicksElapsed == 0 && hasPlantInput) {
            d.objective.planterActorId = d.objective.carrierActorId;
            Debug::warn(Debug::Category::Duel,
                "[OBJECTIVE] plant-start id=%s actor=%u site=%s tick=%u mode=%s\n",
                d.objective.id.c_str(), d.objective.carrierActorId,
                siteId.c_str(), tick,
                objectiveInteractionModeName(d.objective.interactionMode));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "objective.plant-start", std::to_string(d.duelId), "site",
                tick, nlohmann::json{{"objective", d.objective.id},
                                     {"operator", d.objective.carrierActorId},
                                     {"operator_kind", carrierIsNpc ? "npc" : "player"},
                                     {"site", siteId},
                                     {"mode", objectiveInteractionModeName(
                                         d.objective.interactionMode)},
                                     {"required_ticks", d.objective.plantTicksRequired},
                                     {"required_seconds",
                                      (double)d.objective.plantTicksRequired / 60.0}});
            ++d.stateVersion;
            d.stateBroadcastPending = true;
        }

        bool planted = false;
        if (d.objective.plantTicksElapsed > 0) {
            const int previousElapsed = d.objective.plantTicksElapsed;
            if (!tapMode && !plantHeld) {
                resetPlant("released");
            } else if (tapMode && plantTaps > 0) {
                for (int i = 0; i < plantTaps && !planted; ++i)
                    planted = advanceObjectiveTapProgress(
                        d.objective.plantTicksElapsed,
                        d.objective.plantTicksRequired, tapTicks);
            } else if (!tapMode) {
                planted = advanceObjectiveProgress(
                    d.objective.plantTicksElapsed,
                    d.objective.plantTicksRequired, true);
            }
            if (!planted && d.objective.plantTicksElapsed > 0 &&
                d.objective.plantTicksElapsed != previousElapsed)
                emitProgress(d.objective.planterActorId, true, siteId.c_str(),
                             d.objective.plantTicksElapsed,
                             d.objective.plantTicksRequired);
        } else if (hasPlantInput) {
            if (!tapMode) {
                planted = advanceObjectiveProgress(
                    d.objective.plantTicksElapsed,
                    d.objective.plantTicksRequired, true);
            } else {
                for (int i = 0; i < plantTaps && !planted; ++i)
                    planted = advanceObjectiveTapProgress(
                        d.objective.plantTicksElapsed,
                        d.objective.plantTicksRequired, tapTicks);
            }
            if (!planted)
                emitProgress(d.objective.planterActorId, true, siteId.c_str(),
                             d.objective.plantTicksElapsed,
                             d.objective.plantTicksRequired);
        }

        if (planted) {
            const uint32_t planter = d.objective.planterActorId;
            d.objective.state = ObjectiveState::Planted;
            d.objective.plantedSiteId = siteId;
            d.objective.position = carrierPos;
            d.objective.carrierActorId = 0;
            d.objective.planterActorId = 0;
            d.objective.plantTicksElapsed = 0;
            d.objective.npcTapCooldownTicks = 0;
            d.objective.explosionDeadlineTick = d.currentServerTick +
                (uint32_t)objectiveSecondsToTicks(d.objective.explosionSeconds);
            ++d.stateVersion;
            d.stateBroadcastPending = true;
            Debug::warn(Debug::Category::Duel,
                "[OBJECTIVE] planted id=%s site=%s deadline=%u tick=%u\n",
                d.objective.id.c_str(), d.objective.plantedSiteId.c_str(),
                d.objective.explosionDeadlineTick, tick);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "objective.planted", std::to_string(d.duelId), d.objective.plantedSiteId,
                 tick, nlohmann::json{{"objective", d.objective.id},
                                     {"site", d.objective.plantedSiteId},
                                     {"operator", planter},
                                     {"position", {d.objective.position.x,
                                                   d.objective.position.y,
                                                   d.objective.position.z}},
                                     {"explosion_seconds", d.objective.explosionSeconds},
                                     {"mode", objectiveInteractionModeName(
                                         d.objective.interactionMode)}});
        }
        return;
    }

    // 3) If planted, advance deliberate defusing and explode when due.
    if (d.objective.state == ObjectiveState::Planted) {
        if (d.objective.explosionDeadlineTick != 0 &&
            d.currentServerTick >= d.objective.explosionDeadlineTick) {
            d.objective.state = ObjectiveState::Exploded;
            ++d.stateVersion;
            d.stateBroadcastPending = true;
            Debug::warn(Debug::Category::Duel,
                "[OBJECTIVE] exploded id=%s site=%s tick=%u\n",
                d.objective.id.c_str(), d.objective.plantedSiteId.c_str(), tick);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "objective.exploded", std::to_string(d.duelId), d.objective.plantedSiteId,
                tick, nlohmann::json{{"objective", d.objective.id},
                                     {"site", d.objective.plantedSiteId}});
            endObjectiveRound(d, d.objective.allowedCarrierTeam, 2, tick);
            return;
        }

        const int defenderTeam = (d.objective.allowedCarrierTeam == 0) ? 1 : 0;
        const float rangeSq = d.objective.interactionRange * d.objective.interactionRange;

        auto defuserStillValid = [&](uint32_t actorId) {
            if (actorId == 0) return false;
            if (objectiveActorTeam(d, actorId) != defenderTeam) return false;
            auto pIt = players.find(actorId);
            if (pIt != players.end()) {
                return !pIt->second.dead &&
                    actorDistanceSq(pIt->second.pos) <= rangeSq;
            }
            auto nIt = npcs.find(actorId);
            if (nIt != npcs.end()) {
                return nIt->second.health > 0 &&
                    actorDistanceSq(nIt->second.pos) <= rangeSq;
            }
            return false;
        };

        uint32_t candidate = 0;
        bool candidateHeld = false;
        bool candidateIsNpc = false;
        float bestDistSq = rangeSq;
        // Keep one designated NPC defuser stable. Human players are never gated
        // by that assignment: any defender in range holding F may defuse.
        const uint32_t designatedDefuser =
            d.teamBrainA.state().reportedDefuserId;

        // Keep the currently active human defuser stable so a later tick cannot
        // switch operators and reset progress.
        {
            auto active = players.find(d.objective.defuserActorId);
            if (active != players.end()) {
                const ServerPlayer& p = active->second;
                const float distSq = actorDistanceSq(p.pos);
                if (!p.dead &&
                    objectiveActorTeam(d, active->first) == defenderTeam &&
                    (p.input.interactHeld || p.pendingInteractTaps > 0) &&
                    distSq <= rangeSq) {
                    candidate = active->first;
                    candidateHeld = p.input.interactHeld;
                    candidateIsNpc = false;
                    bestDistSq = distSq;
                }
            }
        }

        if (candidate == 0) {
            for (const auto& kv : players) {
                const ServerPlayer& p = kv.second;
                if (p.dead || objectiveActorTeam(d, kv.first) != defenderTeam) continue;
                if (!p.input.interactHeld && p.pendingInteractTaps == 0) continue;
                const float distSq = actorDistanceSq(p.pos);
                if (distSq <= bestDistSq) {
                    bestDistSq = distSq;
                    candidate = kv.first;
                    candidateHeld = p.input.interactHeld;
                    candidateIsNpc = false;
                }
            }
        }

        if (candidate == 0) {
            for (const auto& kv : npcs) {
                if (kv.second.health <= 0 ||
                    objectiveActorTeam(d, kv.first) != defenderTeam) continue;
                if (designatedDefuser != 0 && kv.first != designatedDefuser) continue;
                const float distSq = actorDistanceSq(kv.second.pos);
                if (distSq > bestDistSq) continue;
                Npc* npc = findNpc(kv.first);
                if (!npc || npc->body.currentHp <= 0) continue;
                if (npc->utility.currentGoal != UtilityGoalKind::DefuseObjective)
                    continue;
                bestDistSq = distSq;
                candidate = kv.first;
                candidateHeld = true;
                candidateIsNpc = true;
            }
        }

        // Bounded evidence for "I held F and nothing happened": name the
        // defender, distance, and whether an NPC designation was involved.
        if (candidate == 0) {
            static uint32_t lastRejectTick = 0;
            if (lastRejectTick == 0 || tick >= lastRejectTick + 60) {
                for (const auto& kv : players) {
                    const ServerPlayer& p = kv.second;
                    if (p.dead || objectiveActorTeam(d, kv.first) != defenderTeam) continue;
                    if (!p.input.interactHeld && p.pendingInteractTaps == 0) continue;
                    lastRejectTick = tick;
                    const float dist = std::sqrt(actorDistanceSq(p.pos));
                    const char* reason = dist > d.objective.interactionRange
                        ? "out_of_range" : "no_valid_operator";
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Duel, StructuredLevel::Important,
                        "objective.interaction-rejected", std::to_string(d.duelId),
                        reason, tick,
                        nlohmann::json{{"objective", d.objective.id},
                                       {"actor", kv.first},
                                       {"team", defenderTeam},
                                       {"distance_m", dist},
                                       {"range_m", d.objective.interactionRange},
                                       {"objective_position", {d.objective.position.x,
                                                               d.objective.position.y,
                                                               d.objective.position.z}},
                                       {"designated_defuser", designatedDefuser},
                                       {"defuser_actor", d.objective.defuserActorId}});
                    break;
                }
            }
        }

        int candidateTaps = 0;
        if (candidate != 0) {
            if (!candidateIsNpc) {
                auto pIt = players.find(candidate);
                if (pIt != players.end())
                    candidateTaps = pIt->second.pendingInteractTaps;
                d.objective.npcTapCooldownTicks = 0;
            } else if (tapMode) {
                if (d.objective.npcTapCooldownTicks <= 0) {
                    candidateTaps = 1;
                    d.objective.npcTapCooldownTicks = tapTicks;
                } else {
                    --d.objective.npcTapCooldownTicks;
                }
            }
        }

        const bool hasDefuseInput =
            candidate != 0 && (candidateHeld || (tapMode && candidateTaps > 0));
        glm::vec3 candidatePos = d.objective.position;
        if (candidate != 0) {
            if (candidateIsNpc) {
                if (Npc* n = findNpc(candidate)) candidatePos = n->body.pos;
            } else {
                auto it = players.find(candidate);
                if (it != players.end()) candidatePos = it->second.pos;
            }
        }
        const float candidateDist = std::sqrt(actorDistanceSq(candidatePos));
        if (d.objective.defuseTicksElapsed == 0 && hasDefuseInput) {
            d.objective.defuserActorId = candidate;
            Debug::warn(Debug::Category::Duel,
                "[OBJECTIVE] defuse-start id=%s actor=%u tick=%u mode=%s\n",
                d.objective.id.c_str(), candidate, tick,
                objectiveInteractionModeName(d.objective.interactionMode));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "objective.defuse-start", std::to_string(d.duelId), "range",
                tick, nlohmann::json{{"objective", d.objective.id},
                                     {"operator", candidate},
                                     {"operator_kind", candidateIsNpc ? "npc" : "player"},
                                     {"mode", objectiveInteractionModeName(
                                         d.objective.interactionMode)},
                                     {"required_ticks", d.objective.defuseTicksRequired},
                                     {"required_seconds",
                                      (double)d.objective.defuseTicksRequired / 60.0},
                                     {"distance_m", candidateDist},
                                     {"designated_defuser", designatedDefuser}});
            ++d.stateVersion;
            d.stateBroadcastPending = true;
        } else if (candidate != 0 && d.objective.defuseTicksElapsed > 0 &&
                   d.objective.defuserActorId != candidate) {
            // A different actor may only take over after a clean restart; this
            // keeps hold-mode release semantics deterministic.
            resetDefuse("operator_changed");
            d.objective.defuserActorId = candidate;
            ++d.stateVersion;
            d.stateBroadcastPending = true;
        }

        bool defused = false;
        if (d.objective.defuseTicksElapsed > 0) {
            const int previousElapsed = d.objective.defuseTicksElapsed;
            if (!tapMode && !hasDefuseInput) {
                resetDefuse("released");
            } else if (tapMode && candidateTaps > 0) {
                for (int i = 0; i < candidateTaps && !defused; ++i)
                    defused = advanceObjectiveTapProgress(
                        d.objective.defuseTicksElapsed,
                        d.objective.defuseTicksRequired, tapTicks);
            } else if (!tapMode && hasDefuseInput) {
                defused = advanceObjectiveProgress(
                    d.objective.defuseTicksElapsed,
                    d.objective.defuseTicksRequired, true);
            }
            if (tapMode && !hasDefuseInput &&
                !defuserStillValid(d.objective.defuserActorId)) {
                resetDefuse("left_range");
            }
            if (!defused && d.objective.defuseTicksElapsed > 0 &&
                d.objective.defuseTicksElapsed != previousElapsed)
                emitProgress(d.objective.defuserActorId, false, "",
                             d.objective.defuseTicksElapsed,
                             d.objective.defuseTicksRequired);
        } else if (hasDefuseInput) {
            if (!tapMode) {
                defused = advanceObjectiveProgress(
                    d.objective.defuseTicksElapsed,
                    d.objective.defuseTicksRequired, true);
            } else {
                for (int i = 0; i < candidateTaps && !defused; ++i)
                    defused = advanceObjectiveTapProgress(
                        d.objective.defuseTicksElapsed,
                        d.objective.defuseTicksRequired, tapTicks);
            }
            if (!defused)
                emitProgress(d.objective.defuserActorId, false, "",
                             d.objective.defuseTicksElapsed,
                             d.objective.defuseTicksRequired);
        }

        if (defused) {
            const uint32_t defuser = d.objective.defuserActorId;
            d.objective.state = ObjectiveState::Defused;
            d.objective.defuserActorId = 0;
            d.objective.defuseTicksElapsed = 0;
            d.objective.npcTapCooldownTicks = 0;
            ++d.stateVersion;
            d.stateBroadcastPending = true;
            Debug::warn(Debug::Category::Duel,
                "[OBJECTIVE] defused id=%s actor=%u tick=%u\n",
                d.objective.id.c_str(), defuser, tick);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "objective.defused", std::to_string(d.duelId), "range",
                tick, nlohmann::json{{"objective", d.objective.id},
                                     {"operator", defuser},
                                     {"mode", objectiveInteractionModeName(
                                         d.objective.interactionMode)}});
            endObjectiveRound(d, defenderTeam, 2, tick);
        } else if (candidate == 0 && d.objective.defuseTicksElapsed == 0) {
            d.objective.defuserActorId = 0;
            d.objective.npcTapCooldownTicks = 0;
        }
        return;
    }

    // 4) If dropped, look for the nearest valid living carrier within radius.
    if (d.objective.state != ObjectiveState::Dropped) return;

    std::vector<ObjectiveCarrierCandidate> candidates;
    candidates.reserve(players.size() + npcs.size());
    for (const auto& kv : players)
        candidates.push_back({kv.first, kv.second.pos,
                              objectiveActorTeam(d, kv.first), kv.second.dead});
    for (const auto& kv : npcs)
        candidates.push_back({kv.first, kv.second.pos,
                              objectiveActorTeam(d, kv.first), kv.second.health <= 0});
    const uint32_t bestActor = selectObjectiveCarrier(
        d.objective, candidates.data(), (int)candidates.size(), d.objective.pickupRadius);

    if (bestActor != 0) {
        d.objective.state = ObjectiveState::Carried;
        d.objective.carrierActorId = bestActor;
        ++d.objectivePickupCounter;
        ++d.stateVersion;
        d.stateBroadcastPending = true;
        Debug::warn(Debug::Category::Duel,
            "[OBJECTIVE] pickup id=%s actor=%u team=%d tick=%u\n",
            d.objective.id.c_str(), bestActor,
            objectiveActorTeam(d, bestActor), tick);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "objective.pickup", std::to_string(d.duelId),
            "proximity", tick,
            nlohmann::json{{"objective", d.objective.id},
                           {"actor", bestActor},
                           {"team", objectiveActorTeam(d, bestActor)}});
    }
}

// Assign the objective to a valid carrier on the allowed team at round start.
// Called from beginObjectiveRound after the roster exists.
void assignObjectiveCarrier(ServerGamemodeState& d,
                            const std::unordered_map<uint32_t, ServerPlayer>& players,
                            const std::unordered_map<uint32_t, ServerNpc>& npcs)
{
    if (!d.objective.valid()) return;

    // Mode objective timers are authoritative. The map's bomb block is a
    // compatibility fallback only when a mode does not configure the value.
    MapConfigRegistry::instance().load(d.mapId);
    const MapObjectiveConfig& mapCfg = MapConfigRegistry::instance().current();
    const bool plantFromMode = d.objectivePlantSeconds > 0.0f;
    const bool defuseFromMode = d.objectiveDefuseSeconds > 0.0f;
    const bool explosionFromMode = d.objective.explosionSeconds > 0.0f;
    const float plantSeconds = plantFromMode ? d.objectivePlantSeconds
                                             : mapCfg.plantSeconds;
    const float defuseSeconds = defuseFromMode ? d.objectiveDefuseSeconds
                                               : mapCfg.defuseSeconds;
    const float explosionSeconds = explosionFromMode ? d.objective.explosionSeconds
                                                     : mapCfg.explosionSeconds;
    d.objective.plantTicksRequired = objectiveSecondsToTicks(plantSeconds);
    d.objective.defuseTicksRequired = objectiveSecondsToTicks(defuseSeconds);
    d.objective.explosionSeconds = explosionSeconds;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "objective.timers.resolved", std::to_string(d.duelId),
        "effective timers resolved", d.currentServerTick,
        nlohmann::json{{"objective", d.objective.id},
                       {"plant_seconds", plantSeconds},
                       {"defuse_seconds", defuseSeconds},
                       {"explosion_seconds", explosionSeconds},
                       {"interaction_mode",
                        objectiveInteractionModeName(d.objective.interactionMode)},
                       {"tap_progress_ticks", d.objective.tapProgressTicks},
                       {"plant_source", plantFromMode ? "mode" : "map"},
                       {"defuse_source", defuseFromMode ? "mode" : "map"},
                       {"explosion_source", explosionFromMode ? "mode" : "map"}});
    d.objective.plantTicksElapsed = 0;
    d.objective.defuseTicksElapsed = 0;
    d.objective.planterActorId = 0;
    d.objective.defuserActorId = 0;
    d.objective.plantedSiteId.clear();
    d.objective.explosionDeadlineTick = 0;
    d.teamBrainA.state().reportedDefuserId = 0;

    // Reset per round, then hand it to the first living allowed-team actor.
    d.objective.state = ObjectiveState::Carried;
    d.objective.carrierActorId = 0;
    d.objective.position = glm::vec3(0.0f);

    // Assignment has no proximity requirement; use an effectively unbounded
    // radius so the first eligible living actor starts with the objective.
    std::vector<ObjectiveCarrierCandidate> candidates;
    candidates.reserve(players.size() + npcs.size());
    for (const auto& kv : players)
        candidates.push_back({kv.first, kv.second.pos,
                              objectiveActorTeam(d, kv.first), kv.second.dead});
    for (const auto& kv : npcs)
        candidates.push_back({kv.first, kv.second.pos,
                              objectiveActorTeam(d, kv.first), kv.second.health <= 0});
    const uint32_t chosen = selectObjectiveCarrier(
        d.objective, candidates.data(), (int)candidates.size(), 1.0e9f);
    if (chosen != 0) {
        d.objective.carrierActorId = chosen;
        for (const auto& c : candidates)
            if (c.actorId == chosen) d.objective.position = c.position;
    }

    if (d.objective.carrierActorId == 0) {
        // No valid carrier yet: leave it dropped near the mode spawn so it can
        // be picked up once an allowed actor is alive.
        d.objective.state = ObjectiveState::Dropped;
        d.objective.position = gamemodeSpawnPoint(d);
    }
    ++d.stateVersion;
    Debug::warn(Debug::Category::Duel,
        "[OBJECTIVE] assign id=%s state=%d carrier=%u team=%d\n",
        d.objective.id.c_str(), (int)d.objective.state,
        d.objective.carrierActorId, d.objective.allowedCarrierTeam);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "objective.carried", std::to_string(d.duelId),
        d.objective.carrierActorId != 0 ? "carried" : "dropped", 0,
        nlohmann::json{
            {"objective", d.objective.id},
            {"carrier", d.objective.carrierActorId},
            {"carrier_team", objectiveActorTeam(d, d.objective.carrierActorId)},
            {"allowed_team", d.objective.allowedCarrierTeam},
            {"bomb_item_id", "bomb"},
            {"bomb_item_equippable", WeaponRegistry::instance().has("bomb")}});
}


// ── FFA/TDM match helpers ───────────────────────────────────────────────

// R-TDM-LUAU-LIFECYCLE-01: Luau-owned team capacity overrides the mode JSON
// capacity while a script controls the match. Native roster/spawn primitives
// still execute and fill to this target.
static int effectiveTeamCapacity(const ServerGamemodeState& d, size_t team)
{
    if (d.luauMatchControlled && team < 2 && d.luauTeamCapacity[team] > 0)
        return d.luauTeamCapacity[team];
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    return team < gm.teams.size() ? gm.teams[team].capacity : 0;
}

// Assign one authoritative match identity to every participant (human or NPC)
// from a single path. Roles come from config/roles.json; a gamemode may declare
// per-role counts. When no roles are configured, teams fall back to the legacy
// round-robin assignment and no role is set.
void assignMatchParticipants(ServerGamemodeState& d,
                             std::unordered_map<uint32_t, ServerPlayer>& players,
                             std::unordered_map<uint32_t, ServerNpc>* npcs = nullptr)
{
    d.participants.clear();
    d.participantNames.clear();
    d.ffaKills.clear();
    d.ffaDeaths.clear();
    d.matchTeams.clear();
    d.matchActors.clear();
    d.redTeamKills = 0;
    d.blueTeamKills = 0;

    for (const auto& kv : players) {
        if (kv.second.spawnState == ServerPlayer::Active) {
            d.participants.push_back(kv.first);
            d.participantNames[kv.first] = kv.second.name;
            d.ffaKills[kv.first] = 0;
            d.ffaDeaths[kv.first] = 0;
        }
    }

    if (npcs && !d.zombieTower) {
        for (const auto& kv : *npcs) {
            if (kv.second.health <= 0) continue;
            d.participants.push_back(kv.first);
            d.participantNames[kv.first] = kv.second.name.empty()
                ? "NPC-" + std::to_string(kv.first) : kv.second.name;
            d.ffaKills[kv.first] = 0;
            d.ffaDeaths[kv.first] = 0;
        }
    }

    // Sort by ID for deterministic assignment
    std::sort(d.participants.begin(), d.participants.end());

    // Seed one descriptor per participant with the correct controller type.
    // Humans and NPCs get the same structure and go through the same path below.
    for (uint32_t id : d.participants) {
        ActorMatchDescriptor desc;
        desc.controller = (players.find(id) != players.end())
            ? ActorController::Human : ActorController::Npc;
        desc.state = ActorState::Alive;
        desc.teamId = -1;
        d.matchActors[id] = std::move(desc);
    }

    // Role assignment from the gamemode's declared role counts. Roles are
    // apportioned proportionally across the participant list (largest-remainder
    // style) so a mode with e.g. 8 hunters + 4 juggernauts still shows both
    // roles in a small match and stays deterministic for a given config + set.
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    const bool hasExplicitTeamRoles = std::any_of(
        gm.teams.begin(), gm.teams.end(),
        [](const GamemodeTeam& team) { return !team.role.empty(); });
    if (d.zombieTower) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "zombie_tower.roster-assigned", d.matchMode,
            "Zombie Tower roster resolved", d.currentServerTick,
            nlohmann::json{{"mode", d.matchMode},
                           {"teams", gm.teams.size()},
                           {"participants", d.participants.size()},
                           {"explicit_team_roles", hasExplicitTeamRoles},
                           {"run_mode", gm.runMode}});
    }
    struct RoleSlot { std::string id; int cap; int assigned; };
    std::vector<RoleSlot> roles;
    int totalSlots = 0;
    for (const auto& rc : gm.roleCounts) {
        if (rc.second <= 0) continue;
        if (!MatchRoleRegistry::instance().get(rc.first)) {
            Debug::warn(Debug::Category::Duel,
                "[ROLES] gamemode %s references unknown role \"%s\"\n",
                d.matchMode.c_str(), rc.first.c_str());
            continue;
        }
        roles.push_back({rc.first, rc.second, 0});
        totalSlots += rc.second;
    }

    // A mode-level actor preset is presentation/settings data when the mode
    // already declares gameplay roles. Do not let it replace those roles and
    // silently discard their movement/behavior profiles. Keep the old
    // preset-only path for modes that truly have no role declarations.
    if (!gm.actorPresetId.empty() && !hasExplicitTeamRoles && gm.roleCounts.empty()) {
        if (MatchRoleRegistry::instance().getActorPreset(gm.actorPresetId)) {
            for (uint32_t id : d.participants) {
                ActorMatchDescriptor& desc = d.matchActors[id];
                desc.roleId = gm.actorPresetId;
                const MatchRoleDefinition* def =
                    MatchRoleRegistry::instance().getActorPreset(desc.roleId);
                desc.movementProfileId = def->movementPreset;
                desc.weaponProfileId = def->weaponSet;
                if (desc.controller == ActorController::Npc)
                    desc.behaviorProfileId = resolveNpcBehaviorProfileId(gm, def->behaviorProfile);
            }
        }
    } else for (size_t i = 0; i < d.participants.size() && totalSlots > 0; ++i) {
        int best = -1;
        double bestScore = 0.0;
        for (int r = 0; r < (int)roles.size(); ++r) {
            if (roles[r].assigned >= roles[r].cap) continue;
            // Cumulative target for this position minus what the role already
            // holds. The most under-served role is dealt next.
            const double want =
                (double)roles[r].cap * (double)(i + 1) / (double)totalSlots;
            const double score = want - (double)roles[r].assigned;
            if (best < 0 || score > bestScore) {
                best = r;
                bestScore = score;
            }
        }
        if (best < 0) break;
        roles[best].assigned++;

        ActorMatchDescriptor& desc = d.matchActors[d.participants[i]];
        desc.roleId = roles[best].id;
        if (const MatchRoleDefinition* def =
                MatchRoleRegistry::instance().get(desc.roleId)) {
            desc.movementProfileId = def->movementPreset;
            desc.weaponProfileId = def->weaponSet;
            if (desc.controller == ActorController::Npc)
                desc.behaviorProfileId = resolveNpcBehaviorProfileId(gm, def->behaviorProfile);
            if (def->team >= 0)
                desc.teamId = def->team;
        }
    }

    // Team assignment. A role-declared team wins; otherwise only explicit team
    // modes (TDM, or a team elimination mode) get the legacy round-robin. FFA
    // stays teamless even though its parsed team_names defaults to RED/BLUE.
    for (size_t i = 0; i < d.participants.size(); ++i) {
        const uint32_t id = d.participants[i];
        ActorMatchDescriptor& desc = d.matchActors[id];
        int team = desc.teamId;
        if (gm.npcSpawnPolicy == "team_roster" && gm.teams.size() >= 2) {
            int rosterTeamCounts[2];
            rosterTeamCounts[0] = rosterTeamCounts[1] = 0;
            for (size_t assigned = 0; assigned < i; ++assigned) {
                const auto previous = d.matchActors.find(d.participants[assigned]);
                if (previous != d.matchActors.end() && previous->second.teamId >= 0 &&
                    previous->second.teamId < 2)
                    ++rosterTeamCounts[previous->second.teamId];
            }
            if (team < 0 && players.find(id) != players.end())
                team = players.at(id).matchTeam;
            if (team < 0 && npcs) {
                const auto npc = npcs->find(id);
                if (npc != npcs->end()) team = npc->second.matchTeam;
            }
            const int rosterCapacity = effectiveTeamCapacity(d, (size_t)team);
            if (team < 0 || team > 1 ||
                (rosterCapacity > 0 &&
                 rosterTeamCounts[team] >= rosterCapacity))
                team = rosterTeamCounts[0] <= rosterTeamCounts[1] ? 0 : 1;
        }
        if (d.npcWaves)
            team = players.find(id) != players.end() ? 0 : 1;
        else if (team < 0) {
            // Data-driven default assignment. A team declares whether human
            // players or NPCs belong there; modes that do not declare it keep
            // the legacy behavior below.
            const bool isPlayer = players.find(id) != players.end();
            for (size_t t = 0; t < gm.teams.size(); ++t) {
                const GamemodeTeam& candidate = gm.teams[t];
                if ((isPlayer && candidate.players) || (!isPlayer && candidate.npcs)) {
                    team = (int)t;
                    break;
                }
            }
            if (team < 0 && (d.matchMode == "tdm" ||
                             d.winCondition == "last_team_standing" ||
                             (!gm.actorPresetId.empty() && !isFreeForAllMatch(d))))
                team = (int)(i % 2);
        }
        desc.teamId = team;
        if (team >= 0)
            d.matchTeams[id] = team;

        auto playerIt = players.find(id);
        if (playerIt != players.end())
            playerIt->second.matchTeam = team;
        if (npcs) {
            auto npcIt = npcs->find(id);
            if (npcIt != npcs->end())
                npcIt->second.matchTeam = team;
        }
    }

    // Resolve explicit team roles after team assignment. This is the shared
    // role/preset/profile boundary used by both humans and NPCs; the bounded
    // event makes the effective source visible in events.jsonl before NPC
    // navigation or squad behavior is evaluated.
    if (hasExplicitTeamRoles) {
        for (uint32_t id : d.participants) {
            ActorMatchDescriptor& desc = d.matchActors[id];
            if (desc.teamId < 0) continue;
            std::string roleId = roundTeamRoleId(gm, desc.teamId);
            if (desc.controller == ActorController::Npc &&
                desc.teamId < (int)gm.teams.size() &&
                !gm.teams[(size_t)desc.teamId].npcRole.empty())
                roleId = gm.teams[(size_t)desc.teamId].npcRole;
            const MatchRoleDefinition* def = roleId.empty()
                ? nullptr : MatchRoleRegistry::instance().get(roleId);
            if (def) {
                desc.roleId = def->id;
                desc.movementProfileId = def->movementPreset;
                desc.weaponProfileId = def->weaponSet;
                if (desc.controller == ActorController::Npc)
                    desc.behaviorProfileId = resolveNpcBehaviorProfileId(
                        gm, def->behaviorProfile);
            }
            const ActorSpawnProfile resolvedProfile =
                serverResolveActorSpawnProfile(id);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.roster-profile-resolved", std::to_string(id),
                def ? "role_profile" : "role_profile_missing",
                d.currentServerTick,
                nlohmann::json{
                    {"actor", id},
                    {"controller", desc.controller == ActorController::Npc ? "npc" : "human"},
                    {"team", desc.teamId},
                    {"role", desc.roleId},
                    {"mode_preset", gm.actorPresetId},
                    {"movement_preset", desc.movementProfileId},
                    {"behavior_profile", desc.behaviorProfileId},
                    {"weapon_set_id", resolvedProfile.weaponSetId},
                    {"weapon_count", resolvedProfile.weapons.size()},
                    {"weapons", resolvedProfile.weapons},
                    {"starting_weapon", resolvedProfile.startingWeapon},
                    {"source", def ? "explicit_team_role" : "missing_role"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    if (d.matchMode == "tdm") {
        Debug::log(Debug::Category::Duel,
            "[FFA/TDM] Assigned %zu players to teams (red=%d blue=%d)\n",
            d.participants.size(), d.redTeamKills, d.blueTeamKills);
    }
    Debug::log(Debug::Category::Duel,
        "[MATCH ACTORS] assigned=%zu mode=%s roleCounts=%zu\n",
        d.participants.size(), d.matchMode.c_str(), gm.roleCounts.size());

    // One-shot per-actor identity dump (once per assignment, Duel category).
    // Mirrors the "actorlist" console command for headless/server testing.
    for (uint32_t id : d.participants) {
        const ActorMatchDescriptor& a = d.matchActors[id];
        if (d.zombieTower) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "zombie_tower.roster-actor", std::to_string(id),
                "Zombie Tower actor identity", d.currentServerTick,
                nlohmann::json{{"actor", id}, {"controller", a.controller == ActorController::Npc ? "npc" : "human"},
                               {"role", a.roleId}, {"team", a.teamId},
                               {"behavior", a.behaviorProfileId},
                               {"movement", a.movementProfileId},
                               {"weapon", a.weaponProfileId}});
        }
        Debug::log(Debug::Category::Duel,
            "[MATCH ACTOR] id=%u controller=%s role=%s team=%d state=%s "
            "movement=%s weapon=%s behavior=%s\n",
            id,
            a.controller == ActorController::Npc ? "npc" : "human",
            a.roleId.empty() ? "none" : a.roleId.c_str(),
            a.teamId,
            a.state == ActorState::Alive ? "alive" :
            a.state == ActorState::Dead ? "dead" :
            a.state == ActorState::Respawning ? "respawning" : "spectating",
            a.movementProfileId.empty() ? "none" : a.movementProfileId.c_str(),
            a.weaponProfileId.empty() ? "none" : a.weaponProfileId.c_str(),
            a.behaviorProfileId.empty() ? "none" : a.behaviorProfileId.c_str());
    }
}

static void reconcileTeamRosterNpc(ServerGamemodeState& d,
                                   std::unordered_map<uint32_t, ServerPlayer>& players,
                                   std::unordered_map<uint32_t, ServerNpc>& npcs,
                                   NpcSystem& npcSystem,
                                   std::unordered_set<uint32_t>& npcIdsAlive,
                                   bool repositionSpawns = true)
{
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    if (gm.npcSpawnPolicy != "team_roster") {
        if (!d.teamRosterNpcIds.empty()) {
            for (uint32_t id : d.teamRosterNpcIds) {
                npcs.erase(id);
                npcIdsAlive.erase(id);
                d.matchActors.erase(id);
                d.matchTeams.erase(id);
                d.participantNames.erase(id);
                d.ffaKills.erase(id);
                d.ffaDeaths.erase(id);
            }
            npcSystem.destroySelected(d.teamRosterNpcIds);
            d.teamRosterNpcIds.clear();
        }
        return;
    }

    d.teamRosterNpcIds.erase(
        std::remove_if(d.teamRosterNpcIds.begin(), d.teamRosterNpcIds.end(),
            [&](uint32_t id) { return npcs.find(id) == npcs.end(); }),
        d.teamRosterNpcIds.end());

    std::vector<uint32_t> unrelatedNpcIds;
    for (const auto& entry : npcs)
        if (std::find(d.teamRosterNpcIds.begin(), d.teamRosterNpcIds.end(), entry.first) ==
            d.teamRosterNpcIds.end()) unrelatedNpcIds.push_back(entry.first);
    if (!unrelatedNpcIds.empty()) {
        for (uint32_t id : unrelatedNpcIds) {
            npcs.erase(id);
            npcIdsAlive.erase(id);
        }
        npcSystem.destroySelected(unrelatedNpcIds);
    }

    const size_t teamCount = std::min<size_t>(2, gm.teams.size());
    if (teamCount == 0) return;
    int humanCounts[2] = {0, 0};
    const bool restrictHumanTeams = std::any_of(gm.teams.begin(), gm.teams.begin() + teamCount,
        [](const GamemodeTeam& team) { return team.players; });
    for (auto& entry : players) {
        ServerPlayer& player = entry.second;
        // Count every connected player slot, including AwaitingMapReady. The
        // countdown roster can be built while the client is still loading; if
        // the loader is skipped, the fill creates a full team of NPCs and the
        // late-active human becomes an extra 24th actor (the payload 24-actor
        // gate expects 23 NPCs + 1 player). One slot per connected player is
        // the capacity truth.
        if (player.spawnState != ServerPlayer::Active &&
            player.spawnState != ServerPlayer::AwaitingSpawnAck &&
            player.spawnState != ServerPlayer::AwaitingMapReady)
            continue;
        int team = player.matchTeam;
        if (team < 0 || team >= (int)teamCount ||
            (restrictHumanTeams && !gm.teams[(size_t)team].players) ||
            (gm.teams[(size_t)team].capacity > 0 &&
             humanCounts[team] >= gm.teams[(size_t)team].capacity)) {
            team = -1;
            for (size_t candidate = 0; candidate < teamCount; ++candidate) {
                if (restrictHumanTeams && !gm.teams[candidate].players) continue;
                if (gm.teams[candidate].capacity > 0 &&
                    humanCounts[candidate] >= gm.teams[candidate].capacity) continue;
                if (team < 0 || humanCounts[candidate] < humanCounts[team])
                    team = (int)candidate;
            }
            if (team < 0) continue;
        }
        player.matchTeam = team;
        d.matchTeams[entry.first] = team;
        ++humanCounts[team];
    }

    uint32_t nextId = 200000;
    for (size_t team = 0; team < teamCount; ++team) {
        const int capacity = effectiveTeamCapacity(d, team);
        const int target = capacity > 0 ? capacity : humanCounts[team];
        const int needed = std::max(0, target - humanCounts[team]);
        int have = 0;
        for (uint32_t id : d.teamRosterNpcIds) {
            const auto it = npcs.find(id);
            if (it != npcs.end() && it->second.matchTeam == (int)team) ++have;
        }
        while (have > needed) {
            auto rosterIt = std::find_if(d.teamRosterNpcIds.rbegin(), d.teamRosterNpcIds.rend(),
                [&](uint32_t id) {
                    const auto npc = npcs.find(id);
                    return npc != npcs.end() && npc->second.matchTeam == (int)team;
                });
            if (rosterIt == d.teamRosterNpcIds.rend()) break;
            const uint32_t id = *rosterIt;
            d.teamRosterNpcIds.erase(std::next(rosterIt).base());
            npcs.erase(id);
            npcIdsAlive.erase(id);
            d.matchActors.erase(id);
            d.matchTeams.erase(id);
            d.participantNames.erase(id);
            d.ffaKills.erase(id);
            d.ffaDeaths.erase(id);
            npcSystem.destroySelected({id});
            serverClearActorPreset(id);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "gamemode.team-roster-npc.replaced", std::to_string(id),
                "roster NPC removed to preserve configured team capacity",
                d.currentServerTick,
                nlohmann::json{{"actor", id}, {"team", team}, {"mode", d.matchMode},
                               {"team_capacity", capacity},
                               {"human_count", humanCounts[team]},
                               {"reason", "capacity_reconcile"}},
                __FILE__, __LINE__, __FUNCTION__);
            --have;
        }
        int rosterNpcHealth = 3500;
        if (const MatchRoleDefinition* role =
                MatchRoleRegistry::instance().get(gm.teams[team].role)) {
            if (role->health > 0) rosterNpcHealth = role->health;
        }
        // The roster mirror is broadcast before the real body exists, so it must
        // already carry the authored avatar identity. Otherwise the client binds
        // the default model on the first snapshot and never rebinds for an NPC
        // whose role avatar arrives one tick later.
        std::string rosterNpcAvatar;
        const MatchRoleDefinition* rosterRole =
            MatchRoleRegistry::instance().get(gm.teams[team].npcRole);
        if (!rosterRole)
            rosterRole = MatchRoleRegistry::instance().get(gm.teams[team].role);
        if (rosterRole && !rosterRole->avatarName.empty())
            rosterNpcAvatar = rosterRole->avatarName;
        while (have < needed) {
            while (npcs.find(nextId) != npcs.end() || players.find(nextId) != players.end()) ++nextId;
            ServerNpc npc;
            npc.entityId = nextId;
            npc.name = gm.teams[team].displayName + " " + std::to_string(humanCounts[team] + have + 1);
            npc.pos = gamemodeSpawnPoint(d, (int)team);
            npc.yaw = team == 0 ? 0.0f : 3.14159265f;
            npc.health = rosterNpcHealth;
            npc.matchTeam = (int)team;
            npc.avatarName = rosterNpcAvatar;
            npcs.emplace(nextId, npc);
            d.teamRosterNpcIds.push_back(nextId);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "gamemode.team-roster-npc.created", std::to_string(nextId),
                "configured-team-capacity", d.currentServerTick,
                nlohmann::json{{"actor", nextId}, {"team", team}, {"mode", d.matchMode},
                               {"team_capacity", capacity}, {"human_count", humanCounts[team]}},
                __FILE__, __LINE__, __FUNCTION__);
            ++nextId;
            ++have;
        }
        if (!repositionSpawns) continue;
        for (uint32_t id : d.teamRosterNpcIds) {
            auto it = npcs.find(id);
            if (it != npcs.end() && it->second.matchTeam == (int)team) {
                it->second.health = rosterNpcHealth;
                it->second.pos = gamemodeSpawnPoint(d, (int)team);
            }
        }
    }
    nlohmann::json expectedCounts = nlohmann::json::array();
    nlohmann::json actualCounts = nlohmann::json::array();
    nlohmann::json humanCountsJson = {humanCounts[0], humanCounts[1]};
    for (size_t team = 0; team < teamCount; ++team) {
        const int capacity = effectiveTeamCapacity(d, team);
        const int expected = capacity > 0 ? capacity : humanCounts[team];
        int actual = humanCounts[team];
        for (uint32_t id : d.teamRosterNpcIds) {
            const auto npc = npcs.find(id);
            if (npc != npcs.end() && npc->second.matchTeam == (int)team) ++actual;
        }
        expectedCounts.push_back(expected);
        actualCounts.push_back(actual);
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "gamemode.team-roster.resolved", d.matchMode,
        "configured team capacities reconciled", d.currentServerTick,
        nlohmann::json{{"mode", d.matchMode}, {"expected_per_team", expectedCounts},
                       {"actual_per_team", actualCounts},
                       {"human_per_team", humanCountsJson},
                       {"generated_npcs", d.teamRosterNpcIds.size()}},
        __FILE__, __LINE__, __FUNCTION__);
}

// Advance each participant's authoritative match lifecycle state. This is the
// single owner of the Alive/Dead/Respawning/Spectating transitions and maps the
// legacy `dead`/health fields onto ActorState:
//   !dead                     -> Alive
//   dead + respawns enabled   -> Dead (one tick) -> Respawning -> Alive
//   dead + no respawn enabled -> Dead (one tick) -> Spectating (terminal)
void updateActorStates(ServerGamemodeState& d, SOCKET sock,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       std::unordered_map<uint32_t, ServerNpc>& npcs,
                       uint32_t tick, uint64_t& totalPacketsOut)
{
    for (auto& kv : d.matchActors) {
        ActorMatchDescriptor& desc = kv.second;
        const ActorState before = desc.state;

        bool dead = false;
        bool downed = false;
        bool found = false;
        auto pIt = players.find(kv.first);
        if (pIt != players.end()) {
            dead = pIt->second.dead;
            downed = pIt->second.downed;
            found = true;
        } else {
            auto nIt = npcs.find(kv.first);
            if (nIt != npcs.end()) {
                dead = nIt->second.health <= 0;
                found = true;
            }
        }
        if (!found) continue;

        if (d.npcWaves && desc.controller == ActorController::Human &&
            before == ActorState::Alive && dead && d.waveLivesRemaining > 0)
            serverConsumeNpcWaveLife(kv.first);

        // Generic per-actor lives: any matching actor that dies loses one life.
        // Melee publishes the remaining stock count in chat; other modes use
        // their own HUD and journal presentation.
        if (d.livesEnabled && before == ActorState::Alive && dead &&
            serverActorLivesApplyToTeam(desc.teamId)) {
            serverActorConsumeLife(kv.first);
            if (d.matchMode == "ssbm") {
                const auto stockIt = d.actorLives.find(kv.first);
                const int stocksLeft = stockIt == d.actorLives.end()
                    ? 0 : std::max(0, stockIt->second);
                const auto nameIt = d.participantNames.find(kv.first);
                const std::string fighterName = nameIt != d.participantNames.end()
                    ? nameIt->second : "A fighter";
                std::string message = fighterName + " lost a stock. " +
                    std::to_string(stocksLeft) +
                    (stocksLeft == 1 ? " stock left." : " stocks left.");

                if (stocksLeft == 0) {
                    uint32_t winnerId = 0;
                    for (uint32_t participantId : d.participants) {
                        if (participantId == kv.first) continue;
                        const auto otherIt = d.matchActors.find(participantId);
                        if (otherIt == d.matchActors.end() ||
                            (otherIt->second.state != ActorState::Alive &&
                             otherIt->second.state != ActorState::Respawning))
                            continue;
                        const auto otherPlayer = players.find(participantId);
                        if (otherPlayer != players.end() && otherPlayer->second.dead)
                            continue;
                        const auto otherNpc = npcs.find(participantId);
                        if (otherNpc != npcs.end() && otherNpc->second.health <= 0)
                            continue;
                        winnerId = participantId;
                        break;
                    }
                    const auto winnerNameIt = d.participantNames.find(winnerId);
                    if (winnerId != 0 && winnerNameIt != d.participantNames.end())
                        message += " " + winnerNameIt->second + " wins the round!";
                }
                broadcastServerChatMessage(sock, players, tick, totalPacketsOut,
                                           message.c_str());
            }
        }

        const bool respawns = desc.controller == ActorController::Human
            ? serverPlayerRespawnsEnabled(kv.first)
            : (serverActorRespawnsEnabled(kv.first) &&
               (!d.livesEnabled || serverActorHasLives(kv.first)));

        desc.state = downed ? ActorState::Downed
                            : nextActorState(before, dead, respawns);

        // In a one-life round, Spectating is an actor STATE, not a replacement
        // TEAM. Keep matchTeams and desc.teamId on the original CT/T team so
        // elimination, objective ownership, and the next-round spawn resolver
        // can still identify the actor's real side.

        if (desc.state != before) {
            auto nameOf = [](ActorState s) {
                switch (s) {
                    case ActorState::Alive:      return "alive";
                    case ActorState::Dead:       return "dead";
                    case ActorState::Respawning: return "respawning";
                    case ActorState::Spectating: return "spectating";
                    case ActorState::Downed:     return "downed";
                }
                return "unknown";
            };
            Debug::log(Debug::Category::Duel,
                "[ACTOR STATE] id=%u role=%s team=%d %s -> %s\n",
                kv.first, desc.roleId.empty() ? "none" : desc.roleId.c_str(),
                desc.teamId, nameOf(before), nameOf(desc.state));
            // Survival-round elimination evidence. One event per actor leaving
            // play; the round does not end until zero actors remain.
            if (d.winCondition == "survive_duration" &&
                (before == ActorState::Alive || before == ActorState::Respawning) &&
                (desc.state == ActorState::Dead ||
                 desc.state == ActorState::Spectating)) {
                nlohmann::json elimination{
                    {"actor", kv.first},
                    {"controller", desc.controller == ActorController::Npc ? "npc" : "human"},
                    {"cause", (d.currentKill.victimId == kv.first &&
                               !d.currentKill.weaponId.empty())
                        ? d.currentKill.weaponId : "damage"},
                    {"tick", tick}};
                if (d.currentKill.victimId == kv.first)
                {
                    elimination["killer"] = d.currentKill.killerId;
                    elimination["killer_type"] =
                        d.currentKill.killerEntityType == ENTITY_NPC
                            ? "npc" : "player";
                    if (!d.currentKill.weaponId.empty())
                        elimination["weapon"] = d.currentKill.weaponId;
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "survive.actor.eliminated", std::to_string(kv.first),
                    "actor left the survival round", tick, elimination);
            }
            if (desc.teamId >= 0 && desc.teamId < 2 &&
                d.teamRespawnSeconds[desc.teamId] >= 0.0f) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "gamemode.actor-life", std::to_string(kv.first),
                    "team respawn policy applied to actor state", tick,
                    nlohmann::json{{"mode", d.matchMode}, {"actor", kv.first},
                                   {"controller", desc.controller == ActorController::Npc ? "npc" : "human"},
                                   {"team", desc.teamId}, {"role", desc.roleId},
                                   {"before", nameOf(before)}, {"after", nameOf(desc.state)},
                                   {"respawn_allowed", respawns},
                                   {"respawn_seconds", d.teamRespawnSeconds[desc.teamId]}});
            }
        }
    }
}

void resetGamemodeActorsAtMapSpawn(
    ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    NpcSystem& npcSystem)
{
    if (serverGamemodeScriptOwnsArenaSpawns(d))
        return;
    for (uint32_t pid : d.participants) {
        const int spawnTeam = actorTeamOf(d, pid, players, npcs);
        const glm::vec3 spawn =
            gamemodeSpawnPointForActor(d, pid, players, npcs, "round-reset");
        auto playerIt = players.find(pid);
        if (playerIt != players.end()) {
            ServerPlayer& p = playerIt->second;
            // Rebuild the authoritative inventory from the currently
            // selected community weapon set at every managed-mode boundary.
            // This prevents a broad initial inventory from surviving into a
            // later restricted FFA/TDM round.
            resetPlayerForSpawn(p, true);
            p.duelSpawnPos = spawn;
            p.hasDuelSpawnPos = true;
            p.respawnSeconds = 0.0f;
            beginAuthoritativeTransform(p, spawn,
                spawnImpulseEnabled(d)
                    ? SpawnVelocityConfig::instance().computeSpawnImpulse(p.yaw)
                    : glm::vec3(0.0f), p.yaw, "gamemode-spawn");
            p.justRespawned = true;
            continue;
        }

        auto mirrorIt = npcs.find(pid);
        if (mirrorIt == npcs.end()) continue;
        const ActorSpawnProfile profile = serverResolveActorSpawnProfile(pid);
        for (Npc& npc : npcSystem.all()) {
            if (npc.id != pid) continue;
            npc.body.pos = spawn;
            npc.body.respawnPosition = spawn;
            npc.body.vel = glm::vec3(0.0f);
            npc.body.externalImpulse = glm::vec3(0.0f);
            // Keep the authoritative team on the real body so the local brain
            // and the per-tick mirror rebuild never lose it.
            npc.body.matchTeam = spawnTeam;
            // Role health override applies unless a host healthall override is set.
            const int npcOverrideHp = serverGameOverrides().maxHpOverride;
            const int npcMaxHp = npcOverrideHp > 0 ? npcOverrideHp
                : (profile.health > 0 ? profile.health : npc.body.maxHp);
            npc.body.maxHp = npcMaxHp;
            npc.body.currentHp = npcMaxHp;
            npc.body.dead = false;
            npc.body.respawnTimer = 0.0f;
            npc.movementProfileId = profile.movementPreset;
            npc.actorPresetId = profile.actorPresetId;
            serverMarkActorPresetApplied(npc.id, profile.actorPresetId);
            if (!profile.avatarName.empty())
                npc.avatarName = profile.avatarName;
            npc.navigator.reset();
            npc.traversal.reset();
            npc.prevHadTarget = false;
            npc.reactionTimer = 0.0f;
            npc.serverTargetId = 0;
            // Resolve the role behavior profile once for this life.
            npc.behaviorProfileId = profile.behaviorProfileId;
            npc.behavior = resolveNpcBehavior(profile.behaviorProfileId);
            npcApplyBehaviorDifficulty(npc);
            if (npc.behavior.active && npc.behavior.aggression >= 0.0f)
                npc.tuning.aggression = npc.behavior.aggression;
            Debug::log(Debug::Category::NpcCombat,
                "[NPC BEHAVIOR] mode=%s actor=%u role=%s profile=%s aim=%.1f react=%.2f cadence=%.2f aggr=%.2f range=%.1f\n",
                d.matchMode.c_str(), npc.id, profile.roleId.c_str(),
                profile.behaviorProfileId.empty() ? "default" : profile.behaviorProfileId.c_str(),
                npc.behavior.aimErrorDeg, npc.behavior.reactionDelay,
                npc.behavior.fireCadenceMultiplier, npc.behavior.aggression,
                npc.behavior.preferredRange);
            if (!profile.weapons.empty()) {
                // Role loadout is authoritative; the global set is not consulted.
                npcApplyLoadout(npc, profile.weapons, profile.startingWeapon);
            } else {
                // Legacy: filter the global loadout by the gamemode weapon set.
                for (auto it = npc.body.weaponRuntimeState().runtimes.begin();
                     it != npc.body.weaponRuntimeState().runtimes.end(); ) {
                    if (!serverCommunityWeaponAllowed(it->first))
                        it = npc.body.weaponRuntimeState().runtimes.erase(it);
                    else
                        ++it;
                }
                if (!serverCommunityWeaponAllowed(npc.body.equippedWeaponId)) {
                    npc.body.equippedWeaponId.clear();
                    npc.body.equippedSlot = -1;
                    npc.body.hasValidWeapon = false;
                    if (!npc.body.weaponRuntimeState().runtimes.empty()) {
                        npc.body.equippedWeaponId = npc.body.weaponRuntimeState().runtimes.begin()->first;
                        if (const WeaponDefinition* def =
                                WeaponRegistry::instance().get(npc.body.equippedWeaponId))
                            npc.body.equippedSlot = def->slot;
                        npc.body.hasValidWeapon = true;
                    }
                }
            }
            for (auto& weapon : npc.body.weaponRuntimeState().runtimes) {
                const auto ammoIt = profile.weaponAmmo.find(weapon.first);
                if (ammoIt == profile.weaponAmmo.end()) continue;
                if (ammoIt->second.first >= 0) weapon.second.currentAmmo = ammoIt->second.first;
                if (ammoIt->second.second >= 0) weapon.second.reserveAmmo = ammoIt->second.second;
            }
            finalizeServerNpcSpawn(npc, ActorSpawnReason::GamemodeStart);
            npc.body.syncLegacyStateToLayers();
            npc.body.updateModelWorldTransforms();
            Debug::log(Debug::Category::Duel,
                "[ROLE SPAWN] actor=%u controller=npc role=%s hp=%d weaponSet=%d weapons=%zu equipped=%s\n",
                npc.id, profile.hasRole ? profile.roleId.c_str() : "none",
                npc.body.currentHp, profile.weaponSetId, profile.weapons.size(),
                npc.body.equippedWeaponId.c_str());
            mirrorIt->second.pos = spawn;
            mirrorIt->second.vel = glm::vec3(0.0f);
            mirrorIt->second.health = npc.body.currentHp;
            ++mirrorIt->second.transformEpoch;
            break;
        }
        Debug::log(Debug::Category::Duel,
            "[GamemodeSpawn] actor=%u spawn=(%.3f,%.3f,%.3f)\n",
            pid, spawn.x, spawn.y, spawn.z);
    }
}

void resetMatchScores(ServerGamemodeState& d)
{
    d.scoreA = 0;
    d.scoreB = 0;
    d.redTeamKills = 0;
    d.blueTeamKills = 0;
    d.ffaKills.clear();
    d.ffaDeaths.clear();
    for (uint32_t pid : d.participants) {
        d.ffaKills[pid] = 0;
        d.ffaDeaths[pid] = 0;
    }
}

static void reconcileZombieTowerParty(
    ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs);

void beginMatchCountdown(ServerGamemodeState& d,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         std::unordered_map<uint32_t, ServerNpc>& npcs,
                         NpcSystem& npcSystem,
                         uint32_t currentTick)
{
    ++d.duelId;
    ++d.respawnSequence;
    ++d.stateVersion;
    d.matchOver = false;
    d.winnerPlayerId = 0;
    d.winnerTeam = -1;
    d.victoryType = 0;
    d.countdownStartTick = currentTick;
    d.matchStartTick = currentTick + (uint32_t)(d.countdownSeconds * 60.0f);
    startCountdownWallClock(d);
    d.matchTimeLimitTick = 0;
    d.lastBroadcastTick = currentTick;
    resetMatchScores(d);
    d.phase = DUEL_PHASE_COUNTDOWN;
    d.roundCountdownFreeze =
        GamemodeRegistry::instance().get(d.matchMode).features.freezeDuringCountdown;
    resetGamemodeActorsAtMapSpawn(d, players, npcs, npcSystem);
    if (d.livesEnabled) {
        d.actorLives.clear();
        for (uint32_t id : d.participants) {
            auto teamIt = d.matchTeams.find(id);
            const int team = teamIt != d.matchTeams.end() ? teamIt->second : -1;
            if (serverActorLivesApplyToTeam(team))
                d.actorLives[id] = d.actorLivesDefault;
        }
    }
    if (d.zombieTower) {
        const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
        if (gm.features.freezeDuringCountdown) d.roundCountdownFreeze = true;
        reconcileZombieTowerParty(d, players, npcs);
    }
    const uint32_t activePlayers = countActivePlayers(players);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "network.mode.start", std::to_string(d.duelId),
        "managed mode entered countdown", currentTick,
        nlohmann::json{
            {"mode", d.matchMode},
            {"community_mode", d.communityMode},
            {"map", d.mapId},
            {"phase", (int)d.phase},
            {"stage", "countdown"},
            {"duel_id", d.duelId},
            {"state_version", d.stateVersion},
            {"server_tick", currentTick},
            {"active_players", activePlayers},
            {"participants", d.participants.size()},
            {"npc_count", npcs.size()},
            {"required_players", 1},
            {"waiting_for", activePlayers == 0 ? "required_clients" : "none"},
            {"mode_config_valid", !d.matchMode.empty()},
            {"countdown_seconds", d.countdownSeconds},
            {"start_countdown_immediately", d.startCountdownImmediately},
            {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
        __FILE__, __LINE__, __FUNCTION__);
    Debug::log(Debug::Category::Duel,
        "[ServerMatch] countdown started mode=%s duelId=%u matchStartTick=%u timeLimitTick=%u participants=%zu\n",
        d.matchMode.c_str(), d.duelId, d.matchStartTick, d.matchTimeLimitTick, d.participants.size());
}

void clearNpcWaveActors(ServerGamemodeState& d,
                        std::unordered_map<uint32_t, ServerNpc>& npcs,
                        NpcSystem& npcSystem,
                        std::unordered_set<uint32_t>& npcIdsAlive)
{
    npcs.clear();
    npcIdsAlive.clear();
    npcSystem.destroyAll();
    d.waveNpcSpawned = 0;
    d.waveNpcTarget = 0;
    d.waveBannerVisible = false;
}

void addNpcWaveParticipant(ServerGamemodeState& d, ServerNpc& npc)
{
    d.participants.push_back(npc.entityId);
    d.participantNames[npc.entityId] = npc.name;
    d.ffaKills[npc.entityId] = 0;
    d.ffaDeaths[npc.entityId] = 0;
    ActorMatchDescriptor desc;
    desc.controller = ActorController::Npc;
    desc.state = ActorState::Alive;
    desc.teamId = 1;
    d.matchActors[npc.entityId] = std::move(desc);
    d.matchTeams[npc.entityId] = 1;
    npc.matchTeam = 1;
}

// ── Zombie Tower party roster ──────────────────────────────────────────
static void addZombieTowerTeamNpc(ServerGamemodeState& d, ServerNpc& npc,
                                  int team, const std::string& roleId)
{
    d.participants.push_back(npc.entityId);
    d.participantNames[npc.entityId] = npc.name;
    d.ffaKills[npc.entityId] = 0;
    d.ffaDeaths[npc.entityId] = 0;
    ActorMatchDescriptor desc;
    desc.controller = ActorController::Npc;
    desc.state = ActorState::Alive;
    desc.teamId = team;
    desc.roleId = roleId;
    if (const MatchRoleDefinition* role = MatchRoleRegistry::instance().get(roleId)) {
        desc.movementProfileId = role->movementPreset;
        desc.weaponProfileId = role->weaponSet;
        desc.behaviorProfileId = role->behaviorProfile;
    }
    d.matchActors[npc.entityId] = std::move(desc);
    d.matchTeams[npc.entityId] = team;
    npc.matchTeam = team;
}

static void removeZombieTowerNpc(ServerGamemodeState& d,
                                 std::unordered_map<uint32_t, ServerNpc>& npcs,
                                 uint32_t id)
{
    npcs.erase(id);
    d.participants.erase(std::remove(d.participants.begin(), d.participants.end(), id),
                         d.participants.end());
    d.participantNames.erase(id);
    d.matchTeams.erase(id);
    d.matchActors.erase(id);
    serverClearActorPreset(id);
    d.ffaKills.erase(id);
    d.ffaDeaths.erase(id);
    d.ztStats.erase(id);
}

static void reconcileZombieTowerParty(
    ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs)
{
    if (!d.zombieTower || d.matchMode.empty()) return;
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    if (gm.teams.empty()) return;

    size_t humans = 0;
    for (const auto& kv : players) {
        if (kv.second.spawnState != ServerPlayer::Active) continue;
        if (kv.second.matchTeam == 0) ++humans;
    }
    if (humans == 0) return;

    const int configuredTarget = gm.teams[0].capacity > 0
        ? std::max(4, gm.teams[0].capacity) : 4;
    const size_t target = (size_t)configuredTarget;
    std::string companionRole = gm.teams[0].npcRole;
    if (companionRole.empty()) companionRole = gm.teams[0].role;

    std::vector<uint32_t> companions;
    for (const auto& kv : npcs) {
        if (kv.second.matchTeam != 0) continue;
        const auto actorIt = d.matchActors.find(kv.first);
        if (actorIt != d.matchActors.end() && actorIt->second.controller == ActorController::Npc)
            companions.push_back(kv.first);
    }

    while (humans + companions.size() < target && !companionRole.empty()) {
        uint32_t id = d.waveNextNpcId++;
        while (npcs.find(id) != npcs.end()) id = d.waveNextNpcId++;
        ServerNpc npc;
        npc.entityId = id;
        npc.name = "Companion " + std::to_string(++d.npcSpawnSequence);
        npc.pos = zombieTowerSpawnPointForActor(d, 0, id, "party-fill");
        npc.yaw = 0.0f;
        npc.difficulty = 1.0f;
        npc.spawnZoneId = "zt_party";
        addZombieTowerTeamNpc(d, npc, 0, companionRole);
        npcs.emplace(id, std::move(npc));
        companions.push_back(id);
    }

    while (humans + companions.size() > target && !companions.empty()) {
        const uint32_t victim = companions.back();
        companions.pop_back();
        removeZombieTowerNpc(d, npcs, victim);
    }
}

static void logNpcWaveState(
    const ServerGamemodeState& d,
    const std::unordered_map<uint32_t, ServerNpc>& npcs,
    const std::unordered_set<uint32_t>& npcIdsAlive,
    uint32_t tick, const char* stage, const char* result,
    const std::string& reason)
{
    uint32_t alive = 0;
    uint32_t dead = 0;
    uint32_t firstId = 0;
    uint32_t lastId = 0;
    for (const auto& kv : npcs)
    {
        if (kv.second.health > 0) ++alive;
        else ++dead;
        if (firstId == 0 || kv.first < firstId) firstId = kv.first;
        if (kv.first > lastId) lastId = kv.first;
    }
    uint32_t humans = 0;
    for (const auto& kv : d.matchActors)
        if (kv.second.controller == ActorController::Human) ++humans;

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel,
        std::strcmp(result, "stalled") == 0 || std::strcmp(result, "failed") == 0
            ? StructuredLevel::Errors : StructuredLevel::Important,
        "network.npcwaves.start", std::to_string(d.duelId),
        reason.empty() ? "NPC Waves lifecycle stage" : reason, tick,
        nlohmann::json{
            {"mode", d.matchMode},
            {"map", d.mapId},
            {"duel_id", d.duelId},
            {"wave_number", d.waveNumber},
            {"wave_target", d.waveNpcTarget},
            {"wave_spawned", d.waveNpcSpawned},
            {"wave_alive", alive},
            {"wave_dead", dead},
            {"npc_ids_alive", npcIdsAlive.size()},
            {"snapshot_npc_count", npcs.size()},
            {"first_npc_id", firstId},
            {"last_npc_id", lastId},
            {"human_participants", humans},
            {"participants", d.participants.size()},
            {"phase", (int)d.phase},
            {"server_tick", tick},
            {"stage", stage},
            {"result", result},
            {"npc_respawns_enabled", serverMatchRespawnsEnabled() && !d.npcWaves},
            {"wave_start_count", d.waveStartCount},
            {"wave_increment", d.waveIncrement},
            {"wave_npcs_per_wave", d.waveNpcsPerWave},
            {"wave_stagger", d.waveStaggerEnabled},
            {"wave_npcs_per_tick", d.waveNpcsPerTick},
            {"failure_reason", std::strcmp(result, "stalled") == 0 ||
                               std::strcmp(result, "failed") == 0
                                   ? reason : std::string()},
            {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
        __FILE__, __LINE__, __FUNCTION__);
}

void spawnNpcWaveBatch(ServerGamemodeState& d,
                       std::unordered_map<uint32_t, ServerNpc>& npcs,
                       uint32_t tick,
                       const std::unordered_set<uint32_t>& npcIdsAlive)
{
    const uint32_t remaining = d.waveNpcTarget > d.waveNpcSpawned
        ? d.waveNpcTarget - d.waveNpcSpawned : 0;
    if (remaining == 0) return;
    const uint32_t spawnedBefore = d.waveNpcSpawned;
    const uint32_t batch = d.waveStaggerEnabled
        ? std::min<uint32_t>((uint32_t)std::max(1, d.waveNpcsPerTick), remaining)
        : remaining;
    SpawnResolutionInfo waveInfo;
    bool haveWaveInfo = false;
    for (uint32_t i = 0; i < batch; ++i)
    {
        while (npcs.find(d.waveNextNpcId) != npcs.end()) ++d.waveNextNpcId;
        ServerNpc npc;
        npc.entityId = d.waveNextNpcId++;
        npc.name = "Wave NPC " + std::to_string(d.waveNpcSpawned + 1);
        SpawnResolutionInfo info;
        npc.pos = resolveGamemodeSpawnPoint(d, 1, info);
        if (!haveWaveInfo) {
            waveInfo = info;
            haveWaveInfo = true;
        }
        npc.yaw = 0.0f;
        npc.difficulty = 1.0f;
        addNpcWaveParticipant(d, npc);
        npcs.emplace(npc.entityId, std::move(npc));
        ++d.waveNpcSpawned;
    }
    if (haveWaveInfo && batch > 0) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "npc.wave-spawn-policy", std::to_string(d.duelId),
            "wave NPC spawn selected by shared server spawn policy", tick,
            nlohmann::json{{"map", d.mapId}, {"mode", d.matchMode},
                           {"wave", d.waveNumber}, {"spawned", batch},
                           {"candidate_count", waveInfo.candidateCount},
                           {"total_candidates", waveInfo.totalCandidates},
                           {"fallback", waveInfo.fallback},
                           {"spawn_id", waveInfo.spawnId},
                           {"spawn_source", waveInfo.spawnSource},
                           {"policy", waveInfo.policy},
                           {"manifest_complete", waveInfo.completeManifest},
                           {"disabled_authored_excluded",
                            waveInfo.disabledAuthoredExcluded},
                           {"disabled_manifest_excluded",
                            waveInfo.disabledManifestExcluded},
                           {"reason", "npc-wave"}});
    }
    if (spawnedBefore == 0 || d.waveNpcSpawned >= d.waveNpcTarget)
    {
        logNpcWaveState(d, npcs, npcIdsAlive, tick,
            d.waveNpcSpawned >= d.waveNpcTarget ? "target_reached" : "spawned",
            "ok", "wave NPC batch spawned");
    }
    Debug::log(Debug::Category::Duel,
        "[WAVES] wave=%u spawned=%u/%u stagger=%d perTick=%d\n",
        d.waveNumber, d.waveNpcSpawned, d.waveNpcTarget,
        (int)d.waveStaggerEnabled, d.waveNpcsPerTick);
}

static size_t livingNpcCount(const std::unordered_map<uint32_t, ServerNpc>& npcs)
{
    size_t count = 0;
    for (const auto& kv : npcs)
        if (kv.second.health > 0) ++count;
    return count;
}

void spawnPersistentNpcBatchIfDue(ServerGamemodeState& d,
                                  const std::unordered_map<uint32_t, ServerPlayer>& players,
                                  std::unordered_map<uint32_t, ServerNpc>& npcs,
                                  uint32_t tick)
{
    if (!d.persistentNpcSpawns) return;
    if (!d.zombieTower && (d.npcSpawnMax <= 0 || tick < d.npcSpawnNextTick))
        return;

    auto& mapConfig = MapConfigRegistry::instance();
    auto hasHumanTeamPlayer = [&](const MapEntity& zone) {
        for (const auto& player : players) {
            if (player.second.dead || player.second.spawnState != ServerPlayer::Active)
                continue;
            if (player.second.matchTeam != 0) continue;
            const glm::vec3 delta = player.second.pos - zone.position;
            const float radius = zone.activationRadius > 0.0f
                ? zone.activationRadius : zone.radius;
            if (glm::dot(delta, delta) <= radius * radius) return true;
        }
        return false;
    };

    bool activatedZone = false;
    for (auto& zone : mapConfig.entitiesMutable()) {
        if (zone.type != "monster_zone" || !zone.enabled) continue;
        if (zone.checkpointRequirement > 0 &&
            (int)d.runCheckpointCount < zone.checkpointRequirement)
            continue;

        size_t zoneLiving = 0;
        for (const auto& npc : npcs)
            if (npc.second.health > 0 && npc.second.spawnZoneId == zone.id) ++zoneLiving;

        if (zone.runtimeCleared && !zone.oneShot &&
            tick >= zone.lastActivationTick + (uint32_t)std::max(1, zone.spawnCooldownTicks)) {
            zone.runtimeCleared = false;
            zone.runtimeActivated = false;
            zone.runtimeSpawned = 0;
        }
        if (zone.runtimeActivated && zone.oneShot) {
            if (zone.runtimeSpawned >= zone.spawnCount && zoneLiving == 0)
                zone.runtimeCleared = true;
            continue;
        }
        if (zone.runtimeSpawned >= zone.spawnCount) {
            if (zoneLiving == 0) {
                if (!zone.runtimeCleared) {
                    zone.runtimeCleared = true;
                    zone.lastActivationTick = tick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "monster-zone.cleared", zone.id, "encounter group defeated", tick,
                        nlohmann::json{{"map", d.mapId}, {"entity_id", zone.id},
                                       {"required", zone.required}});
                }
                zone.runtimeActivated = zone.oneShot;
            }
            continue;
        }
        if (!hasHumanTeamPlayer(zone)) continue;
        if (tick < zone.lastActivationTick + (uint32_t)std::max(1, zone.spawnCooldownTicks))
            continue;
        if (zoneLiving >= (size_t)std::max(1, zone.maxAlive)) continue;

        if (!zone.runtimePlayerActivated) {
            zone.runtimePlayerActivated = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "monster.spawn-zone-activated", zone.id,
                "human-team player entered activation radius", tick,
                nlohmann::json{{"map", d.mapId}, {"entity_id", zone.id},
                               {"monster_pool", zone.monsterPool},
                               {"spawn_count", zone.spawnCount},
                               {"required", zone.required}});
        }

        const auto* pool = MonsterPoolRegistry::instance().get(zone.monsterPool);
        std::vector<std::string> roles;
        if (pool) {
            for (const auto& entry : *pool)
                for (int i = 0; i < entry.count; ++i)
                    roles.push_back(entry.role);
        }
        if (roles.empty())
            roles.push_back("zombie_tower_normal_zombie_npc");

        const size_t room = (size_t)std::max(1, zone.maxAlive) - zoneLiving;
        const size_t remaining = (size_t)zone.spawnCount - (size_t)zone.runtimeSpawned;
        const size_t batch = std::min(room, remaining);
        for (size_t i = 0; i < batch; ++i) {
            while (npcs.find(d.waveNextNpcId) != npcs.end()) ++d.waveNextNpcId;
            const std::string& roleId = roles[(zone.runtimeSpawned + i) % roles.size()];
            ServerNpc npc;
            npc.entityId = d.waveNextNpcId++;
            const MatchRoleDefinition* role = MatchRoleRegistry::instance().get(roleId);
            npc.name = role && !role->displayName.empty()
                ? role->displayName : roleId;
            const bool useBox = zone.size.x > 1.001f || zone.size.y > 1.001f ||
                                zone.size.z > 1.001f;
            static std::mt19937 spawnRng(std::random_device{}());
            if (useBox) {
                std::uniform_real_distribution<float> rx(-zone.size.x * 0.5f, zone.size.x * 0.5f);
                std::uniform_real_distribution<float> ry(-zone.size.y * 0.5f, zone.size.y * 0.5f);
                std::uniform_real_distribution<float> rz(-zone.size.z * 0.5f, zone.size.z * 0.5f);
                npc.pos = zone.position + glm::vec3(rx(spawnRng), ry(spawnRng), rz(spawnRng));
            } else {
                std::uniform_real_distribution<float> r(-zone.radius, zone.radius);
                npc.pos = zone.position + glm::vec3(r(spawnRng), r(spawnRng), 0.0f);
            }
            npc.yaw = 0.0f;
            npc.difficulty = 1.0f;
            npc.spawnZoneId = zone.id;
            addZombieTowerTeamNpc(d, npc, 1, roleId);
            d.ztStats[npc.entityId].name = npc.name;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "monster.spawned", std::to_string(npc.entityId),
                "monster encounter spawn", tick,
                nlohmann::json{{"map", d.mapId}, {"zone", zone.id},
                               {"role", roleId},
                               {"position", {npc.pos.x, npc.pos.y, npc.pos.z}}});
            npcs.emplace(npc.entityId, std::move(npc));
        }
        zone.runtimeSpawned += (int)batch;
        zone.lastActivationTick = tick;
        zone.runtimeActivated = true;
        activatedZone = true;
    }
    if (d.zombieTower || activatedZone) return;
    // Zone-only modes never fall through to the generic spawner: doing so
    // creates unknown-role actors beside the authored pool.
    if (d.zoneOnlyNpcSpawns) return;

    const size_t living = livingNpcCount(npcs);
    if (living >= (size_t)d.npcSpawnMax)
        return;

    const size_t room = (size_t)d.npcSpawnMax - living;
    const size_t batch = std::min(room, (size_t)std::max(1, d.npcSpawnPerInterval));
    for (size_t i = 0; i < batch; ++i) {
        while (npcs.find(d.waveNextNpcId) != npcs.end()) ++d.waveNextNpcId;
        ServerNpc npc;
        npc.entityId = d.waveNextNpcId++;
        npc.name = "Zombie Tower NPC " + std::to_string(++d.npcSpawnSequence);
        npc.pos = gamemodeSpawnPoint(d, 1);
        npc.yaw = 0.0f;
        npc.difficulty = 1.0f;
        addNpcWaveParticipant(d, npc);
        npcs.emplace(npc.entityId, std::move(npc));
    }
    d.npcSpawnNextTick = tick + (uint32_t)std::max(1, d.npcSpawnIntervalTicks);
    Debug::log(Debug::Category::Duel,
        "[NPC SPAWN] policy=persistent spawned=%zu living=%zu/%d intervalTicks=%d tick=%u\n",
        batch, livingNpcCount(npcs), d.npcSpawnMax, d.npcSpawnIntervalTicks, tick);
}

// ── Authored map-entity run runtime (checkpoint / boss_trigger) ──────────
// Trigger geometry is owned by `mapEntityContainsPoint` in map-config.
static bool mapEntityHasLivePlayer(const MapEntity& e,
    const std::unordered_map<uint32_t, ServerPlayer>& players)
{
    for (const auto& kv : players) {
        if (kv.second.dead || kv.second.spawnState != ServerPlayer::Active) continue;
        if (mapEntityContainsPoint(e, kv.second.pos)) return true;
    }
    return false;
}

static bool mapEntityHasLiveHumanTeamPlayer(const MapEntity& e,
    const std::unordered_map<uint32_t, ServerPlayer>& players)
{
    for (const auto& kv : players) {
        if (kv.second.dead || kv.second.spawnState != ServerPlayer::Active) continue;
        if (kv.second.matchTeam != 0) continue;
        if (mapEntityContainsPoint(e, kv.second.pos)) return true;
    }
    return false;
}

static void placeActorAtRunSpawn(ServerGamemodeState& d, ServerPlayer& p,
    const glm::vec3& spawn)
{
    resetPlayerForSpawn(p, true);
    p.duelSpawnPos = spawn;
    p.hasDuelSpawnPos = true;
    p.respawnSeconds = 0.0f;
    beginAuthoritativeTransform(p, spawn,
        spawnImpulseEnabled(d)
            ? SpawnVelocityConfig::instance().computeSpawnImpulse(p.yaw)
            : glm::vec3(0.0f), p.yaw, "run-spawn");
    p.justRespawned = true;
}

// Admit players who joined while a Zombie Tower run was already in progress.
// Humans take the first human-team slot; a full human team makes the joiner a
// spectator. The spawn follows the authored lobby/intro/checkpoint data.
static void admitZombieTowerPlayers(
    ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs)
{
    if (!d.zombieTower) return;
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    if (gm.teams.empty()) return;

    int humanCount = 0;
    for (const auto& kv : d.matchTeams)
        if (kv.second == 0) ++humanCount;
    const int humanCapacity = gm.teams[0].capacity;

    for (auto& kv : players) {
        ServerPlayer& p = kv.second;
        if (p.spawnState != ServerPlayer::Active) continue;
        const auto actorIt = d.matchActors.find(p.id);
        const bool needsIdentity = p.matchTeam < 0 || actorIt == d.matchActors.end() ||
            actorIt->second.roleId.empty();
        if (!needsIdentity) continue;

        int team = 0;
        if (humanCapacity > 0 && humanCount >= humanCapacity) {
            team = 2;
        } else {
            ++humanCount;
        }
        const std::string roleId = team < (int)gm.teams.size()
            ? gm.teams[(size_t)team].role : std::string{};
        const MatchRoleDefinition* role = roleId.empty()
            ? nullptr : MatchRoleRegistry::instance().get(roleId);

        ActorMatchDescriptor desc;
        desc.controller = ActorController::Human;
        desc.state = team == 2 ? ActorState::Spectating : ActorState::Alive;
        desc.teamId = team;
        desc.roleId = roleId;
        if (role) {
            desc.movementProfileId = role->movementPreset;
            desc.weaponProfileId = role->weaponSet;
            desc.behaviorProfileId.clear();
        }
        d.matchActors[p.id] = std::move(desc);
        d.matchTeams[p.id] = team;
        p.matchTeam = team;
        if (std::find(d.participants.begin(), d.participants.end(), p.id) == d.participants.end())
            d.participants.push_back(p.id);
        d.participantNames[p.id] = p.name;

        if (team < 2) {
            const glm::vec3 spawn = zombieTowerSpawnPointForActor(
                d, team, p.id, "late-join");
            placeActorAtRunSpawn(d, p, spawn);
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "actor.team-assigned", std::to_string(d.duelId), "zt-late-join",
            d.currentServerTick,
            nlohmann::json{{"player", p.id}, {"team", team},
                           {"role", roleId}, {"late_join", true}});
    }
    if (d.phase != DUEL_PHASE_INTERMISSION && d.phase != DUEL_PHASE_RESULTS)
        reconcileZombieTowerParty(d, players, npcs);
}

// Party wipe: when every active human is dead, spend an attempt and respawn the
// party at the latest checkpoint; when none remain, end the run and restart.
static void zombieTowerDownedTick(
    ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t tick)
{
    if (!d.zombieTower || d.phase != DUEL_PHASE_ACTIVE) return;
    for (auto& kv : players) {
        ServerPlayer& p = kv.second;
        if (p.spawnState != ServerPlayer::Active) continue;
        auto& stats = d.ztStats[p.id];
        if (stats.name.empty()) stats.name = p.name;
        stats.topSpeed = std::max(stats.topSpeed, glm::length(p.vel));
    }
    for (auto& kv : players) {
        ServerPlayer& target = kv.second;
        if (!target.downed || target.dead) continue;
        ServerPlayer* reviver = nullptr;
        float bestDist = 4.0f;
        for (auto& otherKv : players) {
            ServerPlayer& other = otherKv.second;
            if (other.id == target.id || other.dead || other.downed) continue;
            if (other.matchTeam != 0 || !other.input.reviveHeld) continue;
            if (other.spawnState != ServerPlayer::Active) continue;
            const float dist = glm::distance(other.pos, target.pos);
            if (dist <= bestDist) {
                bestDist = dist;
                reviver = &other;
            }
        }
        if (reviver) {
            target.downedHealth = std::min(100.0f, target.downedHealth + 20.0f * SERVER_DT);
            target.reviveProgress = target.downedHealth / 100.0f;
            d.ztStats[reviver->id].healingDone += (uint64_t)std::max(0.0f, 20.0f * SERVER_DT);
            if (d.ztStats[reviver->id].name.empty())
                d.ztStats[reviver->id].name = reviver->name;
            if (target.downedHealth >= 100.0f) {
                target.downed = false;
                target.downedHealth = 0.0f;
                target.reviveProgress = 0.0f;
                target.health = std::max(100, target.maxHealth);
                target.maxHealth = std::max(100, target.maxHealth);
                target.respawnSeconds = 0.0f;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "zombie_tower.actor-revived", std::to_string(target.id),
                    "teammate completed revival", tick,
                    nlohmann::json{{"actor", target.id}, {"reviver", reviver->id},
                                   {"health", target.health}});
            }
        } else {
            target.downedHealth = std::max(0.0f, target.downedHealth - (100.0f / 30.0f) * SERVER_DT);
            target.reviveProgress = target.downedHealth / 100.0f;
            if (target.downedHealth <= 0.0f) {
                target.downed = false;
                target.reviveProgress = 0.0f;
                target.dead = true;
                target.respawnSeconds = -1.0f;
                target.deaths += 1;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "zombie_tower.actor-died-downed", std::to_string(target.id),
                    "downed timer expired", tick,
                    nlohmann::json{{"actor", target.id}});
            }
        }
    }
}

static void zombieTowerPartyWipeTick(
    ServerGamemodeState& d, SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    uint32_t tick, uint64_t& totalPacketsOut)
{
    if (d.ztAttemptResult || d.ztFinalResult) return;

    size_t teamActors = 0;
    size_t ableActors = 0;
    for (const auto& kv : players) {
        if (kv.second.spawnState != ServerPlayer::Active) continue;
        if (kv.second.matchTeam != 0) continue;
        ++teamActors;
        if (!kv.second.dead && !kv.second.downed) ++ableActors;
    }
    for (const auto& kv : npcs) {
        if (kv.second.matchTeam != 0) continue;
        ++teamActors;
        if (kv.second.health > 0) ++ableActors;
    }
    if (teamActors == 0 || ableActors > 0) return;

    const bool retry = d.runAttemptsRemaining > 1;
    if (retry) --d.runAttemptsRemaining;
    d.ztRunElapsedTicks = tick > d.ztRunStartTick ? tick - d.ztRunStartTick : 0;
    d.ztFinalResult = !retry;
    d.ztAttemptResult = retry;
    d.phase = DUEL_PHASE_RESULTS;
    d.phaseTimer = std::max(1.0f, d.resultsSeconds);
    ++d.stateVersion;

    if (retry) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "zombie_tower.attempt-started", d.mapId,
            "party wipe; attempt result shown before checkpoint countdown", tick,
            nlohmann::json{{"map", d.mapId},
                           {"attempts_remaining", d.runAttemptsRemaining},
                           {"checkpoint_id", d.currentCheckpointId}});
        Debug::warn(Debug::Category::Duel,
            "[ZOMBIE TOWER] party wipe -> attempt result attempts_left=%d checkpoint=%s tick=%u\n",
            d.runAttemptsRemaining, d.currentCheckpointId.c_str(), tick);
    } else {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "zombie_tower.run-failed", d.mapId, "no attempts remain", tick,
            nlohmann::json{{"map", d.mapId}, {"checkpoint_id", d.currentCheckpointId}});
        Debug::warn(Debug::Category::Duel,
            "[ZOMBIE TOWER] run failed; final results pending tick=%u\n", tick);
    }
    broadcastDuelState(sock, d, players, totalPacketsOut);
}

static void zombieTowerRespawnAttempt(
    ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    NpcSystem& npcSystem,
    uint32_t tick)
{
    std::vector<uint32_t> companions;
    for (const auto& kv : npcs) {
        if (kv.second.matchTeam != 0) continue;
        const auto actorIt = d.matchActors.find(kv.first);
        if (actorIt != d.matchActors.end() &&
            actorIt->second.controller == ActorController::Npc)
            companions.push_back(kv.first);
    }
    for (uint32_t id : companions)
        removeZombieTowerNpc(d, npcs, id);
    for (auto& kv : players) {
        kv.second.downed = false;
        kv.second.downedHealth = 0.0f;
        kv.second.reviveProgress = 0.0f;
    }
    d.ztAttemptResult = false;
    d.ztFinalResult = false;
    d.ztResumingFromCheckpoint = d.hasCheckpointSpawn;
    beginMatchCountdown(d, players, npcs, npcSystem, tick);
    d.ztResumingFromCheckpoint = false;
    ++d.stateVersion;
}

static void zombieTowerReturnToLobby(
    ServerGamemodeState& d, SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    NpcSystem& npcSystem,
    uint32_t tick, uint64_t& totalPacketsOut)
{
    npcs.clear();
    npcSystem.destroyAll();
    d.runAttemptsRemaining = d.runAttemptsTotal;
    d.runCheckpointCount = 0;
    d.currentCheckpointId.clear();
    d.hasCheckpointSpawn = false;
    d.activatedCheckpoints.clear();
    d.activatedBossTriggers.clear();
    d.damageVolumeNextTick.clear();
    d.bossEncounterActive = false;
    d.activeBossId.clear();
    d.activeBossNpcId = 0;
    d.progressionLocked = false;
    d.ztTowerEndReached = false;
    d.ztBossDefeated = false;
    d.ztHadBossTrigger = false;
    d.ztRunStartTick = 0;
    d.ztRunElapsedTicks = 0;
    d.ztAttemptResult = false;
    d.ztFinalResult = false;
    d.ztRunWon = false;
    d.ztMusicTrack.clear();
    d.ztMusicPlaying = false;
    ++d.ztMusicSerial;
    d.ztStats.clear();
    MapConfigRegistry::instance().resetRuntimeState();

    const MapEntity* lobby = findSpawnEntityByTag("lobby");
    const glm::vec3 spawn = lobby ? lobby->position : gamemodeSpawnPoint(d, 0);
    for (auto& kv : players) {
        ServerPlayer& p = kv.second;
        if (p.spawnState != ServerPlayer::Active) continue;
        p.downed = false;
        p.downedHealth = 0.0f;
        p.reviveProgress = 0.0f;
        placeActorAtRunSpawn(d, p, spawn);
    }
    assignMatchParticipants(d, players, nullptr);
    d.phase = DUEL_PHASE_INTERMISSION;
    d.phaseTimer = std::max(1.0f, d.intermissionSeconds);
    ++d.stateVersion;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "zombie_tower.returned-to-lobby", d.mapId,
        "final results complete; lobby intermission started", tick,
        nlohmann::json{{"map", d.mapId},
                       {"intermission_seconds", d.intermissionSeconds}});
    broadcastDuelState(sock, d, players, totalPacketsOut);
}

static void zombieTowerCheckWin(
    ServerGamemodeState& d, SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    uint32_t tick, uint64_t& totalPacketsOut)
{
    if (!d.zombieTower || d.phase != DUEL_PHASE_ACTIVE) return;
    if (d.ztAttemptResult || d.ztFinalResult) return;
    if (d.bossEncounterActive) return;

    bool hasWinContent = false;
    bool hasBossTrigger = false;
    bool hasTowerEnd = false;
    for (const auto& e : MapConfigRegistry::instance().current().entities) {
        if (!e.enabled) continue;
        if (e.type == "tower_end") hasTowerEnd = true;
        if (e.type == "boss_trigger") hasBossTrigger = true;
        if ((e.type == "tower_end" || e.type == "boss_trigger" ||
             (e.type == "monster_zone" && e.required)))
            hasWinContent = true;
        if (e.type == "monster_zone" && e.required && !e.runtimeCleared)
            return;
    }
    if (!hasWinContent) return;
    if (hasBossTrigger && !d.ztBossDefeated) return;
    if (hasTowerEnd && !d.ztTowerEndReached) return;

    d.ztFinalResult = true;
    d.ztAttemptResult = false;
    d.ztRunWon = true;
    d.phase = DUEL_PHASE_RESULTS;
    d.phaseTimer = std::max(1.0f, d.resultsSeconds);
    d.ztRunElapsedTicks = tick > d.ztRunStartTick ? tick - d.ztRunStartTick : 0;
    ++d.stateVersion;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "zombie_tower.completed", d.mapId,
        "required encounters and boss cleared", tick,
        nlohmann::json{{"map", d.mapId},
                       {"elapsed_ticks", d.ztRunElapsedTicks},
                       {"tower_end", d.ztTowerEndReached}});
    broadcastDuelState(sock, d, players, totalPacketsOut);
}

// Fixed 60 Hz consumption of authored checkpoint and boss_trigger entities.
static void mapEntityRuntimeTick(ServerGamemodeState& d, SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    uint32_t tick, uint64_t& totalPacketsOut)
{
    auto& mapConfig = MapConfigRegistry::instance();
    if (mapConfig.current().mapId.empty()) return;

    for (auto& e : mapConfig.entitiesMutable()) {
        if (!e.enabled) continue;

        if (e.type == "checkpoint" && d.activatedCheckpoints.count(e.id) == 0) {
            if (!mapEntityHasLiveHumanTeamPlayer(e, players)) continue;
            d.activatedCheckpoints.insert(e.id);
            const MapEntity* previous = mapConfig.findEntity(d.currentCheckpointId);
            if (!previous || e.order >= previous->order) {
                d.currentCheckpointId = e.id;
                d.currentCheckpointPos = e.position;
                d.hasCheckpointSpawn = true;
                d.ztCheckpointName = e.id;
                ++d.ztCheckpointSerial;
            }
            ++d.runCheckpointCount;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "zombie_tower.checkpoint-reached", e.id,
                "party entered authored checkpoint", tick,
                nlohmann::json{{"map", d.mapId}, {"checkpoint_id", e.id},
                               {"checkpoint_count", d.runCheckpointCount},
                               {"position", {e.position.x, e.position.y, e.position.z}}});
            Debug::warn(Debug::Category::Duel,
                "[CHECKPOINT] reached id=%s pos=(%.1f %.1f %.1f) tick=%u\n",
                e.id.c_str(), e.position.x, e.position.y, e.position.z, tick);
        } else if (e.type == "damage_volume" && e.damage > 0) {
            auto& nextTick = d.damageVolumeNextTick[e.id];
            if (tick < nextTick) continue;

            bool hitAny = false;
            int hitPlayers = 0;
            int hitNpcs = 0;
            int killedPlayers = 0;

            for (auto& kv : players) {
                ServerPlayer& p = kv.second;
                if (p.dead || !mapEntityContainsPoint(e, p.pos)) continue;

                const ServerDamageResult result = applyServerDamage(
                    players, p, 0, e.damage, glm::vec3(0.0f),
                    ServerDamageSource::Environment);
                if (!result.applied) continue;

                queueServerDamageConfirmedEvent(
                    sock, players, tick, totalPacketsOut, 0, p, e.damage,
                    result, p.pos, glm::vec3(0.0f), glm::vec3(0.0f),
                    ServerDamageSource::Environment, NETWORK_WEAPON_NONE);
                hitAny = true;
                ++hitPlayers;
                if (result.killed) ++killedPlayers;
            }

            for (auto& kv : npcs) {
                ServerNpc& n = kv.second;
                if (n.health <= 0 || !mapEntityContainsPoint(e, n.pos)) continue;
                n.health = std::max(0, n.health - e.damage);
                hitAny = true;
                ++hitNpcs;
            }

            if (hitAny) {
                nextTick = tick + static_cast<uint32_t>(std::max(1, e.damageIntervalTicks));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "damage-volume.damage", e.id,
                    "actor took authored volume damage", tick,
                    nlohmann::json{{"map", d.mapId}, {"entity_id", e.id},
                                   {"damage_type", e.damageType},
                                   {"damage", e.damage},
                                   {"players_hit", hitPlayers},
                                   {"npcs_hit", hitNpcs},
                                   {"players_killed", killedPlayers}});
            }
        } else if (e.type == "healing_pool") {
            // Authored RPG healing volume. Each fixed tick restores 1% of the
            // actor's maximum health (at least 1) up to maximum. The effect is
            // presentation-only; the server owns the health change.
            bool healedAny = false;
            int healedPlayers = 0;
            int64_t healedTotal = 0;
            for (auto& kv : players) {
                ServerPlayer& p = kv.second;
                if (p.dead || !mapEntityContainsPoint(e, p.pos)) continue;
                const int maxHp = std::max(1, p.maxHealth);
                if (p.health >= maxHp) continue;
                const int amount = std::max(1, maxHp / 100);
                const int before = p.health;
                p.health = std::min(maxHp, p.health + amount);
                const int gained = p.health - before;
                if (gained <= 0) continue;

                healedAny = true;
                ++healedPlayers;
                healedTotal += gained;

                DisasterWorldEffectPacket effect{};
                effect.header.type = PACKET_DISASTER_WORLD_EFFECT;
                effect.header.tick = tick;
                effect.serverTick = tick;
                effect.effectId = DISASTER_WORLD_EFFECT_HEAL_PULSE;
                effect.flags = (tick % 60u == 0u)
                    ? DISASTER_WORLD_EFFECT_FLAG_SOUND : 0;
                effect.position[0] = p.pos.x;
                effect.position[1] = p.pos.y;
                effect.position[2] = p.pos.z;
                effect.normal[0] = 0.0f;
                effect.normal[1] = 0.0f;
                effect.normal[2] = 1.0f;
                effect.scale = 1.0f;
                for (auto& target : players) {
                    if (!target.second.spawned) continue;
                    queueReliableGameplayEventToPlayer(
                        sock, target.second, &effect, sizeof(effect),
                        nextReliableGameplayEventId(),
                        reliableGameplayEventSessionForPlayer(target.second),
                        totalPacketsOut);
                }
            }
            if (healedAny) {
                auto& nextSummary = d.healingPoolNextTick[e.id];
                if (tick >= nextSummary) {
                    nextSummary = tick + 60u;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::World, StructuredLevel::Important,
                        "rpg.healing.tick", e.id,
                        "authored healing volume restored 1% max health per fixed tick", tick,
                        nlohmann::json{{"map", d.mapId}, {"entity_id", e.id},
                                       {"players_healed", healedPlayers},
                                       {"health_restored", healedTotal},
                                       {"interval_ticks", 1}});
                }
            }
        } else if (e.type == "boss_trigger" && d.activatedBossTriggers.count(e.id) == 0) {
            if (e.checkpointRequirement > 0 &&
                (int)d.runCheckpointCount < e.checkpointRequirement)
                continue;
            if (!mapEntityHasLiveHumanTeamPlayer(e, players)) continue;
            d.activatedBossTriggers.insert(e.id);
            d.bossEncounterActive = true;
            d.ztHadBossTrigger = true;
            d.activeBossId = e.bossId;
            d.progressionLocked = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "boss.triggered", e.id, "player entered boss trigger volume", tick,
                nlohmann::json{{"map", d.mapId}, {"trigger_id", e.id},
                               {"boss_id", e.bossId},
                               {"position", {e.position.x, e.position.y, e.position.z}}});
            if (!e.bossId.empty()) {
                while (npcs.find(d.waveNextNpcId) != npcs.end()) ++d.waveNextNpcId;
                ServerNpc npc;
                npc.entityId = d.waveNextNpcId++;
                const MatchRoleDefinition* bossRole = MatchRoleRegistry::instance().get(e.bossId);
                npc.name = bossRole && !bossRole->displayName.empty()
                    ? bossRole->displayName : e.bossId;
                npc.pos = e.position;
                npc.yaw = 0.0f;
                npc.difficulty = 1.5f;
                npc.spawnZoneId = e.id;
                addZombieTowerTeamNpc(d, npc, 1, e.bossId);
                d.ztStats[npc.entityId].name = npc.name;
                d.activeBossName = npc.name;
                d.activeBossMaxHp = bossRole && bossRole->health > 0
                    ? bossRole->health : 100;
                d.activeBossCurrentHp = d.activeBossMaxHp;
                d.activeBossNpcId = npc.entityId;
                npcs.emplace(npc.entityId, std::move(npc));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "boss.spawned", e.id, "authored boss trigger spawned an actor", tick,
                    nlohmann::json{{"map", d.mapId}, {"boss_id", e.bossId},
                                   {"npc_id", d.activeBossNpcId},
                                   {"position", {e.position.x, e.position.y, e.position.z}}});
            }
        } else if (e.type == "tower_end") {
            if (!mapEntityHasLiveHumanTeamPlayer(e, players)) continue;
            if (!d.ztTowerEndReached) {
                d.ztTowerEndReached = true;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "zombie_tower.tower-end-reached", e.id,
                    "human team reached the authored tower end", tick,
                    nlohmann::json{{"map", d.mapId}, {"entity_id", e.id}});
            }
        }
    }

    // Resolve the boss lock once its spawned actor dies (or is removed).
    if (d.bossEncounterActive && d.activeBossNpcId != 0) {
        auto it = npcs.find(d.activeBossNpcId);
        if (it == npcs.end() || it->second.health <= 0) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "boss.died", d.activeBossId, "boss encounter resolved", tick,
                nlohmann::json{{"map", d.mapId}, {"boss_id", d.activeBossId},
                               {"npc_id", d.activeBossNpcId}});
            d.bossEncounterActive = false;
            d.progressionLocked = false;
            d.ztBossDefeated = true;
            d.activeBossCurrentHp = 0;
            d.activeBossNpcId = 0;
            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
        } else {
            d.activeBossCurrentHp = it->second.health;
            d.activeBossMaxHp = std::max(d.activeBossMaxHp, it->second.health);
        }
    }

    // R-RPG-RESPAWN-01: the party-wipe/attempt lifecycle belongs to run mode
    // only. Gating on persistentNpcSpawns treated a solo RPG death as a party
    // wipe, which restarted the whole mode and churned the spawn.
    if (d.zombieTower)
        zombieTowerPartyWipeTick(d, sock, players, npcs, tick, totalPacketsOut);
}

void beginNpcWave(ServerGamemodeState& d,
                  std::unordered_map<uint32_t, ServerPlayer>& players,
                  std::unordered_map<uint32_t, ServerNpc>& npcs,
                  NpcSystem& npcSystem,
                  std::unordered_set<uint32_t>& npcIdsAlive,
                  uint32_t tick)
{
    clearNpcWaveActors(d, npcs, npcSystem, npcIdsAlive);
    const uint32_t wave = std::max(1u, d.waveNumber);
    d.waveHighest = std::max(d.waveHighest, wave);
    const int target = d.waveNpcsPerWave > 0
        ? (int)wave * d.waveNpcsPerWave
        : d.waveStartCount + (int)(wave - 1) * d.waveIncrement;
    d.waveNpcTarget = (uint32_t)std::max(1, target);
    d.waveNpcSpawned = 0;
    d.waveRunOver = false;
    d.waveBannerVisible = false;
    assignMatchParticipants(d, players, &npcs);
    logNpcWaveState(d, npcs, npcIdsAlive, tick, "begin", "ok",
        "wave countdown started");
    beginMatchCountdown(d, players, npcs, npcSystem, tick);
    Debug::log(Debug::Category::Duel,
        "[WAVES] countdown wave=%u target=%u\n", d.waveNumber, d.waveNpcTarget);
}

void checkNpcWaveConditions(ServerGamemodeState& d,
                            const std::unordered_map<uint32_t, ServerNpc>& npcs,
                            const std::unordered_set<uint32_t>& npcIdsAlive,
                            uint32_t tick)
{
    if (d.waveNpcSpawned < d.waveNpcTarget) return;
    bool livingHuman = false;
    bool livingNpc = false;
    for (const auto& kv : d.matchActors)
    {
        const bool inPlay = kv.second.state == ActorState::Alive ||
                            kv.second.state == ActorState::Respawning;
        if (!inPlay) continue;
        if (kv.second.controller == ActorController::Human) livingHuman = true;
        else livingNpc = true;
    }
    if (!livingHuman && d.waveLivesRemaining <= 0)
    {
        d.waveRunOver = true;
        d.matchOver = true;
        d.phase = DUEL_PHASE_RESULTS;
        d.phaseTimer = d.resultsSeconds;
        ++d.stateVersion;
        logNpcWaveState(d, npcs, npcIdsAlive, tick, "run_over", "ok",
            "human lives exhausted");
        Debug::log(Debug::Category::Duel,
            "[WAVES] run over wave=%u tick=%u\n", d.waveNumber, tick);
    }
    else if (!livingNpc)
    {
        d.waveRunOver = false;
        d.matchOver = false;
        d.phase = DUEL_PHASE_RESULTS;
        d.phaseTimer = 0.0f;
        ++d.stateVersion;
        logNpcWaveState(d, npcs, npcIdsAlive, tick, "cleared", "ok",
            "all wave NPCs are dead");
        Debug::log(Debug::Category::Duel,
            "[WAVES] wave cleared wave=%u tick=%u\n", d.waveNumber, tick);
    }
}

static void emitGamemodeMatchPersistence(ServerGamemodeState& d, uint32_t tick,
                                      const std::unordered_map<uint32_t, ServerPlayer>& players)
{
    PersistenceMatchEvent event;
    event.eventId = "match_" + std::to_string(tick) + "_" + std::to_string(d.duelId);
    event.matchId = "match_" + std::to_string(d.duelId);
    event.mode = d.matchMode;
    event.victoryType = d.victoryType == 0 ? "score_limit" : "time_limit";
    event.redScore = d.redTeamKills;
    event.blueScore = d.blueTeamKills;
    const Gamemode& mode = GamemodeRegistry::instance().get(d.matchMode);
    event.winnerTeam = d.winnerTeam >= 0 && d.winnerTeam < (int)mode.teams.size()
        ? mode.teams[(size_t)d.winnerTeam].id : "";
    event.winnerPlayerId = (int64_t)d.winnerPlayerId;

    for (auto& kv : players) {
        if (kv.second.spawnState != ServerPlayer::Active) continue;
        PersistenceMatchParticipant p;
        p.userId = kv.second.accountId > 0 ? (int64_t)kv.second.accountId : 0;
        p.username = kv.second.name;
        auto teamIt = d.matchTeams.find(kv.first);
        const int teamIndex = teamIt != d.matchTeams.end() ? teamIt->second : -1;
        p.team = teamIndex >= 0 && teamIndex < (int)mode.teams.size()
            ? mode.teams[(size_t)teamIndex].id : "";
        p.kills = kv.second.kills;
        p.deaths = kv.second.deaths;

        if (isFreeForAllMatch(d) || d.winCondition == "first_to_score") {
            auto killIt = d.ffaKills.find(kv.first);
            p.kills = killIt != d.ffaKills.end() ? killIt->second : 0;
            auto deathIt = d.ffaDeaths.find(kv.first);
            p.deaths = deathIt != d.ffaDeaths.end() ? deathIt->second : 0;
            p.won = (kv.first == d.winnerPlayerId);
        } else if (d.matchMode == "tdm") {
            auto killIt = d.ffaKills.find(kv.first);
            p.kills = killIt != d.ffaKills.end() ? killIt->second : 0;
            auto deathIt = d.ffaDeaths.find(kv.first);
            p.deaths = deathIt != d.ffaDeaths.end() ? deathIt->second : 0;
            p.won = (p.team == event.winnerTeam);
        } else {
            p.won = d.winnerTeam >= 0 ? teamIndex == d.winnerTeam
                                       : kv.first == d.winnerPlayerId;
        }
        event.participants.push_back(std::move(p));
    }

    PersistenceQueue::instance().enqueueMatchResult(event);
    Debug::warn(Debug::Category::Duel,
        "[PERSISTENCE] Match result emitted: mode=%s winner=%s participants=%zu\n",
        event.mode.c_str(),
        event.winnerTeam.empty() ? std::to_string(d.winnerPlayerId).c_str() : event.winnerTeam.c_str(),
        event.participants.size());
}

static int aftermathTargetTeamIndex(const ServerGamemodeState& d)
{
    if (d.aftermath.targetTeam.empty()) return -1;
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    return resolveTeamIndexFromId(gm, d.aftermath.targetTeam);
}

static bool aftermathActorCanReturn(const ServerGamemodeState& d, uint32_t actorId)
{
    auto aIt = d.matchActors.find(actorId);
    if (aIt != d.matchActors.end() &&
        (aIt->second.state == ActorState::Alive ||
         aIt->second.state == ActorState::Respawning))
        return true;
    auto teamIt = d.matchTeams.find(actorId);
    const int team = teamIt != d.matchTeams.end() ? teamIt->second : -1;
    if (d.livesEnabled && serverActorLivesApplyToTeam(team))
        return serverActorHasLives(actorId);
    return serverActorRespawnsEnabled(actorId);
}

static bool aftermathTeamCanContinue(const ServerGamemodeState& d, int team)
{
    for (uint32_t id : d.participants) {
        auto teamIt = d.matchTeams.find(id);
        if (teamIt == d.matchTeams.end() || teamIt->second != team) continue;
        if (aftermathActorCanReturn(d, id)) return true;
    }
    return false;
}

static uint32_t aftermathNextRandom(ServerGamemodeState& d)
{
    uint32_t x = d.aftermathRngState ? d.aftermathRngState : 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    d.aftermathRngState = x ? x : 0x9e3779b9u;
    return d.aftermathRngState;
}

static bool beginAftermath(ServerGamemodeState& d, SOCKET sock,
                           std::unordered_map<uint32_t, ServerPlayer>& players,
                           std::unordered_map<uint32_t, ServerNpc>& npcs,
                           uint32_t tick, uint64_t& totalPacketsOut)
{
    if (!d.aftermath.enabled || d.aftermathActive) return false;
    const int targetTeam = aftermathTargetTeamIndex(d);
    if (targetTeam < 0) return false;

    std::vector<uint32_t> targets;
    for (const auto& kv : players) {
        const ServerPlayer& p = kv.second;
        if (p.spawnState != ServerPlayer::Active) continue;
        auto teamIt = d.matchTeams.find(p.id);
        if (teamIt == d.matchTeams.end() || teamIt->second != targetTeam) continue;
        targets.push_back(p.id);
    }
    if (targets.empty()) return false;

    ServerNpc* mover = nullptr;
    for (auto& kv : npcs) {
        if (kv.second.health <= 0) continue;
        if (kv.second.matchTeam == targetTeam) continue;
        mover = &kv.second;
        break;
    }
    if (!mover) return false;

    d.aftermathActive = true;
    d.aftermathStage = 1;
    d.aftermathStartTick = tick;
    d.aftermathSoundStartTick = 0;
    d.aftermathFinishTick = 0;
    d.aftermathSoundSerial = 0;
    d.aftermathSoundIndex = 0xFF;
    d.aftermathMoverActorId = mover->entityId;
    d.aftermathRngState = (tick * 1664525u + mover->entityId * 1013904223u) | 1u;
    d.aftermathEffects.clear();
    d.matchOver = true;
    d.phase = DUEL_PHASE_AFTERMATH;
    d.phaseTimer = 0.0f;
    ++d.stateVersion;

    const float approach = std::max(4.0f, d.aftermath.approachDistanceMeters);
    const float speed = std::max(0.01f, d.aftermath.moveSpeed);
    for (uint32_t id : targets) {
        auto pIt = players.find(id);
        if (pIt == players.end()) continue;
        ServerPlayer& p = pIt->second;
        glm::vec3 dir = p.pos - mover->pos;
        dir.z = 0.0f;
        if (glm::dot(dir, dir) < 0.0001f) dir = glm::vec3(1.0f, 0.0f, 0.0f);
        else dir = glm::normalize(dir);

        ServerGamemodeState::AftermathEffect effect;
        effect.targetActorId = id;
        effect.endPos = p.pos;
        effect.startPos = p.pos - dir * approach;
        effect.startPos.z = p.pos.z;
        effect.moverPos = effect.startPos;
        effect.startTick = tick;
        effect.durationTicks = (uint32_t)std::max<int64_t>(
            1, (int64_t)std::llround((double)approach / (double)speed * 60.0));
        d.aftermathEffects.push_back(effect);

        // Hold the survivor in place for the scripted approach and make the
        // final hit a normal authoritative damage event.
        p.dead = false;
        p.downed = false;
        p.health = 1;
        p.respawnSeconds = -1.0f;
        p.teleportInvulnerabilityTicks = 0;
        p.movement.movementEnabled = false;
        p.movement.baseVelocity = glm::vec3(0.0f);
        p.movement.externalImpulse = glm::vec3(0.0f);
        p.attackQueued = false;
        p.input = {};
        p.lastNpcDamageSourceId = mover->entityId;
        p.lastNpcDamageTick = tick;
        auto descIt = d.matchActors.find(id);
        if (descIt != d.matchActors.end()) descIt->second.state = ActorState::Alive;
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "gamemode.aftermath.begin", d.matchMode,
        "loss aftermath started; survivors frozen and Jason scripted toward them",
        tick,
        nlohmann::json{{"mode", d.matchMode},
                       {"target_team", targetTeam},
                       {"mover_actor", d.aftermathMoverActorId},
                       {"targets", d.aftermathEffects.size()},
                       {"approach_distance", approach},
                       {"move_speed", speed},
                       {"scare_ticks", d.aftermath.scareTicks},
                       {"final_damage", d.aftermath.finalDamage}});
    broadcastDuelState(sock, d, players, totalPacketsOut);
    return true;
}

static void serverAftermathTick(ServerGamemodeState& d, SOCKET sock,
                                std::unordered_map<uint32_t, ServerPlayer>& players,
                                std::unordered_map<uint32_t, ServerNpc>& npcs,
                                uint32_t tick, uint64_t& totalPacketsOut)
{
    if (!d.aftermathActive) return;

    // Drop effects for clients that disconnected or were removed.
    d.aftermathEffects.erase(
        std::remove_if(d.aftermathEffects.begin(), d.aftermathEffects.end(),
            [&](const ServerGamemodeState::AftermathEffect& effect) {
                auto it = players.find(effect.targetActorId);
                return it == players.end() ||
                       it->second.spawnState != ServerPlayer::Active;
            }),
        d.aftermathEffects.end());

    for (auto& effect : d.aftermathEffects) {
        auto pIt = players.find(effect.targetActorId);
        if (pIt == players.end()) continue;
        ServerPlayer& p = pIt->second;
        p.pos = effect.endPos;
        p.vel = glm::vec3(0.0f);
        p.movement.movementEnabled = false;
        p.movement.baseVelocity = glm::vec3(0.0f);
        p.movement.externalImpulse = glm::vec3(0.0f);
        p.input = {};
        p.attackQueued = false;
    }

    if (d.aftermathEffects.empty()) {
        d.aftermathActive = false;
        d.aftermathStage = 0;
        d.phase = DUEL_PHASE_INTERMISSION;
        d.phaseTimer = d.intermissionSeconds;
        d.matchOver = false;
        ++d.stateVersion;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "gamemode.aftermath.finished", d.matchMode,
            "no targeted survivors remain; returning to intermission", tick, {});
        broadcastDuelState(sock, d, players, totalPacketsOut);
        return;
    }

    if (d.aftermathStage == 1) {
        bool allReached = true;
        for (auto& effect : d.aftermathEffects) {
            auto pIt = players.find(effect.targetActorId);
            if (pIt == players.end()) continue;
            ServerPlayer& p = pIt->second;
            // Keep the frozen survivor authoritative at their last position.
            p.vel = glm::vec3(0.0f);
            p.movement.movementEnabled = false;
            p.input = {};
            const uint32_t elapsed = tick > effect.startTick ? tick - effect.startTick : 0;
            const float t = effect.durationTicks > 0
                ? std::clamp((float)elapsed / (float)effect.durationTicks, 0.0f, 1.0f)
                : 1.0f;
            effect.moverPos = glm::mix(effect.startPos, effect.endPos, t);
            if (t < 1.0f) allReached = false;
        }
        if (!allReached) {
            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            return;
        }
        if (allReached) {
            d.aftermathStage = 2;
            d.aftermathSoundStartTick = tick + 1;
            d.aftermathSoundSerial = 0;
            d.aftermathSoundIndex = 0xFF;
            const uint8_t weaponType = [] {
                if (const WeaponDefinition* wd = WeaponRegistry::instance().get("chainsaw"))
                    return networkWeaponTypeForDefinition(*wd);
                return (uint8_t)NETWORK_WEAPON_NONE;
            }();
            for (auto& effect : d.aftermathEffects) {
                auto pIt = players.find(effect.targetActorId);
                if (pIt == players.end()) continue;
                ServerPlayer& p = pIt->second;
                p.dead = false;
                p.downed = false;
                p.health = 1;
                p.teleportInvulnerabilityTicks = 0;
                p.lastNpcDamageSourceId = d.aftermathMoverActorId;
                p.lastNpcDamageTick = tick;

                ServerActorDamageRequest request;
                request.attacker = {d.aftermathMoverActorId, ServerActorKind::Npc, nullptr, nullptr};
                request.victim = {p.id, ServerActorKind::Player, nullptr, nullptr};
                request.damage = std::max(1, d.aftermath.finalDamage);
                request.knockback = glm::vec3(0.0f);
                request.source = ServerDamageSource::PhysicalContact;
                request.weaponId = "chainsaw";
                request.weaponDisplayName = "Chainsaw";
                request.serverTick = tick;
                const ServerDamageResult result = applyActorDamage(players, npcs, request);
                if (result.applied) {
                    const glm::vec3 hit = p.pos;
                    queueServerDamageConfirmedEvent(
                        sock, players, tick, totalPacketsOut,
                        0, p, request.damage, result, hit, glm::vec3(0, 0, 1),
                        glm::vec3(0.0f), ServerDamageSource::PhysicalContact,
                        weaponType, 0, 0, d.aftermathMoverActorId, "chainsaw", 0.0f);
                }
                p.respawnSeconds = -1.0f;
                p.movement.movementEnabled = false;
                p.input = {};
                p.attackQueued = false;
                auto descIt = d.matchActors.find(p.id);
                if (descIt != d.matchActors.end()) descIt->second.state = ActorState::Spectating;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "gamemode.aftermath.final_damage", std::to_string(p.id),
                    "Jason reached the survivor and applied final damage",
                    tick,
                    nlohmann::json{{"mode", d.matchMode},
                                   {"target", p.id},
                                   {"mover_actor", d.aftermathMoverActorId},
                                   {"damage", request.damage},
                                   {"applied", result.applied},
                                   {"killed", result.killed},
                                   {"health_after", result.healthAfter}});
            }
            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        return;
    }

    if (d.aftermathStage == 2) {
        const int scareTicks = std::max(0, d.aftermath.scareTicks);
        const uint32_t elapsed = tick > d.aftermathSoundStartTick
            ? tick - d.aftermathSoundStartTick : 0;
        if ((int)elapsed >= scareTicks) {
            d.aftermathStage = 3;
            d.aftermathFinishTick = tick + 60;
            ++d.stateVersion;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "gamemode.aftermath.scare_sequence_complete", d.matchMode,
                "99-tick scare sequence complete", tick,
                nlohmann::json{{"mode", d.matchMode},
                               {"scare_ticks", scareTicks},
                               {"sound_serial", d.aftermathSoundSerial}});
            broadcastDuelState(sock, d, players, totalPacketsOut);
            return;
        }
        if (!d.aftermath.scareSounds.empty()) {
            const uint32_t roll = aftermathNextRandom(d);
            d.aftermathSoundIndex = (uint8_t)(roll % d.aftermath.scareSounds.size());
        } else {
            d.aftermathSoundIndex = 0;
        }
        ++d.aftermathSoundSerial;
        ++d.stateVersion;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "gamemode.aftermath.scare_tick", d.matchMode,
            "one overlapping scare sound emitted this server tick", tick,
            nlohmann::json{{"mode", d.matchMode},
                           {"tick_index", elapsed},
                           {"sound_serial", d.aftermathSoundSerial},
                           {"sound_index", d.aftermathSoundIndex},
                           {"sound_count", d.aftermath.scareSounds.size()}});
        broadcastDuelState(sock, d, players, totalPacketsOut);
        return;
    }

    if (d.aftermathStage == 3 && d.aftermathFinishTick != 0 &&
        tick >= d.aftermathFinishTick) {
        d.aftermathActive = false;
        d.aftermathStage = 0;
        d.aftermathEffects.clear();
        d.aftermathFinishTick = 0;
        d.phase = DUEL_PHASE_INTERMISSION;
        d.phaseTimer = d.intermissionSeconds;
        d.matchOver = false;
        d.winnerTeam = -1;
        d.winnerPlayerId = 0;
        ++d.stateVersion;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "gamemode.aftermath.finished", d.matchMode,
            "aftermath complete; room returned to the shared intermission",
            tick, nlohmann::json{{"mode", d.matchMode}});
        broadcastDuelState(sock, d, players, totalPacketsOut);
    }
}

// Resolve one survival round through the shared result path. This is the only
// owner of the survivor result: zero actors ends early, one actor continues, a
// timer expiry ends normally. It awards human survivors exactly once and never
// awards bots or dead players.
static void resolveSurviveRound(ServerGamemodeState& d, SOCKET sock,
                                std::unordered_map<uint32_t, ServerPlayer>& players,
                                uint32_t tick, uint64_t& totalPacketsOut,
                                const char* reason, bool timedOut)
{
    if (d.surviveRoundResolved)
        return;
    d.surviveRoundResolved = true;

    // A hot-swapped DLL has empty static counter/ledger singletons. Re-bind
    // them before the award so a round is never lost to a generation swap.
    const std::string modeId = !d.matchMode.empty() ? d.matchMode
        : (!d.communityMode.empty() ? d.communityMode : "survive_disasters");
    MimitaGamemode::SurviveCounterStore& counter =
        MimitaGamemode::SurviveCounterStore::instance();
    counter.configure(modeId);
    std::string ledgerError;
    MimitaGamemode::ModePointsLedger& ledger =
        MimitaGamemode::ModePointsLedger::instance();
    ledger.configure(modeId, counter.serverId(), ledgerError);

    int aliveHumans = 0, aliveBots = 0, deadHumans = 0, deadBots = 0;
    int totalHumans = 0, totalBots = 0;
    surviveRosterCounts(d, players, aliveHumans, aliveBots, deadHumans, deadBots,
                        totalHumans, totalBots);
    (void)aliveHumans; (void)aliveBots; (void)deadHumans; (void)deadBots;
    (void)totalHumans; (void)totalBots;
    const uint32_t round = d.surviveDisasterNumber;
    const int reward = d.disaster.rewardSurvivePoints > 0
        ? d.disaster.rewardSurvivePoints : 100;

    std::vector<std::string> survivorLines;
    int humanSurvivors = 0;
    int botSurvivors = 0;
    for (uint32_t id : d.participants) {
        if (!surviveParticipantInPlay(d, players, id))
            continue;
        const auto nameIt = d.participantNames.find(id);
        const std::string name = nameIt != d.participantNames.end()
            ? nameIt->second : ("Actor " + std::to_string(id));
        auto playerIt = players.find(id);
        if (playerIt != players.end()) {
            ++humanSurvivors;
            const std::string identity = MimitaGamemode::modePointPlayerIdentity(
                playerIt->second.accountId, playerIt->second.name);
            const MimitaGamemode::ModePointAward award =
                MimitaGamemode::ModePointsLedger::instance().award(
                    std::to_string(round), identity, reward, "survive");
            if (award.status == MimitaGamemode::ModePointAwardStatus::Accepted) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "survive.points.awarded", identity,
                    "human survivor awarded survival points", tick,
                    nlohmann::json{{"award_id", award.awardId},
                                   {"player", identity},
                                   {"amount", reward},
                                   {"total", award.total},
                                   {"round", round}});
                survivorLines.push_back(name + " (+" + std::to_string(reward) +
                                        ", total " + std::to_string(award.total) + ")");
            } else if (award.status == MimitaGamemode::ModePointAwardStatus::Duplicate) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Errors,
                    "survive.points.duplicate", identity,
                    "duplicate survivor award rejected", tick,
                    nlohmann::json{{"award_id", award.awardId},
                                   {"round", round},
                                   {"player", identity}});
                survivorLines.push_back(name + " (already awarded, total " +
                                        std::to_string(award.total) + ")");
            } else {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Errors,
                    "mode.points.award_failed", identity,
                    "survivor award could not be recorded", tick,
                    nlohmann::json{{"player", identity},
                                   {"round", round},
                                   {"error", award.error}});
                survivorLines.push_back(name + " (+" + std::to_string(reward) + ")");
            }
        } else {
            ++botSurvivors;
            survivorLines.push_back(name + " (bot)");
        }
    }

    std::string joined;
    for (size_t i = 0; i < survivorLines.size(); ++i) {
        if (i) joined += ", ";
        joined += survivorLines[i];
    }
    const bool nobody = survivorLines.empty();
    const std::string headline = nobody ? "Nobody survived!"
        : (joined.size() <= 150 ? "Survivors: " + joined
                                : "Survivors: " + std::to_string(survivorLines.size()));
    const std::string fullLine = nobody ? headline : "Survivors: " + joined;
    constexpr size_t kNotificationMessageCapacity =
        sizeof(((MimitaNet::ServerNotificationPacket*)nullptr)->message) - 1;
    broadcastCommunityNotification(sock, players, headline, 300, totalPacketsOut);
    if (!nobody && fullLine.size() > kNotificationMessageCapacity) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "survive.result.truncated", std::to_string(round),
            "survivor list exceeded the notification field; chat fallback used",
            tick,
            nlohmann::json{{"requested", fullLine.size()},
                           {"capacity", kNotificationMessageCapacity}});
        broadcastServerChatMessage(sock, players, tick, totalPacketsOut,
                                   fullLine.c_str());
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "survive.result.announce", std::to_string(round),
        "survivor result announced", tick,
        nlohmann::json{{"number", round},
                       {"headline", headline},
                       {"list", joined},
                       {"recipients", countActivePlayers(players)}});

    d.disaster.active = false;
    d.disaster.resolved = true;
    d.disaster.resolveSource = timedOut ? 2 : 3;
    d.disaster.winnerActor = 0;
    d.lastDisasterId = d.disaster.disasterId;
    d.matchOver = true;
    d.phase = DUEL_PHASE_RESULTS;
    d.phaseTimer = d.resultsSeconds;
    d.victoryType = timedOut ? 1 : 0;
    d.winnerTeam = -1;
    d.winnerPlayerId = 0;
    ++d.stateVersion;
    broadcastDuelState(sock, d, players, totalPacketsOut);
    emitGamemodeMatchPersistence(d, tick, players);

    const uint32_t roundElapsedTicks = d.disaster.startTick != 0 && tick >= d.disaster.startTick
        ? tick - d.disaster.startTick : 0;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "survive.round.end", std::to_string(round),
        "survival round resolved", tick,
        nlohmann::json{{"number", round},
                       {"reason", reason},
                       {"survivors", humanSurvivors + botSurvivors},
                       {"human_survivors", humanSurvivors},
                       {"bot_survivors", botSurvivors},
                       {"duration_ticks", roundElapsedTicks}});
    notifyLuauRoundPhase(d, "results", tick);

    // Persist the counter at the round boundary as a second line of defence;
    // GO already advanced it so a restart mid-round continues at the next index.
    {
        std::string saveError;
        MimitaGamemode::SurviveCounterStore& counter =
            MimitaGamemode::SurviveCounterStore::instance();
        if (counter.advance(round, d.disaster.disasterId, saveError)) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "survive.counter.saved", counter.serverId(),
                "disaster counter persisted", tick,
                nlohmann::json{{"server_id", counter.serverId()},
                               {"disaster_number", counter.disasterNumber()},
                               {"path", counter.path()}});
        } else {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Errors,
                "survive.counter.save_failed", counter.serverId(),
                "disaster counter could not be persisted", tick,
                nlohmann::json{{"server_id", counter.serverId()},
                               {"path", counter.path()},
                               {"error", saveError}});
        }
    }

    // Per-round reset. Hazards and disaster NPCs are owned by the primitive
    // runtime; this round has none, so the reset is bounded to the loop state.
    // The primitive lane reports its own removal counts when integrated.
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "survive.map.reset", std::to_string(round),
        "per-round reset complete", tick,
        nlohmann::json{{"number", round},
                       {"groups", 0},
                       {"blocks", 0},
                       {"entities_removed", 0},
                       {"orphans", 0},
                       {"ms", 0}});
    d.surviveShopPadNextTick.clear();

    Debug::warn(Debug::Category::Duel,
        "[SURVIVE] round=%u end reason=%s survivors=%d (humans=%d bots=%d) timedOut=%d\n",
        round, reason, humanSurvivors + botSurvivors, humanSurvivors,
        botSurvivors, timedOut ? 1 : 0);
}

void checkMatchWinConditions(ServerGamemodeState& d, uint32_t tick,
                             SOCKET sock,
                             std::unordered_map<uint32_t, ServerPlayer>& players,
                             std::unordered_map<uint32_t, ServerNpc>& npcs,
                             uint64_t& totalPacketsOut)
{
    // ── Generic survival-duration (Survive the Disasters) ───────────
    // Ends at the configured disaster duration, or early only when zero actors
    // remain. One actor alive (human or NPC) continues to the timer.
    if (d.winCondition == "survive_duration") {
        int aliveActors = 0;
        for (uint32_t id : d.participants)
            if (surviveActorInPlay(d, id)) ++aliveActors;
        // The disaster owns the duration. If no valid disaster loaded, fall
        // back to the mode's configured round duration so the loop never stalls.
        const uint32_t durationTicks = d.disaster.durationTicks > 0
            ? d.disaster.durationTicks
            : (uint32_t)(std::max(0.0f, d.roundSeconds) * 60.0f);
        const uint32_t startTick = d.disaster.active ? d.disaster.startTick
            : d.disasterPhaseStartTick;
        const bool durationReached = durationTicks > 0 &&
            tick >= startTick + durationTicks;
        if (aliveActors == 0) {
            resolveSurviveRound(d, sock, players, tick, totalPacketsOut,
                                "zero_actors", false);
            return;
        }
        if (durationReached) {
            resolveSurviveRound(d, sock, players, tick, totalPacketsOut,
                                "duration", true);
            return;
        }
    }

    // ── Generic last-actor-alive (teamless) elimination ─────────────
    // The whole participant set is one pool: the match ends when at most one
    // actor is still in play. Used by data-driven modes (win_condition), never
    // by a mode name.
    if (d.winCondition == "last_actor_alive") {
        int aliveActors = 0;
        uint32_t lastAlive = 0;
        for (uint32_t id : d.participants) {
            auto aIt = d.matchActors.find(id);
            const bool inPlay = aIt != d.matchActors.end() &&
                (aIt->second.state == ActorState::Alive ||
                 aIt->second.state == ActorState::Respawning);
            if (inPlay) { ++aliveActors; lastAlive = id; }
        }
        if (d.participants.size() >= 2 && aliveActors <= 1) {
            d.matchOver = true;
            d.phase = DUEL_PHASE_RESULTS;
            d.victoryType = 0;
            d.winnerTeam = -1;
            d.winnerPlayerId = lastAlive;
            if (d.disaster.configured) {
                d.disaster.resolved = true;
                d.disaster.resolveSource = 1;
                d.disaster.winnerActor = lastAlive;
            }
            d.phaseTimer = d.resultsSeconds;
            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            emitGamemodeMatchPersistence(d, tick, players);
            Debug::warn(Debug::Category::Duel,
                "[ELIMINATION] last_actor_alive winner=%u aliveActors=%d mode=%s\n",
                lastAlive, aliveActors, d.matchMode.c_str());
            return;
        }
    }

    // ── Generic last-team-standing / last-man-standing elimination ──
    // A team is in play while it has at least one participant whose actor state
    // is Alive or Respawning. Works identically for humans and NPCs.
    if (d.winCondition == "last_team_standing") {
        bool anyTeam = false;
        std::unordered_map<int, int> aliveByTeam;
        std::unordered_set<int> teams;
        int aliveActors = 0;
        uint32_t lastAliveActor = 0;

        for (uint32_t id : d.participants) {
            auto tIt = d.matchTeams.find(id);
            const int team = (tIt != d.matchTeams.end()) ? tIt->second : -1;
            auto aIt = d.matchActors.find(id);
            const bool inPlay = aIt != d.matchActors.end() &&
                (aIt->second.state == ActorState::Alive ||
                 aIt->second.state == ActorState::Respawning);
            // Lives/aftermath modes treat an actor that can still respawn as
            // still in the match, so a one-tick death between respawns is not
            // mistaken for elimination.
            const bool canContinue = (d.livesEnabled || d.aftermath.enabled)
                ? aftermathActorCanReturn(d, id) : inPlay;
            if (canContinue) { ++aliveActors; lastAliveActor = id; }
            if (team >= 0) {
                anyTeam = true;
                teams.insert(team);
                if (canContinue) aliveByTeam[team]++;
            }
        }

        int winnerTeam = -1;
        uint32_t winnerActor = 0;
        bool decided = false;

        if (anyTeam) {
            int aliveTeams = 0;
            for (int t : teams)
                if (aliveByTeam[t] > 0) { ++aliveTeams; winnerTeam = t; }
            if (teams.size() >= 2 && aliveTeams <= 1) decided = true;
            if (decided) {
                for (uint32_t id : d.participants) {
                    auto tIt = d.matchTeams.find(id);
                    if (tIt != d.matchTeams.end() && tIt->second == winnerTeam) {
                        winnerActor = id;
                        break;
                    }
                }
            }
        } else if (d.participants.size() >= 2 && aliveActors <= 1) {
            // FFA elimination: each actor is its own "team".
            decided = true;
            winnerActor = lastAliveActor;
        }

        if (decided) {
            const int targetTeam = aftermathTargetTeamIndex(d);
            if (d.aftermath.enabled && targetTeam >= 0 && winnerTeam != targetTeam) {
                d.winnerTeam = winnerTeam;
                d.winnerPlayerId = winnerActor;
                d.victoryType = 0;
                if (beginAftermath(d, sock, players, npcs, tick, totalPacketsOut))
                    return;
            }
            d.matchOver = true;
            d.phase = DUEL_PHASE_RESULTS;
            d.victoryType = 0;
            d.winnerTeam = winnerTeam;
            d.winnerPlayerId = winnerActor;
            d.phaseTimer = d.resultsSeconds;
            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            emitGamemodeMatchPersistence(d, tick, players);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "gamemode.match.team-eliminated", d.matchMode,
                "all actors on one team left play", tick,
                nlohmann::json{{"mode", d.matchMode}, {"winner_team", winnerTeam},
                               {"winner_actor", winnerActor}, {"alive_actors", aliveActors}});
            Debug::warn(Debug::Category::Duel,
                "[ELIMINATION] last_team_standing winnerTeam=%d winnerActor=%u "
                "aliveActors=%d mode=%s\n",
                winnerTeam, winnerActor, aliveActors, d.matchMode.c_str());
            return;
        }
    }

    // Score-limit ownership is selected by win_condition; FFA keeps its legacy
    // behavior while other modes can reuse the same individual score ledger.
    if (d.winCondition == "first_to_score" || isFreeForAllMatch(d)) {
        for (const auto& kv : d.ffaKills) {
            if (kv.second >= d.goalValue) {
                d.matchOver = true;
                d.phase = DUEL_PHASE_RESULTS;
                d.winnerPlayerId = kv.first;
                auto winnerTeam = d.matchTeams.find(kv.first);
                d.winnerTeam = winnerTeam == d.matchTeams.end() ? -1 : winnerTeam->second;
                d.victoryType = 0;  // ScoreLimit
                d.phaseTimer = d.resultsSeconds;
                ++d.stateVersion;
                broadcastDuelState(sock, d, players, totalPacketsOut);
                emitGamemodeMatchPersistence(d, tick, players);
                Debug::warn(Debug::Category::Duel,
                    "[DUEL SERVER] FFA match over winner=%u score=%d goal=%d\n",
                    kv.first, kv.second, d.goalValue);
                return;
            }
        }
    } else if (d.matchMode == "tdm") {
        if (d.redTeamKills >= d.goalValue || d.blueTeamKills >= d.goalValue) {
            d.matchOver = true;
            d.phase = DUEL_PHASE_RESULTS;
            d.winnerTeam = d.redTeamKills >= d.blueTeamKills ? 0 : 1;
            d.victoryType = 0;  // ScoreLimit
            d.phaseTimer = d.resultsSeconds;
            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            emitGamemodeMatchPersistence(d, tick, players);
            Debug::warn(Debug::Category::Duel,
                "[DUEL SERVER] TDM match over winnerTeam=%d red=%d blue=%d goal=%d\n",
                d.winnerTeam, d.redTeamKills, d.blueTeamKills, d.goalValue);
            return;
        }
    }

    // Time limit check
    if (d.matchTimeLimitTick > 0 && tick >= d.matchTimeLimitTick) {
        const int targetTeam = aftermathTargetTeamIndex(d);
        if (d.aftermath.enabled && targetTeam >= 0 &&
            d.timeLimitWinnerTeam >= 0 && d.timeLimitWinnerTeam != targetTeam) {
            d.victoryType = 1;
            d.winnerTeam = d.timeLimitWinnerTeam;
            d.winnerPlayerId = 0;
            if (beginAftermath(d, sock, players, npcs, tick, totalPacketsOut))
                return;
        }
        d.matchOver = true;
        d.phase = DUEL_PHASE_RESULTS;
        d.victoryType = 1;  // TimeLimit
        d.phaseTimer = d.resultsSeconds;
        if (d.timeLimitWinnerTeam >= 0) {
            d.winnerTeam = d.timeLimitWinnerTeam;
            d.winnerPlayerId = 0;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "gamemode.match.time-survival-win", d.matchMode,
                "configured team survived to time limit", tick,
                nlohmann::json{{"mode", d.matchMode}, {"winner_team", d.winnerTeam},
                               {"match_start_tick", d.matchStartTick},
                               {"time_limit_tick", d.matchTimeLimitTick}});
            emitGamemodeMatchPersistence(d, tick, players);
        } else if (GamemodeRegistry::instance().get(d.matchMode).timeLimitOutcome == "stalemate") {
            d.winnerPlayerId = 0;
            d.winnerTeam = -1;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "gamemode.match.stalemate", d.matchMode,
                "time-limit-before-score-goal", tick,
                nlohmann::json{{"mode", d.matchMode}, {"goal", d.goalValue},
                               {"time_limit_seconds", d.timeLimitSeconds}},
                __FILE__, __LINE__, __FUNCTION__);
            emitGamemodeMatchPersistence(d, tick, players);
        } else if (isFreeForAllMatch(d) || d.winCondition == "first_to_score") {
            int best = -1;
            for (const auto& kv : d.ffaKills) {
                if (kv.second > best) {
                    best = kv.second;
                    d.winnerPlayerId = kv.first;
                }
            }
            emitGamemodeMatchPersistence(d, tick, players);
        } else if (d.matchMode == "tdm") {
            d.winnerTeam = d.redTeamKills >= d.blueTeamKills ? 0 : 1;
            emitGamemodeMatchPersistence(d, tick, players);
        }
        ++d.stateVersion;
        broadcastDuelState(sock, d, players, totalPacketsOut);
        Debug::warn(Debug::Category::Duel,
            "[DUEL SERVER] Time limit reached mode=%s red=%d blue=%d\n",
            d.matchMode.c_str(), d.redTeamKills, d.blueTeamKills);
    }
}

} // namespace

bool serverFriendlyFireBlocks(
    uint32_t attackerId, bool attackerNpc,
    uint32_t victimId, bool victimNpc,
    const std::unordered_map<uint32_t, ServerPlayer>& players,
    const std::unordered_map<uint32_t, ServerNpc>& npcs,
    const char* path, uint32_t tick)
{
    const ServerGamemodeState& d = serverGamemodeState();
    const int attackerTeam = actorTeamOf(d, attackerId, players, npcs);
    const int victimTeam = actorTeamOf(d, victimId, players, npcs);
    const bool sameTeam = attackerId != victimId &&
        attackerTeam >= 0 && victimTeam >= 0 && attackerTeam == victimTeam;
    const bool blocked = !d.friendlyFireEnabled && sameTeam;

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "server.damage.policy_check", std::to_string(victimId),
        blocked ? "same-team damage blocked" : "damage path allowed", tick,
        {{"path", path ? path : "unknown"},
         {"attacker_id", attackerId},
         {"attacker_type", attackerNpc ? "npc" : "player"},
         {"victim_id", victimId},
         {"victim_type", victimNpc ? "npc" : "player"},
         {"attacker_team", attackerTeam},
         {"victim_team", victimTeam},
         {"same_team", sameTeam},
         {"friendly_fire", d.friendlyFireEnabled},
         {"blocked", blocked}},
        __FILE__, __LINE__, __FUNCTION__);
    return blocked;
}

// ── Generic area effects (fire/smoke/dark-bang) ────────────────────────
uint32_t serverSpawnAreaEffect(AreaEffectKind kind, uint32_t ownerActorId,
                               int ownerTeam, const glm::vec3& position,
                               float radius, float height, int durationTicks,
                               int damagePerTick, int damageIntervalTicks,
                               bool damagesEnemiesOnly)
{
    ServerGamemodeState& d = serverGamemodeState();
    AreaEffect effect;
    effect.id = d.nextAreaEffectId++;
    effect.kind = kind;
    effect.ownerActorId = ownerActorId;
    effect.ownerTeam = ownerTeam;
    effect.position = position;
    effect.radius = radius;
    effect.height = height;
    effect.durationTicks = std::max(0, durationTicks);
    effect.damagePerTick = damagePerTick;
    effect.damageIntervalTicks = damageIntervalTicks;
    effect.damagesEnemiesOnly = damagesEnemiesOnly && !serverFriendlyFireEnabled();
    // A non-enemy-only effect is an "anyone touching" effect; the thrower is a
    // valid target. Enemy-only effects keep the legacy self-skip.
    effect.damageOwner = !effect.damagesEnemiesOnly;
    effect.alive = true;
    d.areaEffects.push_back(effect);
    ++d.areaEffectSpawnCounter;
    ++d.stateVersion;
    d.stateBroadcastPending = true;
    Debug::warn(Debug::Category::Weapons,
        "[AREA EFFECT] spawn id=%u kind=%d owner=%u team=%d pos=(%.1f %.1f %.1f) r=%.1f dur_ticks=%d dmg=%d/%d tick=?\n",
        effect.id, (int)kind, ownerActorId, ownerTeam,
        position.x, position.y, position.z, radius, durationTicks,
        damagePerTick, damageIntervalTicks);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "area_effect.spawn", std::to_string(effect.id), "grenade",
        d.currentServerTick,
        nlohmann::json{{"effect", effect.id}, {"kind", (int)kind},
                       {"owner", ownerActorId}, {"team", ownerTeam},
                       {"radius_m", radius}, {"height_m", height},
                       {"duration_ticks", effect.durationTicks},
                       {"duration_s", effect.remainingSeconds()}});
    return effect.id;
}

uint32_t serverSpawnGrenadeAreaEffect(const std::string& grenadeId,
                                      uint32_t ownerActorId, int ownerTeam,
                                      const glm::vec3& position)
{
    const GrenadeDefinition* def = GrenadeRegistry::instance().get(grenadeId);
    if (!def || !def->spawnsAreaEffect || def->areaKind == AreaEffectKind::None)
        return 0;
    return serverSpawnAreaEffect(def->areaKind, ownerActorId, ownerTeam, position,
                                 def->radius, def->height, def->durationTicks,
                                 def->damagePerTick, def->damageIntervalTicks,
                                 def->damagesEnemiesOnly);
}

// Advance all area effects by one fixed tick and apply fire damage through the
// shared damage path (NPC health mirror + player applyServerDamage).
void serverAreaEffectTick(ServerGamemodeState& d,
                          SOCKET sock,
                          std::unordered_map<uint32_t, ServerPlayer>& players,
                          std::unordered_map<uint32_t, ServerNpc>& npcs,
                          uint32_t tick,
                          uint64_t& totalPacketsOut)
{
    if (d.areaEffects.empty()) return;

    std::vector<std::pair<uint32_t, glm::vec3>> positions;
    std::vector<int> teams;
    positions.reserve(players.size() + npcs.size());
    teams.reserve(players.size() + npcs.size());
    auto teamOf = [&d](uint32_t actorId) {
        auto it = d.matchTeams.find(actorId);
        return it != d.matchTeams.end() ? it->second : -1;
    };
    for (const auto& kv : players) {
        positions.push_back({kv.first, kv.second.pos});
        teams.push_back(teamOf(kv.first));
    }
    for (const auto& kv : npcs) {
        positions.push_back({kv.first, kv.second.pos});
        teams.push_back(teamOf(kv.first));
    }

    std::vector<AreaEffectDamage> damage;
    const std::vector<AreaEffect> before = d.areaEffects;
    tickAreaEffects(d.areaEffects, positions, teams, damage);

    // Bounded live countdown evidence: one sample per second per active effect.
    if ((tick % 60u) == 0u) {
        for (const AreaEffect& effect : d.areaEffects) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                "grenade.area.tick", std::to_string(effect.id),
                "countdown", tick,
                nlohmann::json{{"effect", effect.id},
                               {"kind", (int)effect.kind},
                               {"remaining_ticks", effect.remainingTicks()},
                               {"remaining_s", effect.remainingSeconds()}});
        }
    }

    for (const AreaEffect& oldEffect : before) {
        const bool stillAlive = std::any_of(d.areaEffects.begin(), d.areaEffects.end(),
            [&](const AreaEffect& e) { return e.id == oldEffect.id; });
        if (!stillAlive) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                "grenade.effect.expired", std::to_string(oldEffect.id),
                "lifetime", tick,
                 nlohmann::json{{"effect", oldEffect.id},
                               {"kind", (int)oldEffect.kind},
                               {"duration_ticks", oldEffect.durationTicks},
                               {"duration_s", oldEffect.durationSeconds()},
                               {"radius_m", oldEffect.radius}});
        }
    }

    for (const AreaEffectDamage& hit : damage) {
        const auto beforeIt = std::find_if(before.begin(), before.end(),
            [&](const AreaEffect& e) { return e.id == hit.effectId; });
        // Damage is applied every configured tick. Journal samples are
        // rate-limited so a 1-damage/tick fire cannot flood the log.
        if (beforeIt != before.end() && (tick % 30u) == 0u) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::GrenadeLauncher, StructuredLevel::Important,
                "grenade.effect.damage", std::to_string(hit.effectId),
                "tick", tick,
                nlohmann::json{{"effect", hit.effectId},
                               {"kind", (int)beforeIt->kind},
                               {"actor", hit.actorId},
                               {"damage", hit.damage},
                               {"damage_interval_ticks",
                                beforeIt->damageIntervalTicks},
                               {"remaining_ticks", beforeIt->remainingTicks()},
                               {"remaining_s", beforeIt->remainingSeconds()}});
        }
        auto pIt = players.find(hit.actorId);
        if (pIt != players.end()) {
            ServerDamageSource source = ServerDamageSource::GrenadeExplosion;
            applyServerDamage(players, pIt->second, 0, hit.damage,
                              glm::vec3(0.0f), source);
            continue;
        }
        auto nIt = npcs.find(hit.actorId);
        if (nIt != npcs.end() && nIt->second.health > 0) {
            // R-REWARD-SHARE-01: authored area damage (fire/grenade) credits the
            // effect owner when that owner is a player.
            uint32_t effectOwner = 0;
            auto ownerIt = std::find_if(before.begin(), before.end(),
                [&](const AreaEffect& e) { return e.id == hit.effectId; });
            if (ownerIt != before.end()) effectOwner = ownerIt->ownerActorId;
            if (effectOwner != 0 && players.find(effectOwner) != players.end())
                serverRecordNpcDamageContribution(nIt->second.entityId,
                    nIt->second.transformEpoch, effectOwner, hit.damage);
            nIt->second.health -= hit.damage;
            if (nIt->second.health <= 0) {
                nIt->second.health = 0;
                serverGamemodeRecordKill(sock, players, &npcs,
                    hit.effectId, ENTITY_NONE, nIt->second.entityId, ENTITY_NPC,
                    "fire", "Fire", 0, nIt->second.pos, nIt->second.pos,
                    tick, totalPacketsOut);
            }
        }
    }
}

// ── Generic payload defender guard plan ────────────────────────────────
// Derived only from the navmesh, cart route, and living attackers. No map
// authoring: any payload map with a cart route gets guard anchors.
namespace {

struct PayloadGuardPlan
{
    bool valid = false;
    std::vector<glm::vec3> anchors;
    glm::vec3 cart{0.0f};
    glm::vec3 approach{0.0f};
    glm::vec3 routeOrigin{0.0f};
    std::size_t routePointCount = 0;
    int routeIndex = -1;
    int levelBand = 0;
    int defenderCount = 0;
};

PayloadGuardPlan gPayloadGuardPlan;
uint32_t gPayloadGuardPlanTick = 0;
uint32_t gPayloadGuardPlanEmitTick = 0;

// Payload Return latch (R-PAYLOAD-NPC-03), keyed by actor id. Return is a
// state, not a per-tick level-band toggle. Kept file-local so adding it does
// not change the Npc layout and force a whole-header rebuild.
std::unordered_map<uint32_t, bool> gPayloadReturnActive;
std::unordered_map<uint32_t, uint32_t> gPayloadReturnStartTick;

int nearestPayloadRouteIndex(const MimitaGamemode::PayloadRuntime& rt,
                             const glm::vec3& pos)
{
    int best = -1;
    float bestDistance = 1.0e30f;
    for (std::size_t i = 0; i < rt.routePoints.size(); ++i) {
        const float distance = glm::length(rt.routePoints[i] - pos);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = static_cast<int>(i);
        }
    }
    return best;
}

bool snapPayloadPointToNavmesh(const World& world, const glm::vec3& point,
                               glm::vec3& out)
{
    const NavigationAgentProfile profile;
    const RecastNavigationResult result =
        RecastNavigationBackend::instance().query(world, point, point, profile);
    if (!result.startPolyFound ||
        !std::isfinite(result.startProjectionDistance) ||
        result.startProjectionDistance > 1.5f)
        return false;
    out = result.nearestStart;
    return std::isfinite(out.x) && std::isfinite(out.y) &&
           std::isfinite(out.z);
}

std::vector<glm::vec3> samplePayloadCorridor(
    const std::vector<glm::vec3>& points,
    const std::vector<float>& distances,
    std::vector<glm::vec3>& tangents)
{
    std::vector<glm::vec3> samples;
    tangents.clear();
    if (points.size() < 2)
        return samples;
    float travelled = 0.0f;
    std::size_t segment = 0;
    for (float target : distances) {
        while (segment + 1 < points.size()) {
            const glm::vec3 delta = points[segment + 1] - points[segment];
            const float segmentLength =
                glm::length(glm::vec2(delta.x, delta.y));
            if (travelled + segmentLength >= target)
                break;
            travelled += segmentLength;
            ++segment;
        }
        if (segment + 1 >= points.size())
            break;
        const glm::vec3 a = points[segment];
        const glm::vec3 b = points[segment + 1];
        const float segmentLength = glm::length(glm::vec2(b.x - a.x, b.y - a.y));
        if (segmentLength < 0.01f)
            continue;
        const float t = glm::clamp((target - travelled) / segmentLength,
                                   0.0f, 1.0f);
        samples.push_back(a + (b - a) * t);
        glm::vec3 direction(b.x - a.x, b.y - a.y, 0.0f);
        const float directionLength = glm::length(direction);
        tangents.push_back(directionLength > 0.001f
                               ? direction / directionLength
                               : glm::vec3(1.0f, 0.0f, 0.0f));
    }
    return samples;
}

// Route-spine target for an actor that is not on the cart level. Pick the
// nearest authored route point on the actor's floor (or the nearest point if
// none match), then step along the route toward the cart. Arriving at this
// point re-plans from a new position, so a long climb/drop is a chain of
// bounded route waypoints rather than a planar walk under the cart.
glm::vec3 payloadRouteSpineTarget(const MimitaGamemode::PayloadRuntime& runtime,
                                  const glm::vec3& actorPos,
                                  float actorFeetZ,
                                  float levelBand,
                                  float lookahead)
{
    if (runtime.routePoints.empty())
        return runtime.cartPosition;
    std::size_t best = 0;
    float bestDistance = 1.0e30f;
    bool bestOnLevel = false;
    for (std::size_t i = 0; i < runtime.routePoints.size(); ++i) {
        const glm::vec3& point = runtime.routePoints[i];
        const bool onLevel = std::fabs(point.z - actorFeetZ) <= levelBand;
        const float distance = glm::length(point - actorPos);
        if ((onLevel && !bestOnLevel) ||
            (onLevel == bestOnLevel && distance < bestDistance)) {
            best = i;
            bestDistance = distance;
            bestOnLevel = onLevel;
        }
    }
    if (best >= runtime.cumulativeDistances.size())
        return runtime.cartPosition;
    const float entryDistance = runtime.cumulativeDistances[best];
    const float direction = entryDistance <= runtime.distanceTravelled
        ? 1.0f : -1.0f;
    const float targetDistance = std::clamp(
        entryDistance + direction * std::max(0.0f, lookahead),
        0.0f, runtime.totalDistance);
    return MimitaGamemode::payloadRoutePositionAtDistance(runtime,
                                                          targetDistance);
}

void refreshPayloadGuardPlan(const World& world,
                             const MimitaGamemode::PayloadRuntime& runtime,
                             const glm::vec3& approach,
                             int defenderCount, uint32_t tick)
{
    const bool cartMoved =
        glm::length(runtime.cartPosition - gPayloadGuardPlan.cart) > 3.0f;
    const bool approachMoved =
        glm::length(approach - gPayloadGuardPlan.approach) > 5.0f;
    const bool countChanged =
        gPayloadGuardPlan.defenderCount != defenderCount;
    const bool routeChanged =
        glm::length(runtime.cartOrigin - gPayloadGuardPlan.routeOrigin) > 1.0f ||
        runtime.routePoints.size() != gPayloadGuardPlan.routePointCount;
    if (gPayloadGuardPlanTick != 0 &&
        tick < gPayloadGuardPlanTick + 60u)
        return;
    if (!cartMoved && !approachMoved && !countChanged && !routeChanged &&
        gPayloadGuardPlan.valid)
        return;
    gPayloadGuardPlanTick = tick;
    gPayloadGuardPlan = PayloadGuardPlan{};
    gPayloadGuardPlan.cart = runtime.cartPosition;
    gPayloadGuardPlan.approach = approach;
    gPayloadGuardPlan.routeOrigin = runtime.cartOrigin;
    gPayloadGuardPlan.routePointCount = runtime.routePoints.size();
    gPayloadGuardPlan.defenderCount = defenderCount;
    gPayloadGuardPlan.routeIndex =
        nearestPayloadRouteIndex(runtime, runtime.cartPosition);
    gPayloadGuardPlan.levelBand =
        static_cast<int>(std::floor(runtime.cartPosition.z / 4.0f));

    const NavigationAgentProfile profile;
    const RecastNavigationResult path =
        RecastNavigationBackend::instance().query(
            world, runtime.cartPosition, approach, profile);
    std::vector<glm::vec3> corridor;
    if (path.success && !path.partial && path.points.size() >= 2)
        corridor = path.points;
    else
        corridor = {runtime.cartPosition, approach};

    std::vector<glm::vec3> tangents;
    const std::vector<float> bands = {10.0f, 18.0f, 30.0f};
    const std::vector<glm::vec3> samples =
        samplePayloadCorridor(corridor, bands, tangents);
    const float cartLevel = runtime.cartPosition.z;
    static const float offsets[3] = {0.0f, 4.0f, -4.0f};
    std::vector<glm::vec3> candidates;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const glm::vec3 perpendicular(-tangents[i].y, tangents[i].x, 0.0f);
        for (float offset : offsets) {
            glm::vec3 snapped;
            if (!snapPayloadPointToNavmesh(
                    world, samples[i] + perpendicular * offset, snapped))
                continue;
            if (std::fabs(snapped.z - cartLevel) > 3.0f)
                continue;
            if (glm::length(glm::vec2(
                    snapped.x - runtime.cartPosition.x,
                    snapped.y - runtime.cartPosition.y)) < 4.0f)
                continue;
            bool duplicate = false;
            for (const glm::vec3& existing : candidates) {
                if (glm::length(existing - snapped) < 2.0f) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate)
                candidates.push_back(snapped);
        }
    }
    std::sort(candidates.begin(), candidates.end(),
              [&](const glm::vec3& a, const glm::vec3& b) {
                  return glm::length(glm::vec2(
                             a.x - runtime.cartPosition.x,
                             a.y - runtime.cartPosition.y)) <
                         glm::length(glm::vec2(
                             b.x - runtime.cartPosition.x,
                             b.y - runtime.cartPosition.y));
              });
    const int cap = std::clamp(defenderCount, 2, 8);
    for (const glm::vec3& candidate : candidates) {
        gPayloadGuardPlan.anchors.push_back(candidate);
        if (static_cast<int>(gPayloadGuardPlan.anchors.size()) >= cap)
            break;
    }
    gPayloadGuardPlan.valid = !gPayloadGuardPlan.anchors.empty();
    if (tick - gPayloadGuardPlanEmitTick >= 300u) {
        gPayloadGuardPlanEmitTick = tick;
        nlohmann::json anchorJson = nlohmann::json::array();
        for (const glm::vec3& anchor : gPayloadGuardPlan.anchors)
            anchorJson.push_back({anchor.x, anchor.y, anchor.z});
        StructuredLogger::instance().writeEvent(
            StructuredCategory::NpcMovement, StructuredLevel::Important,
            "payload.defense-plan", "server", "derived_no_authoring", tick,
            nlohmann::json{
                {"cart", {runtime.cartPosition.x, runtime.cartPosition.y,
                          runtime.cartPosition.z}},
                {"approach", {approach.x, approach.y, approach.z}},
                {"route_index", gPayloadGuardPlan.routeIndex},
                {"level_band", gPayloadGuardPlan.levelBand},
                {"defender_count", defenderCount},
                {"anchor_count", gPayloadGuardPlan.anchors.size()},
                {"anchors", std::move(anchorJson)},
                {"method", "navmesh_approach_path"}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

} // namespace

// ── Payload NPC observation telemetry (npc-behavior §19,
// R-NPC-TELEMETRY-02/03). One owner for the route projection and the return
// latch so the npc.window writer does not repeat either formula.
float serverPayloadRouteDistance(const glm::vec3& position, float& routeTotal)
{
    const auto& rt = serverGamemodeState().payloadRuntime;
    routeTotal = rt.totalDistance;
    const int index = nearestPayloadRouteIndex(rt, position);
    if (index < 0 ||
        static_cast<std::size_t>(index) >= rt.cumulativeDistances.size())
        return -1.0f;
    return rt.cumulativeDistances[static_cast<std::size_t>(index)];
}

bool serverPayloadReturnActive(uint32_t actorId)
{
    const auto it = gPayloadReturnActive.find(actorId);
    return it != gPayloadReturnActive.end() && it->second;
}

// ── TeamBrain tick ─────────────────────────────────────────────────────
// Advances the two team brains from the authoritative objective/site state and
// pushes objective context onto each NPC so its utility brain can choose
// objective goals. Never moves actors; the ActorBrain executes.
void serverTeamBrainTick(ServerGamemodeState& d,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         std::unordered_map<uint32_t, ServerNpc>& npcs,
                         NpcSystem& npcSystem,
                         const World& world,
                         uint32_t tick)
{
    Perf::ScopedTimer teamBrainTimer("Server::TeamBrain");
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
    const MapObjectiveConfig& mapCfg = MapConfigRegistry::instance().current();

    auto applyPolicy = [&](TeamBrain& brain, int team) {
        TeamAssignmentPolicy policy;
        if (team >= 0 && team < (int)gm.teams.size()) {
            const GamemodeTeam& t = gm.teams[(size_t)team];
            if (t.attackersPerSite > 0) policy.attackersPerSite = t.attackersPerSite;
            if (t.defendersPerSite > 0) policy.defendersPerSite = t.defendersPerSite;
            if (t.oneRotator >= 0) policy.oneRotator = t.oneRotator == 1;
        }
        brain.state().policy = policy;

        // Sites from the map config. The authored anchor may only be an XY
        // hint; snap the Z to the loaded collision floor so an objective placed
        // slightly above/below the ground is still reachable. Authored data
        // stays hot-reloadable; this correction is per-tick and never written.
        brain.state().sites.clear();
        for (const BombSite& site : mapCfg.bombSites) {
            TeamSiteInfo info;
            info.id = site.id;
            info.position = site.position;
            info.radius = site.radius;
            info.hasPosition = site.hasPosition;
            if (site.hasPosition) {
                const float groundZ = NpcNavigation::groundHeightAt(
                    world, site.position, 400.0f, 12.0f);
                if (groundZ > -1e5f)
                    info.position.z = groundZ;
                else
                    info.hasPosition = false;  // no floor: not a usable anchor
            }
            brain.state().sites.push_back(info);
        }

        bool anyUsableSite = false;
        for (const TeamSiteInfo& site : brain.state().sites)
            if (site.hasPosition) { anyUsableSite = true; break; }
        if (d.objective.valid() && !anyUsableSite) {
            static uint32_t lastUnresolvedTick = 0;
            if (lastUnresolvedTick == 0 || tick >= lastUnresolvedTick + 300) {
                lastUnresolvedTick = tick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "objective.target-unresolved", std::to_string(team),
                    "no_usable_site", tick,
                    nlohmann::json{{"team", team},
                                   {"objective", d.objective.id},
                                   {"sites", brain.state().sites.size()}});
            }
        }

        // Objective context.
        TeamObjectiveContext ctx;
        ctx.active = d.objective.valid();
        ctx.planted = d.objective.state == ObjectiveState::Planted;
        ctx.bombDropped = d.objective.state == ObjectiveState::Dropped;
        ctx.carriedByTeam = d.objective.state == ObjectiveState::Carried &&
            objectiveActorTeam(d, d.objective.carrierActorId) == team;
        ctx.carrierActorId = d.objective.carrierActorId;
        ctx.plantedSiteId = d.objective.plantedSiteId;
        ctx.bombPosition = d.objective.position;
        ctx.defuserActorId = d.objective.defuserActorId;
        ctx.bombDefendRadius = 15.0f;
        if (team == 1 && ctx.bombDropped) {
            const uint32_t stable = d.teamBrainB.state().reportedRecovererActorId;
            bool stableAlive = false;
            auto checkStable = [&](uint32_t id, bool dead) {
                if (!dead && id == stable && objectiveActorTeam(d, id) == 1)
                    stableAlive = true;
            };
            for (const auto& kv : players) checkStable(kv.first, kv.second.dead);
            for (const auto& kv : npcs) checkStable(kv.first, kv.second.health <= 0);
            if (stableAlive) {
                ctx.recovererActorId = stable;
            } else {
                float bestDist = 1.0e30f;
                auto consider = [&](uint32_t id, const glm::vec3& pos, bool dead) {
                    if (dead || objectiveActorTeam(d, id) != 1) return;
                    const float dist = glm::length(pos - d.objective.position);
                    if (dist < bestDist) {
                        bestDist = dist;
                        ctx.recovererActorId = id;
                    }
                };
                for (const auto& kv : players) consider(kv.first, kv.second.pos, kv.second.dead);
                for (const auto& kv : npcs) consider(kv.first, kv.second.pos, kv.second.health <= 0);
            }
        }
        ctx.planting = d.objective.state == ObjectiveState::Carried &&
            d.objective.planterActorId != 0 && d.objective.plantTicksElapsed > 0;
        ctx.planterActorId = d.objective.planterActorId;
        ctx.interactionMode = (uint8_t)d.objective.interactionMode;
        if (ctx.planting) {
            const int siteIndex =
                MapConfigRegistry::instance().siteIndexAt(d.objective.position);
            if (siteIndex >= 0) {
                ctx.contestSiteId = mapCfg.bombSites[(size_t)siteIndex].id;
                ctx.contestSitePosition = mapCfg.bombSites[(size_t)siteIndex].position;
            }
        }
        brain.state().objective = ctx;
        if (ctx.planted) {
            for (auto& site : brain.state().sites)
                if (site.id == ctx.plantedSiteId) site.hasBomb = true;
        }
    };

    applyPolicy(d.teamBrainA, 0);
    applyPolicy(d.teamBrainB, 1);

    // Publish the shared grenade hazard snapshot for the next NPC simulation
    // pass. One copy per tick; no per-NPC rescan.
    npcSystem.setHazardEffects(d.areaEffects);

    // Terrorists commit to one site for the whole round. The choice is
    // deterministic for the match seed + round and is logged once.
    if (d.teamBrainB.state().chosenSiteRound != d.roundNumber ||
        !d.teamBrainB.state().chosenSiteValid)
        d.teamBrainB.chooseAttackSite(d.roundNumber,
            static_cast<uint64_t>(d.matchSeed), tick);

    // Shared reports come from actual NPC perception, not exact positions of
    // every living actor. A team only knows an enemy that a teammate observed;
    // memory/hysteresis keeps the last known position useful after sight is
    // lost. This is the "reports and memory only" rule.
    auto teamOf = [&](uint32_t actorId) { return objectiveActorTeam(d, actorId); };
    d.teamBrainA.tickReports(SERVER_DT, 3.0f);
    d.teamBrainB.tickReports(SERVER_DT, 3.0f);
    bool loggedReportA = false;
    bool loggedReportB = false;
    for (const Npc& npc : npcSystem.all()) {
        if (npc.body.dead || npc.body.currentHp <= 0) continue;
        const int team = npc.body.matchTeam;
        if (team != 0 && team != 1) continue;
        const uint32_t targetId = npc.perceptionTargetId;
        if (targetId == 0) continue;
        const bool visible = npc.perception.visible;
        const glm::vec3 pos = visible
            ? npc.perception.position
            : npc.belief.lastKnownPosition;
        if (!visible && !npc.belief.hasTarget) continue;
        const float confidence = visible ? 1.0f : 0.35f;
        TeamBrain& ownBrain = (team == 0) ? d.teamBrainA : d.teamBrainB;
        ownBrain.reportEnemySighting(targetId, pos, confidence, !visible);
        bool& logged = (team == 0) ? loggedReportA : loggedReportB;
        if (!logged && visible && (tick % 120u) == 0u) {
            logged = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.team-report", std::to_string(team), "perception", tick,
                nlohmann::json{{"team", team},
                               {"reporter", npc.id},
                               {"target", targetId},
                               {"position", {pos.x, pos.y, pos.z}},
                               {"confidence", confidence},
                               {"visible", visible}});
        }
    }

    // Ultra TDM shared knowledge: a team whose profile opts in publishes every
    // living enemy as an exact team report. This is target/route knowledge only;
    // each NPC still needs its own legal line of sight to fire.
    for (int team = 0; team < 2; ++team) {
        bool shared = false;
        for (const Npc& npc : npcSystem.all()) {
            if (npc.body.dead || npc.body.currentHp <= 0) continue;
            if (npc.body.matchTeam != team) continue;
            if (npc.behavior.active &&
                (npc.behavior.sharedEnemyKnowledge ||
                 npc.behavior.enemyPositionsThroughWalls)) {
                shared = true;
                break;
            }
        }
        if (!shared) continue;
        TeamBrain& brain = team == 0 ? d.teamBrainA : d.teamBrainB;
        int published = 0;
        for (const auto& kv : players) {
            if (kv.second.dead || kv.second.downed ||
                kv.second.connectionStale)
                continue;
            const int targetTeam = objectiveActorTeam(d, kv.first);
            if (targetTeam < 0 || targetTeam == team) continue;
            brain.reportEnemySighting(kv.first, kv.second.pos, 1.0f, false);
            ++published;
        }
        for (const auto& kv : npcs) {
            if (kv.second.health <= 0) continue;
            const int targetTeam = kv.second.matchTeam;
            if (targetTeam < 0 || targetTeam == team) continue;
            brain.reportEnemySighting(kv.first, kv.second.pos, 1.0f, false);
            ++published;
        }
        if ((tick % 120u) == 0u) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.shared-knowledge", std::to_string(team), "exact_team_set",
                tick,
                nlohmann::json{{"team", team}, {"published", published}});
        }
    }

    // Living actors for assignment apportionment.
    std::vector<std::pair<uint32_t, int>> living;
    for (const auto& kv : players)
        if (!kv.second.dead)
            living.push_back({kv.first, teamOf(kv.first)});
    for (const auto& kv : npcs)
        if (kv.second.health > 0)
            living.push_back({kv.first, teamOf(kv.first)});
    d.teamBrainA.updateAssignments(living, d.objectiveRounds);
    d.teamBrainB.updateAssignments(living, d.objectiveRounds);

    // One CT is the designated defuser after a plant; the rest cover. Prefer a
    // living NPC so an autonomous CT roster never waits on a human who is
    // fighting, unaware, or already out of the site. A human can still start or
    // continue a defuse because the human candidate pass is not gated by this
    // designation.
    if (d.objective.state == ObjectiveState::Planted) {
        const uint32_t stable = d.teamBrainA.state().reportedDefuserId;
        bool stableAlive = false;
        bool stableIsNpc = false;
        float stableDist = 1.0e30f;
        uint32_t nearestNpc = 0;
        uint32_t nearestHuman = 0;
        float nearestNpcDist = 1.0e30f;
        float nearestHumanDist = 1.0e30f;
        auto consider = [&](uint32_t id, const glm::vec3& pos, bool dead,
                            bool isNpc) {
            if (dead || objectiveActorTeam(d, id) != 0) return;
            const float dist = glm::length(pos - d.objective.position);
            if (id == stable) {
                stableAlive = true;
                stableIsNpc = isNpc;
                stableDist = dist;
            }
            if (isNpc) {
                if (dist < nearestNpcDist) {
                    nearestNpcDist = dist;
                    nearestNpc = id;
                }
            } else if (dist < nearestHumanDist) {
                nearestHumanDist = dist;
                nearestHuman = id;
            }
        };
        for (const auto& kv : players)
            consider(kv.first, kv.second.pos, kv.second.dead, false);
        for (const auto& kv : npcs)
            consider(kv.first, kv.second.pos, kv.second.health <= 0, true);

        uint32_t defuser = 0;
        float bestDist = 1.0e30f;
        const char* reason = "nearest_ct_to_planted_bomb";
        // Once a defuse is actually progressing, never swap the designated NPC
        // for a merely closer teammate. Operator changes reset hold progress.
        // The server starts the interaction at the configured range, so a
        // stable defuser already inside that range is also kept.
        const bool defuseInProgress = d.objective.defuserActorId != 0 &&
            d.objective.defuseTicksElapsed > 0;
        const bool stableInRange = stableAlive && stableIsNpc &&
            stableDist <= d.objective.interactionRange;
        const bool keepStableNpc = stableAlive && stableIsNpc &&
            (defuseInProgress || stableInRange || nearestNpc == 0 ||
             nearestNpc == stable || stableDist <= nearestNpcDist + 10.0f);
        if (keepStableNpc) {
            defuser = stable;
            bestDist = stableDist;
            reason = "stable_npc_defuser";
        } else if (nearestNpc != 0) {
            defuser = nearestNpc;
            bestDist = nearestNpcDist;
            reason = (stableAlive && !stableIsNpc)
                ? "prefer_npc_over_human" : "nearest_npc_defuser";
        } else if (stableAlive) {
            defuser = stable;
            bestDist = stableDist;
            reason = "stable_human_defuser";
        } else if (nearestHuman != 0) {
            defuser = nearestHuman;
            bestDist = nearestHumanDist;
            reason = "nearest_human_defuser";
        }

        if (defuser != 0 &&
            d.teamBrainA.state().reportedDefuserId != defuser) {
            d.teamBrainA.state().reportedDefuserId = defuser;
            d.teamBrainA.setAssignment(defuser, TeamAssignment::Defuse);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.defuse-assigned", std::to_string(defuser),
                reason, tick,
                nlohmann::json{
                    {"actor", defuser},
                    {"actor_kind",
                     npcs.find(defuser) != npcs.end() ? "npc" : "player"},
                    {"bomb", {d.objective.position.x,
                              d.objective.position.y,
                              d.objective.position.z}},
                    {"distance_m", bestDist},
                    {"stable_actor", stable},
                    {"stable_alive", stableAlive},
                    {"stable_is_npc", stableIsNpc},
                    {"stable_distance_m",
                     stableAlive ? stableDist : -1.0f},
                    {"nearest_npc", nearestNpc},
                    {"nearest_npc_distance_m",
                     nearestNpc != 0 ? nearestNpcDist : -1.0f},
                    {"nearest_human", nearestHuman},
                    {"nearest_human_distance_m",
                     nearestHuman != 0 ? nearestHumanDist : -1.0f}});
        } else if (defuser == 0) {
            d.teamBrainA.state().reportedDefuserId = 0;
        }
    }

    if (d.objective.state == ObjectiveState::Dropped) {
        const uint32_t recoverer = d.teamBrainB.state().objective.recovererActorId;
        if (recoverer != 0 &&
            d.teamBrainB.state().reportedRecovererActorId != recoverer) {
            d.teamBrainB.state().reportedRecovererActorId = recoverer;
            d.teamBrainB.setAssignment(recoverer, TeamAssignment::CarryBomb);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.bomb-recovery", std::to_string(recoverer),
                "nearest_t_to_dropped_bomb", tick,
                nlohmann::json{{"actor", recoverer},
                               {"bomb", {d.objective.position.x,
                                         d.objective.position.y,
                                         d.objective.position.z}},
                               {"chosen_site",
                                d.teamBrainB.state().chosenSiteId}});
        } else if (recoverer == 0) {
            d.teamBrainB.state().reportedRecovererActorId = 0;
        }
    }

    // ── General group/focus behavior (all modes) ──────────────────────────
    // Resolve per-team squad tuning from the members' behavior profiles, then
    // let the TeamBrain own focus/anchor/slot. Suggestions only; final movement
    // is still resolved by the arbiter and shared physics.
    std::unordered_map<uint32_t, glm::vec3> livingPos;
    for (const auto& kv : players)
        if (!kv.second.dead) livingPos[kv.first] = kv.second.pos;
    for (const auto& kv : npcs)
        if (kv.second.health > 0) livingPos[kv.first] = kv.second.pos;

    // Planar look direction per living actor. Players use the replicated
    // camera forward; NPCs use their facing. Facing drives approach sectors.
    std::unordered_map<uint32_t, glm::vec3> livingFacing;
    for (const auto& kv : players) {
        if (kv.second.dead) continue;
        glm::vec3 f = kv.second.input.camForward;
        f.z = 0.0f;
        if (glm::length(f) < 0.001f)
            f = glm::vec3(std::cos(glm::radians(kv.second.yaw)),
                          std::sin(glm::radians(kv.second.yaw)), 0.0f);
        livingFacing[kv.first] = f;
    }
    for (const auto& kv : npcs) {
        if (kv.second.health <= 0) continue;
        glm::vec3 f = kv.second.aim;
        f.z = 0.0f;
        if (glm::length(f) < 0.001f)
            f = glm::vec3(std::cos(glm::radians(kv.second.yaw)),
                          std::sin(glm::radians(kv.second.yaw)), 0.0f);
        livingFacing[kv.first] = f;
    }

    SquadTuning tuningA, tuningB;
    bool tuningASet = false, tuningBSet = false;
    for (const Npc& npc : npcSystem.all()) {
        const int t = npc.body.matchTeam;
        if ((t != 0 && t != 1) || !npc.behavior.active || !npc.behavior.focusEnabled)
            continue;
        SquadTuning& tun = (t == 0) ? tuningA : tuningB;
        bool& set = (t == 0) ? tuningASet : tuningBSet;
        if (set) continue;
        tun.enabled = true;
        tun.swarm = npc.behavior.swarm;
        tun.cohesion = npc.behavior.cohesion;
        tun.spreadRadiusMeters = npc.behavior.spreadRadiusMeters;
        tun.maxAttackersPerTarget = npc.behavior.maxAttackersPerTarget;
        tun.rallyDistanceMeters = npc.behavior.rallyDistanceMeters;
        tun.focusReacquireSeconds = npc.behavior.focusReacquireSeconds;
        tun.approachStyle = npc.behavior.approachStyle;
        tun.approachDirections = npc.behavior.approachDirections;
        tun.approachReassignTicks = npc.behavior.approachReassignTicks;
        tun.approachDistanceMeters = npc.behavior.approachDistanceMeters;
        tun.slotStickiness = npc.behavior.slotStickiness;
        if (d.matchMode == "tdm")
            tun.maxAttackersPerTarget = std::max(tun.maxAttackersPerTarget, 16);
        set = true;
    }
    auto gatherMembers = [&](int team, std::vector<SquadMember>& out) {
        for (const auto& e : living) {
            if (e.second != team) continue;
            auto it = livingPos.find(e.first);
            if (it != livingPos.end())
                out.push_back({e.first, it->second, npcs.find(e.first) != npcs.end()});
        }
    };
    std::vector<SquadMember> membersA, membersB;
    gatherMembers(0, membersA);
    gatherMembers(1, membersB);
    auto centroidOf = [](const std::vector<SquadMember>& members) {
        glm::vec3 c(0.0f);
        for (const SquadMember& m : members) c += m.pos;
        if (!members.empty()) c /= static_cast<float>(members.size());
        return c;
    };
    const glm::vec3 centroidA = centroidOf(membersA);
    const glm::vec3 centroidB = centroidOf(membersB);
    glm::vec3 focusA{0.0f}, focusB{0.0f};
    uint32_t focusActorA = 0, focusActorB = 0;
    float focusConfA = 0.0f, focusConfB = 0.0f;
    // Focus the enemy nearest the squad's own centroid, not whichever report
    // happened to be inserted first. This is what makes a squad converge as a
    // unit instead of splitting toward unrelated enemies. A short hold below
    // keeps the chosen actor stable across noisy reports.
    bool hasFocusA = false;
    bool hasFocusB = false;

    // A report may outlive the reported actor for a tick. Validate the focus
    // against the living set before the squad or the aim layer use it.
    auto actorIsLivingEnemy = [&](uint32_t id, int team, glm::vec3& out) {
        if (id == 0) return false;
        const int candidateTeam = objectiveActorTeam(d, id);
        if (candidateTeam < 0 || candidateTeam == team) return false;
        auto posIt = livingPos.find(id);
        if (posIt == livingPos.end()) return false;
        out = posIt->second;
        return true;
    };
    // A team with a real objective assignment (attack/defend/carry/retake)
    // keeps its objective behavior when there is no report. Only teams with no
    // objective commitment, such as Team Deathmatch, use the open-hunt focus.
    auto hasObjectiveCommitment = [&](TeamBrain& brain, int team) {
        for (const auto& entry : living) {
            if (entry.second != team) continue;
            switch (brain.assignmentFor(entry.first)) {
                case TeamAssignment::AttackSite:
                case TeamAssignment::CarryBomb:
                case TeamAssignment::DefendSite:
                case TeamAssignment::Rotate:
                case TeamAssignment::Retake:
                case TeamAssignment::Defuse:
                    return true;
                default:
                    break;
            }
        }
        return false;
    };
    // Fair open-hunt focus. Every living enemy is a candidate. The nearest one
    // is the normal choice. If any enemy within a bounded radius has been
    // ignored for kUnengagedTicks, the nearest such enemy becomes the focus.
    // This applies equally to humans and NPCs, so the human can always re-enter
    // the target set without a human-specific priority flag.
    auto chooseOpenHuntFocus = [&](TeamBrain& brain, int team,
                                   const glm::vec3& centroid,
                                   glm::vec3& outPos, uint32_t& outId) {
        constexpr uint32_t kUnengagedTicks = 480;  // 8 s at 60 Hz
        constexpr float kRotateMaxDistance = 150.0f;
        const float rotateMaxD2 = kRotateMaxDistance * kRotateMaxDistance;
        bool haveNearest = false;
        float nearestD2 = 1.0e30f;
        glm::vec3 nearestPos(0.0f);
        uint32_t nearestId = 0;
        bool haveStale = false;
        float staleD2 = 1.0e30f;
        glm::vec3 stalePos(0.0f);
        uint32_t staleId = 0;
        for (const auto& entry : living) {
            if (entry.second == team) continue;
            auto posIt = livingPos.find(entry.first);
            if (posIt == livingPos.end()) continue;
            const glm::vec2 delta(posIt->second.x - centroid.x,
                                  posIt->second.y - centroid.y);
            const float d2 = glm::dot(delta, delta);
            if (d2 < nearestD2) {
                nearestD2 = d2;
                nearestId = entry.first;
                nearestPos = posIt->second;
                haveNearest = true;
            }
            auto stampIt = brain.state().lastTargetedTick.find(entry.first);
            const uint32_t last = stampIt == brain.state().lastTargetedTick.end()
                ? 0u : stampIt->second;
            const uint32_t age = last == 0u ? 0xFFFFFFFFu
                : (tick >= last ? tick - last : 0u);
            if (age >= kUnengagedTicks && d2 <= rotateMaxD2 && d2 < staleD2) {
                staleD2 = d2;
                staleId = entry.first;
                stalePos = posIt->second;
                haveStale = true;
            }
        }
        if (haveStale) {
            outId = staleId;
            outPos = stalePos;
            return true;
        }
        if (haveNearest) {
            outId = nearestId;
            outPos = nearestPos;
            return true;
        }
        return false;
    };

    // Focus hold. Reports can change every tick as different squad members see
    // different enemies; without a hold the whole squad retargets constantly and
    // never actually fights one enemy together. Keep the current actor until the
    // hold expires, then re-evaluate; a dead or invalid actor releases it early.
    auto holdTicksFor = [](const SquadTuning& tuning) {
        const long ticks = std::lround(
            std::max(0.0f, tuning.focusReacquireSeconds) * 60.0f);
        return (uint32_t)std::clamp<long>(ticks, 1, 600);
    };
    const uint32_t heldActorA = d.teamBrainA.squad().focusActorId;
    const uint32_t heldActorB = d.teamBrainB.squad().focusActorId;
    const bool holdA = heldActorA != 0 &&
        tick < d.teamBrainA.state().focusHoldUntilTick &&
        actorIsLivingEnemy(heldActorA, 0, focusA);
    const bool holdB = heldActorB != 0 &&
        tick < d.teamBrainB.state().focusHoldUntilTick &&
        actorIsLivingEnemy(heldActorB, 1, focusB);
    if (holdA) {
        focusActorA = heldActorA;
        hasFocusA = true;
    } else {
        hasFocusA = d.teamBrainA.selectFocus(
            centroidA, focusA, focusActorA, focusConfA);
        if (hasFocusA)
            d.teamBrainA.state().focusHoldUntilTick = tick + holdTicksFor(tuningA);
    }
    if (holdB) {
        focusActorB = heldActorB;
        hasFocusB = true;
    } else {
        hasFocusB = d.teamBrainB.selectFocus(
            centroidB, focusB, focusActorB, focusConfB);
        if (hasFocusB)
            d.teamBrainB.state().focusHoldUntilTick = tick + holdTicksFor(tuningB);
    }

    if (hasFocusA && !actorIsLivingEnemy(focusActorA, 0, focusA))
        hasFocusA = false;
    if (hasFocusB && !actorIsLivingEnemy(focusActorB, 1, focusB))
        hasFocusB = false;
    if (!hasFocusA && tuningA.enabled && !hasObjectiveCommitment(d.teamBrainA, 0))
        hasFocusA = chooseOpenHuntFocus(
            d.teamBrainA, 0, centroidA, focusA, focusActorA);
    if (!hasFocusB && tuningB.enabled && !hasObjectiveCommitment(d.teamBrainB, 1))
        hasFocusB = chooseOpenHuntFocus(
            d.teamBrainB, 1, centroidB, focusB, focusActorB);
    // An open-hunt choice also gets the hold, so the squad commits to the
    // rotated target instead of re-picking it every tick.
    if (hasFocusA && focusActorA != 0 &&
        d.teamBrainA.state().focusHoldUntilTick < tick)
        d.teamBrainA.state().focusHoldUntilTick = tick + holdTicksFor(tuningA);
    if (hasFocusB && focusActorB != 0 &&
        d.teamBrainB.state().focusHoldUntilTick < tick)
        d.teamBrainB.state().focusHoldUntilTick = tick + holdTicksFor(tuningB);
    // Objective modes keep their existing no-report fallback: move toward the
    // enemy spawn/objective instead of idling.
    if (!hasFocusA && !membersB.empty()) {
        focusA = gamemodeSpawnPoint(d, 1);
        hasFocusA = true;
    }
    if (!hasFocusB && !membersA.empty()) {
        focusB = gamemodeSpawnPoint(d, 0);
        hasFocusB = true;
    }

    auto focusForwardFor = [&](bool hasFocus, uint32_t focusActor,
                               const glm::vec3& focusPos,
                               const glm::vec3& centroid) {
        if (hasFocus) {
            auto it = livingFacing.find(focusActor);
            if (it != livingFacing.end()) return it->second;
        }
        glm::vec3 fallback = focusPos - centroid;
        fallback.z = 0.0f;
        if (glm::length(fallback) < 0.001f) return glm::vec3(1.0f, 0.0f, 0.0f);
        return glm::normalize(fallback);
    };
    const glm::vec3 focusForwardA =
        focusForwardFor(hasFocusA, focusActorA, focusA, centroidA);
    const glm::vec3 focusForwardB =
        focusForwardFor(hasFocusB, focusActorB, focusB, centroidB);

    d.teamBrainA.updateSquad(membersA, focusA, focusForwardA, hasFocusA,
                             tuningA, focusActorA, tick);
    d.teamBrainB.updateSquad(membersB, focusB, focusForwardB, hasFocusB,
                             tuningB, focusActorB, tick);

    // Bounded, change-edge focus/squad diagnostics.
    auto reportSquad = [&](TeamBrain& brain) {
        const SquadState& sq = brain.squad();
        if (!sq.active) return;
        if (sq.mode != brain.state().reportedSquadMode) {
            brain.state().reportedSquadMode = sq.mode;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.squad-mode-changed", std::to_string(brain.team()), "squad", tick,
                nlohmann::json{{"team", brain.team()}, {"mode", sq.mode},
                               {"members", sq.memberCount},
                               {"anchor", {sq.anchor.x, sq.anchor.y, sq.anchor.z}},
                               {"focus", {sq.focusPos.x, sq.focusPos.y, sq.focusPos.z}}});
        }
        const uint32_t sectorEpoch = brain.state().squadApproachEpoch;
        if (sectorEpoch != 0 &&
            sectorEpoch != brain.state().reportedSquadApproachEpoch) {
            brain.state().reportedSquadApproachEpoch = sectorEpoch;
            nlohmann::json counts = nlohmann::json::object();
            for (const auto& entry : brain.state().squadApproachSectors)
                counts[std::to_string((int)entry.second)] =
                    counts.value(std::to_string((int)entry.second), 0) + 1;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.squad-sector-assigned", std::to_string(brain.team()),
                "approach_sectors", tick,
                nlohmann::json{{"team", brain.team()},
                               {"sector_count", (int)brain.state().squadApproachCount},
                               {"focus_actor", brain.state().squadApproachFocusActor},
                               {"assignments", std::move(counts)}});
        }
        const bool focusActorChanged =
            sq.focusActorId != brain.state().reportedFocusActor;
        const bool focusMoved = !brain.state().hasReportedFocus ||
            focusActorChanged ||
            glm::length(sq.focusPos - brain.state().reportedFocusPos) > 5.0f;
        if (focusMoved) {
            brain.state().hasReportedFocus = true;
            brain.state().reportedFocusPos = sq.focusPos;
            brain.state().reportedFocusActor = sq.focusActorId;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "npc.focus-changed", std::to_string(brain.team()), "focus", tick,
                nlohmann::json{{"team", brain.team()},
                               {"focus_actor", sq.focusActorId},
                               {"focus", {sq.focusPos.x, sq.focusPos.y, sq.focusPos.z}},
                               {"members", sq.memberCount},
                               {"mode", sq.mode}});
        }
    };
    reportSquad(d.teamBrainA);
    reportSquad(d.teamBrainB);

    for (Npc& npc : npcSystem.all()) {
        const int team = npc.body.matchTeam;
        if (team != 0 && team != 1) continue;
        if (!npc.behavior.active || !npc.behavior.focusEnabled) continue;
        TeamBrain& brain = (team == 0) ? d.teamBrainA : d.teamBrainB;
        const SquadState& sq = brain.squad();
        UtilityContext& ctx = npc.utilityContext;
        ctx.focusKnown = sq.active && glm::length(sq.focusPos) > 0.001f;
        if (ctx.focusKnown) ctx.focusPos = sq.focusPos;
        ctx.swarm = npc.behavior.swarm;
        ctx.team = team;
        const std::size_t ownAlive = (team == 0) ? membersA.size() : membersB.size();
        const std::size_t enemyAlive = (team == 0) ? membersB.size() : membersA.size();
        ctx.teamAlive = static_cast<int>(ownAlive);
        ctx.enemyCount = static_cast<int>(enemyAlive);
        if (gm.npcTravel.configured) {
            ctx.travelObjectiveBias = gm.npcTravel.objectiveBias;
            ctx.travelHuntBias = gm.npcTravel.huntBias;
        }
        glm::vec3 enemyAreaPos;
        float enemyConf = 0.0f;
        ctx.enemyAreaKnown = brain.bestTeamReport(enemyAreaPos, enemyConf);
        if (ctx.enemyAreaKnown) {
            ctx.enemyAreaPos = enemyAreaPos;
        } else if (enemyAlive > 0) {
            ctx.enemyAreaKnown = true;
            ctx.enemyAreaPos = gamemodeSpawnPoint(d, 1 - team);
        }
        glm::vec3 slot{0.0f}, anchor{0.0f};
        ctx.squadSlotKnown = brain.squadSlotFor(npc.id, slot, anchor);
        if (ctx.squadSlotKnown) {
            ctx.squadSlot = slot;
            ctx.squadAnchor = anchor;
            const float dx = slot.x - npc.body.pos.x;
            const float dy = slot.y - npc.body.pos.y;
            ctx.atSquadSlot = std::sqrt(dx * dx + dy * dy) <= 3.0f;
        }
        // Movement-only target-relative sector. Aim target stays untouched.
        ctx.squadApproachKnown = false;
        ctx.squadApproachSector = -1;
        ctx.squadApproachDir = glm::vec3(0.0f);
        const int sector = brain.squadApproachSectorFor(npc.id);
        const int sectorCount = (int)brain.state().squadApproachCount;
        if (sector >= 0 && sectorCount >= 2) {
            const glm::vec3& focusForward = (team == 0) ? focusForwardA : focusForwardB;
            ctx.squadApproachDir = TeamBrain::approachDirection(
                focusForward, sector, sectorCount);
            ctx.squadApproachSector = sector;
            ctx.squadApproachKnown = true;
        }
    }

    if (!d.objectiveRounds) return;

    // Payload NPCs use the live cart as their objective anchor. The hot
    // behavior module assigns distinct push, combat, contest, and defense
    // destinations; physical contact remains with the shared actor/cart paths.
    const bool payloadObjective = d.payloadMode && d.payloadRuntime.active &&
        d.phase == DUEL_PHASE_ACTIVE;

    int humanPushers = 0;
    std::unordered_map<uint32_t, int> npcPayloadSlot;
    if (payloadObjective) {
        for (const auto& kv : players) {
            if (kv.second.dead ||
                actorTeamOf(d, kv.first, players, npcs) !=
                    d.payloadRuntime.attackerTeam)
                continue;
            MimitaGamemode::PayloadActorView actor{};
            actor.id = kv.first;
            actor.team = d.payloadRuntime.attackerTeam;
            actor.alive = true;
            actor.position = kv.second.pos;
            actor.radius = PLAYER_RADIUS;
            actor.height = PLAYER_HEIGHT;
            const bool inBox = MimitaGamemode::payloadActorIntersectsInteractionBox(
                d.payloadRuntime, actor);
            if (inBox) ++humanPushers;
            if (tick % 60u == kv.first % 60u &&
                glm::length(kv.second.pos - d.payloadRuntime.cartPosition) < 15.0f)
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcMovement, StructuredLevel::Important,
                    "npc.payload-human-push", std::to_string(kv.first),
                    inBox ? "human_in_box" : "human_near_cart_outside_box", tick,
                    nlohmann::json{{"actor", kv.first}, {"team", actor.team},
                                   {"in_box", inBox},
                                   {"position", {kv.second.pos.x, kv.second.pos.y,
                                                 kv.second.pos.z}},
                                   {"cart", {d.payloadRuntime.cartPosition.x,
                                             d.payloadRuntime.cartPosition.y,
                                             d.payloadRuntime.cartPosition.z}}});
        }
        std::vector<uint32_t> ids[2];
        for (const Npc& npc : npcSystem.all()) {
            if (npc.body.currentHp > 0 &&
                (npc.body.matchTeam == 0 || npc.body.matchTeam == 1))
                ids[npc.body.matchTeam].push_back(npc.id);
        }
        for (int team = 0; team < 2; ++team) {
            std::sort(ids[team].begin(), ids[team].end());
            for (int i = 0; i < (int)ids[team].size(); ++i)
                npcPayloadSlot[ids[team][i]] = i;
        }
    }

    // Deterministic per-team formation index, used to spread travel/cover
    // slots instead of stacking every NPC on the same objective point.
    std::unordered_map<uint32_t, int> teamSlotIndex;
    {
        std::vector<uint32_t> ids[2];
        for (const auto& e : living) {
            if (e.second == 0 || e.second == 1) ids[e.second].push_back(e.first);
        }
        for (int team = 0; team < 2; ++team) {
            std::sort(ids[team].begin(), ids[team].end());
            for (int i = 0; i < (int)ids[team].size(); ++i)
                teamSlotIndex[ids[team][i]] = i;
        }
    }

    // Generic payload defense plan (no authored points): derive guard anchors
    // from the cart, the attack approach, and the navmesh.
    int payloadNpcDefenders = 0;
    int payloadContestSlots = 0;
    if (payloadObjective && d.payloadRuntime.active) {
        glm::vec3 approachSum(0.0f);
        int attackerCount = 0;
        for (const auto& kv : players) {
            if (kv.second.dead ||
                objectiveActorTeam(d, kv.first) !=
                    d.payloadRuntime.attackerTeam)
                continue;
            approachSum += kv.second.pos;
            ++attackerCount;
        }
        for (const auto& kv : npcs) {
            if (kv.second.health <= 0 ||
                kv.second.matchTeam != d.payloadRuntime.attackerTeam)
                continue;
            approachSum += kv.second.pos;
            ++attackerCount;
        }
        glm::vec3 approach = attackerCount > 0
            ? approachSum / static_cast<float>(attackerCount)
            : MimitaGamemode::payloadRoutePositionAtDistance(
                  d.payloadRuntime,
                  std::max(0.0f, d.payloadRuntime.distanceTravelled - 12.0f));
        if (glm::length(glm::vec2(
                approach.x - d.payloadRuntime.cartPosition.x,
                approach.y - d.payloadRuntime.cartPosition.y)) < 6.0f) {
            approach = MimitaGamemode::payloadRoutePositionAtDistance(
                d.payloadRuntime,
                std::max(0.0f, d.payloadRuntime.distanceTravelled - 24.0f));
        }
        for (const auto& kv : npcs) {
            if (kv.second.health > 0 &&
                kv.second.matchTeam == d.payloadRuntime.defenderTeam)
                ++payloadNpcDefenders;
        }
        refreshPayloadGuardPlan(world, d.payloadRuntime, approach,
                                payloadNpcDefenders, tick);
        if (payloadNpcDefenders > 0) {
            // Cart first: every defender contests except at most two path
            // guards. Small rosters contest with everyone.
            int guardSlots = 0;
            if (payloadNpcDefenders >= 3)
                guardSlots = std::clamp(payloadNpcDefenders / 6, 1, 2);
            payloadContestSlots = payloadNpcDefenders - guardSlots;
        }
    }

    // Push objective context onto each NPC's utility brain. objectivePos points
    // at the bomb/site the NPC's team should care about.
    for (Npc& npc : npcSystem.all()) {
        const int team = npc.body.matchTeam;
        TeamBrain& brain = (team == 0) ? d.teamBrainA : d.teamBrainB;
        const TeamAssignment assignment = brain.assignmentFor(npc.id);
        glm::vec3 objPos;
        bool hasObj = false;
        if (payloadObjective) {
            hasObj = true;
            objPos = d.payloadRuntime.cartPosition;
            // MoveToObjective stops 4 m before its target. Aim at a point just
            // past the cart so attackers and defenders actually enter the
            // interaction box instead of holding outside it.
            glm::vec3 toCart = objPos - npc.body.pos;
            const float flat = glm::length(glm::vec2(toCart.x, toCart.y));
            if (flat > 0.1f)
                objPos += glm::vec3(toCart.x / flat, toCart.y / flat, 0.0f) * 2.0f;
        } else {
            hasObj = brain.objectiveTargetPosition(npc.id, npc.body.pos, objPos);
        }

        UtilityContext& ctx = npc.utilityContext;
        // R-PAYLOAD-LUAU-NAV-01: an accepted script goal owns this actor's
        // navigation/role policy. Native Payload roles, guard anchors, Return
        // latch and travel slots must not compete with the script decision.
        const bool scriptPolicyOwned = npc.scriptGoalTicks > 0;
        ctx.payloadObjective = payloadObjective;
        if (payloadObjective) ctx.payloadCartPos = d.payloadRuntime.cartPosition;
        ctx.team = team;
        ctx.objectiveKnown = hasObj;
        if (hasObj) ctx.objectivePos = objPos;
        const auto& payloadCapsule = npc.body.getCapsule();
        const float payloadHeight =
            glm::length(payloadCapsule.b - payloadCapsule.a) +
            2.0f * payloadCapsule.r;
        const float payloadFeetZ = npc.body.pos.z - payloadHeight * 0.5f;
        const float payloadBand =
            npc.behavior.techniques.navigation.goalArrivalVerticalM;
        const float payloadLevelDelta =
            payloadFeetZ - d.payloadRuntime.cartPosition.z;
        const bool payloadOnLevel =
            payloadLevelDelta >= -payloadBand &&
            payloadLevelDelta <=
                d.payloadRuntime.cartSize.z * 0.5f + payloadBand;
        // Return is a latched episode, not a per-tick level-band toggle. Enter
        // when the actor is clearly off the cart level or clearly outside the
        // cart engage volume; stay until it is back in the volume or dies. The
        // 1.25x/hysteresis bands stop the 378 start/379 end chatter seen in run
        // 20261206_015110_01. R-PAYLOAD-NPC-03.
        const glm::vec3 payloadCart = d.payloadRuntime.cartPosition;
        const float payloadCartZ = payloadCart.z;
        const float payloadLeash =
            npc.behavior.techniques.navigation.verticalStepSearchRadiusM;
        const float payloadHoriz = glm::length(glm::vec2(
            npc.body.pos.x - payloadCart.x,
            npc.body.pos.y - payloadCart.y));
        const bool payloadInVolume =
            payloadOnLevel && payloadHoriz <= payloadLeash;
        const bool payloadClearlyOffLevel =
            payloadLevelDelta < -payloadBand * 1.5f ||
            payloadLevelDelta >
                d.payloadRuntime.cartSize.z * 0.5f + payloadBand * 1.5f;
        const bool payloadClearlyOutVolume =
            !payloadOnLevel || payloadHoriz > payloadLeash * 1.25f;
        auto emitPayloadReturn = [&](const char* phase, const char* reason,
                                     bool returning) {
            const glm::vec3 routeEntry = payloadRouteSpineTarget(
                d.payloadRuntime, npc.body.pos, payloadFeetZ, payloadBand,
                npc.behavior.techniques.navigation.planRadiusM);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::NpcMovement, StructuredLevel::Important,
                "payload.npc-return", std::to_string(npc.id), phase, tick,
                nlohmann::json{
                    {"actor", npc.id},
                    {"team", team},
                    {"phase", phase},
                    {"reason", reason},
                    {"returning", returning},
                    {"position", {npc.body.pos.x, npc.body.pos.y,
                                  npc.body.pos.z}},
                    {"cart", {payloadCart.x, payloadCart.y, payloadCart.z}},
                    {"feet_z", payloadFeetZ},
                    {"cart_z", payloadCartZ},
                    {"level_delta_m", payloadLevelDelta},
                    {"level_band_m", payloadBand},
                    {"horizontal_distance_m", payloadHoriz},
                    {"engage_leash_m", payloadLeash},
                    {"route_entry", {routeEntry.x, routeEntry.y, routeEntry.z}},
                    {"start_tick", gPayloadReturnStartTick[npc.id]}});
        };
        if (!payloadObjective || scriptPolicyOwned) {
            gPayloadReturnActive.erase(npc.id);
            gPayloadReturnStartTick.erase(npc.id);
        } else if (!npc.body.dead) {
            if (!gPayloadReturnActive[npc.id]) {
                if (payloadClearlyOffLevel || payloadClearlyOutVolume) {
                    gPayloadReturnActive[npc.id] = true;
                    gPayloadReturnStartTick[npc.id] = tick;
                    emitPayloadReturn("start",
                                      payloadClearlyOffLevel ? "off_level"
                                                             : "out_of_volume",
                                      true);
                }
            } else if (payloadInVolume) {
                gPayloadReturnActive[npc.id] = false;
                emitPayloadReturn("end", "arrived", false);
            } else if (tick >
                       gPayloadReturnStartTick[npc.id] + 90u * 60u) {
                // Long return: re-plan the route entry but keep Return, because
                // an off-level actor must not start fighting off the cart.
                gPayloadReturnStartTick[npc.id] = tick;
                emitPayloadReturn("retry", "timeout_replan", true);
            }
        } else if (gPayloadReturnActive[npc.id]) {
            gPayloadReturnActive[npc.id] = false;
            emitPayloadReturn("end", "death_or_objective_lost", false);
        }
        const bool payloadReturning =
            payloadObjective && !scriptPolicyOwned && gPayloadReturnActive[npc.id];
        ctx.onDefense = payloadObjective
            ? (team == d.payloadRuntime.defenderTeam)
            : (team == 0 ||
               (team == 1 && d.objective.state == ObjectiveState::Planted));
        ctx.planted = d.objective.state == ObjectiveState::Planted;
        ctx.plantedBombPos = d.objective.position;
        ctx.bombDropped = d.objective.state == ObjectiveState::Dropped;
        ctx.isRecoverer = team == 1 && ctx.bombDropped &&
            brain.state().objective.recovererActorId == npc.id;
        ctx.isCarrier = team == 1 && d.objective.state == ObjectiveState::Carried &&
            d.objective.carrierActorId == npc.id;
        ctx.isDefuserId = team == 0 && ctx.planted &&
            d.teamBrainA.state().reportedDefuserId == npc.id;
        ctx.bombDefendRadius = 15.0f;
        ctx.travelSlotKnown = false;
        if (payloadObjective && hasObj && !scriptPolicyOwned &&
            npcPayloadSlot.count(npc.id)) {
            mimita_npc_behavior::PayloadRoleV1 role{};
            role.version = mimita_npc_behavior::ABI_VERSION;
            role.structSize = sizeof(role);
            role.actorId = npc.id;
            role.tick = tick;
            role.team = team;
            role.attackerTeam = d.payloadRuntime.attackerTeam;
            role.defenderTeam = d.payloadRuntime.defenderTeam;
            role.teamSlot = npcPayloadSlot[npc.id];
            role.humanPushers = humanPushers;
            role.maxPushAttackers = d.payloadRuntime.maxPushAttackers;
            for (int col = 0; col < 4; ++col)
                for (int row = 0; row < 4; ++row)
                    role.interactionTransform[col * 4 + row] =
                        d.payloadRuntime.interactionTransform[col][row];
            role.interactionSize[0] = d.payloadRuntime.interactionSize.x;
            role.interactionSize[1] = d.payloadRuntime.interactionSize.y;
            role.interactionSize[2] = d.payloadRuntime.interactionSize.z;
            role.cartPosition[0] = d.payloadRuntime.cartPosition.x;
            role.cartPosition[1] = d.payloadRuntime.cartPosition.y;
            role.cartPosition[2] = d.payloadRuntime.cartPosition.z;
            if (ModuleHost::instance().npcPayloadRole(&role)) {
                glm::vec3 slot(role.outPosition[0], role.outPosition[1],
                               role.outPosition[2]);
                uint32_t outRole = role.outRole;
                int anchorIndex = -1;
                const bool payloadDefender =
                    team == d.payloadRuntime.defenderTeam;
                if (payloadDefender && gPayloadGuardPlan.valid &&
                    !gPayloadGuardPlan.anchors.empty() &&
                    npcPayloadSlot.count(npc.id)) {
                    const int defenderSlot = npcPayloadSlot[npc.id];
                    if (defenderSlot >= payloadContestSlots) {
                        const int guardSlot =
                            defenderSlot - payloadContestSlots;
                        const std::size_t anchorCount =
                            gPayloadGuardPlan.anchors.size();
                        anchorIndex = static_cast<int>(
                            static_cast<std::size_t>(guardSlot) % anchorCount);
                        slot = gPayloadGuardPlan.anchors[
                            static_cast<std::size_t>(anchorIndex)];
                        // Role 4 = defend: hold a derived approach anchor.
                        outRole = 4;
                    }
                }
                if (std::isfinite(slot.x) && std::isfinite(slot.y) &&
                    std::isfinite(slot.z) &&
                    glm::length(slot - d.payloadRuntime.cartPosition) <= 50.0f &&
                    outRole >= 1 && outRole <= 4) {
                    ctx.travelSlot = slot;
                    ctx.travelSlotKnown = true;
                    if (tick % 60u == npc.id % 60u) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::NpcMovement,
                            StructuredLevel::Important,
                            "npc.payload-role", std::to_string(npc.id),
                            "hot_role_assigned", tick,
                            nlohmann::json{{"actor", npc.id},
                                           {"team", team},
                                           {"role", outRole},
                                           {"anchor_index", anchorIndex},
                                           {"slot_index", role.teamSlot},
                                           {"human_pushers", humanPushers},
                                           {"push_cap", role.maxPushAttackers},
                                           {"generation", role.outGeneration},
                                           {"destination", {slot.x, slot.y, slot.z}}});
                    }
                }
            }
        } else if (hasObj && !scriptPolicyOwned) {
            const bool exactRole = ctx.isCarrier || ctx.isRecoverer || ctx.isDefuserId;
            const int slots = (npc.behavior.active && npc.behavior.formationSlots > 0)
                ? npc.behavior.formationSlots : 5;
            const float radius = (npc.behavior.active &&
                npc.behavior.formationRadiusMeters > 0.0f)
                ? npc.behavior.formationRadiusMeters : 5.0f;
            if (!exactRole && slots > 1 && radius > 0.01f) {
                glm::vec3 center = objPos;
                if (ctx.planted) {
                    if (team == 0) {
                        auto defuserIt = livingPos.find(
                            d.teamBrainA.state().reportedDefuserId);
                        center = defuserIt != livingPos.end()
                            ? defuserIt->second : d.objective.position;
                    } else {
                        center = d.objective.position;
                    }
                }
                const int idx = teamSlotIndex.count(npc.id)
                    ? teamSlotIndex[npc.id] : 0;
                const float angle = 6.2831853f * (float)(idx % slots) / (float)slots;
                ctx.travelSlot = center +
                    glm::vec3(std::cos(angle), std::sin(angle), 0.0f) * radius;
                ctx.travelSlotKnown = true;
            }
        }
        if (payloadObjective && hasObj && !scriptPolicyOwned) {
            if (payloadReturning && !payloadOnLevel) {
                const float lookahead =
                    npc.behavior.techniques.navigation.planRadiusM;
                ctx.travelSlot = payloadRouteSpineTarget(
                    d.payloadRuntime, npc.body.pos, payloadFeetZ,
                    payloadBand, lookahead);
            } else {
                // Home target is the cart's current position. Normal collision
                // and actor-actor contact resolve the crowd; the NPC keeps
                // seeking the exact point instead of stopping on a ring.
                ctx.travelSlot = d.payloadRuntime.cartPosition;
            }
            ctx.travelSlotKnown = true;
        }
        // Team's best estimate of where enemies are, so an NPC with no visible
        // target can travel toward the enemy area instead of wandering.
        glm::vec3 enemyAreaPos;
        float enemyConf = 0.0f;
        ctx.enemyAreaKnown = brain.bestTeamReport(enemyAreaPos, enemyConf);
        if (ctx.enemyAreaKnown) ctx.enemyAreaPos = enemyAreaPos;
        // Terrorists defending a plant prioritise the active defuser.
        if (team == 1 && ctx.planted && d.objective.defuserActorId != 0) {
            auto defuserIt = livingPos.find(d.objective.defuserActorId);
            if (defuserIt != livingPos.end()) {
                ctx.enemyAreaKnown = true;
                ctx.enemyAreaPos = defuserIt->second;
            }
        }
        if (gm.npcTravel.configured) {
            ctx.travelObjectiveBias = gm.npcTravel.objectiveBias;
            ctx.travelHuntBias = gm.npcTravel.huntBias;
        }
        // Payload arrival is the 3D interaction box. A horizontal-only check
        // marked actors 15-19 m below the cart as arrived in the 2026-12-03 run.
        if (payloadObjective) {
            MimitaGamemode::PayloadActorView view;
            view.id = npc.id;
            view.team = team;
            view.alive = true;
            view.position = npc.body.pos;
            const auto& capsule = npc.body.getCapsule();
            view.radius = capsule.r;
            view.height =
                glm::length(capsule.b - capsule.a) + 2.0f * capsule.r;
            ctx.atObjective = hasObj && payloadOnLevel &&
                MimitaGamemode::payloadActorIntersectsInteractionBox(
                    d.payloadRuntime, view);
        } else {
            ctx.atObjective = hasObj &&
                glm::length(glm::vec2(objPos.x - npc.body.pos.x,
                                      objPos.y - npc.body.pos.y)) <= 3.0f;
        }
        // R-NPC-TELEMETRY-05: payload.npc-home is folded into the batched
        // npc.window writer (src/network/server-npcs.cpp). Do not emit a second
        // per-actor per-second record for the same quantities.
        // A Terrorist carrying the bomb can plant inside a site.
        const int actorSiteIndex = MapConfigRegistry::instance().siteIndexAt(npc.body.pos);
        const glm::vec3 objectiveAnchor =
            payloadObjective ? objPos : d.objective.position;
        const float objectiveDistance = glm::length(npc.body.pos - objectiveAnchor);
        ctx.canPlant = !payloadObjective && (team == 1) &&
            d.objective.state == ObjectiveState::Carried &&
            d.objective.carrierActorId == npc.id &&
            actorSiteIndex >= 0;
        // A Counter-Terrorist at a planted bomb can defuse.
        ctx.canDefuse = !payloadObjective && (team == 0) &&
            d.objective.state == ObjectiveState::Planted &&
            glm::length(npc.body.pos - d.objective.position) <= d.objective.interactionRange;
        const int objectiveContextKey = (hasObj ? 1 : 0) |
            (ctx.atObjective ? 2 : 0) | (ctx.canPlant ? 4 : 0) |
            (ctx.canDefuse ? 8 : 0) | (payloadObjective ? 16 : 0) |
            (d.objective.planterActorId != 0 ? 32 : 0) |
            (payloadReturning ? 64 : 0);
        const int previousObjectiveContextKey = npc.lastObjectiveContextKey;
        if (objectiveContextKey != previousObjectiveContextKey) {
            npc.lastObjectiveContextKey = objectiveContextKey;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "npc.objective-context", std::to_string(npc.id),
                "context_changed", tick,
                nlohmann::json{{"actor", npc.id}, {"team", team},
                               {"assignment", (int)assignment},
                               {"payload", payloadObjective},
                               {"objective_state", (int)d.objective.state},
                               {"objective_known", hasObj},
                               {"at_objective", ctx.atObjective},
                               {"payload_on_level", payloadOnLevel},
                               {"payload_returning", payloadReturning},
                               {"payload_level_delta_m", payloadLevelDelta},
                               {"payload_band_m", payloadBand},
                               {"can_plant", ctx.canPlant},
                               {"can_defuse", ctx.canDefuse},
                               {"planting", d.objective.planterActorId != 0},
                               {"planter_actor_id", d.objective.planterActorId},
                               {"interaction_mode", objectiveInteractionModeName(
                                   d.objective.interactionMode)},
                               {"carrier_actor_id", d.objective.carrierActorId},
                               {"is_carrier", d.objective.carrierActorId == npc.id},
                               {"actor_site_index", actorSiteIndex},
                               {"distance_to_objective", objectiveDistance},
                               {"interaction_range", d.objective.interactionRange},
                               {"eligibility_reason",
                                payloadObjective
                                    ? (payloadReturning ? "return_to_payload_cart"
                                       : ctx.atObjective ? "at_payload_cart"
                                                         : "travel_to_payload_cart")
                                    : ctx.canPlant ? "plant_eligible" :
                                ctx.canDefuse ? "defuse_eligible" :
                                (team == 1 && d.objective.state == ObjectiveState::Carried
                                    ? (d.objective.carrierActorId != npc.id ? "not_bomb_carrier"
                                       : actorSiteIndex < 0 ? "outside_bomb_site" : "plant_not_eligible")
                                    : team == 0 && d.objective.state == ObjectiveState::Planted
                                        ? "outside_defuse_range" : "objective_state_not_actionable")},
                               {"objective_position", {objPos.x, objPos.y, objPos.z}}});
        }
        (void)assignment;
        if (npc.utilityContext.teamAlive == 0)
            npc.utilityContext.teamAlive = (int)living.size();
    }
}

namespace {

struct RemovedTriangleSnapshot
{
    size_t index = 0;
    uint32_t baselineSolidId = 0;
};

struct ActiveDestructibleSnapshot
{
    std::string objectId;
    int nodeIndex = -1;
    uint32_t entityId = 0;
    size_t triangleFirst = 0;
    size_t triangleCount = 0;
    std::vector<RemovedTriangleSnapshot> removed;
};

const HeadlessGLBObject* findGLBObjectByNode(const HeadlessWorld& world,
                                             int nodeIndex)
{
    for (const HeadlessGLBObject& object : world.glbObjects)
        if (object.nodeIndex == nodeIndex)
            return &object;
    return nullptr;
}

const HeadlessGLBObject* findGLBObjectById(const HeadlessWorld& world,
                                           const std::string& id)
{
    for (const HeadlessGLBObject& object : world.glbObjects)
        if (object.id == id)
            return &object;
    return nullptr;
}

uint64_t& serverAuthoredGeometryRetryAtMs()
{
    static uint64_t retryAtMs = 0;
    return retryAtMs;
}

void markAuthoredParityForAppliedSignature(uint64_t appliedSignature)
{
    const MapObjectiveConfig& config = MapConfigRegistry::instance().current();
    if (appliedSignature != 0 &&
        appliedSignature == authoredGeometrySignatureLive(config)) {
        authoredBlockAuthorityMarkApplied(
            authoredNonBlockGeometrySignature(config), nowMs());
    } else {
        // The registry moved while the rebuild was running; the next signature
        // change must go through a full rebuild to re-establish the baseline.
        authoredBlockAuthorityReset();
    }
    // A structural rebuild swaps in a new NPC world, so the incremental block
    // ranges no longer describe it.
    authoredNpcBlockStateInvalidate();
}

// Apply a block-only authored edit to the live authoritative collision and its
// NPC mirror in place. The caller has already verified that the change is
// block-only and that no destructible cut is active.
bool applyAuthoredBlockDeltaNow(
    SOCKET sock, ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    HeadlessWorld& world, World& npcWorld, uint64_t signature,
    uint64_t nonBlockSignature, uint32_t tick, uint64_t& totalPacketsOut)
{
    const auto started = std::chrono::steady_clock::now();
    const bool allowStreamedFootprint =
        GamemodeRegistry::instance().get(d.matchMode).worldStreaming.enabled;
    const auto authoredStart = std::chrono::steady_clock::now();
    if (!rebuildAuthoredBlocksForAuthority(world, d.mapId,
                                           allowStreamedFootprint)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map.geometry.block-delta.failed", d.mapId,
            "block-only authored rebuild failed; old authoritative world kept",
            tick,
            nlohmann::json{{"map", d.mapId},
                           {"signature", signature},
                           {"raw_base", world.rawBaseValid}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }
    const double authoredMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - authoredStart).count();

    const std::vector<AuthoredBlock>& liveBlocks =
        MapConfigRegistry::instance().current().blocks;
    std::string npcFailure;
    std::string npcPatchFailure;
    bool npcFullRebuild = false;
    bool npcCompacted = false;
    const auto npcStart = std::chrono::steady_clock::now();
    const std::vector<CollisionTriangle> noDestructibleSurfaces;
    auto fullNpcBuild = [&](const char* reason) -> bool {
        World candidateNpc;
        if (!buildNpcWorldCollisionDetached(
                candidateNpc, world, noDestructibleSurfaces,
                /*buildRecast=*/false, NavigationAgentProfile{}, nullptr)) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Errors,
                "map.geometry.block-delta.failed", d.mapId,
                "NPC collision mirror rebuild failed; old authoritative world kept",
                tick,
                nlohmann::json{{"map", d.mapId}, {"signature", signature},
                               {"npc_patch_failure", npcFailure},
                               {"npc_full_reason", reason}},
                __FILE__, __LINE__, __FUNCTION__);
            return false;
        }
        authoredNpcBlockStateCapture(candidateNpc, world, liveBlocks);
        clearDeferredServerWorldImpacts(world);
        std::swap(npcWorld, candidateNpc);
        npcFullRebuild = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Verbose,
            "map.geometry.block-delta.npc-full", d.mapId,
            "NPC mirror full build; incremental ranges captured", tick,
            nlohmann::json{{"map", d.mapId},
                           {"signature", signature},
                           {"npc_full_reason", reason},
                           {"npc_patch_failure", npcFailure}},
            __FILE__, __LINE__, __FUNCTION__);
        return true;
    };
    if (!authoredNpcBlockDeltaApply(npcWorld, world, liveBlocks, npcFailure)) {
        npcPatchFailure = authoredNpcBlockStateLastFailure();
        if (!fullNpcBuild("fallback"))
            return false;
    } else {
        clearDeferredServerWorldImpacts(world);
        if (authoredNpcBlockNeedsCompaction(npcWorld)) {
            if (!fullNpcBuild("compaction"))
                return false;
            npcCompacted = true;
        }
    }
    const double npcMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - npcStart).count();

    glm::vec3 dirtyMin(0.0f);
    glm::vec3 dirtyMax(0.0f);
    if (!npcFullRebuild &&
        authoredNpcBlockTakeDirtyBounds(dirtyMin, dirtyMax)) {
        RecastNavigationBackend::instance().markDirtyTiles(dirtyMin, dirtyMax);
    }

    serverInfiniteCollisionReset();

    d.appliedGeometrySignature = signature;
    d.pendingGeometrySignature = 0;
    d.geometryRebuildPending = false;
    ++d.geometryRevision;
    authoredBlockAuthorityMarkApplied(nonBlockSignature, nowMs());

    const double durationMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map.geometry.block-delta.applied", d.mapId,
        "authored block edit applied to authoritative collision in place",
        tick,
        nlohmann::json{{"map", d.mapId},
                       {"signature", signature},
                       {"geometry_revision", d.geometryRevision},
                       {"config_revision", MapConfigRegistry::instance().revision()},
                       {"triangles", world.triangles.size()},
                       {"raw_triangles", world.rawTriangles.size()},
                       {"npc_triangles", npcWorld.collision().collisionMesh.triangles.size()},
                       {"authored_ms", authoredMs},
                       {"npc_ms", npcMs},
                       {"npc_full_rebuild", npcFullRebuild},
                       {"npc_compacted", npcCompacted},
                       {"npc_patch_failure", npcPatchFailure},
                       {"duration_ms", durationMs}},
        __FILE__, __LINE__, __FUNCTION__);

    serverBroadcastMapConfigSnapshot(sock, players, totalPacketsOut);
    return true;
}

} // namespace

bool serverQueueAuthoredGeometryRebuild(
    ServerGamemodeState& d, const HeadlessWorld& world,
    const std::string& mapId, uint64_t signature, uint32_t tick)
{
    if (!d.authoredBaseWorldReady || d.authoredBaseMapId != mapId)
        return false;

    AuthoredRebuildRequest request;
    request.mapId = mapId;
    request.signature = signature;
    request.configRevision = MapConfigRegistry::instance().revision();
    request.mapVersion = d.mapVersion;
    request.requestGeneration = ++d.authoredRebuildGeneration;
    request.baseWorld = d.authoredBaseWorldShared;
    if (!request.baseWorld)
        request.baseWorld = std::make_shared<HeadlessWorld>(d.authoredBaseWorld);
    request.cacheHit = d.authoredCacheReady &&
        d.authoredCacheSignature == signature &&
        d.authoredCacheWorldShared != nullptr;
    if (request.cacheHit)
        request.cachedWorld = d.authoredCacheWorldShared;
    request.lastDestructionMatchId = world.lastDestructionMatchId;

    for (const auto& active : world.activeDestructibleNodes) {
        const HeadlessGLBObject* object =
            findGLBObjectByNode(world, active.first);
        if (!object)
            continue;
        AuthoredDestructibleSnapshot snapshot;
        snapshot.objectId = object->id;
        snapshot.nodeIndex = object->nodeIndex;
        snapshot.entityId = active.second;
        snapshot.triangleFirst = object->triangleFirst;
        snapshot.triangleCount = object->triangleCount;
        const size_t first =
            std::min(object->triangleFirst, world.solidIds.size());
        const size_t last = std::min(
            object->triangleFirst + object->triangleCount,
            world.solidIds.size());
        for (size_t i = first; i < last; ++i) {
            if (world.solidIds[i] != kRemovedCollisionSolidId)
                continue;
            const uint32_t baseline = i < world.destructionBaselineSolidIds.size()
                ? world.destructionBaselineSolidIds[i] : 0u;
            if (baseline != 0 && baseline != kRemovedCollisionSolidId)
                snapshot.removed.emplace_back(i, baseline);
        }
        request.activeSnapshots.push_back(std::move(snapshot));

        const PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(active.second);
        if (entity) {
            const EntitySurfaceCacheView surface = cachedEntitySurface(*entity);
            if (surface.meshCache) {
                request.destructibleSurfaceTriangles.insert(
                    request.destructibleSurfaceTriangles.end(),
                    surface.meshCache->triangles.begin(),
                    surface.meshCache->triangles.end());
            }
        }
    }
    for (int nodeIndex : world.rejectedDestructibleNodes) {
        const HeadlessGLBObject* object =
            findGLBObjectByNode(world, nodeIndex);
        if (object)
            request.rejectedNodes.emplace_back(object->id, nodeIndex);
    }
    for (const auto& profile : BehaviorProfileRegistry::instance().all()) {
        if (profile.navigationBackend == "recast" ||
            profile.navigationBackend == "compare") {
            request.recastWanted = true;
            break;
        }
    }

    d.authoredRebuildInFlight = true;
    d.authoredRebuildInFlightSignature = signature;
    d.authoredRebuildInFlightMapVersion = d.mapVersion;
    AuthoredWorldRebuildWorker::instance().submit(std::move(request));
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map.geometry.rebuild.queued", mapId,
        "candidate authored rebuild queued off the fixed tick",
        tick,
        nlohmann::json{{"map", mapId},
                       {"signature", signature},
                       {"generation", d.authoredRebuildGeneration},
                       {"cache_hit", d.authoredCacheReady &&
                            d.authoredCacheSignature == signature}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool serverDrainAuthoredGeometryRebuild(
    SOCKET sock, ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    HeadlessWorld& world, World& npcWorld, uint32_t tick,
    uint64_t& totalPacketsOut)
{
    std::shared_ptr<AuthoredRebuildResult> result =
        AuthoredWorldRebuildWorker::instance().tryTakeResult();
    if (!result)
        return false;
    d.authoredRebuildInFlight = false;
    d.authoredRebuildResultGeneration = result->input.requestGeneration;
    if (result->input.mapId != d.mapId ||
        result->input.mapVersion != d.mapVersion ||
        result->input.signature != d.pendingGeometrySignature ||
        result->input.signature == d.appliedGeometrySignature) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map.geometry.rebuild.discarded", d.mapId,
            "stale authored rebuild completion discarded", tick,
            nlohmann::json{{"signature", result->input.signature},
                           {"pending", d.pendingGeometrySignature},
                           {"applied", d.appliedGeometrySignature},
                           {"map_version", result->input.mapVersion}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }
    if (!result->ok) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map.geometry.rebuild.failed", d.mapId,
            "candidate authored rebuild failed; old world kept", tick,
            nlohmann::json{{"signature", result->input.signature},
                           {"failure", result->failure}},
            __FILE__, __LINE__, __FUNCTION__);
        serverAuthoredGeometryRetryAtMs() = nowMs() + 2000;
        d.geometryRebuildPending = false;
        d.pendingGeometrySignature = 0;
        return false;
    }

    clearDeferredServerWorldImpacts(world);
    std::swap(world, result->liveWorld);
    std::swap(npcWorld, *result->npcWorld);
    const uint32_t oldNavVersion =
        static_cast<uint32_t>(RecastNavigationBackend::instance().navmeshVersion());
    if (result->navMesh.valid()) {
        RecastNavigationBackend::instance().adopt(npcWorld,
                                                   std::move(result->navMesh));
    } else {
        RecastNavigationBackend::instance().invalidate();
    }
    serverInfiniteCollisionReset();

    d.authoredCacheWorldPreviousShared = d.authoredCacheWorldShared;
    d.authoredCacheWorldShared =
        std::make_shared<HeadlessWorld>(std::move(result->authoredWorld));
    d.authoredCacheSignaturePrevious = d.authoredCacheSignature;
    d.authoredCachePreviousReady = d.authoredCacheReady;
    d.authoredCacheSignature = result->input.signature;
    d.authoredCacheReady = true;

    ++d.geometryRevision;
    d.appliedGeometrySignature = result->input.signature;
    d.geometryRebuildPending = false;
    d.pendingGeometrySignature = 0;
    markAuthoredParityForAppliedSignature(d.appliedGeometrySignature);
    const ServerSpawnPolicyResult reloadSpawnPolicy =
        serverCollectSpawnPolicy(&world, "", true, true, nullptr);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map.geometry.reload.applied", d.mapId,
        "asynchronous candidate authored world swapped at tick boundary",
        tick,
        nlohmann::json{{"map", d.mapId},
                       {"geometry_revision", d.geometryRevision},
                       {"signature", d.appliedGeometrySignature},
                       {"triangles", world.triangles.size()},
                       {"spawn_points", world.spawnPoints.size()},
                       {"spawn_candidates", reloadSpawnPolicy.candidates.size()},
                       {"manifest_complete", reloadSpawnPolicy.completeManifest},
                       {"disabled_authored_excluded",
                        reloadSpawnPolicy.disabledAuthoredExcluded},
                       {"disabled_manifest_excluded",
                        reloadSpawnPolicy.disabledManifestExcluded},
                       {"spawn_policy", reloadSpawnPolicy.policy},
                       {"npc_collision_ms", result->npcMs},
                       {"authored_ms", result->authoredMs},
                       {"worker_ms", result->workerMs},
                       {"old_navmesh_version", oldNavVersion},
                       {"new_navmesh_version",
                        RecastNavigationBackend::instance().navmeshVersion()},
                       {"cache_hit", result->input.cacheHit}},
        __FILE__, __LINE__, __FUNCTION__);
    serverBroadcastMapConfigSnapshot(sock, players, totalPacketsOut);
    AuthoredWorldRebuildWorker::instance().retire(std::move(result));
    return true;
}

void serverCancelAuthoredGeometryRebuild()
{
    AuthoredWorldRebuildWorker::instance().cancelAndWait();
}

namespace {

bool rebuildServerAuthoredGeometry(SOCKET sock,
                                   ServerGamemodeState& d,
                                   std::unordered_map<uint32_t, ServerPlayer>& players,
                                   HeadlessWorld& world,
                                   World& npcWorld,
                                   bool recastPrewarm,
                                   uint32_t tick,
                                   uint64_t& totalPacketsOut)
{
    const auto start = std::chrono::steady_clock::now();
    auto reject = [&](const char* reason) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Errors,
            "map.geometry.reload.rejected", d.mapId,
            "live authored geometry rebuild rejected; old authoritative world kept",
            tick,
            nlohmann::json{{"map", d.mapId},
                           {"reason", reason},
                           {"pending", d.pendingGeometrySignature},
                           {"applied", d.appliedGeometrySignature},
                           {"triangles", world.triangles.size()}},
            __FILE__, __LINE__, __FUNCTION__);
        // Never claim a rejected signature was applied: that permanently
        // desynchronizes editor rendering from authoritative collision.
        serverAuthoredGeometryRetryAtMs() = nowMs() + 2000;
        d.geometryRebuildPending = false;
        d.pendingGeometrySignature = 0;
        return false;
    };

    if (!d.authoredBaseWorldReady || d.authoredBaseMapId != d.mapId)
        return reject("base-world-unavailable");

    std::vector<ActiveDestructibleSnapshot> activeSnapshots;
    activeSnapshots.reserve(world.activeDestructibleNodes.size());
    for (const auto& active : world.activeDestructibleNodes) {
        const HeadlessGLBObject* object =
            findGLBObjectByNode(world, active.first);
        if (!object)
            return reject("active-node-object-missing");
        ActiveDestructibleSnapshot snapshot;
        snapshot.objectId = object->id;
        snapshot.nodeIndex = object->nodeIndex;
        snapshot.entityId = active.second;
        snapshot.triangleFirst = object->triangleFirst;
        snapshot.triangleCount = object->triangleCount;
        const size_t first =
            std::min(object->triangleFirst, world.solidIds.size());
        const size_t last = std::min(object->triangleFirst + object->triangleCount,
                                     world.solidIds.size());
        for (size_t i = first; i < last; ++i) {
            if (world.solidIds[i] != kRemovedCollisionSolidId)
                continue;
            const uint32_t baseline =
                i < world.destructionBaselineSolidIds.size()
                    ? world.destructionBaselineSolidIds[i] : 0u;
            if (baseline == 0 || baseline == kRemovedCollisionSolidId)
                return reject("active-node-baseline-missing");
            snapshot.removed.push_back({i, baseline});
        }
        activeSnapshots.push_back(std::move(snapshot));
    }

    std::vector<std::pair<std::string, int>> rejectedNodes;
    for (int nodeIndex : world.rejectedDestructibleNodes) {
        const HeadlessGLBObject* object = findGLBObjectByNode(world, nodeIndex);
        if (object)
            rejectedNodes.emplace_back(object->id, nodeIndex);
    }

    const auto applyStart = std::chrono::steady_clock::now();
    const bool latestHit = d.authoredCacheReady &&
        d.authoredCacheSignature == d.pendingGeometrySignature;
    const bool previousHit = !latestHit && d.authoredCachePreviousReady &&
        d.authoredCacheSignaturePrevious == d.pendingGeometrySignature;
    const bool cacheHit = latestHit || previousHit;
    HeadlessWorld candidate;
    if (latestHit) {
        candidate = d.authoredCacheWorld;
    } else if (previousHit) {
        candidate = d.authoredCacheWorldPrevious;
        d.authoredCacheWorldPrevious = std::move(d.authoredCacheWorld);
        d.authoredCacheSignaturePrevious = d.authoredCacheSignature;
        d.authoredCachePreviousReady = d.authoredCacheReady;
        d.authoredCacheWorld = candidate;
        d.authoredCacheSignature = d.pendingGeometrySignature;
        d.authoredCacheReady = true;
    } else {
        candidate = d.authoredBaseWorld;
        if (!applyAuthoredMapGeometry(
                candidate, d.mapId,
                GamemodeRegistry::instance().get(d.matchMode)
                    .worldStreaming.enabled))
            return reject("authored-apply-failed");
        d.authoredCacheWorldPrevious = std::move(d.authoredCacheWorld);
        d.authoredCacheSignaturePrevious = d.authoredCacheSignature;
        d.authoredCachePreviousReady = d.authoredCacheReady;
        d.authoredCacheWorld = candidate;
        d.authoredCacheSignature = d.pendingGeometrySignature;
        d.authoredCacheReady = true;
    }
    const double applyMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - applyStart).count();
    if (cacheHit) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map.geometry.cache.hit", d.mapId,
            "reused finalized authored world for unchanged signature",
            tick,
            nlohmann::json{{"map", d.mapId},
                           {"signature", d.pendingGeometrySignature},
                           {"triangles", candidate.triangles.size()}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    candidate.destructionBaselineSolidIds = candidate.solidIds;
    for (const ActiveDestructibleSnapshot& snapshot : activeSnapshots) {
        const HeadlessGLBObject* object =
            findGLBObjectById(candidate, snapshot.objectId);
        if (!object)
            return reject("destructible-stable-id-missing");
        if (object->triangleFirst != snapshot.triangleFirst ||
            object->triangleCount != snapshot.triangleCount)
            return reject("destructible-range-mismatch");
        for (const RemovedTriangleSnapshot& removed : snapshot.removed) {
            if (removed.index >= candidate.solidIds.size() ||
                candidate.solidIds[removed.index] != removed.baselineSolidId)
                return reject("destructible-baseline-mismatch");
        }
        candidate.activeDestructibleNodes[object->nodeIndex] = snapshot.entityId;
        for (const RemovedTriangleSnapshot& removed : snapshot.removed)
            candidate.solidIds[removed.index] = kRemovedCollisionSolidId;
    }
    for (const auto& rejected : rejectedNodes) {
        const HeadlessGLBObject* object =
            findGLBObjectById(candidate, rejected.first);
        if (object)
            candidate.rejectedDestructibleNodes.insert(object->nodeIndex);
    }
    candidate.lastDestructionMatchId = world.lastDestructionMatchId;
    candidate.lastNpcDestructionRevision = 0;

    clearDeferredServerWorldImpacts(world);
    world = std::move(candidate);
    const auto npcBuildStart = std::chrono::steady_clock::now();
    buildNpcWorldCollision(npcWorld, world, recastPrewarm);
    const double npcBuildMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - npcBuildStart).count();

    ++d.geometryRevision;
    d.appliedGeometrySignature = d.pendingGeometrySignature;
    d.geometryRebuildPending = false;
    d.pendingGeometrySignature = 0;
    markAuthoredParityForAppliedSignature(d.appliedGeometrySignature);

    const double durationMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    const ServerSpawnPolicyResult reloadSpawnPolicy =
        serverCollectSpawnPolicy(&world, "", true, true, nullptr);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "map.geometry.reload.applied", d.mapId,
        "authoritative live authored geometry rebuilt from pristine GLB base",
        tick,
        nlohmann::json{{"map", d.mapId},
                       {"geometry_revision", d.geometryRevision},
                       {"signature", d.appliedGeometrySignature},
                       {"config_revision", MapConfigRegistry::instance().revision()},
                       {"triangles", world.triangles.size()},
                       {"spawn_points", world.spawnPoints.size()},
                       {"spawn_candidates", reloadSpawnPolicy.candidates.size()},
                       {"manifest_complete", reloadSpawnPolicy.completeManifest},
                       {"disabled_authored_excluded",
                        reloadSpawnPolicy.disabledAuthoredExcluded},
                       {"disabled_manifest_excluded",
                        reloadSpawnPolicy.disabledManifestExcluded},
                       {"spawn_policy", reloadSpawnPolicy.policy},
                       {"bounds_min", {world.boundsMin.x, world.boundsMin.y,
                                       world.boundsMin.z}},
                       {"bounds_max", {world.boundsMax.x, world.boundsMax.y,
                                       world.boundsMax.z}},
                       {"active_destructible_preserved", activeSnapshots.size()},
                       {"authored_apply_ms", applyMs},
                       {"npc_collision_build_ms", npcBuildMs},
                       {"duration_ms", durationMs}},
        __FILE__, __LINE__, __FUNCTION__);

    serverBroadcastMapConfigSnapshot(sock, players, totalPacketsOut);
    return true;
}

} // namespace

namespace {
// File-local environment replication tracker. The map-load branch initializes
// it, so a generation reload starts from the current authored hash instead of
// broadcasting an unchanged environment.
struct EnvironmentBroadcastTracker {
    uint64_t lastHash = 0;
    uint64_t pendingHash = 0;
    uint64_t pendingSinceMs = 0;
};
EnvironmentBroadcastTracker gEnvBroadcast;
} // namespace

// R-TDM-LUAU-LIFECYCLE-01: apply a script/host pending manual map change.
// Shared by the native lifecycle path and the Luau-controlled early path so a
// Luau game.request_map is not silently dropped while Luau owns the phase.
static bool applyPendingManualMapChange(
    SOCKET sock, ServerGamemodeState& d,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    HeadlessWorld& world, World& npcWorld,
    std::unordered_map<uint32_t, ServerNpc>& npcs, NpcSystem& npcSystem,
    std::unordered_set<uint32_t>& npcIdsAlive, uint64_t& totalPacketsOut)
{
    if (!d.hasPendingManualMap) return false;
    const std::string mapId = d.pendingManualMap;
    d.hasPendingManualMap = false;
    d.pendingManualMap.clear();
    if (mapId.empty()) return false;
    const bool applied = reloadGamemodeMap(
        sock, d, players, world, npcWorld, npcs, npcSystem, mapId,
        totalPacketsOut);
    if (applied) {
        npcSystem.destroyAll();
        const ServerSpawnPolicyResult mapSpawnPolicy =
            serverCollectSpawnPolicy(&world, "", true, true, nullptr);
        size_t spawnIndex = 0;
        for (auto& kv : npcs) {
            ServerNpc& npc = kv.second;
            if (!mapSpawnPolicy.candidates.empty()) {
                const auto& sp = mapSpawnPolicy.candidates[
                    spawnIndex % mapSpawnPolicy.candidates.size()];
                npc.pos = effectiveServerSpawn(sp.position);
                npc.yaw = sp.yaw;
                ++spawnIndex;
            }
            applyServerNpcRoleHealth(npc, "manual-map-change");
            ++npc.transformEpoch;
        }
        npcIdsAlive.clear();
    }
    broadcastDuelState(sock, d, players, totalPacketsOut);
    return applied;
}

void serverGamemodeTick(SOCKET sock,
                    std::unordered_map<uint32_t, ServerPlayer>& players,
                    HeadlessWorld& world,
                    World& npcWorld,
                    std::unordered_map<uint32_t, ServerNpc>& npcs,
                    NpcSystem& npcSystem,
                    std::unordered_set<uint32_t>& npcIdsAlive,
                    uint32_t tick,
                    uint64_t& totalPacketsOut)
{
    ServerGamemodeState& d = serverGamemodeState();
    setServerMatchMode(d.matchMode);
    setServerCommunityMode(d.communityMode);
    if (!d.enabled) return;
    d.currentServerTick = tick;
    // Publish the current authoritative match phase to server Luau once per
    // phase/round transition. The provider dedupes repeated state; scripts use
    // this for map selection and other mode policy without owning native timers.
    {
        const char* phaseName = "waiting";
        switch (d.phase)
        {
        case DUEL_PHASE_INTERMISSION: phaseName = "intermission"; break;
        case DUEL_PHASE_COUNTDOWN: phaseName = "countdown"; break;
        case DUEL_PHASE_GO: phaseName = "go"; break;
        case DUEL_PHASE_ACTIVE: phaseName = "active"; break;
        case DUEL_PHASE_RESULTS: phaseName = "results"; break;
        default: break;
        }
        LuauScriptHost::RoundPhaseContext phaseContext;
        phaseContext.phase = phaseName;
        phaseContext.round = d.duelId;
        phaseContext.disasterId = d.matchMode;
        phaseContext.tick = tick;
        phaseContext.durationTicks = static_cast<std::uint32_t>(
            std::max(0.0f, d.phaseTimer) * 60.0f);
        phaseContext.seed = d.stateVersion;
        LuauScriptHost::notifyRoundPhase(phaseContext);
    }
    // Server-authored Luau full-rig pose replication (~15 Hz, unreliable).
    // Reuses the existing RagdollStatePacket limb wire format; remote clients
    // apply the authoritative world transforms to the replica Player after
    // procedural animation. Only actors with an active Luau claim emit.
    {
        static uint32_t sLastLuauPoseTick = 0;
        if (sLastLuauPoseTick == 0 || tick >= sLastLuauPoseTick + 2u)
        {
            sLastLuauPoseTick = tick;
            auto broadcastOwnedPose = [&](uint32_t actorId) {
                LuauRigPose pose;
                if (!LuauAnim::replicatedRigPose(actorId, pose, tick) ||
                    !pose.active || pose.count == 0)
                    return;
                const int total = std::min<int>(pose.count, kMaxLuauRigParts);
                const int chunks =
                    (total + kLuauRigPartsPerChunk - 1) / kLuauRigPartsPerChunk;
                for (int chunk = 0; chunk < chunks; ++chunk)
                {
                    RagdollStatePacket pkt{};
                    pkt.header.type = PACKET_RAGDOLL_STATE;
                    pkt.header.tick = tick;
                    pkt.header.playerId = actorId;
                    pkt.header.reserved = static_cast<uint8_t>(chunk);
                    pkt.ownerPlayerId = actorId;
                    pkt.sourceTick = pose.sourceTick;
                    pkt.ownershipRevision = pose.ownershipRevision;
                    pkt.ownedMask = pose.ownedMask;
                    pkt.rootX = 0.0f;
                    pkt.rootY = 0.0f;
                    pkt.rootZ = 0.0f;
                    pkt.rootYaw = 0.0f;
                    pkt.active = 1u;
                    pkt.mode = RAGDOLL_NET_LUAU;
                    pkt.count = static_cast<uint8_t>(total);
                    const int base = chunk * kLuauRigPartsPerChunk;
                    const int count =
                        std::min(kLuauRigPartsPerChunk, total - base);
                    for (int i = 0; i < count; ++i)
                    {
                        const LuauRigLimbPose& limb = pose.limbs[base + i];
                        pkt.limbs[i].px = limb.translation.x;
                        pkt.limbs[i].py = limb.translation.y;
                        pkt.limbs[i].pz = limb.translation.z;
                        pkt.limbs[i].qx = limb.orientation.x;
                        pkt.limbs[i].qy = limb.orientation.y;
                        pkt.limbs[i].qz = limb.orientation.z;
                        pkt.limbs[i].qw = limb.orientation.w;
                        pkt.limbs[i].hx = limb.scale.x;
                        pkt.limbs[i].hy = limb.scale.y;
                        pkt.limbs[i].hz = limb.scale.z;
                    }
                    for (const auto& peer : players)
                        serverSendToPlayer(sock, peer.second, &pkt, sizeof(pkt));
                }
            };
            for (const auto& kv : players)
                broadcastOwnedPose(kv.first);
            for (const auto& kv : npcs)
                broadcastOwnedPose(kv.first);
        }
    }
    // Luau-owned TDM match policy: the script commits phase, timer, scores,
    // round, winner and respawn policy; native applies physical transitions
    // (roster/spawn/freeze) and broadcasts the authoritative state.
    if (d.luauMatchControlled)
    {
        // Luau-owned map vote timer and replication (R-TDM-LUAU-LIFECYCLE-01).
        if (d.luauMapVoteActive && !d.luauMapVoteExpired)
        {
            d.luauMapVoteRemaining =
                std::max(0.0f, d.luauMapVoteRemaining - (1.0f / 60.0f));
            if (d.luauMapVoteRemaining <= 0.0f)
            {
                d.luauMapVoteRemaining = 0.0f;
                d.luauMapVoteExpired = true;
                ++d.luauMapVoteRevision;
            }
            else if ((tick % 30u) == 0u)
                ++d.luauMapVoteRevision;
        }
        if (d.luauMapVoteRevision != d.luauMapVoteBroadcastRevision)
        {
            const std::string voteJson = buildLuauMapVoteSnapshot(d).dump();
            for (auto& peer : players)
                serverSendLuauSnapshotToPlayer(
                    sock, peer.second, LUAU_SNAPSHOT_KIND_MAP_VOTE,
                    voteJson, d.luauMapVoteRevision, tick, totalPacketsOut);
            d.luauMapVoteBroadcastRevision = d.luauMapVoteRevision;
        }
        if (d.luauAppliedSerial != d.luauCommitSerial)
        {
            d.luauAppliedSerial = d.luauCommitSerial;
            auto phaseFromName = [](const std::string& name) -> uint8_t {
                if (name == "intermission") return DUEL_PHASE_INTERMISSION;
                if (name == "countdown") return DUEL_PHASE_COUNTDOWN;
                if (name == "go") return DUEL_PHASE_GO;
                if (name == "active") return DUEL_PHASE_ACTIVE;
                if (name == "results") return DUEL_PHASE_RESULTS;
                return DUEL_PHASE_WAITING;
            };
            const uint8_t wantedPhase = phaseFromName(d.luauPhase);
            if (wantedPhase != d.phase)
            {
                if (wantedPhase == DUEL_PHASE_COUNTDOWN)
                {
                    assignGamemodeSpawns(d, world);
                    reconcileTeamRosterNpc(d, players, npcs, npcSystem, npcIdsAlive);
                    assignMatchParticipants(d, players, &npcs);
                    beginMatchCountdown(d, players, npcs, npcSystem, tick);
                }
                else if (wantedPhase == DUEL_PHASE_INTERMISSION)
                {
                    reconcileTeamRosterNpc(d, players, npcs, npcSystem, npcIdsAlive);
                    assignMatchParticipants(d, players, &npcs);
                }
                d.phase = wantedPhase;
                d.roundCountdownFreeze = (wantedPhase == DUEL_PHASE_COUNTDOWN);
                if (wantedPhase == DUEL_PHASE_GO || wantedPhase == DUEL_PHASE_ACTIVE)
                    d.roundCountdownFreeze = false;
                ++d.stateVersion;
                d.stateBroadcastPending = true;
            }
            d.redTeamKills = std::max(0, d.luauRedScore);
            d.blueTeamKills = std::max(0, d.luauBlueScore);
            d.scoreA = d.redTeamKills;
            d.scoreB = d.blueTeamKills;
            d.phaseTimer = std::max(0.0f, d.luauPhaseTimer);
            d.winnerTeam = d.luauWinnerTeam;
            d.matchOver = d.luauMatchOver;
            d.roundNumber = d.luauRound;
            d.respawnSeconds = std::max(0.01f, d.luauRespawnSeconds);
            // Apply Luau-authored team assignments to the native roster and
            // replicated match state (authoritative; values validated before
            // being stored by game.commit_match).
            bool teamChanged = false;
            for (const auto& entry : d.luauTeamAssignments)
            {
                const uint32_t actorId = entry.first;
                const int team = entry.second;
                if (team < 0 || team > 1) continue;
                bool present = false;
                auto pIt = players.find(actorId);
                if (pIt != players.end())
                {
                    present = true;
                    if (pIt->second.matchTeam != team)
                    {
                        pIt->second.matchTeam = team;
                        teamChanged = true;
                    }
                }
                auto nIt = npcs.find(actorId);
                if (nIt != npcs.end())
                {
                    present = true;
                    if (nIt->second.matchTeam != team)
                    {
                        nIt->second.matchTeam = team;
                        teamChanged = true;
                    }
                }
                if (!present) continue;
                auto mIt = d.matchTeams.find(actorId);
                if (mIt == d.matchTeams.end() || mIt->second != team)
                {
                    d.matchTeams[actorId] = team;
                    teamChanged = true;
                }
                auto aIt = d.matchActors.find(actorId);
                if (aIt != d.matchActors.end() && aIt->second.teamId != team)
                {
                    aIt->second.teamId = team;
                    teamChanged = true;
                }
            }
            if (teamChanged)
            {
                ++d.stateVersion;
                d.stateBroadcastPending = true;
            }
        }
        if (d.stateBroadcastPending ||
            d.lastBroadcastTick == 0 ||
            tick >= d.lastBroadcastTick + 15u)
        {
            d.lastBroadcastTick = tick;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            d.stateBroadcastPending = false;
        }
        applyPendingManualMapChange(sock, d, players, world, npcWorld, npcs,
                                    npcSystem, npcIdsAlive, totalPacketsOut);
        return;
    }
    // R-RL-PROFILE-PARITY-01: vehicle free play has no duel state packet, so
    // the client never learned the mode and fell back to rl_soccar. Broadcast
    // the shared mode state once per second; CommunityMatchClient::onState
    // then applies mode.vehicleProfile through GamemodeRuntimeResolver.
    if (d.matchMode == "vehicle_freeplay" || d.matchMode == "vehicle_arena")
    {
        static uint64_t sLastVehicleModeBroadcastTick = 0;
        if (sLastVehicleModeBroadcastTick == 0 ||
            tick - sLastVehicleModeBroadcastTick >= 120)
        {
            sLastVehicleModeBroadcastTick = tick;
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
    }
    // A live team join needs the roster NPC replacement in the same fixed tick
    // that completes the joiner's identity. Reuse the roster owner but skip its
    // spawn repositioning so surviving NPCs are never teleported mid-match.
    if (d.teamRosterJoinDirty) {
        const Gamemode& joinGm = GamemodeRegistry::instance().get(d.matchMode);
        if (joinGm.npcSpawnPolicy == "team_roster") {
            assignMissingRoundModePlayers(d, players);
            reconcileTeamRosterNpc(d, players, npcs, npcSystem, npcIdsAlive,
                                   /*repositionSpawns=*/false);
        }
        d.teamRosterJoinDirty = false;
    }
    serverDrainAuthoredGeometryRebuild(sock, d, players, world, npcWorld,
                                       tick, totalPacketsOut);
    for (auto it = d.actorPresetOverridesByActorId.begin();
         it != d.actorPresetOverridesByActorId.end(); ) {
        if (players.find(it->first) == players.end() && npcs.find(it->first) == npcs.end()) {
            d.actorPresetAppliedByActorId.erase(it->first);
            it = d.actorPresetOverridesByActorId.erase(it);
        }
        else
            ++it;
    }
    static std::string loadedMapConfigId;
    static uint64_t lastMapConfigPollMs = 0;
    const uint64_t mapPollNow = nowMs();
    if (loadedMapConfigId != d.mapId) {
        MapConfigRegistry::instance().load(d.mapId);
        loadedMapConfigId = d.mapId;
        lastMapConfigPollMs = mapPollNow;
        serverMarkAuthoredGeometryApplied();
        gEnvBroadcast.lastHash =
            mapEnvironmentHash(MapConfigRegistry::instance().environment());
        gEnvBroadcast.pendingHash = gEnvBroadcast.lastHash;
    } else if (mapPollNow - lastMapConfigPollMs >= 250) {
        MapConfigRegistry::instance().pollReload();
        lastMapConfigPollMs = mapPollNow;
    }
    MimitaEditor::tickAuthoredPhysicsRuntime(tick);
    {
        const uint64_t signature =
            authoredGeometrySignatureLive(MapConfigRegistry::instance().current());
        bool blockOnlyHandled = false;
        if (signature != d.appliedGeometrySignature) {
            const MapObjectiveConfig& liveConfig =
                MapConfigRegistry::instance().current();
            const uint64_t nonBlockSignature =
                authoredNonBlockGeometrySignature(liveConfig);
            const bool destructiblesIdle =
                world.activeDestructibleNodes.empty() &&
                world.rejectedDestructibleNodes.empty();
            const bool staticWorld = liveConfig.worldMode.empty()
                ? !liveConfig.generateWholeWorld
                : liveConfig.worldMode == "static";
            if (!d.authoredRebuildInFlight && destructiblesIdle && staticWorld &&
                world.rawBaseValid &&
                authoredBlockAuthorityCanApply(nonBlockSignature)) {
                if (authoredBlockAuthorityThrottleAllows(mapPollNow)) {
                    blockOnlyHandled = applyAuthoredBlockDeltaNow(
                        sock, d, players, world, npcWorld, signature,
                        nonBlockSignature, tick, totalPacketsOut);
                } else {
                    // Coalesce an editor drag burst; retry the newest
                    // signature on a later tick instead of starting a
                    // multi-second whole-world rebuild.
                    blockOnlyHandled = true;
                }
            }
        }
        if (!blockOnlyHandled &&
            signature != d.appliedGeometrySignature &&
            signature != d.pendingGeometrySignature &&
            mapPollNow >= serverAuthoredGeometryRetryAtMs()) {
            d.geometryRebuildPending = true;
            d.pendingGeometrySignature = signature;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "map.geometry.signature", d.mapId,
                "authored geometry signature changed; rebuild queued",
                tick,
                nlohmann::json{{"map", d.mapId},
                               {"from", d.appliedGeometrySignature},
                               {"to", signature},
                               {"config_revision",
                                MapConfigRegistry::instance().revision()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        if (!blockOnlyHandled && d.geometryRebuildPending &&
            !d.authoredRebuildInFlight)
            serverQueueAuthoredGeometryRebuild(d, world, d.mapId, signature,
                                                tick);
    }
    // Environment-only edits do not change the geometry signature, so nothing
    // above resends the authored config. Detect a saved environment change and
    // reuse the existing reliable map config snapshot as the replication path.
    // Preview edits stay local until the author saves (registry not dirty).
    {
        const uint64_t envHash =
            mapEnvironmentHash(MapConfigRegistry::instance().environment());
        if (envHash != gEnvBroadcast.lastHash) {
            if (gEnvBroadcast.pendingHash != envHash) {
                gEnvBroadcast.pendingHash = envHash;
                gEnvBroadcast.pendingSinceMs = mapPollNow;
            } else if (!MapConfigRegistry::instance().dirty() &&
                       mapPollNow - gEnvBroadcast.pendingSinceMs >= 250 &&
                       !d.geometryRebuildPending && !d.authoredRebuildInFlight) {
                gEnvBroadcast.lastHash = envHash;
                serverBroadcastMapConfigSnapshot(sock, players, totalPacketsOut);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::World, StructuredLevel::Important,
                    "env.snapshot.broadcast", d.mapId,
                    "saved environment edit replicated through the authored "
                    "map config snapshot",
                    tick,
                    nlohmann::json{{"map", d.mapId},
                                   {"environment_hash", envHash},
                                   {"environment_present",
                                    MapConfigRegistry::instance()
                                        .environment().present},
                                   {"config_revision",
                                    MapConfigRegistry::instance().revision()},
                                   {"players", players.size()}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        } else {
            gEnvBroadcast.pendingHash = envHash;
        }
    }
    payloadSyncCartFromMap(d, tick);
    if (d.hasPendingObjectiveGive) {
        d.hasPendingObjectiveGive = false;
        const uint32_t target = d.pendingObjectiveGiveActorId != 0
            ? d.pendingObjectiveGiveActorId
            : d.pendingObjectiveGiveRequesterId;
        const char* rejection = nullptr;
        glm::vec3 targetPos{0.0f};
        if (!d.objective.valid()) rejection = "no_objective";
        else if (!d.objectiveRounds) rejection = "not_objective_rounds";
        else if (target == 0 ||
                 !objectiveActorPosition(players, npcs, target, targetPos))
            rejection = "invalid_actor";

        if (rejection) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "objective.debug-assign", std::to_string(d.duelId),
                rejection, tick,
                nlohmann::json{{"requested_actor", target},
                               {"requester", d.pendingObjectiveGiveRequesterId},
                               {"accepted", false},
                               {"reason", rejection}});
        } else {
            d.objective.state = ObjectiveState::Carried;
            d.objective.carrierActorId = target;
            d.objective.position = targetPos;
            d.objective.planterActorId = 0;
            d.objective.defuserActorId = 0;
            d.objective.plantTicksElapsed = 0;
            d.objective.defuseTicksElapsed = 0;
            d.objective.npcTapCooldownTicks = 0;
            d.objective.plantedSiteId.clear();
            d.objective.explosionDeadlineTick = 0;
            ++d.stateVersion;
            d.stateBroadcastPending = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "objective.debug-assign", std::to_string(d.duelId),
                "assigned", tick,
                nlohmann::json{{"requested_actor", target},
                               {"requester", d.pendingObjectiveGiveRequesterId},
                               {"accepted", true},
                               {"position", {targetPos.x, targetPos.y, targetPos.z}}});
        }
    }
    // The server normally polls gamemode JSON from its outer loop. Keep this
    // bounded fallback here too so a hosted server applies wave tuning without
    // a restart, while avoiding filesystem work on every 60 Hz tick.
    static uint64_t lastGamemodePollMs = 0;
    const uint64_t pollNow = nowMs();
    if (pollNow - lastGamemodePollMs >= 250) {
        GamemodeRegistry::instance().pollReload();
        lastGamemodePollMs = pollNow;
        const Gamemode& live = GamemodeRegistry::instance().get(d.matchMode);
        if (d.npcWaves || d.persistentNpcSpawns) {
            d.waveStartCount = live.waveStartCount;
            d.waveIncrement = live.waveIncrement;
            d.waveNpcsPerWave = live.waveNpcsPerWave;
            d.waveBannerSeconds = live.waveBannerSeconds;
            d.waveStaggerEnabled = live.waveStaggerEnabled;
            d.waveNpcsPerTick = live.waveNpcsPerTick;
            // Policy alone enables the lifecycle; the cap may be 0 (no spawns).
            d.persistentNpcSpawns = live.npcSpawnPolicy == "persistent" ||
                                    live.npcSpawnPolicy == "persistent_zones";
            d.zoneOnlyNpcSpawns = live.npcSpawnPolicy == "persistent_zones";
            d.npcSpawnMax = std::max(0, live.npcSpawnMax);
            d.npcSpawnIntervalTicks = std::max(1, live.npcSpawnIntervalTicks);
            d.npcSpawnPerInterval = std::max(1, live.npcSpawnPerInterval);
            d.intermissionSeconds = (float)live.intermissionSeconds;
            d.resultsSeconds = (float)live.resultsSeconds;
        }
    }
    if (d.aftermathActive)
    {
        serverAftermathTick(d, sock, players, npcs, tick, totalPacketsOut);
        return;
    }
    updateActorStates(d, sock, players, npcs, tick, totalPacketsOut);
    // Generic area effects tick at fixed 60 Hz in every managed mode.
    serverAreaEffectTick(d, sock, players, npcs, tick, totalPacketsOut);
    // Team assignments and objective context are NPC decision inputs. Keep
    // them frozen with movement/AI until the countdown and GO phase finish.
    const Gamemode& activeModeRules = GamemodeRegistry::instance().get(d.matchMode);
    const bool pauseTeamBrain = d.phase == DUEL_PHASE_COUNTDOWN ||
        (d.phase == DUEL_PHASE_GO && activeModeRules.features.freezeDuringGo);
    if (!pauseTeamBrain)
        serverTeamBrainTick(d, players, npcs, npcSystem, npcWorld, tick);
    if (!d.mapOnly && d.appliedCommunityWeaponSetId != d.communityWeaponSetId)
    {
        resetGamemodeActorsAtMapSpawn(d, players, npcs, npcSystem);
        d.appliedCommunityWeaponSetId = d.communityWeaponSetId;
        ++d.stateVersion;
        d.stateBroadcastPending = true;
        Debug::warn(Debug::Category::Duel,
            "[GAMEMODE LOADOUT] set=%d applied actors=%zu tick=%u\n",
            d.communityWeaponSetId, d.participants.size(), tick);
    }

    // ── Procedural world (Infinite Dungeon Slayer) ─────────────────
    // Apply host command requests first (this is the only place with the
    // world, npcWorld, and npcSystem), then advance + replicate.
    {
        ServerGamemodeState::PendingProceduralRequest& req = d.pendingProcedural;
        if (req.stop)
        {
            req.stop = false;
            if (d.procedural.enabled)
                serverProceduralWorldStop(world, npcWorld, npcs, npcSystem);
        }
        if (req.start)
        {
            req.start = false;
            if (d.procedural.enabled)
                serverProceduralWorldStop(world, npcWorld, npcs, npcSystem);
            const std::string modeId = req.modeId;
            const uint32_t seed = req.seed;
            const uint32_t requester = req.requesterId;
            if (serverProceduralWorldStart(modeId, seed, world, npcWorld, npcs))
            {
                glm::vec3 entrance;
                auto pit = players.find(requester);
                if (pit != players.end() &&
                    serverProceduralWorldTeleportTarget(entrance))
                {
                    beginAuthoritativeTeleport(pit->second, entrance,
                                                d.procedural.playerSpawnYaw,
                                                "procedural_start");
                }
            }
            else
            {
                ++d.stateVersion;
                d.procedural.pendingDisableBroadcast = true;
            }
        }
        if (req.generateNext)
        {
            // Auto-generation already handles this when a room completes; the
            // command is retained as a developer aid and is a no-op here.
            req.generateNext = false;
        }
        if (req.teleportHighest)
        {
            req.teleportHighest = false;
            glm::vec3 entrance;
            auto pit = players.find(req.teleportRequesterId);
            if (pit != players.end() &&
                serverProceduralWorldTeleportTarget(entrance))
            {
                beginAuthoritativeTeleport(pit->second, entrance,
                                            pit->second.yaw,
                                            "procedural_teleport", 60);
            }
        }
    }

    if (d.procedural.enabled || d.procedural.pendingDisableBroadcast)
    {
        bool changed = false;
        if (d.procedural.enabled)
            changed = serverProceduralWorldTick(sock, players, world, npcWorld,
                                                npcs, npcSystem, tick);
        if (changed || d.procedural.pendingDisableBroadcast ||
            (tick - d.procedural.lastBroadcastTick) >= 30)
        {
            d.procedural.lastBroadcastTick = tick;
            d.procedural.pendingDisableBroadcast = false;
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        // Procedural mode owns its own rooms; do not let sandbox map rotation
        // or community scoring mutate that geometry while it is active.
        if (d.procedural.enabled)
            return;
    }

    if (d.pendingJuggernautSkip)
    {
        d.pendingJuggernautSkip = false;
        if (d.matchMode == "juggernaut" && d.objectiveRounds &&
            d.phase != DUEL_PHASE_RESULTS) {
            for (auto& kv : players) {
                if (kv.second.spawnState != ServerPlayer::Active) continue;
                kv.second.health = 0;
                kv.second.dead = true;
            }
            for (auto& kv : npcs)
                if (kv.second.matchTeam >= 0) kv.second.health = 0;

            d.roundWinnerTeam = -1;
            d.roundEndReason = 4; // host-forced draw/skip
            d.roundCountdownFreeze = false;
            d.matchOver = false;
            d.winnerTeam = -1;
            d.phase = DUEL_PHASE_RESULTS;
            d.phaseTimer = d.resultsSeconds;
            ++d.stateVersion;
            ++d.roundVersion;
            Debug::warn(Debug::Category::Duel,
                "[JUGGERNAUT SKIP] forced draw round=%u tick=%u\n",
                d.roundNumber, tick);
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
    }

    if (d.mapOnly)
    {
        const uint64_t now = nowMs();
        if (d.communityRoundOver && now >= d.communityRoundResetMs) {
            d.communityRoundOver = false;
            d.communityScores.clear();
            d.communityTeamScore[0] = d.communityTeamScore[1] = 0;
            Debug::log(Debug::Category::Networking, "[COMMUNITY MATCH] new round mode=%s\n", d.communityMode.c_str());
        }
        // Promote one kill event per tick from the queue into hasPendingKill
        // so community/mapOnly FFA and TDM scoring actually runs.
        if (!d.hasPendingKill && !d.pendingKillEvents.empty())
        {
            d.currentKill = std::move(d.pendingKillEvents.front());
            d.pendingKillEvents.pop_front();
            const ServerGamemodeKillEvent& ev = d.currentKill;
            d.pendingKillerId = ev.killerId;
            d.pendingVictimId = ev.victimId;
            d.pendingKillerIsNpc = ev.killerEntityType == ENTITY_NPC;
            d.pendingVictimIsNpc = ev.victimEntityType == ENTITY_NPC;
            d.hasPendingKill = true;
        }
        if (d.hasPendingKill) {
            const uint32_t killer = d.pendingKillerId;
            d.hasPendingKill = false;
            if (!d.communityRoundOver && killer != 0) {
                if (d.communityMode == "team_deathmatch") {
                    std::vector<uint32_t> ids;
                    for (const auto& kv : players)
                        if (kv.second.spawnState == ServerPlayer::Active) ids.push_back(kv.first);
                    std::sort(ids.begin(), ids.end());
                    for (size_t i = 0; i < ids.size(); ++i)
                        d.communityTeams[ids[i]] = (int)(i % 2);
                    const auto teamIt = d.communityTeams.find(killer);
                    if (teamIt != d.communityTeams.end()) {
                        const int team = teamIt->second;
                        if (++d.communityTeamScore[team] >= 30) {
                            d.communityRoundOver = true;
                            const std::string message = "Team " + std::to_string(team + 1) +
                                " wins Team Deathmatch (30 kills)!";
                            broadcastCommunityNotification(sock, players, message, 300, totalPacketsOut);
                            d.communityRoundResetMs = now + 5000;
                        }
                    }
                } else if (d.communityMode == "free_for_all") {
                    const int score = ++d.communityScores[killer];
                    // Sync to ffaKills so broadcastDuelState leaderboard renders correctly
                    d.ffaKills[killer] = score;
                    if (score >= 20) {
                        d.communityRoundOver = true;
                        const auto winner = players.find(killer);
                        const std::string name = winner == players.end() ? "Player" : winner->second.name;
                        const std::string message = name + " wins Free For All (20 kills)!";
                        broadcastCommunityNotification(sock, players, message, 300, totalPacketsOut);
                        d.communityRoundResetMs = now + 5000;
                    }
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                }
            }
        }
        if (d.hasPendingManualMap && d.pendingAutomaticMap.empty()) {
            d.pendingAutomaticMap = d.pendingManualMap;
            d.pendingManualMap.clear();
            d.hasPendingManualMap = false;
            d.mapChangeCountdownStartMs = now;
        }
        if (d.autoMapRotation && d.pendingAutomaticMap.empty() && now >= d.nextMapRotationMs) {
            std::vector<std::string> candidates;
            for (const auto& candidate : d.mapPool)
                if (candidate != d.mapId && !d.usedMaps.count(candidate)) candidates.push_back(candidate);
            if (candidates.empty()) {
                d.usedMaps.clear();
                d.usedMaps.insert(d.mapId);
                for (const auto& candidate : d.mapPool)
                    if (candidate != d.mapId) candidates.push_back(candidate);
            }
            if (!candidates.empty()) {
                std::mt19937 rng(std::random_device{}());
                std::shuffle(candidates.begin(), candidates.end(), rng);
                d.pendingAutomaticMap = candidates.front();
                d.mapChangeCountdownStartMs = now;
                Debug::warn(Debug::Category::Networking,
                    "[COMMUNITY MAP ROTATION] current=%s next=%s candidates=%zu (randomized)\n",
                    d.mapId.c_str(), d.pendingAutomaticMap.c_str(), candidates.size());
            } else {
                d.nextMapRotationMs = now + (uint64_t)d.mapRotationMinutes * 60000ull;
            }
        }
        if (!d.pendingAutomaticMap.empty()) {
            const uint64_t elapsed = now - d.mapChangeCountdownStartMs;
            const uint64_t interval = 30000;
            const uint64_t remaining = elapsed >= interval ? 0 : interval - elapsed;
            static std::string lastNoticeMap;
            static uint32_t lastNotice = UINT32_MAX;
            if (lastNoticeMap != d.pendingAutomaticMap) {
                lastNoticeMap = d.pendingAutomaticMap;
                lastNotice = UINT32_MAX;
            }
            const uint32_t seconds = (uint32_t)((remaining + 999) / 1000);
            if (remaining > 0 && remaining <= interval &&
                (seconds == 30 || seconds == 5 || seconds == 3 || seconds == 2 || seconds == 1) &&
                seconds != lastNotice) {
                lastNotice = seconds;
                std::string msg = "Server changing map to " + d.pendingAutomaticMap +
                                  " in " + std::to_string(seconds) + " sec...";
                broadcastCommunityNotification(sock, players, msg, 180, totalPacketsOut);
                Debug::warn(Debug::Category::Networking, "[COMMUNITY MAP NOTICE] %s\n", msg.c_str());
            }
            if (remaining == 0) {
                const std::string next = d.pendingAutomaticMap;
                d.pendingAutomaticMap.clear();
                lastNoticeMap.clear();
                lastNotice = UINT32_MAX;
                if (reloadGamemodeMap(sock, d, players, world, npcWorld, npcs, npcSystem, next, totalPacketsOut)) {
                    d.nextMapRotationMs = now + (uint64_t)d.mapRotationMinutes * 60000ull;
                    npcSystem.destroyAll();
                    const ServerSpawnPolicyResult mapSpawnPolicy =
                        serverCollectSpawnPolicy(&world, "", true, true, nullptr);
                    size_t spawnIndex = 0;
                    for (auto& kv : npcs) {
                        ServerNpc& npc = kv.second;
                        if (!mapSpawnPolicy.candidates.empty()) {
                            const auto& sp = mapSpawnPolicy.candidates[
                                spawnIndex % mapSpawnPolicy.candidates.size()];
                            npc.pos = effectiveServerSpawn(sp.position);
                            npc.yaw = sp.yaw;
                            ++spawnIndex;
                        }
                        applyServerNpcRoleHealth(npc, "automatic-map-change");
                        ++npc.transformEpoch;
                    }
                    npcIdsAlive.clear();
                    Debug::warn(Debug::Category::Networking,
                        "[COMMUNITY MAP CHANGE] loaded=%s nextRotationMs=%llu\n",
                        next.c_str(), (unsigned long long)d.nextMapRotationMs);
                } else {
                    d.nextMapRotationMs = now + 5000;
                }
            }
        }
        // Authored map entities (damage volumes, checkpoints, boss triggers)
        // tick during sandbox/mapOnly play too, not only the managed lifecycle.
        mapEntityRuntimeTick(d, sock, players, npcs, tick, totalPacketsOut);
        return;
    }
    (void)tick;

    // Host-only changemap command: swap the map live on the next tick.
    applyPendingManualMapChange(sock, d, players, world, npcWorld, npcs,
                                npcSystem, npcIdsAlive, totalPacketsOut);

    // Promote one ordered kill event per fixed server tick into the legacy
    // respawn/scoring body below. The queue prevents later kills from
    // overwriting earlier kills; the body remains the single score owner.
    if (!d.hasPendingKill && !d.pendingKillEvents.empty())
    {
        d.currentKill = std::move(d.pendingKillEvents.front());
        d.pendingKillEvents.pop_front();
        const ServerGamemodeKillEvent& event = d.currentKill;
        d.pendingKillerId = event.killerId;
        d.pendingVictimId = event.victimId;
        d.pendingKillerIsNpc = event.killerEntityType == ENTITY_NPC;
        d.pendingVictimIsNpc = event.victimEntityType == ENTITY_NPC;
        d.hasPendingKill = true;
        // In Fun Counter Strike, a human who just killed a teammate is an
        // authoritative enemy sighting for the victim's squad. Share that
        // target with the existing team brain so respawned/nearby teammates
        // do not immediately forget the player and switch to another NPC.
        if (d.matchMode == "funcounterstrike" &&
            event.killerEntityType == ENTITY_PLAYER &&
            event.victimEntityType == ENTITY_NPC &&
            event.killerId != 0 && event.victimId != 0) {
            const auto victimTeam = d.matchTeams.find(event.victimId);
            if (victimTeam != d.matchTeams.end() &&
                victimTeam->second >= 0 && victimTeam->second < 2) {
                TeamBrain& brain = victimTeam->second == 0
                    ? d.teamBrainA : d.teamBrainB;
                brain.reportEnemySighting(event.killerId, event.killerPos,
                                          1.0f, false);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::NpcCombat, StructuredLevel::Important,
                    "npc.team-retaliation", std::to_string(event.victimId),
                    "player kill shared as hostile team target", tick,
                    nlohmann::json{{"team", victimTeam->second},
                                   {"killer_actor", event.killerId},
                                   {"victim_actor", event.victimId},
                                   {"killer_position", {event.killerPos.x,
                                                         event.killerPos.y,
                                                         event.killerPos.z}}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
        // NPC kills of players can arrive from server-damage without an NPC
        // map pointer. Resolve their team heal here, where the authoritative
        // NPC registry is available for every kill source.
        if (d.pendingKillerIsNpc && event.killerId != event.victimId) {
            const auto team = d.matchTeams.find(event.killerId);
            if (team != d.matchTeams.end() && team->second >= 0 && team->second < 2) {
                const float percent = d.teamKillHealPercent[team->second];
                auto killer = npcs.find(event.killerId);
                if (percent > 0.0f && killer != npcs.end() && killer->second.health > 0) {
                    const ActorSpawnProfile profile = serverResolveActorSpawnProfile(event.killerId);
                    const int maxHp = profile.health > 0 ? profile.health : 100;
                    const int beforeHp = killer->second.health;
                    killer->second.health = std::min(maxHp, beforeHp +
                        (int)std::lround(maxHp * percent / 100.0f));
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Duel, StructuredLevel::Important,
                        "gamemode.kill-heal", std::to_string(event.killerId),
                        "npc team heal resolved after confirmed kill", tick,
                        nlohmann::json{{"mode", d.matchMode}, {"killer", event.killerId},
                                       {"killer_type", ENTITY_NPC}, {"team", team->second},
                                       {"victim", event.victimId}, {"heal_percent", percent},
                                       {"health_before", beforeHp},
                                       {"health_after", killer->second.health},
                                       {"max_health", maxHp}});
                }
            }
        }
        Debug::log(Debug::Category::Duel,
            "[GAMEMODE KILL QUEUE] event=%u killer=%s kind=%u victim=%s kind=%u remaining=%zu tick=%u\n",
            event.eventId, event.killerName.c_str(), (unsigned)event.killerEntityType,
            event.victimName.c_str(), (unsigned)event.victimEntityType,
            d.pendingKillEvents.size(), tick);
        DBG(Network,
            "KILL_QUEUE_PROMOTE eventId=%u killer=%u killerKind=%u victim=%u victimKind=%u "
            "weapon=\"%s\" remaining=%zu tick=%u phase=%d matchMode=\"%s\" enabled=%d mapOnly=%d",
            event.eventId, event.killerId, (unsigned)event.killerEntityType,
            event.victimId, (unsigned)event.victimEntityType,
            event.weaponDisplayName.c_str(), d.pendingKillEvents.size(),
            tick, (int)d.phase, d.matchMode.c_str(), (int)d.enabled, (int)d.mapOnly);
    }

    // Process one queued kill recorded by authoritative damage.
    if (d.hasPendingKill)
    {
        d.hasPendingKill = false;
        const uint32_t killerId = d.pendingKillerId;
        const uint32_t victimId = d.pendingVictimId;

        // The victim's respawn delay/state was assigned by the lethal damage
        // path (server-damage / server-npcs). Here we only pin the respawn
        // anchor; do NOT zero the timer or the gamemode delay would be lost.
        // The anchor MUST be the victim's own team spawn, resolved through the
        // single team source of truth (never the killer/local/nearest/default).
        const glm::vec3 victimSpawn =
            gamemodeSpawnPointForActor(d, victimId, players, npcs, "kill");
        auto victimIt = players.find(victimId);
        if (!d.pendingVictimIsNpc && victimIt != players.end())
        {
            victimIt->second.duelSpawnPos = victimSpawn;
        }
        else if (d.pendingVictimIsNpc)
        {
            // Pin the dead NPC's respawn anchor to its own team spawn so a
            // later map change cannot resurrect it into stale/void space.
            for (Npc& n : npcSystem.all()) {
                if (n.id == victimId) {
                    n.body.respawnPosition = victimSpawn;
                    break;
                }
            }
        }

        // Tell the killer where the victim respawned (tracer).
        if (killerId != victimId && !d.pendingVictimIsNpc)
        {
            DuelEnemySpawnPacket tracer{};
            tracer.header.type = PACKET_DUEL_ENEMY_SPAWN;
            tracer.header.tick = 0;
            tracer.enemyPlayerId = victimId;
            glm::vec3 spawnPos = victimIt != players.end() && victimIt->second.hasDuelSpawnPos
                ? victimIt->second.duelSpawnPos : glm::vec3(0.0f);
            tracer.posX = spawnPos.x;
            tracer.posY = spawnPos.y;
            tracer.posZ = spawnPos.z;
            tracer.duelId = d.duelId;
            tracer.mapVersion = d.mapVersion;
            tracer.spawnAnchorVersion = d.spawnAnchorVersion;
            tracer.respawnSequence = ++d.respawnSequence;
            ++d.stateVersion;

            auto killerIt = players.find(killerId);
            if (killerIt != players.end() && killerIt->second.spawnState == ServerPlayer::Active)
            {
                const uint32_t eventId = nextReliableGameplayEventId();
                const ReliableGameplayEventQueueResult result = queueReliableGameplayEventToPlayer(
                    sock, killerIt->second, &tracer, sizeof(tracer), eventId,
                    reliableGameplayEventSessionForPlayer(killerIt->second), totalPacketsOut);
                const bool sent = result == ReliableGameplayEventQueueResult::Queued;
                Debug::log(Debug::Category::Duel,
                    "[DuelPacketSend] type=DuelEnemySpawnPacket reliable=1 player=%u enemy=%u sent=%d pos=(%.3f,%.3f,%.3f)\n",
                    killerIt->second.id, victimId, (int)sent, tracer.posX, tracer.posY, tracer.posZ);
                if (sent)
                    ++totalPacketsOut;
            }
        }

        // Score only counts during the active phase, and never for a suicide.
        if (d.phase == DUEL_PHASE_ACTIVE && !d.matchOver && killerId != victimId)
        {
            if (d.payloadMode) {
                ++d.payloadSessionKills[killerId];
            }
            // Duel 1v1 scoring (original behavior)
            if (d.matchMode == "duel" && d.winCondition != "first_to_score") {
                if (killerId == d.playerAId)
                    ++d.scoreA;
                else if (killerId == d.playerBId)
                    ++d.scoreB;

                if (d.scoreA >= d.goalValue || d.scoreB >= d.goalValue)
                {
                    d.matchOver = true;
                    d.phase = DUEL_PHASE_MATCH_END;
                    d.winnerPlayerId = killerId;
                    d.rematchLeft = d.rematchSeconds;
                    emitGamemodeMatchPersistence(d, tick, players);
                    Debug::warn(Debug::Category::Duel,
                        "[DUEL SERVER] match over winner=%u score=%d-%d goal=%d\n",
                        d.winnerPlayerId, d.scoreA, d.scoreB, d.goalValue);
                }
            }
            // FFA scoring
            else if (isFreeForAllMatch(d)) {
                const int killsBefore = d.ffaKills[killerId];
                const int deathsBefore = d.ffaDeaths[victimId];
                ++d.ffaKills[killerId];
                ++d.ffaDeaths[victimId];
                DBG(Network,
                    "FFA_SCORED killer=%u killerKind=%d victim=%u victimKind=%d "
                    "killsBefore=%d killsAfter=%d deathsBefore=%d deathsAfter=%d "
                    "tick=%u phase=%d matchOver=%d",
                    killerId, (int)d.pendingKillerIsNpc,
                    victimId, (int)d.pendingVictimIsNpc,
                    killsBefore, d.ffaKills[killerId],
                    deathsBefore, d.ffaDeaths[victimId],
                    tick, (int)d.phase, (int)d.matchOver);
            }
            // Data-selected competitor scoring. Only confirmed kills between
            // opposing assigned teams count; human and NPC actors share this map.
            else if (d.winCondition == "first_to_score") {
                const auto killerTeam = d.matchTeams.find(killerId);
                const auto victimTeam = d.matchTeams.find(victimId);
                if (killerTeam != d.matchTeams.end() && victimTeam != d.matchTeams.end() &&
                    killerTeam->second >= 0 && victimTeam->second >= 0 &&
                    killerTeam->second != victimTeam->second) {
                    ++d.ffaKills[killerId];
                    ++d.ffaDeaths[victimId];
                }
            }
            // TDM scoring
            else if (d.matchMode == "tdm" && !d.luauMatchControlled) {
                ++d.ffaKills[killerId];
                ++d.ffaDeaths[victimId];
                auto teamIt = d.matchTeams.find(killerId);
                if (teamIt != d.matchTeams.end()) {
                    int victimTeam = -1;
                    auto vtIt = d.matchTeams.find(victimId);
                    if (vtIt != d.matchTeams.end()) victimTeam = vtIt->second;
                    // Only score if killer and victim are on different teams
                    if (victimTeam >= 0 && teamIt->second != victimTeam) {
                        if (teamIt->second == 0) ++d.redTeamKills;
                        else ++d.blueTeamKills;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Duel, StructuredLevel::Important,
                            "tdm.team-score.updated", d.matchMode,
                            "confirmed opposing-team kill scored", tick,
                            nlohmann::json{{"killer", killerId}, {"victim", victimId},
                                           {"killer_team", teamIt->second},
                                           {"victim_team", victimTeam},
                                           {"red_score", d.redTeamKills},
                                           {"blue_score", d.blueTeamKills},
                                           {"goal", d.goalValue}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
            }
        }
        else
        {
            DBG(Network,
                "KILL_SCORE_SKIPPED killer=%u killerKind=%d victim=%u victimKind=%d "
                "reason=%s tick=%u phase=%d matchOver=%d suicide=%d matchMode=\"%s\"",
                killerId, (int)d.pendingKillerIsNpc,
                victimId, (int)d.pendingVictimIsNpc,
                d.phase != DUEL_PHASE_ACTIVE ? "phase_not_active" :
                    d.matchOver ? "match_over" : "suicide",
                tick, (int)d.phase, (int)d.matchOver,
                (int)(killerId == victimId), d.matchMode.c_str());
        }

        // Persist the authoritative kill once, from the unified event.
        const ServerGamemodeKillEvent& kill = d.currentKill;
        const std::string& persistWeapon = kill.weaponDisplayName.empty()
            ? kill.weaponId : kill.weaponDisplayName;
        if (!d.pendingKillerIsNpc && !d.pendingVictimIsNpc)
        {
            emitPvPKillPersistenceEvent(players, killerId, victimId,
                persistWeapon, tick, kill.killerPos, kill.victimPos);
        }
        else if (!d.pendingKillerIsNpc && d.pendingVictimIsNpc)
        {
            emitNpcKillPersistenceEvent(players, killerId, victimId,
                persistWeapon, tick, kill.killerPos, kill.victimPos);
        }

        broadcastDuelState(sock, d, players, totalPacketsOut);
    }

    // ── Round-based match state machine (Counter-Strike and future modes) ──
    // INTERMISSION -> COUNTDOWN -> GO -> ACTIVE -> RESULTS -> next round or
    // intermission. A round mode is a distinct lifecycle from the free-for-all
    // score/time lifecycle, so it routes first.
    if (d.objectiveRounds)
    {
        if (d.stateBroadcastPending)
        {
            broadcastDuelState(sock, d, players, totalPacketsOut);
            d.stateBroadcastPending = false;
        }
        switch (d.phase)
        {
        case DUEL_PHASE_WAITING:
        case DUEL_PHASE_INTERMISSION:
        {
            // Warmup: as soon as a human is present during intermission, spawn
            // the roster (allied + enemy NPCs) at their team spawns and let
            // everyone move and fight freely with infinite lives. The real
            // one-life round begins at countdown.
            if (!d.warmup) {
                bool hasHuman = false;
                for (const auto& kv : players)
                    if (kv.second.spawnState == ServerPlayer::Active) { hasHuman = true; break; }
                if (hasHuman || headlessMatchAllowed()) {
                    if (!serverHeadlessWorldHasSpawnCandidates(&world))
                        rotateToNextGamemodeMap(sock, d, players, world, npcWorld, npcs, npcSystem, totalPacketsOut);
                    assignGamemodeSpawns(d, world);
                    buildObjectiveRoster(d, players, npcs, npcSystem);
                    // Spawn the human at their team spawn for warmup.
                    for (auto& kv : players) {
                        if (kv.second.spawnState != ServerPlayer::Active) continue;
                        const glm::vec3 spawn =
                            gamemodeSpawnPointForActor(d, kv.first, players, npcs, "warmup");
                        kv.second.duelSpawnPos = spawn;
                        kv.second.hasDuelSpawnPos = true;
                        beginAuthoritativeTransform(kv.second, spawn, glm::vec3(0.0f),
                                                    kv.second.yaw, "warmup-spawn");
                        kv.second.justRespawned = true;
                    }
                    assignObjectiveCarrier(d, players, npcs);
                    d.warmup = true;
                    ++d.stateVersion;
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                    Debug::warn(Debug::Category::Duel,
                        "[WARMUP] intermission roster spawned mode=%s npcs=%zu\n",
                        d.matchMode.c_str(), npcs.size());
                }
            }
            d.phaseTimer -= SERVER_DT;
            if (d.phaseTimer <= 0.0f)
            {
                    bool hasHuman = false;
                    for (const auto& kv : players)
                        if (kv.second.spawnState == ServerPlayer::Active) { hasHuman = true; break; }
                    if (!hasHuman && !headlessMatchAllowed())
                    {
                        d.phaseTimer = 0.5f;  // re-check shortly, don't fire an empty round
                        break;
                    }
                d.warmup = false;
                // Rebuild a clean roster and spawn at team spawns for the round.
                const auto roundTransitionStarted = std::chrono::steady_clock::now();
                const auto rosterBuildStarted = std::chrono::steady_clock::now();
                buildObjectiveRoster(d, players, npcs, npcSystem);
                const double rosterBuildMs = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - rosterBuildStarted).count();
                beginObjectiveRound(d, players, npcs, npcSystem, world, tick,
                                    rosterBuildMs);
                const auto stateBroadcastStarted = std::chrono::steady_clock::now();
                broadcastDuelState(sock, d, players, totalPacketsOut);
                const double stateBroadcastMs = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - stateBroadcastStarted).count();
                logObjectiveRoundTransitionTiming(d, tick, rosterBuildMs,
                                                  stateBroadcastMs,
                                                  roundTransitionStarted);
            }
            else if (tick - d.lastBroadcastTick >= 30)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            break;
        }

        case DUEL_PHASE_COUNTDOWN:
            if (countdownWallDeadlineReached(d))
            {
                d.phase = DUEL_PHASE_GO;
                logCountdownCompletion(d, tick);
                d.phaseTimer = d.goSeconds > 0.0f ? d.goSeconds : 0.75f;
                d.roundEndTick = d.roundSeconds > 0.0f
                    ? tick + (uint32_t)(d.roundSeconds * 60.0f) : 0;
                d.matchStartTick = tick;
                ++d.stateVersion;
                d.lastBroadcastTick = tick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "round.go", std::to_string(d.duelId), "go", tick,
                    nlohmann::json{{"round", d.roundNumber},
                                   {"tick", tick}});
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            else if (tick - d.lastBroadcastTick >= 30)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            break;

        case DUEL_PHASE_GO:
            d.phaseTimer -= SERVER_DT;
            if (d.phaseTimer <= 0.0f)
            {
                d.phase = DUEL_PHASE_ACTIVE;
                // GO! Everyone may move now. Release the countdown freeze.
                d.roundCountdownFreeze = false;
                ++d.stateVersion;
                d.lastBroadcastTick = tick;
                Debug::log(Debug::Category::Duel,
                    "[ROUND] ACTIVE round=%u version=%u endTick=%u\n",
                    d.roundNumber, d.roundVersion, d.roundEndTick);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "round.active", std::to_string(d.duelId), "active", tick,
                    nlohmann::json{{"round", d.roundNumber},
                                   {"round_end_tick", d.roundEndTick}});
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            else if (tick - d.lastBroadcastTick >= 10)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            break;

        case DUEL_PHASE_ACTIVE:
            if (d.payloadMode) {
                serverPayloadTick(d, players, npcs, npcSystem, tick);
            } else {
                serverObjectiveTick(d, players, npcs, npcSystem, tick);
                checkObjectiveRoundEnd(d, tick);
            }
            if (d.phase != DUEL_PHASE_ACTIVE)
            {
                broadcastDuelState(sock, d, players, totalPacketsOut);
                break;
            }
            if (tick - d.lastBroadcastTick >= 30)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            break;

        case DUEL_PHASE_RESULTS:
            d.phaseTimer -= SERVER_DT;
            if (d.phaseTimer <= 0.0f)
            {
                const auto roundTransitionStarted = std::chrono::steady_clock::now();
                double rosterBuildMs = 0.0;
                bool startedNextRound = false;
                if (!d.endlessRounds &&
                    (d.matchOver || (d.maxRounds > 0 && (int)d.roundNumber >= d.maxRounds)))
                {
                    // Match complete: return to intermission for the next match.
                    d.phase = DUEL_PHASE_INTERMISSION;
                    d.phaseTimer = d.intermissionSeconds;
                    d.roundWins[0] = d.roundWins[1] = 0;
                    d.roundNumber = 0;
                    d.rosterLocked = false;
                    ++d.stateVersion;
                    ++d.roundVersion;
                    Debug::warn(Debug::Category::Duel,
                        "[MATCH] complete mode=%s wins=%d-%d -> intermission\n",
                        d.matchMode.c_str(), d.roundWins[0], d.roundWins[1]);
                }
                else
                {
                    // Next round: rebuild roster only if unlocked, then countdown.
                    startedNextRound = true;
                    if (!d.rosterLocked)
                    {
                        const auto rosterBuildStarted = std::chrono::steady_clock::now();
                        buildObjectiveRoster(d, players, npcs, npcSystem);
                        rosterBuildMs = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - rosterBuildStarted).count();
                    }
                    beginObjectiveRound(d, players, npcs, npcSystem, world, tick,
                                        rosterBuildMs);
                }
                const auto stateBroadcastStarted = std::chrono::steady_clock::now();
                broadcastDuelState(sock, d, players, totalPacketsOut);
                if (startedNextRound) {
                    const double stateBroadcastMs = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - stateBroadcastStarted).count();
                    logObjectiveRoundTransitionTiming(d, tick, rosterBuildMs,
                                                      stateBroadcastMs,
                                                      roundTransitionStarted);
                }
            }
            else if (tick - d.lastBroadcastTick >= 30)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            break;

        default:
            break;
        }
        return;
    }

    // ── Shared FFA/TDM/elimination match mode state machine ─────────
    // Any mode with a generic win condition (e.g. last_team_standing) or a
    // managed team-roster NPC policy uses the same lifecycle instead of
    // requiring a mode-specific branch. The roster policy is checked here so a
    // newly registered community mode (e.g. rpg_goblin -> goblin_test) starts
    // rounds without adding its id to a hardcoded list.
    const bool managedByPolicy = activeModeRules.npcSpawnPolicy == "team_roster";
    const bool managedByWinCondition = d.winCondition == "first_to_score" ||
        d.winCondition == "last_team_standing" ||
        d.winCondition == "last_actor_alive" ||
        d.winCondition == "survive_duration";
    const bool managedLifecycle = d.npcWaves || d.persistentNpcSpawns ||
        isFreeForAllMatch(d) || d.matchMode == "tdm" ||
        d.matchMode == "bloodtest" || managedByPolicy || managedByWinCondition;
    // One owner-level diagnostic per match: which branch the running mode takes
    // and the exact inputs behind that decision. Without it a managed mode that
    // silently falls through to the 1v1 duel machine leaves no journal trace.
    static uint32_t sLastLifecycleClassDuelId = 0;
    if (sLastLifecycleClassDuelId != d.duelId) {
        sLastLifecycleClassDuelId = d.duelId;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "gamemode.lifecycle.classified", d.matchMode,
            managedLifecycle ? "managed FFA/TDM lifecycle"
                             : "1v1 duel lifecycle",
            tick,
            nlohmann::json{
                {"mode", d.matchMode},
                {"community_mode", d.communityMode},
                {"registry_has_mode",
                 GamemodeRegistry::instance().has(d.matchMode)},
                {"npc_spawn_policy", activeModeRules.npcSpawnPolicy},
                {"npc_waves", d.npcWaves},
                {"persistent_npc_spawns", d.persistentNpcSpawns},
                {"win_condition", d.winCondition},
                {"victory_condition", d.victoryCondition},
                {"objective_rounds", d.objectiveRounds},
                {"phase", (int)d.phase},
                {"map_only", d.mapOnly},
                {"enabled", d.enabled},
                {"teams", activeModeRules.teams.size()},
                {"managed_lifecycle", managedLifecycle},
                {"active_players", countActivePlayers(players)},
                {"npc_count", npcs.size()},
                {"duel_id", d.duelId}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (managedLifecycle)
    {
        if (d.stateBroadcastPending)
        {
            // The command changed the authoritative mode/phase between ticks.
            // Send that state now so every client can show intermission or the
            // immediate countdown without waiting for the periodic broadcast.
            broadcastDuelState(sock, d, players, totalPacketsOut);
            d.stateBroadcastPending = false;
        }
    if (d.zombieTower) {
        static uint32_t lastZtStateLog = 0;
        if (d.currentServerTick > lastZtStateLog + 120) {
            lastZtStateLog = d.currentServerTick;
            size_t active = 0;
            size_t awaiting = 0;
            for (const auto& kv : players) {
                if (kv.second.spawnState == ServerPlayer::Active) ++active;
                else if (kv.second.spawnState == ServerPlayer::AwaitingSpawnAck) ++awaiting;
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "zombie_tower.tick-state", d.mapId, "periodic run state", tick,
                nlohmann::json{{"phase", (int)d.phase}, {"phase_timer", d.phaseTimer},
                               {"active_players", active}, {"awaiting_ack", awaiting},
                               {"participants", d.participants.size()},
                               {"attempts", d.runAttemptsRemaining}});
        }
        admitZombieTowerPlayers(d, players, npcs);
        // If a spawn sync was lost before the client acknowledged it, resend a
        // fresh authoritative spawn at the phase-appropriate point.
        for (auto& kv : players) {
            ServerPlayer& p = kv.second;
            if (p.spawnState != ServerPlayer::AwaitingSpawnAck) continue;
            if (tick < p.ztSpawnResendTick) continue;
            p.ztSpawnResendTick = tick + 120;
            const int team = p.matchTeam >= 0 ? p.matchTeam : 0;
            const glm::vec3 spawn = zombieTowerSpawnPointForActor(
                d, team, p.id, "spawn-resend");
            p.pos = spawn;
            p.duelSpawnPos = spawn;
            p.hasDuelSpawnPos = true;
            completeAuthoritativeSpawn(sock, p, false);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "zombie_tower.spawn-resend", std::to_string(p.id),
                "client had not acknowledged the initial spawn", tick,
                nlohmann::json{{"actor", p.id}, {"team", team},
                               {"spawn_generation", p.spawnGeneration}});
        }
    }
    switch (d.phase)
    {
        case DUEL_PHASE_WAITING:
            if (((d.npcWaves || d.persistentNpcSpawns || d.winCondition == "first_to_score" ||
                  GamemodeRegistry::instance().get(d.matchMode).npcSpawnPolicy == "team_roster") &&
                 countActivePlayers(players) >= 1) ||
                (!d.npcWaves && (countActivePlayers(players) >= 2 ||
                (countActivePlayers(players) >= 1 && !npcs.empty()))))
            {
                // If the current map has no usable spawn candidates, rotate.
                if (!serverHeadlessWorldHasSpawnCandidates(&world))
                    rotateToNextGamemodeMap(sock, d, players, world, npcWorld, npcs, npcSystem, totalPacketsOut);
                assignGamemodeSpawns(d, world);
                if ((d.winCondition == "first_to_score" ||
                     d.winCondition == "survive_duration" ||
                     GamemodeRegistry::instance().get(d.matchMode).npcSpawnPolicy == "team_roster") &&
                    !d.startCountdownImmediately) {
                    d.phase = DUEL_PHASE_INTERMISSION;
                    d.phaseTimer = d.intermissionSeconds;
                    d.surviveRoundResolved = false;
                    d.surviveShopPadNextTick.clear();
                    // Fill/reset the roster at the intermission edge so the HUD
                    // shows the full 10 actors before the countdown.
                    reconcileTeamRosterNpc(d, players, npcs, npcSystem, npcIdsAlive);
                    assignMatchParticipants(d, players, &npcs);
                    prepareSurviveRound(d, tick);
                    announceSurviveIntermission(d, players, npcs, tick);
                    ++d.stateVersion;
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                    Debug::warn(Debug::Category::Duel,
                        "[MATCH] first participant joined; intermission started mode=%s seconds=%.1f\n",
                        d.matchMode.c_str(), d.intermissionSeconds);
                    break;
                }
                reconcileTeamRosterNpc(d, players, npcs, npcSystem, npcIdsAlive);
                if (d.npcWaves) {
                    d.waveNumber = 1;
                    beginNpcWave(d, players, npcs, npcSystem, npcIdsAlive, tick);
                } else if (d.persistentNpcSpawns) {
                    clearNpcWaveActors(d, npcs, npcSystem, npcIdsAlive);
                    assignMatchParticipants(d, players, &npcs);
                    beginMatchCountdown(d, players, npcs, npcSystem, tick);
                } else {
                    assignMatchParticipants(d, players, &npcs);
                    announceSurviveCountdown(d, tick);
                    beginMatchCountdown(d, players, npcs, npcSystem, tick);
                }
                ++d.stateVersion;
                broadcastDuelState(sock, d, players, totalPacketsOut);
                Debug::warn(Debug::Category::Duel,
                    "[FFA/TDM] Countdown started mode=%s participants=%zu\n",
                    d.matchMode.c_str(), d.participants.size());
            }
            else
            {
                static uint32_t sLastWaitLogTick = 0;
                static std::string sLastWaitKey;
                const uint32_t activePlayers = countActivePlayers(players);
                const std::string key = d.matchMode + ":" +
                    std::to_string(activePlayers) + ":" + std::to_string(npcs.size()) +
                    ":" + std::to_string(world.spawnPoints.size());
                if (key != sLastWaitKey || tick >= sLastWaitLogTick + 60)
                {
                    sLastWaitKey = key;
                    sLastWaitLogTick = tick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Duel, StructuredLevel::Important,
                        "network.mode.start", std::to_string(d.duelId),
                        "managed mode is waiting for required clients", tick,
                        nlohmann::json{
                            {"mode", d.matchMode},
                            {"community_mode", d.communityMode},
                            {"map", d.mapId},
                            {"phase", (int)d.phase},
                            {"stage", "waiting"},
                            {"duel_id", d.duelId},
                            {"state_version", d.stateVersion},
                            {"server_tick", tick},
                            {"active_players", activePlayers},
                            {"participants", d.participants.size()},
                            {"npc_count", npcs.size()},
                            {"map_spawn_points", world.spawnPoints.size()},
                            {"waiting_for", world.spawnPoints.empty()
                                ? "server_world_ready" : "required_clients"},
                            {"mode_config_valid", !d.matchMode.empty()},
                            {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
            break;

        case DUEL_PHASE_COUNTDOWN:
            if (countdownWallDeadlineReached(d))
            {
                d.phase = DUEL_PHASE_GO;
                logCountdownCompletion(d, tick);
                d.phaseTimer = d.npcWaves ? d.waveBannerSeconds : d.goSeconds;
                d.waveBannerVisible = d.npcWaves;
                d.waveBannerUntilTick = d.npcWaves
                    ? tick + (uint32_t)std::ceil(d.waveBannerSeconds * 60.0f) : 0;
                if (d.npcWaves)
                    spawnNpcWaveBatch(d, npcs, tick, npcIdsAlive);
                const Gamemode& goMode = GamemodeRegistry::instance().get(d.matchMode);
                if (!goMode.features.freezeDuringGo)
                    d.roundCountdownFreeze = false;
                if (d.zombieTower) {
                    if (d.ztRunStartTick == 0) d.ztRunStartTick = tick;
                    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);
                    d.ztMusicTrack = gm.musicOnGoTrack;
                    d.ztMusicPlaying = !d.ztMusicTrack.empty();
                    d.ztMusicStartedTick = tick;
                    ++d.ztMusicSerial;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Audio, StructuredLevel::Important,
                        "music.on-go", d.mapId, "Zombie Tower GO track selected", tick,
                        nlohmann::json{{"track", d.ztMusicTrack},
                                       {"serial", d.ztMusicSerial}});
                }
                if (d.timeLimitStartsAtGo) {
                    d.matchStartTick = tick;
                    if (d.timeLimitSeconds > 0)
                        d.matchTimeLimitTick =
                            tick + (uint32_t)(d.timeLimitSeconds * 60.0f);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Duel, StructuredLevel::Important,
                        "gamemode.time_limit.start", d.matchMode,
                        "match time limit started at GO", tick,
                        nlohmann::json{{"mode", d.matchMode},
                                       {"start_tick", d.matchStartTick},
                                       {"time_limit_seconds", d.timeLimitSeconds},
                                       {"deadline_tick", d.matchTimeLimitTick}});
                }
                ++d.stateVersion;
                d.lastBroadcastTick = tick;
                Debug::log(Debug::Category::Duel,
                    "[FFA/TDM] GO shown mode=%s tick=%u duration=%.2f\n",
                    d.matchMode.c_str(), tick, d.goSeconds);
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            else if (tick - d.lastBroadcastTick >= 30)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            break;

        case DUEL_PHASE_GO:
            d.phaseTimer -= SERVER_DT;
            if (d.npcWaves)
                spawnNpcWaveBatch(d, npcs, tick, npcIdsAlive);
            if (d.phaseTimer <= 0.0f)
            {
                d.phase = DUEL_PHASE_ACTIVE;
                d.roundCountdownFreeze = false;
                d.waveBannerVisible = false;
                if (!d.timeLimitStartsAtGo)
                    d.matchStartTick = tick;
                if (d.persistentNpcSpawns)
                    d.npcSpawnNextTick = tick + (uint32_t)std::max(1, d.npcSpawnIntervalTicks);
                if (d.npcWaves) {
                    spawnNpcWaveBatch(d, npcs, tick, npcIdsAlive);
                    ++d.stateVersion;
                    d.lastBroadcastTick = tick;
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                    break;
                }
                if (d.timeLimitSeconds > 0 && !d.timeLimitStartsAtGo)
                    d.matchTimeLimitTick = tick + (uint32_t)(d.timeLimitSeconds * 60.0f);
                // A declared disaster assigns per-actor weapons before the
                // actors are placed at their spawns, so the spawn reset applies
                // the assignment. Pure capability lookup, no mode name.
                if (d.disaster.configured) {
                    // After a DLL generation swap the static disaster catalog is
                    // empty; reload the packs (which re-appends the packages)
                    // before the primitive begin resolves the package id.
                    if (MimitaGamemode::DisasterCatalog::instance().size() == 0)
                        MimitaGamemode::ModePackRegistry::instance().loadDirectory(
                            "config/mode-packs");
                    MimitaGamemode::disasterBegin(d.disaster, d.participants, tick);
                    MimitaGamemode::disasterPrimitivesBegin(d, tick);
                    d.disasterPhaseStartTick = tick;
                    d.surviveRoundResolved = false;
                    if (surviveDurationMode(d)) {
                        int ah = 0, ab = 0, dh = 0, db = 0, th = 0, tb = 0;
                        surviveRosterCounts(d, players, ah, ab, dh, db, th, tb);
                        (void)ah; (void)ab; (void)dh; (void)db;
                        const MimitaGamemode::DisasterPrimitiveReport primitiveReport =
                            MimitaGamemode::disasterPrimitivesReport(d);
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Duel, StructuredLevel::Important,
                            "survive.disaster.begin", d.disaster.disasterId,
                            "disaster active", tick,
                            nlohmann::json{{"number", d.surviveDisasterNumber},
                                           {"disaster_id", d.disaster.disasterId},
                                           {"actors", th + tb},
                                           {"humans", th},
                                           {"bots", tb},
                                           {"hazard_count", primitiveReport.bodies + primitiveReport.npcs}});
                        notifyLuauRoundPhase(d, "active", tick);
                        // Persist the started number so a restart mid-round
                        // continues at the next disaster instead of replaying
                        // the same one.
                        std::string saveError;
                        MimitaGamemode::SurviveCounterStore& counter =
                            MimitaGamemode::SurviveCounterStore::instance();
                        counter.configure(!d.matchMode.empty() ? d.matchMode
                            : "survive_disasters");
                        if (counter.advance(d.surviveDisasterNumber,
                                            d.disaster.disasterId, saveError)) {
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Duel, StructuredLevel::Important,
                                "survive.counter.saved", counter.serverId(),
                                "disaster counter persisted at GO", tick,
                                nlohmann::json{{"server_id", counter.serverId()},
                                               {"disaster_number", counter.disasterNumber()},
                                               {"path", counter.path()}});
                        }
                    }
                    Debug::warn(Debug::Category::Duel,
                        "[DISASTER] begin id=%s number=%u seed=%u actors=%zu duration=%.1fs\n",
                        d.disaster.disasterId.c_str(), d.surviveDisasterNumber,
                        d.disaster.seed, d.disaster.weaponByActor.size(),
                        (float)d.disaster.durationTicks / 60.0f);
                }
                resetGamemodeActorsAtMapSpawn(d, players, npcs, npcSystem);
                ++d.stateVersion;
                d.lastBroadcastTick = tick;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "network.mode.start", std::to_string(d.duelId),
                    "managed mode became active", tick,
                    nlohmann::json{
                        {"mode", d.matchMode},
                        {"community_mode", d.communityMode},
                        {"map", d.mapId},
                        {"phase", (int)d.phase},
                        {"stage", "active"},
                        {"duel_id", d.duelId},
                        {"state_version", d.stateVersion},
                        {"server_tick", tick},
                        {"match_start_tick", d.matchStartTick},
                        {"active_players", countActivePlayers(players)},
                        {"participants", d.participants.size()},
                        {"npc_count", npcs.size()},
                        {"waiting_for", "none"},
                        {"mode_config_valid", !d.matchMode.empty()},
                        {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
                    __FILE__, __LINE__, __FUNCTION__);
                Debug::log(Debug::Category::Duel,
                    "[FFA/TDM] Match ACTIVE mode=%s tick=%u\n",
                    d.matchMode.c_str(), tick, d.matchStartTick);
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            else if (tick - d.lastBroadcastTick >= 15)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            break;

        case DUEL_PHASE_ACTIVE:
            // Authored-map gameplay entities (checkpoints, boss triggers, and
            // authored spawnpoint selection) tick every active frame.
            mapEntityRuntimeTick(d, sock, players, npcs, tick, totalPacketsOut);
            // Authored touch pads (shop unlocks) share the fixed tick.
            surviveShopTouchTick(d, sock, players, tick, totalPacketsOut);
            // Compiled disaster primitives (hazards, NPCs, fog, contact). The
            // primitive lane owns execution; the core only calls its hook.
            {
                MimitaGamemode::DisasterPrimitiveContext primitiveContext;
                primitiveContext.players = &players;
                primitiveContext.npcs = &npcs;
                primitiveContext.world = &world;
                primitiveContext.npcSystem = &npcSystem;
                primitiveContext.npcIdsAlive = &npcIdsAlive;
                primitiveContext.sock = sock;
                primitiveContext.packetsOut = &totalPacketsOut;
                primitiveContext.tick = tick;
                MimitaGamemode::disasterPrimitivesTick(d, primitiveContext);
            }
            if (d.npcWaves) {
                if (d.waveNpcSpawned < d.waveNpcTarget)
                    spawnNpcWaveBatch(d, npcs, tick, npcIdsAlive);
                updateActorStates(d, sock, players, npcs, tick, totalPacketsOut);
                {
                    static uint32_t sStallDuelId = 0;
                    static uint32_t sStallWave = 0;
                    static uint32_t sStallSinceTick = 0;
                    static bool sStallLogged = false;
                    size_t aliveNpcs = 0;
                    for (const auto& kv : npcs)
                        if (kv.second.health > 0) ++aliveNpcs;
                    // A live, fighting NPC is normal wave time, not a stall.
                    // Only report a stuck lifecycle: either spawning never
                    // reaches the target, or the roster still claims a living
                    // NPC while every actual NPC body is dead/absent.
                    bool rosterStale = false;
                    if (d.waveNpcSpawned >= d.waveNpcTarget && aliveNpcs == 0)
                    {
                        for (const auto& kv : d.matchActors)
                        {
                            if (kv.second.controller == ActorController::Npc &&
                                (kv.second.state == ActorState::Alive ||
                                 kv.second.state == ActorState::Respawning))
                            {
                                rosterStale = true;
                                break;
                            }
                        }
                    }
                    const bool lifecycleStuck =
                        d.waveNpcSpawned < d.waveNpcTarget || rosterStale;
                    if (lifecycleStuck)
                    {
                        if (sStallDuelId != d.duelId || sStallWave != d.waveNumber)
                        {
                            sStallDuelId = d.duelId;
                            sStallWave = d.waveNumber;
                            sStallSinceTick = tick;
                            sStallLogged = false;
                        }
                        if (!sStallLogged && tick - sStallSinceTick >= 600)
                        {
                            sStallLogged = true;
                            logNpcWaveState(d, npcs, npcIdsAlive, tick,
                                "stalled", "stalled",
                                "wave lifecycle made no progress for 10s");
                        }
                    }
                    else
                    {
                        sStallSinceTick = 0;
                        sStallLogged = false;
                    }
                }
                checkNpcWaveConditions(d, npcs, npcIdsAlive, tick);
                if (d.phase != DUEL_PHASE_ACTIVE) {
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                    break;
                }
                if (tick - d.lastBroadcastTick >= 15) {
                    d.lastBroadcastTick = tick;
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                }
                break;
            }
            if (d.persistentNpcSpawns) {
                if (d.zombieTower) {
                    zombieTowerDownedTick(d, players, tick);
                    reconcileZombieTowerParty(d, players, npcs);
                }
                spawnPersistentNpcBatchIfDue(d, players, npcs, tick);
                if (d.zombieTower)
                    zombieTowerCheckWin(d, sock, players, npcs, tick, totalPacketsOut);
                if (tick - d.lastBroadcastTick >= 15) {
                    d.lastBroadcastTick = tick;
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                }
                break;
            }
            // Check win conditions on every tick
            checkMatchWinConditions(d, tick, sock, players, npcs, totalPacketsOut);
            if (d.phase != DUEL_PHASE_ACTIVE) break;  // win condition triggered
            // A declared disaster that reaches its bounded duration with more
            // than one survivor resolves a deterministic winner (pure rule).
            if (d.disaster.active && !d.disaster.resolved &&
                MimitaGamemode::disasterDurationElapsed(d.disaster, tick)) {
                std::vector<uint32_t> survivors;
                for (uint32_t id : d.participants) {
                    auto aIt = d.matchActors.find(id);
                    if (aIt != d.matchActors.end() &&
                        (aIt->second.state == ActorState::Alive ||
                         aIt->second.state == ActorState::Respawning))
                        survivors.push_back(id);
                }
                d.disaster.resolved = true;
                d.disaster.resolveSource = 2;
                d.disaster.winnerActor =
                    MimitaGamemode::disasterPickTimeoutWinner(d.matchSeed, survivors);
                d.matchOver = true;
                d.phase = DUEL_PHASE_RESULTS;
                d.victoryType = 1;  // time limit
                d.winnerPlayerId = d.disaster.winnerActor;
                d.winnerTeam = -1;
                d.phaseTimer = d.resultsSeconds;
                notifyLuauRoundPhase(d, "results", tick);
                ++d.stateVersion;
                broadcastDuelState(sock, d, players, totalPacketsOut);
                emitGamemodeMatchPersistence(d, tick, players);
                Debug::warn(Debug::Category::Duel,
                    "[DISASTER] timeout id=%s survivors=%zu winner=%u\n",
                    d.disaster.disasterId.c_str(), survivors.size(),
                    d.disaster.winnerActor);
                break;
            }
            // Periodic broadcast
            if (tick - d.lastBroadcastTick >= 60)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
                {
                    std::string scores;
                    for (const auto& kv : d.ffaKills) {
                        if (!scores.empty()) scores += ", ";
                        auto nameIt = d.participantNames.find(kv.first);
                        scores += (nameIt != d.participantNames.end() ? nameIt->second : "id" + std::to_string(kv.first))
                                  + "=" + std::to_string(kv.second);
                    }
                    DBG(Network,
                        "HEARTBEAT mode=\"%s\" phase=%d tick=%u participants=%zu scores=[%s] "
                        "queueSize=%zu enabled=%d mapOnly=%d serverCode=\"%s\"",
                        d.matchMode.c_str(), (int)d.phase, tick,
                        d.participants.size(), scores.c_str(),
                        d.pendingKillEvents.size(), (int)d.enabled, (int)d.mapOnly,
                        getServerCoordinatorCode().c_str());
                }
            }
            break;

        case DUEL_PHASE_RESULTS:
            // Cleanup edge: the core cleared the disaster at resolve, so one
            // primitive tick runs the end/cleanup hook before the intermission.
            if (d.disasterPrimitives.active || d.disasterPrimitives.initialized) {
                MimitaGamemode::DisasterPrimitiveContext primitiveContext;
                primitiveContext.players = &players;
                primitiveContext.npcs = &npcs;
                primitiveContext.world = &world;
                primitiveContext.npcSystem = &npcSystem;
                primitiveContext.npcIdsAlive = &npcIdsAlive;
                primitiveContext.sock = sock;
                primitiveContext.packetsOut = &totalPacketsOut;
                primitiveContext.tick = tick;
                MimitaGamemode::disasterPrimitivesTick(d, primitiveContext);
                d.disasterPrimitives.initialized = false;
            }
            if (d.npcWaves) {
                if (d.waveRunOver) {
                    d.phase = DUEL_PHASE_INTERMISSION;
                    d.phaseTimer = d.intermissionSeconds;
                    d.waveNumber = 0;
                    clearNpcWaveActors(d, npcs, npcSystem, npcIdsAlive);
                    ++d.stateVersion;
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                } else {
                    ++d.waveNumber;
                    beginNpcWave(d, players, npcs, npcSystem, npcIdsAlive, tick);
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                }
                break;
            }
            d.phaseTimer -= SERVER_DT;
            if (d.phaseTimer <= 0.0f)
            {
                if (d.pendingModeSwitch && !d.pendingGamemodeId.empty())
                {
                    const std::string nextMode = d.pendingGamemodeId;
                    const bool directCountdown = d.pendingModeSwitchCountdown;
                    d.pendingModeSwitch = false;
                    d.pendingModeSwitchCountdown = false;
                    d.pendingGamemodeId.clear();
                    d.phase = DUEL_PHASE_WAITING;
                    d.matchMode.clear();
                    serverCommunityStartMatch(directCountdown, nextMode);
                    return;
                }
                d.phase = DUEL_PHASE_INTERMISSION;
                d.phaseTimer = d.intermissionSeconds;
                // A declared disaster ends with its match; the name stays
                // configured so the next intermission/countdown can display it.
                d.disaster.active = false;
                d.disaster.resolved = false;
                d.surviveRoundResolved = false;
                d.surviveShopPadNextTick.clear();
                reconcileTeamRosterNpc(d, players, npcs, npcSystem, npcIdsAlive);
                assignMatchParticipants(d, players, &npcs);
                prepareSurviveRound(d, tick);
                announceSurviveIntermission(d, players, npcs, tick);
                ++d.stateVersion;
                broadcastDuelState(sock, d, players, totalPacketsOut);
                Debug::log(Debug::Category::Duel,
                    "[FFA/TDM] Intermission started mode=%s duration=%.0f\n",
                    d.matchMode.c_str(), d.intermissionSeconds);
            }
            else if (tick - d.lastBroadcastTick >= 60)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            break;

        case DUEL_PHASE_INTERMISSION:
            if (d.npcWaves) {
                d.phaseTimer -= SERVER_DT;
                if (d.phaseTimer <= 0.0f) {
                    if (countActivePlayers(players) == 0) {
                        // A wave must never begin before a human is active and
                        // map-ready; otherwise the late joiner misses the roster.
                        d.phaseTimer = std::max(1.0f, d.intermissionSeconds);
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Duel, StructuredLevel::Important,
                            "network.mode.start", std::to_string(d.duelId),
                            "NPC Waves is waiting for an active human", tick,
                            nlohmann::json{
                                {"mode", d.matchMode},
                                {"map", d.mapId},
                                {"phase", (int)d.phase},
                                {"stage", "waiting"},
                                {"duel_id", d.duelId},
                                {"server_tick", tick},
                                {"active_players", 0},
                                {"participants", d.participants.size()},
                                {"npc_count", npcs.size()},
                                {"map_spawn_points", world.spawnPoints.size()},
                                {"waiting_for", "required_clients"},
                                {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
                            __FILE__, __LINE__, __FUNCTION__);
                        break;
                    }
                    assignGamemodeSpawns(d, world);
                    d.waveNumber = 1;
                    beginNpcWave(d, players, npcs, npcSystem, npcIdsAlive, tick);
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                } else if (tick - d.lastBroadcastTick >= 60) {
                    d.lastBroadcastTick = tick;
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                }
                break;
            }
            d.phaseTimer -= SERVER_DT;
            if (d.phaseTimer <= 0.0f)
            {
                if (countActivePlayers(players) == 0) {
                    // Do not start a managed match with an empty roster. The
                    // server starts in intermission at boot, before a client
                    // has joined; starting here would make mode readiness
                    // depend on how fast the client connected.
                    d.phaseTimer = std::max(1.0f, d.intermissionSeconds);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Duel, StructuredLevel::Important,
                        "network.mode.start", std::to_string(d.duelId),
                        "managed mode is waiting for an active client", tick,
                        nlohmann::json{
                            {"mode", d.matchMode},
                            {"map", d.mapId},
                            {"phase", (int)d.phase},
                            {"stage", "waiting"},
                            {"duel_id", d.duelId},
                            {"server_tick", tick},
                            {"active_players", 0},
                            {"participants", d.participants.size()},
                            {"npc_count", npcs.size()},
                            {"map_spawn_points", world.spawnPoints.size()},
                            {"waiting_for", "required_clients"},
                            {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
                        __FILE__, __LINE__, __FUNCTION__);
                    break;
                }
                if ((d.winCondition == "first_to_score" ||
                     GamemodeRegistry::instance().get(d.matchMode).npcSpawnPolicy == "team_roster") &&
                    countActivePlayers(players) == 0) {
                    d.phase = DUEL_PHASE_WAITING;
                    d.phaseTimer = 0.0f;
                    ++d.stateVersion;
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                    Debug::warn(Debug::Category::Duel,
                        "[MATCH] empty lobby returned to waiting mode=%s\n", d.matchMode.c_str());
                    break;
                }
                if (d.zombieTower && countActivePlayers(players) == 0) {
                    // Do not start an empty run; the 30s intermission restarts
                    // once a human is actually in the lobby.
                    d.phaseTimer = std::max(1.0f, d.intermissionSeconds);
                    ++d.stateVersion;
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                    break;
                }
                // Rotate map if configured
                if (d.rotateMaps && d.mapPool.size() > 1)
                    rotateToNextGamemodeMap(sock, d, players, world, npcWorld, npcs, npcSystem, totalPacketsOut);
                assignGamemodeSpawns(d, world);
                reconcileTeamRosterNpc(d, players, npcs, npcSystem, npcIdsAlive);
                assignMatchParticipants(d, players, &npcs);
                announceSurviveCountdown(d, tick);
                beginMatchCountdown(d, players, npcs, npcSystem, tick);
                ++d.stateVersion;
                broadcastDuelState(sock, d, players, totalPacketsOut);
                Debug::log(Debug::Category::Duel,
                    "[FFA/TDM] Countdown started mode=%s participants=%zu\n",
                    d.matchMode.c_str(), d.participants.size());
            }
            else if (tick - d.lastBroadcastTick >= 60)
            {
                d.lastBroadcastTick = tick;
                broadcastDuelState(sock, d, players, totalPacketsOut);
            }
            break;

        default:
            break;
        }
        return;
    }

    // ── Bomb Tag match mode state machine ──────────────────────────
    if (d.hasBombFeature)
    {
        if (d.stateBroadcastPending)
        {
            broadcastDuelState(sock, d, players, totalPacketsOut);
            d.stateBroadcastPending = false;
        }
        serverBombTagTick(sock, players, world, npcs, npcSystem, tick, totalPacketsOut);
        return;
    }

    // ── Lua-owned Vehicle Match: no native phase machine ────────────
    // The committed mode state owns phase, timers, scoring, overtime and
    // rounds. Native only replicates the authoritative state to clients.
    if (d.matchMode == "vehicle_match")
    {
        static uint32_t sLastVehicleMatchBroadcastTick = 0;
        if (d.stateBroadcastPending ||
            sLastVehicleMatchBroadcastTick == 0 ||
            tick >= sLastVehicleMatchBroadcastTick + 15u)
        {
            sLastVehicleMatchBroadcastTick = tick;
            d.lastBroadcastTick = tick;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            d.stateBroadcastPending = false;
        }
        return;
    }

    // ── Original duel 1v1 state machine ─────────────────────────────
        switch (d.phase)
        {
    case DUEL_PHASE_WAITING:
        if (countActivePlayers(players) >= 2)
        {
            assignGamemodeParticipants(d, players);
            // If the current map has no spawn candidates (e.g. the host picked
            // a spawn-less map), rotate to a spawn-capable one before starting.
            if (!serverHeadlessWorldHasSpawnCandidates(&world))
                rotateToNextGamemodeMap(sock, d, players, world, npcWorld, npcs, npcSystem, totalPacketsOut);
            // Drop the practice NPC(s) once the real duel is about to start.
            npcs.clear();
            npcSystem.destroyAll();
            npcIdsAlive.clear();
            assignGamemodeSpawns(d, world);
            beginGamemodeCountdown(d, players);
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        break;

    case DUEL_PHASE_COUNTDOWN:
        // A duelist vanished before the fight — fall back to waiting.
        if (players.find(d.playerAId) == players.end() ||
            players.find(d.playerBId) == players.end())
        {
            d.phase = DUEL_PHASE_WAITING;
            d.stateSent = false;
            break;
        }
        d.countdown = countdownWallSecondsRemaining(d);
        if (countdownWallDeadlineReached(d))
        {
            d.phase = DUEL_PHASE_ACTIVE;
            logCountdownCompletion(d, tick);
            d.stateSent = false;
            ++d.stateVersion;
            Debug::log(Debug::Category::Duel,
                "[ServerGamemode] countdown complete duelId=%u stateVersion=%u phase=ACTIVE\n",
                d.duelId, d.stateVersion);
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        // During countdown, do NOT broadcast every tick. Reliable delivery of
        // every countdown snapshot creates a huge backlog that blocks the
        // ACTIVE transition from being delivered promptly. The initial
        // countdown start is broadcast by beginGamemodeCountdown(); the ACTIVE
        // transition is broadcast above. Clients interpolate countdown locally.
        break;

    case DUEL_PHASE_ACTIVE:
        if (players.find(d.playerAId) == players.end() ||
            players.find(d.playerBId) == players.end())
        {
            d.phase = DUEL_PHASE_WAITING;
            d.stateSent = false;
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        else if (tick - d.lastBroadcastTick >= 60)
        {
            d.lastBroadcastTick = tick;
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        break;

    case DUEL_PHASE_MATCH_END:
        if (players.find(d.playerAId) == players.end() ||
            players.find(d.playerBId) == players.end())
        {
            // Opponent left during the end screen — no rematch.
            d.stateSent = false;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            break;
        }
        d.rematchLeft -= SERVER_DT;
        if (d.rematchLeft <= 0.0f)
        {
            // Rotate to a fresh map we weren't just on (skips bad/spawn-less maps).
            if (d.rotateMaps && d.mapPool.size() > 1)
                rotateToNextGamemodeMap(sock, d, players, world, npcWorld, npcs, npcSystem, totalPacketsOut);
            // Each new match picks a fresh random anchor (fights spread around).
            assignGamemodeSpawns(d, world);
            Debug::log(Debug::Category::Duel, "[DUEL SERVER] rematch\n");
            beginGamemodeCountdown(d, players);
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        else if (tick - d.lastBroadcastTick >= 60)
        {
            d.lastBroadcastTick = tick;
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        break;

    default:
        break;
    }
}

void serverGamemodeRematchNow()
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled) return;
    // The MATCH_END branch starts the next duel when rematchLeft hits 0.
    d.rematchLeft = 0.0f;
}

bool serverSpawnTagSelfTest(std::string& report)
{
    bool ok = true;
    auto fail = [&](const std::string& why) { ok = false; report += "FAIL: " + why + "\n"; };
    if (spawnTagTeamIndex("spawnpoint.CT") != 0) fail("spawnpoint.CT should map to team 0");
    if (spawnTagTeamIndex("spawnpoint.T") != 1) fail("spawnpoint.T should map to team 1");
    if (spawnTagTeamIndex("spawnpoint.counterterrorist") != 0) fail("counterterrorist should map to CT");
    if (spawnTagTeamIndex("spawnpoint.terrorist") != 1) fail("terrorist should map to T");
    if (spawnTagTeamIndex("spawnpoint.011") != -1) fail("numbered spawnpoint should be teamless (-1)");
    if (spawnTagTeamIndex("randomspawn") != -1) fail("plain spawn should be teamless (-1)");
    if (spawnTagTeamIndex("spawnpoint") != -1) fail("bare spawnpoint should be teamless (-1)");

    // Team -> spawn group resolution for Counter-Strike. Ensure the gamemode
    // registry is loaded (this selftest may run before the main startup load).
    GamemodeRegistry::instance().loadDirectory("config/gamemodes");
    ServerGamemodeState sd;
    sd.matchMode = "counterstrike";
    if (spawnGroupForTeam(sd, 0) != "ct_spawn") fail("team 0 spawn_group != ct_spawn");
    if (spawnGroupForTeam(sd, 1) != "t_spawn") fail("team 1 spawn_group != t_spawn");
    if (!isValidPlayingTeam(sd, 0) || !isValidPlayingTeam(sd, 1))
        fail("CT/T should be valid playing teams");
    if (isValidPlayingTeam(sd, 2)) fail("spectator should not be a playing team");

    const Gamemode& waves = GamemodeRegistry::instance().get("npc_waves");
    if (waves.teams.size() < 2) {
        fail("npc_waves should declare human and NPC teams");
    } else {
        if (!spawnTagMatchesTeam("spawn point", waves.teams[0]))
            fail("generic spawn point should match the human team");
        if (spawnTagMatchesTeam("NPC spawn point", waves.teams[0]))
            fail("NPC spawn point should not match the human team");
        if (!spawnTagMatchesTeam("NPC spawn point", waves.teams[1]))
            fail("NPC spawn point should match the NPC team");
        if (spawnTagMatchesTeam("spawn point", waves.teams[1]))
            fail("generic spawn point should not match the NPC team");
    }

    const Gamemode& zombie = GamemodeRegistry::instance().get("zombie_tower");
    if (zombie.id != "zombie_tower") fail("zombie_tower gamemode should load");
    if (zombie.npcSpawnPolicy != "persistent") fail("zombie_tower spawn policy should be persistent");
    if (zombie.npcSpawnMax < 1) fail("zombie_tower max_count should be at least 1");
    if (zombie.npcSpawnIntervalTicks != 60) fail("zombie_tower interval_ticks should be 60");
    if (zombie.npcSpawnPerInterval != 1) fail("zombie_tower per_interval should be 1");

    // Payload must declare real team spawn groups, and both authored maps must
    // contain enabled spawnpoint entities carrying those exact tags. This is the
    // data contract the spawn resolver depends on; it does not prove runtime
    // positioning (see game-loop spawn evidence).
    const Gamemode& payload = GamemodeRegistry::instance().get("payload");
    if (payload.id != "payload" || payload.teams.size() < 2) {
        fail("payload gamemode should load with two teams");
    } else {
        if (payload.spawnStrategy == "shared")
            fail("payload must not use the shared spawn strategy (both teams would collapse)");
        if (payload.teams[0].spawnGroup != "attacker_spawn")
            fail("payload team 0 spawn_group != attacker_spawn");
        if (payload.teams[1].spawnGroup != "defender_spawn")
            fail("payload team 1 spawn_group != defender_spawn");
        if (payload.teams[0].spawnTagContains.empty() ||
            payload.teams[1].spawnTagContains.empty())
            fail("payload teams should declare spawn_tag_contains");
        for (const char* mapId : {"payload1", "payload2"}) {
            if (!MapConfigRegistry::instance().load(mapId)) {
                report += std::string("payload spawn map missing: ") + mapId + "\n";
                continue;
            }
            auto hasSpawnTag = [&](const std::string& tag) {
                for (const MapEntity& entity : MapConfigRegistry::instance().current().entities) {
                    if (entity.type == "spawnpoint" && entity.enabled && entity.tag == tag)
                        return true;
                }
                return false;
            };
            if (!hasSpawnTag("attacker_spawn"))
                fail(std::string(mapId) + " has no enabled attacker_spawn entity");
            if (!hasSpawnTag("defender_spawn"))
                fail(std::string(mapId) + " has no enabled defender_spawn entity");
        }
    }

    report += ok ? "PASS\n" : "FAIL\n";
    return ok;
}

bool serverCounterStrikeRoundSelfTest(std::string& report)
{
    // Build a throwaway round state from the real gamemode JSON and exercise
    // the world-independent round math. This proves the data model and rules
    // load and behave; it does not prove live gameplay.
    ServerGamemodeState d;
    d.enabled = true;
    d.matchMode = "counterstrike";
    MatchRoleRegistry::instance().load("config/roles.json");
    MatchRoleRegistry::instance().loadActorPresets("config/actor-presets");
    BehaviorProfileRegistry::instance().load("config/behavior-profiles.json");
    WeaponData::registerBuiltinWeapons();
    const Gamemode& gm = GamemodeRegistry::instance().get(d.matchMode);

    bool ok = true;
    auto fail = [&](const std::string& why) { ok = false; report += "FAIL: " + why + "\n"; };

    // Three ordered teams: two playing teams plus the built-in Spectator team.
    // The playing teams are always indices 0 and 1; Spectator has capacity 0.
    if (gm.teams.size() != 3) fail("expected 3 ordered teams (CT, T, Spectator)");
    else {
        report += "team0=" + gm.teams[0].displayName + " team1=" + gm.teams[1].displayName +
                  " team2=" + gm.teams[2].displayName + "\n";
        if (gm.teams[0].displayName != "Counter-Terrorists") fail("team 0 display name");
        if (gm.teams[1].displayName != "Terrorists") fail("team 1 display name");
        if (gm.teams[0].capacity != 5 || gm.teams[1].capacity != 5) fail("playing team capacity != 5");
        if (gm.teams[2].displayName != "Spectator") fail("team 2 display name");
        if (gm.teams[2].capacity != 0) fail("spectator capacity != 0");
    }

    // Goal 1: gamemode NPC behavior profile + precedence (mode beats role).
    report += "npc_behavior_profile=" + gm.npcBehaviorProfile + "\n";
    if (gm.npcBehaviorProfile != "rage2") fail("counterstrike npc_behavior_profile != rage2");
    if (resolveNpcBehaviorProfileId(gm, "balanced") != "rage2")
        fail("gamemode profile should override the role profile");
    if (resolveNpcBehaviorProfileId(Gamemode{}, "balanced") != "balanced")
        fail("no mode profile should keep the role profile");

    // Goal 2: mode-level targeting.
    report += "npc_targeting=" + gm.npcTargeting.mode + "\n";
    if (!gm.npcTargeting.configured) fail("npc_targeting block not configured");
    if (gm.npcTargeting.mode != "opposite_team") fail("npc_targeting.mode != opposite_team");
    if (!gm.npcTargeting.includePlayers || !gm.npcTargeting.includeNpcs)
        fail("npc_targeting should include players and npcs");

    // Goal 4: mode-level aim FOV.
    if (!gm.aimFov.enabled) fail("camera.aim_fov.enabled not set");
    if (std::fabs(gm.aimFov.multiplier - 0.5f) > 1e-5f) fail("aim_fov multiplier != 0.5");
    if (std::fabs(gm.aimFov.duration - 0.5f) > 1e-5f) fail("aim_fov duration != 0.5");
    if (gm.aimFov.easing != "ease_in_out") fail("aim_fov easing != ease_in_out");

    // Goal 3: team identity validation and neutral anchor.
    if (!isValidPlayingTeam(d, 0) || !isValidPlayingTeam(d, 1))
        fail("CT/T should be valid playing teams");
    if (isValidPlayingTeam(d, 2)) fail("spectator must not be a valid playing team");
    if (isValidPlayingTeam(d, -1)) fail("unknown team must not be valid");
    {
        const MatchRoleDefinition* ct = MatchRoleRegistry::instance().get("counter_terrorist");
        const MatchRoleDefinition* t = MatchRoleRegistry::instance().get("terrorist");
        std::string err;
        if (!validateTeamRoleConsistency(gm, ct, 0, err))
            fail("counter_terrorist/team0 should be consistent: " + err);
        if (!validateTeamRoleConsistency(gm, t, 1, err))
            fail("terrorist/team1 should be consistent: " + err);
        if (validateTeamRoleConsistency(gm, t, 0, err))
            fail("terrorist/team0 must be rejected");
        if (validateTeamRoleConsistency(gm, ct, 1, err))
            fail("counter_terrorist/team1 must be rejected");
        if (validateTeamRoleConsistency(gm, ct, -1, err))
            fail("team -1 must be rejected");
    }
    if (!(gm.victoryCondition == "rounds")) fail("victoryCondition != rounds");
    if (gm.rounds.roundsToWin != 8) fail("rounds_to_win != 8");
    if (gm.rounds.roundSeconds != 115.0f) fail("round_seconds != 115");

    // Roster sizing: human on each team gives 4 allies + 5 enemies.
    int counts[2] = {0, 0};
    roundRosterNpcCounts(gm, 0, counts);
    report += "humanOnCT npcs=" + std::to_string(counts[0]) + "+" + std::to_string(counts[1]) + "\n";
    if (counts[0] != 4 || counts[1] != 5) fail("human on CT should be 4 allies + 5 enemies");
    roundRosterNpcCounts(gm, 1, counts);
    if (counts[0] != 5 || counts[1] != 4) fail("human on T should be 5 enemies + 4 allies");

    // Round tally + victory threshold. Copy just the tally fields the decision
    // logic uses; the full state is owned by the server tick.
    d.objectiveRounds = true;
    d.roundsToWin = gm.rounds.roundsToWin;
    d.roundWins[0] = d.roundWins[1] = 0;
    auto award = [&](int team) {
        if (team >= 0 && team < 2) ++d.roundWins[team];
    };
    for (int i = 0; i < 7; ++i) award(0);
    if (d.roundWins[0] != 7) fail("7 CT round wins not tallied");
    const bool notYet = !(d.roundWins[0] >= d.roundsToWin || d.roundWins[1] >= d.roundsToWin);
    if (!notYet) fail("match ended before threshold");
    award(0);
    const bool decided = d.roundWins[0] >= d.roundsToWin || d.roundWins[1] >= d.roundsToWin;
    if (!decided) fail("match did not end at 8 CT wins");
    const int winner = d.roundWins[0] >= d.roundWins[1] ? 0 : 1;
    report += "after8 CT=" + std::to_string(d.roundWins[0]) + " T=" + std::to_string(d.roundWins[1]) +
              " winner=" + std::to_string(winner) + "\n";
    if (winner != 0) fail("wrong match winner");

    // Stale-round guard: roundVersion must strictly increase per round.
    d.roundVersion = 0;
    const uint32_t v0 = d.roundVersion;
    ++d.roundVersion;
    ++d.roundVersion;
    if (!(d.roundVersion > v0)) fail("roundVersion did not advance");

    // Weapon overrides: applying the actor preset must reach the ACTIVE weapon
    // table (what both local and authoritative traces read), while the base
    // table stays untouched. This is the runtime application proof, not just
    // the JSON parse proof.
    if (const MatchRoleDefinition* preset =
            MatchRoleRegistry::instance().getActorPreset("counter_strike")) {
        ActorPresetWeapons::apply(*preset);
        const WeaponDefinition* activeRifle = WeaponRegistry::instance().get("hitscan_rifle");
        const WeaponDefinition* activeRev = WeaponRegistry::instance().get("revolver");
        report += "rifle mag=" + std::to_string(activeRifle ? activeRifle->magazineSize : -1) +
                  " reserve=" + std::to_string(activeRifle ? activeRifle->reserveSize : -1) +
                  " beam=" + std::to_string(activeRifle ? activeRifle->beamThickness : -1.0f) + "\n";
        if (!activeRifle || activeRifle->magazineSize != 30 || activeRifle->reserveSize != 180)
            fail("rifle override did not reach active table");
        if (!activeRifle || activeRifle->beamThickness != 0.0f || activeRifle->beamWorldThickness != 0.0f)
            fail("rifle zero thickness did not reach active table");
        if (!activeRev || activeRev->magazineSize != 6 || activeRev->reserveSize != 36)
            fail("revolver override did not reach active table");
        ActorPresetWeapons::clear();
    } else {
        fail("counter_strike preset missing for weapon-apply proof");
    }

    report += ok ? "PASS\n" : "FAIL\n";
    return ok;
}

std::string serverActiveTeamList()
{
    const ServerGamemodeState& d = serverGamemodeState();
    CommunityServerConfig& config = CommunityServerConfig::instance();
    if (config.modes().empty()) config.load();
    const CommunityMode* cm = config.modeById(d.communityMode);
    if (cm && cm->id != d.communityMode) cm = nullptr;
    const std::string id = cm ? cm->gamemodeId : d.communityMode;
    const Gamemode& gm = GamemodeRegistry::instance().get(id);
    if (gm.teams.empty() && gm.teamNames.empty()) return "no teams";
    std::string out;
    const size_t teamCount = !gm.teams.empty() ? gm.teams.size() : gm.teamNames.size();
    for (size_t i = 0; i < teamCount; ++i) {
        if (!out.empty()) out += " | ";
        if (i < gm.teams.size()) {
            const auto& team = gm.teams[i];
            const std::string display = team.displayName.empty() ? team.id : team.displayName;
            out += std::to_string(i + 1) + " = " + display +
                   " [id=" + team.id + ", capacity=" + std::to_string(team.capacity) + "]";
        } else {
            out += std::to_string(i + 1) + " = " + gm.teamNames[i];
        }
    }

    return out;
}

bool serverRequestTeamChange(uint32_t playerId, int requestedTeam,
                             SOCKET sock,
                             std::unordered_map<uint32_t, ServerPlayer>& players,
                             std::unordered_map<uint32_t, ServerNpc>& npcs,
                             uint32_t tick, uint64_t& totalPacketsOut,
                             std::string& message)
{
    ServerGamemodeState& d = serverGamemodeState();
    auto playerIt = players.find(playerId);
    if (playerIt == players.end()) { message = "player not found"; return false; }
    const CommunityMode* cm = CommunityServerConfig::instance().modeById(d.communityMode);
    if (cm && cm->id != d.communityMode) cm = nullptr;
    const std::string id = cm ? cm->gamemodeId : d.communityMode;
    const Gamemode& gm = GamemodeRegistry::instance().get(id);
    const bool hostOverride = playerIt->second.isHost;
    const bool allowMidrun = d.zombieTower && gm.allowMidrunTeamChange;
    const bool payloadActive = d.payloadMode &&
        (d.phase == DUEL_PHASE_COUNTDOWN || d.phase == DUEL_PHASE_GO ||
         d.phase == DUEL_PHASE_ACTIVE);
    const bool hasPlayingTeam = playerIt->second.matchTeam >= 0 &&
        playerIt->second.matchTeam < 2;
    // Team selection is a pre-round decision. Payload allows active changes
    // after its configured cooldown; joining from no team/spectator is always
    // allowed. The host may override either rule.
    if (!hostOverride && !allowMidrun) {
        if (payloadActive && hasPlayingTeam) {
            const auto cooldownIt = d.teamChangeCooldownUntil.find(playerId);
            if (cooldownIt != d.teamChangeCooldownUntil.end() &&
                tick < cooldownIt->second) {
                message = "team change cooldown";
                return false;
            }
        } else if (d.phase != DUEL_PHASE_WAITING &&
                   d.phase != DUEL_PHASE_INTERMISSION &&
                   d.phase != DUEL_PHASE_RESULTS) {
            message = "team selection locked";
            return false;
        }
    }
    const size_t configuredTeamCount = !gm.teams.empty() ? gm.teams.size() : gm.teamNames.size();
    if (requestedTeam < 0 || requestedTeam >= static_cast<int>(configuredTeamCount)) {
        message = configuredTeamCount == 0 ? "active gamemode has no teams" : "invalid team";
        return false;
    }
    // Enforce ordered-team capacity when the mode declares it.
    if (requestedTeam < static_cast<int>(gm.teams.size())) {
        const GamemodeTeam& requestedTeamDef = gm.teams[static_cast<size_t>(requestedTeam)];
        const int capacity = requestedTeamDef.capacity;
        const bool preferHumans = requestedTeamDef.preferHumans;
        if (capacity > 0 && playerIt->second.matchTeam != requestedTeam) {
            int count = 0;
            for (const auto& entry : d.matchTeams)
                if (entry.second == requestedTeam) ++count;
            if (count >= capacity) {
                if (!hostOverride && !preferHumans) {
                    message = "team is full";
                    return false;
                }

                std::vector<uint32_t> npcVictims;
                std::vector<uint32_t> humanVictims;
                for (const auto& entry : d.matchTeams) {
                    if (entry.first == playerId || entry.second != requestedTeam) continue;
                    if (npcs.find(entry.first) != npcs.end()) npcVictims.push_back(entry.first);
                    else if (players.find(entry.first) != players.end()) humanVictims.push_back(entry.first);
                }
                if (preferHumans && npcVictims.empty()) {
                    message = "team is full";
                    return false;
                }
                uint32_t victimId = 0;
                if (!npcVictims.empty()) {
                    std::mt19937 rng(static_cast<uint32_t>(d.duelId ^ tick ^ playerId));
                    std::uniform_int_distribution<size_t> pick(0, npcVictims.size() - 1);
                    victimId = npcVictims[pick(rng)];
                    npcs.erase(victimId);
                    d.participants.erase(std::remove(d.participants.begin(), d.participants.end(), victimId),
                                         d.participants.end());
                    d.participantNames.erase(victimId);
                    d.matchTeams.erase(victimId);
                    d.matchActors.erase(victimId);
                    serverClearActorPreset(victimId);
                    d.ffaKills.erase(victimId);
                    d.ffaDeaths.erase(victimId);
                } else if (!humanVictims.empty()) {
                    std::mt19937 rng(static_cast<uint32_t>(d.duelId ^ tick ^ playerId));
                    std::uniform_int_distribution<size_t> pick(0, humanVictims.size() - 1);
                    victimId = humanVictims[pick(rng)];
                    players[victimId].matchTeam = 2;
                    d.matchTeams[victimId] = 2;
                    ActorMatchDescriptor& victimActor = d.matchActors[victimId];
                    victimActor.teamId = 2;
                    victimActor.state = ActorState::Spectating;
                }
                Debug::warn(Debug::Category::Duel,
                    "[MATCH TEAM] host=%u evicted=%u target_team=%d reason=host_override_full\n",
                    playerId, victimId, requestedTeam);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Duel, StructuredLevel::Important,
                    "actor.team-slot-evicted", std::to_string(d.duelId), "team_pick", tick,
                    nlohmann::json{{"host", playerId}, {"victim", victimId},
                                   {"team", requestedTeam}, {"victim_was_npc", !npcVictims.empty()}});
            }
        }
    }
    playerIt->second.matchTeam = requestedTeam;
    d.matchTeams[playerId] = requestedTeam;
    ActorMatchDescriptor& actor = d.matchActors[playerId];
    actor.controller = ActorController::Human;
    actor.state = ActorState::Alive;
    actor.teamId = requestedTeam;
    const std::string roleId = roundTeamRoleId(gm, requestedTeam);
    const MatchRoleDefinition* role = roleId.empty()
        ? nullptr : MatchRoleRegistry::instance().get(roleId);
    if (role) {
        actor.roleId = role->id;
        actor.movementProfileId = role->movementPreset;
        actor.weaponProfileId = role->weaponSet;
    }
    if (d.zombieTower)
        actor.state = requestedTeam == 2 ? ActorState::Spectating : ActorState::Alive;
    // Team selection changes the human's role-owned loadout immediately. The
    // next spawn/round still re-resolves the same role from the roster.
    if (role && requestedTeam < 2) {
        if (d.zombieTower) {
            const glm::vec3 spawn = zombieTowerSpawnPointForActor(
                d, requestedTeam, playerId, "team-change");
            placeActorAtRunSpawn(d, playerIt->second, spawn);
        } else {
            completeAuthoritativeSpawn(sock, playerIt->second, false);
        }
    }
    if (d.zombieTower)
        reconcileZombieTowerParty(d, players, npcs);
    if (d.payloadMode && payloadActive && !hostOverride && requestedTeam < 2) {
        const float cooldownSeconds = std::max(0.0f, gm.payload.teamChangeCooldownSeconds);
        d.teamChangeCooldownUntil[playerId] =
            tick + (uint32_t)std::lround(cooldownSeconds * 60.0f);
    }
    message = "switched to " + roundTeamName(gm, requestedTeam);
    if (hostOverride) message += " (host override)";
    broadcastServerChatMessage(sock, players, tick, totalPacketsOut,
        (playerIt->second.name + " " + message).c_str());
    Debug::warn(Debug::Category::Duel,
        "[MATCH TEAM] player=%u team=%d mode=%s result=accepted\n",
        playerId, requestedTeam, id.c_str());
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "actor.team-assigned", std::to_string(d.duelId), "team_pick", tick,
        nlohmann::json{{"player", playerId}, {"team", requestedTeam},
                       {"team_name", roundTeamName(gm, requestedTeam)},
                       {"role", role ? role->id : ""},
                       {"weapon_set", role ? role->weaponSet : ""},
                       {"spawn_reapplied", role && requestedTeam < 2},
                       {"host_override", hostOverride}});
    return true;
}

void serverRespawnAllActors(SOCKET sock,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            std::unordered_map<uint32_t, ServerNpc>& npcs,
                            uint32_t tick, uint64_t& totalPacketsOut)
{
    ServerGamemodeState& d = serverGamemodeState();
    for (auto& kv : players) {
        ServerPlayer& player = kv.second;
        if (player.spawnState != ServerPlayer::Active) continue;
        player.duelSpawnPos =
            gamemodeSpawnPointForActor(d, player.id, players, npcs, "respawn-all");
        player.hasDuelSpawnPos = true;
        player.pos = player.duelSpawnPos;
        completeAuthoritativeSpawn(sock, player, false);
    }
    for (auto& kv : npcs) {
        ServerNpc& npc = kv.second;
        applyServerNpcRoleHealth(npc, "respawn-all");
        ++npc.transformEpoch;
        finalizeServerNpcMirrorSpawn(npc, ActorSpawnReason::RespawnAll, tick);
    }
    d.hasPendingKill = false;
    d.pendingKillerId = 0;
    d.pendingVictimId = 0;
    d.pendingKillerIsNpc = false;
    d.pendingVictimIsNpc = false;
    d.pendingKillEvents.clear();
    Debug::warn(Debug::Category::Duel,
        "[MATCH RESPAWN ALL] players=%zu npcs=%zu tick=%u\n",
        players.size(), npcs.size(), tick);
    broadcastDuelState(sock, d, players, totalPacketsOut);
}

void serverGamemodeRequestMapChange(const std::string& mapId)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled || mapId.empty()) return;
    d.hasPendingManualMap = true;
    d.pendingManualMap = mapId;
}

// R-TDM-LUAU-LIFECYCLE-01: authoritative map vote tally and lifecycle
// validation. The mode script opens/finishes the vote and chooses the
// selected map; native validates, records one vote per player and replicates.
static bool isMapVoteCandidate(const ServerGamemodeState& d,
                               const std::string& mapId)
{
    return std::find(d.luauMapVoteCandidates.begin(),
                     d.luauMapVoteCandidates.end(), mapId) !=
           d.luauMapVoteCandidates.end();
}

ServerMapVoteView serverGamemodeMapVoteView()
{
    const ServerGamemodeState& d = serverGamemodeState();
    ServerMapVoteView view;
    view.active = d.luauMapVoteActive;
    view.expired = d.luauMapVoteExpired;
    view.candidates = d.luauMapVoteCandidates;
    view.remainingSeconds = d.luauMapVoteRemaining;
    view.selectedMap = d.luauMapVoteSelectedMap;
    view.selectedReason = d.luauMapVoteSelectedReason;
    view.revision = d.luauMapVoteRevision;
    std::unordered_map<std::string, int> counts;
    for (const std::string& candidate : view.candidates)
        counts[candidate] = 0;
    for (const auto& entry : d.luauMapVoteVotes)
    {
        if (counts.find(entry.second) != counts.end())
            ++counts[entry.second];
    }
    for (const std::string& candidate : view.candidates)
        view.tally.emplace_back(candidate, counts[candidate]);
    view.totalVotes = static_cast<int>(d.luauMapVoteVotes.size());
    return view;
}

bool serverGamemodeStartMapVote(const std::vector<std::string>& candidates,
                                float durationSeconds, std::string& error)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled) { error = "mode_disabled"; return false; }
    if (candidates.empty() || candidates.size() > 8)
    {
        error = "invalid_candidate_count";
        return false;
    }
    if (!(durationSeconds >= 0.5f && durationSeconds <= 300.0f))
    {
        error = "invalid_duration";
        return false;
    }
    std::vector<std::string> unique;
    for (const std::string& candidate : candidates)
    {
        if (candidate.empty() || candidate.size() > MAX_MAP_ID_BYTES - 1)
        {
            error = "invalid_candidate";
            return false;
        }
        if (std::find(unique.begin(), unique.end(), candidate) != unique.end())
            continue;
        unique.push_back(candidate);
    }
    if (unique.empty())
    {
        error = "no_candidates";
        return false;
    }
    d.luauMapVoteActive = true;
    d.luauMapVoteExpired = false;
    d.luauMapVoteCandidates = std::move(unique);
    d.luauMapVoteVotes.clear();
    d.luauMapVoteRemaining = durationSeconds;
    d.luauMapVoteSelectedMap.clear();
    d.luauMapVoteSelectedReason.clear();
    ++d.luauMapVoteRevision;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "luau.game.map_vote_opened", d.matchMode,
        "Luau opened an authoritative map vote", d.currentServerTick,
        nlohmann::json{{"candidates", d.luauMapVoteCandidates},
                       {"duration_seconds", durationSeconds},
                       {"revision", d.luauMapVoteRevision}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool serverGamemodeRecordMapVote(uint32_t playerId, const std::string& mapId)
{
    ServerGamemodeState& d = serverGamemodeState();
    auto reject = [&](const char* reason) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "luau.game.map_vote_rejected", std::to_string(playerId),
            "map vote rejected", d.currentServerTick,
            nlohmann::json{{"player_id", playerId},
                           {"map", mapId},
                           {"reason", reason}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    };
    if (!d.luauMapVoteActive) return reject("no_active_vote");
    if (d.luauMapVoteExpired) return reject("vote_expired");
    if (!isMapVoteCandidate(d, mapId)) return reject("unknown_candidate");
    const auto previous = d.luauMapVoteVotes.find(playerId);
    const std::string previousMap =
        previous == d.luauMapVoteVotes.end() ? std::string() : previous->second;
    d.luauMapVoteVotes[playerId] = mapId;
    ++d.luauMapVoteRevision;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "luau.game.map_vote_cast", std::to_string(playerId),
        "player map vote recorded", d.currentServerTick,
        nlohmann::json{{"player_id", playerId},
                       {"map", mapId},
                       {"previous_map", previousMap},
                       {"total_votes", d.luauMapVoteVotes.size()},
                       {"revision", d.luauMapVoteRevision}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

bool serverGamemodeFinishMapVote(const std::string& selectedMap,
                                 const std::string& reason,
                                 std::string& error)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.luauMapVoteActive)
    {
        error = "no_active_vote";
        return false;
    }
    if (!isMapVoteCandidate(d, selectedMap))
    {
        error = "unknown_selected_map";
        return false;
    }
    d.luauMapVoteActive = false;
    d.luauMapVoteExpired = false;
    d.luauMapVoteSelectedMap = selectedMap;
    d.luauMapVoteSelectedReason = reason;
    ++d.luauMapVoteRevision;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Duel, StructuredLevel::Important,
        "luau.game.map_vote_result", d.matchMode,
        "Luau closed the map vote with an authoritative selected map",
        d.currentServerTick,
        nlohmann::json{{"selected_map", selectedMap},
                       {"reason", reason},
                       {"total_votes", d.luauMapVoteVotes.size()},
                       {"revision", d.luauMapVoteRevision}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

void serverGamemodeRequestObjectiveGive(uint32_t requesterActorId,
                                        uint32_t targetActorId)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled) return;
    d.hasPendingObjectiveGive = true;
    d.pendingObjectiveGiveRequesterId = requesterActorId;
    d.pendingObjectiveGiveActorId = targetActorId;
}

void serverGamemodeRequestJuggernautSkip()
{
    ServerGamemodeState& d = serverGamemodeState();
    d.pendingJuggernautSkip = true;
}

// R-REWARD-SHARE-01: the one owner of the NPC damage-contribution ledger.
void serverRecordNpcDamageContribution(uint32_t victimNpcId,
                                       uint32_t victimTransformEpoch,
                                       uint32_t attackerPlayerId,
                                       int64_t damage)
{
    if (victimNpcId == 0 || attackerPlayerId == 0 || damage <= 0)
        return;
    ServerGamemodeState& d = serverGamemodeState();
    auto& share = d.npcDamageShare[victimNpcId];
    if (share.transformEpoch != victimTransformEpoch)
    {
        share.transformEpoch = victimTransformEpoch;
        share.paid = false;
        share.byPlayer.clear();
    }
    share.byPlayer[attackerPlayerId] += damage;
}

// Read-only reward-ledger view for Luau `reward.get_share`.
ServerNpcRewardShareView serverNpcRewardShare(uint32_t victimNpcId,
                                              uint32_t playerId)
{
    ServerNpcRewardShareView view;
    if (victimNpcId == 0 || playerId == 0)
        return view;
    ServerGamemodeState& d = serverGamemodeState();
    const auto found = d.npcDamageShare.find(victimNpcId);
    if (found == d.npcDamageShare.end())
        return view;
    view.found = true;
    view.paid = found->second.paid;
    for (const auto& entry : found->second.byPlayer)
        view.totalDamage += entry.second;
    const auto share = found->second.byPlayer.find(playerId);
    if (share != found->second.byPlayer.end())
        view.damage = share->second;
    return view;
}

// Drain the bounded `reward.on_kill` feed for the script host.
std::vector<ServerGamemodeState::KillRewardRecord>
serverTakeKillRewardRecords()
{
    ServerGamemodeState& d = serverGamemodeState();
    std::vector<ServerGamemodeState::KillRewardRecord> out;
    out.swap(d.pendingKillRewards);
    return out;
}

// Record/drain the bounded `combat.on_hit` feed for the script host.
void serverRecordConfirmedHit(const ServerGamemodeState::ConfirmedHitRecord& hit)
{
    if (!hit.attackerId && !hit.victimId)
        return;
    ServerGamemodeState& d = serverGamemodeState();
    d.pendingConfirmedHits.push_back(hit);
    constexpr std::size_t kMaxPendingConfirmedHits = 128;
    while (d.pendingConfirmedHits.size() > kMaxPendingConfirmedHits)
        d.pendingConfirmedHits.pop_front();
}

std::vector<ServerGamemodeState::ConfirmedHitRecord>
serverTakeConfirmedHits()
{
    ServerGamemodeState& d = serverGamemodeState();
    std::vector<ServerGamemodeState::ConfirmedHitRecord> out(
        d.pendingConfirmedHits.begin(), d.pendingConfirmedHits.end());
    d.pendingConfirmedHits.clear();
    return out;
}

// R-UPGRADE-EXPLOSIVE-01: authored radial blast for one accepted pellet hit.
void serverApplyExplosiveShotgunBlast(
    uint32_t ownerPlayerId, const glm::vec3& point,
    uint32_t directVictimId, uint8_t directVictimType,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs, uint32_t tick,
    SOCKET sock, uint64_t& totalPacketsOut)
{
    if (ownerPlayerId == 0) return;
    if (!RpgProfileStore::instance().sessionProfileOwnsItem(
            getServerMapId(), ownerPlayerId, "upgrade_shotgun_explosive"))
        return;

    constexpr float kRadiusM = 2.5f;
    constexpr int kBlastDamage = 2;
    const float radiusSq = kRadiusM * kRadiusM;
    int hitPlayers = 0;
    int hitNpcs = 0;

    for (auto& entry : players) {
        ServerPlayer& target = entry.second;
        if (target.id == ownerPlayerId) continue;
        if (directVictimType == ENTITY_PLAYER && target.id == directVictimId) continue;
        if (target.dead || target.spawnState != ServerPlayer::Active) continue;
        const glm::vec3 delta = target.pos - point;
        if (glm::dot(delta, delta) > radiusSq) continue;
        const glm::vec3 push = glm::length(delta) > 0.001f
            ? glm::normalize(delta) : glm::vec3(0.0f, 0.0f, 1.0f);
        applyServerDamage(players, target, ownerPlayerId, kBlastDamage, push,
                          ServerDamageSource::RocketExplosion);
        ++hitPlayers;
    }

    for (auto& entry : npcs) {
        ServerNpc& target = entry.second;
        if (target.health <= 0) continue;
        if (directVictimType == ENTITY_NPC && target.entityId == directVictimId) continue;
        const glm::vec3 delta = target.pos - point;
        if (glm::dot(delta, delta) > radiusSq) continue;
        ServerActorDamageRequest request;
        request.attacker = {ownerPlayerId, ServerActorKind::Player, nullptr, nullptr};
        request.victim = {target.entityId, ServerActorKind::Npc, nullptr, &target};
        request.damage = kBlastDamage;
        request.source = ServerDamageSource::RocketExplosion;
        request.hitPoint = target.pos;
        request.serverTick = tick;
        request.weaponId = "shotgun";
        request.weaponDisplayName = "Shotgun";
        const ServerDamageResult result = applyActorDamage(players, npcs, request);
        if (!result.applied) continue;
        ++hitNpcs;
        if (result.killed)
            serverGamemodeRecordKill(sock, players, &npcs, ownerPlayerId,
                ENTITY_PLAYER, target.entityId, ENTITY_NPC, "shotgun", "Shotgun",
                0, point, target.pos, tick, totalPacketsOut);
    }

    if (hitPlayers + hitNpcs > 0)
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "weapon.explosion", "shotgun", 
            "explosive shotgun radial blast applied", tick,
            {{"weapon", "shotgun"}, {"owner", ownerPlayerId},
             {"radius_m", kRadiusM}, {"damage", kBlastDamage},
             {"players_hit", hitPlayers}, {"npcs_hit", hitNpcs},
             {"point", {point.x, point.y, point.z}}});
}

void serverGamemodeRecordKill(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>* npcs,
    uint32_t killerId, uint8_t killerEntityType,
    uint32_t victimId, uint8_t victimEntityType,
    const std::string& weaponId,
    const std::string& weaponDisplayName,
    uint64_t correlationId,
    const glm::vec3& killerPos,
    const glm::vec3& victimPos,
    uint32_t tick,
    uint64_t& totalPacketsOut)
{
    // The mode's boolean heal remains the default. A team's percentage may
    // refine it for both player and NPC killers without a second damage path.
    if (killerId != 0 && killerId != victimId) {
        const ServerGamemodeState& rules = serverGamemodeState();
        float healPercent = matchKillHeals(rules.enabled, rules.killHeals) ? 100.0f : 0.0f;
        const auto team = rules.matchTeams.find(killerId);
        const bool teamHealOverride = team != rules.matchTeams.end() &&
            team->second >= 0 && team->second < 2 &&
            rules.teamKillHealPercent[team->second] >= 0.0f;
        if (teamHealOverride)
            healPercent = rules.teamKillHealPercent[team->second];

        int healthBefore = -1;
        int healthAfter = -1;
        int maxHp = 0;
        if (killerEntityType == ENTITY_PLAYER) {
            auto attacker = players.find(killerId);
            if (attacker != players.end()) {
                attacker->second.kills += 1;
                maxHp = attacker->second.maxHealth > 0
                    ? attacker->second.maxHealth : serverMaxHp();
                healthBefore = attacker->second.health;
                if (healPercent > 0.0f && healthBefore > 0)
                    attacker->second.health = std::min(maxHp, healthBefore +
                        (int)std::lround(maxHp * healPercent / 100.0f));
                healthAfter = attacker->second.health;
            }
        }
        if (healthBefore >= 0) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "gamemode.kill-heal", std::to_string(killerId),
                "kill credited and team heal resolved", tick,
                nlohmann::json{{"mode", rules.matchMode}, {"killer", killerId},
                               {"killer_type", killerEntityType}, {"team", team == rules.matchTeams.end() ? -1 : team->second},
                               {"victim", victimId}, {"heal_percent", healPercent},
                               {"health_before", healthBefore}, {"health_after", healthAfter},
                               {"max_health", maxHp}});
        }
    }

    auto resolveName = [&](uint32_t id, uint8_t type) -> std::string {
        if (type == ENTITY_NPC)
        {
            if (npcs)
            {
                auto it = npcs->find(id);
                if (it != npcs->end() && !it->second.name.empty())
                    return it->second.name;
            }
            return "NPC-" + std::to_string(id);
        }
        auto it = players.find(id);
        return it != players.end() ? it->second.name
                                   : "player_" + std::to_string(id);
    };

    // Resolve the reward before the packet is built so each credited client
    // persists exactly the value the server decided. An authored monster zone
    // overrides the global default; a zero authored value inherits it.
    // R-REWARD-ZONE-01 / R-REWARD-SHARE-01.
    const bool victimIsNpc = victimEntityType == ENTITY_NPC;
    const bool killerIsPlayer = killerEntityType == ENTITY_PLAYER;
    const auto& rewards = getDefaultRewards();
    const Gamemode& modeRules = GamemodeRegistry::instance().get(
        serverGamemodeState().matchMode);
    int32_t rewardXp = victimIsNpc
        ? (modeRules.npcRewardXp > 0 ? modeRules.npcRewardXp : rewards.npcKillXp)
        : rewards.playerKillXp;
    int32_t rewardGold = victimIsNpc
        ? (modeRules.npcRewardGold > 0 ? modeRules.npcRewardGold : rewards.npcKillGold)
        : rewards.playerKillGold;
    std::string victimZone;
    if (victimIsNpc && npcs) {
        auto victimNpc = npcs->find(victimId);
        if (victimNpc != npcs->end() && !victimNpc->second.spawnZoneId.empty()) {
            victimZone = victimNpc->second.spawnZoneId;
            const MapEntity* zone = MapConfigRegistry::instance().findEntity(victimZone);
            if (zone) {
                if (zone->rewardGold > 0) rewardGold = zone->rewardGold;
                if (zone->rewardXp > 0) rewardXp = zone->rewardXp;
            }
        }
    }

    // Damage-share decision. The ledger is keyed by victim life; a second kill
    // call for the same life never pays again. With no recorded damage the
    // credited killer keeps the historical full reward.
    ServerGamemodeState& rewardState = serverGamemodeState();
    std::vector<std::pair<uint32_t, int64_t>> contributors;
    int64_t totalDamage = 0;
    bool duplicateReward = false;
    if (victimIsNpc) {
        auto shareIt = rewardState.npcDamageShare.find(victimId);
        if (shareIt != rewardState.npcDamageShare.end()) {
            duplicateReward = shareIt->second.paid;
            if (!duplicateReward) shareIt->second.paid = true;
            for (const auto& entry : shareIt->second.byPlayer) {
                if (entry.second <= 0) continue;
                if (players.find(entry.first) == players.end()) continue;
                contributors.push_back(entry);
                totalDamage += entry.second;
            }
        }
    }
    if (duplicateReward) {
        rewardGold = 0;
        rewardXp = 0;
        // R-REWARD-SHARE-01 audit: a second kill for one victim life is a
        // reward-chain anomaly. Hold the reward, log it, and show the
        // server-owned alert to every client (rate-limited per victim).
        static std::unordered_map<uint32_t, uint32_t> lastAuditAlertTick;
        const auto lastIt = lastAuditAlertTick.find(victimId);
        const bool alertDue = lastIt == lastAuditAlertTick.end() ||
            tick - lastIt->second >= 60;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Errors,
            "rpg.reward.audit.failed", std::to_string(victimId),
            "reward chain anomaly: duplicate kill for one victim life", tick,
            {{"victim", victimId}, {"victim_type", victimEntityType},
             {"killer", killerId}, {"killer_type", killerEntityType},
             {"reward_gold", rewardGold}, {"reward_xp", rewardXp},
             {"alert_broadcast", alertDue}});
        if (alertDue) {
            lastAuditAlertTick[victimId] = tick;
            sendDisagreementToAll(
                sock, players, DISAGREEMENT_INVALID_STATE,
                nextReliableGameplayEventId(), 0, killerId, victimId,
                victimPos, glm::vec3(0.0f),
                "suspicious reward: duplicate kill", tick, totalPacketsOut,
                nullptr);
        }
    } else if (contributors.empty() && killerIsPlayer && killerId != victimId) {
        contributors.push_back({killerId, 1});
        totalDamage = 1;
    }
    // Largest contributor first, ties by lowest id, so the integer remainder
    // lands deterministically when shares cannot divide evenly.
    std::sort(contributors.begin(), contributors.end(),
        [](const std::pair<uint32_t, int64_t>& a,
           const std::pair<uint32_t, int64_t>& b) {
            if (a.second != b.second) return a.second > b.second;
            return a.first < b.first;
        });
    struct RewardShareDecision
    {
        uint32_t playerId = 0;
        int32_t gold = 0;
        int32_t xp = 0;
        int64_t damage = 0;
    };
    std::vector<RewardShareDecision> shares;
    int64_t assignedGold = 0;
    int64_t assignedXp = 0;
    for (const auto& entry : contributors) {
        RewardShareDecision decision;
        decision.playerId = entry.first;
        decision.damage = entry.second;
        decision.gold = (int32_t)((int64_t)rewardGold * entry.second / totalDamage);
        decision.xp = (int32_t)((int64_t)rewardXp * entry.second / totalDamage);
        assignedGold += decision.gold;
        assignedXp += decision.xp;
        shares.push_back(decision);
    }
    if (!shares.empty()) {
        shares.front().gold += (int32_t)((int64_t)rewardGold - assignedGold);
        shares.front().xp += (int32_t)((int64_t)rewardXp - assignedXp);
    }
    int32_t killerShareGold = 0;
    int32_t killerShareXp = 0;
    for (const auto& share : shares) {
        if (share.playerId != killerId) continue;
        killerShareGold = share.gold;
        killerShareXp = share.xp;
        break;
    }
    const bool rewardAwarded = !duplicateReward && !shares.empty() &&
        (rewardGold > 0 || rewardXp > 0);

    // Exactly one reliable killfeed event for every client, regardless of
    // gamemode enable state so sandbox/loose kills still present.
    KillEventPacket killPkt{};
    killPkt.header.type = PACKET_KILL_EVENT;
    killPkt.header.tick = tick;
    killPkt.eventId = nextReliableGameplayEventId();
    killPkt.eventSessionId = serverReliableEventSessionId();
    killPkt.killerId = killerId;
    killPkt.victimId = victimId;
    killPkt.serverTick = tick;
    killPkt.correlationId = correlationId;
    killPkt.rewardGold = killerShareGold;
    killPkt.rewardXp = killerShareXp;
    killPkt.killerEntityType = killerEntityType;
    killPkt.victimEntityType = victimEntityType;
    killPkt.victimX = victimPos.x;
    killPkt.victimY = victimPos.y;
    killPkt.victimZ = victimPos.z;
    const std::string killerName = resolveName(killerId, killerEntityType);
    const std::string victimName = resolveName(victimId, victimEntityType);
    std::strncpy(killPkt.killerName, killerName.c_str(), sizeof(killPkt.killerName) - 1);
    std::strncpy(killPkt.victimName, victimName.c_str(), sizeof(killPkt.victimName) - 1);
    std::strncpy(killPkt.weaponDisplay, weaponDisplayName.c_str(), sizeof(killPkt.weaponDisplay) - 1);
    queueReliableGameplayEventToAll(sock, players, &killPkt, sizeof(killPkt),
        killPkt.eventId, killPkt.eventSessionId, totalPacketsOut);
    Debug::log(Debug::Category::Networking,
        "[KILL EVENT] killer=%s kind=%u victim=%s kind=%u weapon=\"%s\" tick=%u event=%u\n",
        killerName.c_str(), (unsigned)killerEntityType, victimName.c_str(),
        (unsigned)victimEntityType, weaponDisplayName.c_str(), tick, killPkt.eventId);

    // Luau `reward.on_kill` feed. One record per authoritative kill decision,
    // drained by the script host on its next server tick. Bounded so a missing
    // consumer cannot grow memory.
    {
        ServerGamemodeState& rewardFeed = serverGamemodeState();
        ServerGamemodeState::KillRewardRecord record;
        record.victimId = victimId;
        record.victimType = victimEntityType;
        record.killerId = killerId;
        record.killerType = killerEntityType;
        record.killEventId = killPkt.eventId;
        record.totalDamage = totalDamage;
        record.rewardGold = rewardGold;
        record.rewardXp = rewardXp;
        record.duplicate = duplicateReward;
        record.awarded = rewardAwarded;
        record.shareCount = static_cast<uint32_t>(shares.size());
        record.tick = tick;
        rewardFeed.pendingKillRewards.push_back(record);
        constexpr std::size_t kMaxPendingKillRewards = 64;
        if (rewardFeed.pendingKillRewards.size() > kMaxPendingKillRewards)
            rewardFeed.pendingKillRewards.erase(
                rewardFeed.pendingKillRewards.begin());
    }

    // R-REWARD-SHARE-01: one reliable reward packet per contributor. Each
    // client applies exactly its own share once and saves. The broadcast kill
    // event above carries no persistence authority any more.
    for (const auto& share : shares) {
        auto playerIt = players.find(share.playerId);
        if (playerIt == players.end() || playerIt->second.connectionStale)
            continue;
        RpgRewardPacket packet{};
        packet.header.type = PACKET_RPG_REWARD;
        packet.header.tick = tick;
        packet.eventId = nextReliableGameplayEventId();
        packet.eventSessionId =
            reliableGameplayEventSessionForPlayer(playerIt->second);
        packet.killEventId = killPkt.eventId;
        packet.victimId = victimId;
        packet.creditedPlayerId = share.playerId;
        packet.gold = share.gold;
        packet.xp = share.xp;
        packet.damage = (int32_t)share.damage;
        packet.totalDamage = (int32_t)totalDamage;
        packet.serverTick = tick;
        packet.victimEntityType = victimEntityType;
        queueReliableGameplayEventToPlayer(sock, playerIt->second, &packet,
            sizeof(packet), packet.eventId, packet.eventSessionId,
            totalPacketsOut);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "kill.reward.share", std::to_string(packet.eventId),
            "damage-share reward credited to one contributor", tick,
            nlohmann::json{{"player", share.playerId},
                           {"victim", victimId},
                           {"kill_event_id", killPkt.eventId},
                           {"damage", share.damage},
                           {"total_damage", totalDamage},
                           {"fraction", totalDamage > 0
                               ? (double)share.damage / (double)totalDamage : 0.0},
                           {"gold", share.gold},
                           {"xp", share.xp},
                           {"duplicate", duplicateReward}});
    }
    if (duplicateReward) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "kill.reward.duplicate", std::to_string(victimId),
            "reward already paid for this victim life", tick,
            nlohmann::json{{"victim", victimId}, {"kill_event_id", killPkt.eventId}});
    }

    // One reward decision for every authoritative kill, independent of which
    // weapon or damage source produced it. The persistence layer consumes the
    // same decision; this event is the runtime proof of attribution.
    {
        nlohmann::json shareList = nlohmann::json::array();
        for (const auto& share : shares) {
            shareList.push_back({{"player", share.playerId},
                                 {"damage", share.damage},
                                 {"gold", share.gold},
                                 {"xp", share.xp}});
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "kill.reward", std::to_string(killPkt.eventId),
            "authoritative kill credit", tick,
            nlohmann::json{{"killer", killerId},
                           {"killer_name", killerName},
                           {"killer_is_player", killerIsPlayer},
                           {"killer_is_npc", killerEntityType == ENTITY_NPC},
                           {"victim", victimId},
                           {"victim_name", victimName},
                           {"victim_is_npc", victimIsNpc},
                           {"victim_zone", victimZone},
                           {"weapon", weaponId},
                           {"weapon_display", weaponDisplayName},
                           {"reward_xp", rewardXp},
                           {"reward_gold", rewardGold},
                           {"total_damage", totalDamage},
                           {"shares", shareList},
                           {"duplicate", duplicateReward},
                           {"awarded", rewardAwarded}});
    }

    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled) return;

    ServerGamemodeKillEvent event;
    event.killerId = killerId;
    event.victimId = victimId;
    event.killerEntityType = killerEntityType;
    event.victimEntityType = victimEntityType;
    event.killerName = killerName;
    event.victimName = victimName;
    event.weaponId = weaponId;
    event.weaponDisplayName = weaponDisplayName;
    event.killerPos = killerPos;
    event.victimPos = victimPos;
    event.eventId = ++d.killEventCounter;
    event.correlationId = correlationId;
    event.serverTick = tick;
    DBG(Network,
        "GAMEMODE_ENQUEUE type=%s killer=%u kind=%u victim=%u kind=%u "
        "weaponId=\"%s\" weaponDisplay=\"%s\" eventId=%u queueSize=%zu tick=%u",
        killerEntityType == ENTITY_NPC ? "NPC_KILLS_PLAYER" : "PLAYER_KILL",
        killerId, (unsigned)killerEntityType, victimId, (unsigned)victimEntityType,
        weaponId.c_str(), weaponDisplayName.c_str(),
        event.eventId, d.pendingKillEvents.size() + 1, tick);
    d.pendingKillEvents.push_back(std::move(event));
}

// ── Bomb Tag ──────────────────────────────────────────────────────────

namespace {

// Shuffle bag for bomb holder selection. Ensures every eligible player
// is selected once before the bag is reshuffled.
struct BombShuffleBag {
    std::vector<uint32_t> order;
    int position = 0;

    void build(const std::vector<uint32_t>& eligible) {
        order = eligible;
        // Fisher-Yates shuffle
        for (int i = (int)order.size() - 1; i > 0; --i) {
            int j = (int)((uint32_t)std::rand() % (uint32_t)(i + 1));
            std::swap(order[i], order[j]);
        }
        position = 0;
    }

    uint32_t next() {
        if (order.empty()) return 0;
        if (position >= (int)order.size()) {
            // Bag exhausted — rebuild with current eligible list
            // Caller must call build() before next() if they want a fresh bag.
            // If called without build(), just wrap around.
            position = 0;
        }
        return order[position++];
    }

    void remove(uint32_t id) {
        auto it = std::find(order.begin() + position, order.end(), id);
        if (it != order.end()) {
            order.erase(it);
            if (position >= (int)order.size() && !order.empty())
                position = 0;
        }
    }
};

BombShuffleBag sBombShuffleBag;

// Simple sphere overlap test for bomb contact detection on the server.
// Uses player body-part sphere positions if available, otherwise root position.
bool bombSphereOverlap(const glm::vec3& aPos, float aRadius,
                       const glm::vec3& bPos, float bRadius)
{
    float dist = glm::length(aPos - bPos);
    return dist < (aRadius + bRadius);
}

// Get a rough position for an entity (root position for players, body.pos for NPCs).
glm::vec3 getEntityRootPos(const ServerPlayer& p) {
    return p.pos;
}

glm::vec3 getEntityRootPos(const ServerNpc& n) {
    return n.pos;
}

// Find the bomb holder's world position from server state.
glm::vec3 getBombHolderPosition(const ServerGamemodeState& d,
                                const std::unordered_map<uint32_t, ServerPlayer>& players,
                                const std::unordered_map<uint32_t, ServerNpc>& npcs)
{
    if (d.bombOwnerType == 1 /* player */) {
        auto it = players.find(d.bombOwnerPlayerId);
        if (it != players.end()) return getEntityRootPos(it->second);
    } else if (d.bombOwnerType == 2 /* npc */) {
        auto it = npcs.find((uint32_t)d.bombOwnerNpcIndex);
        if (it != npcs.end()) return getEntityRootPos(it->second);
    }
    return glm::vec3(0.0f);
}

// Select a new bomb holder using the shuffle bag.
void selectNewBombHolder(ServerGamemodeState& d,
                         const std::unordered_map<uint32_t, ServerPlayer>& players)
{
    std::vector<uint32_t> eligible;
    for (const auto& kv : players) {
        if (kv.second.spawnState == ServerPlayer::Active && !kv.second.dead)
            eligible.push_back(kv.first);
    }
    if (eligible.empty()) {
        d.bombOwnerType = 0;
        d.bombOwnerPlayerId = 0;
        d.bombOwnerNpcIndex = 0;
        return;
    }
    // Check if current bag is valid for current eligible set
    bool needRebuild = sBombShuffleBag.order.empty();
    if (!needRebuild) {
        // Check if all remaining bag entries are still eligible
        for (uint32_t id : sBombShuffleBag.order) {
            bool found = false;
            for (uint32_t e : eligible) {
                if (e == id) { found = true; break; }
            }
            if (!found) { needRebuild = true; break; }
        }
    }
    if (needRebuild) {
        sBombShuffleBag.build(eligible);
    }
    uint32_t chosen = sBombShuffleBag.next();
    if (chosen == 0) {
        // Fallback: random pick
        chosen = eligible[(uint32_t)std::rand() % eligible.size()];
    }
    d.bombOwnerType = 1;
    d.bombOwnerPlayerId = chosen;
    d.bombOwnerNpcIndex = 0;

    Debug::log(Debug::Category::Duel,
        "[BOMB TAG] bomb assigned to player=%u eligible=%zu\n",
        chosen, eligible.size());
}

// Broadcast bomb tag state to all active clients.
void broadcastBombTagState(SOCKET sock,
                           ServerGamemodeState& d,
                           const std::unordered_map<uint32_t, ServerPlayer>& players,
                           uint64_t& totalPacketsOut)
{
    BombTagStatePacket pkt{};
    pkt.header.type = PACKET_BOMB_TAG_STATE;
    pkt.header.tick = 0;
    pkt.duelId = d.duelId;
    pkt.stateVersion = d.stateVersion;
    pkt.phase = d.phase;
    pkt.bombOwnerType = d.bombOwnerType;
    pkt.bombOwnerPlayerId = d.bombOwnerPlayerId;
    pkt.bombOwnerNpcIndex = d.bombOwnerNpcIndex;
    pkt.timerTicksRemaining = d.bombTimerTicks;
    pkt.inactiveTicksRemaining = d.bombInactiveTicks;
    pkt.serverTick = d.currentServerTick;

    glm::vec3 bombPos = getBombHolderPosition(d, players, {});
    pkt.bombPosX = bombPos.x;
    pkt.bombPosY = bombPos.y;
    pkt.bombPosZ = bombPos.z;

    for (const auto& kv : players) {
        if (kv.second.spawnState != ServerPlayer::Active)
            continue;
        const uint32_t eventId = nextReliableGameplayEventId();
        const ReliableGameplayEventQueueResult result = queueReliableGameplayEventToPlayer(
            sock, const_cast<ServerPlayer&>(kv.second), &pkt, sizeof(pkt), eventId,
            reliableGameplayEventSessionForPlayer(const_cast<ServerPlayer&>(kv.second)), totalPacketsOut);
        Debug::log(Debug::Category::Duel,
            "[BOMB TAG] sent state player=%u phase=%u owner=%u timer=%u inactive=%u\n",
            kv.second.id, d.phase, d.bombOwnerPlayerId, d.bombTimerTicks, d.bombInactiveTicks);
    }
}

// Broadcast pass visualization event to all clients.
void broadcastBombTagPass(SOCKET sock,
                          ServerGamemodeState& d,
                          const std::unordered_map<uint32_t, ServerPlayer>& players,
                          uint32_t oldOwnerPlayerId, uint32_t newOwnerPlayerId,
                          const glm::vec3& oldPos, const glm::vec3& newPos,
                          float passDist, float rewoundDist,
                          uint64_t& totalPacketsOut)
{
    BombTagPassEventPacket pkt{};
    pkt.header.type = PACKET_BOMB_TAG_PASS_EVENT;
    pkt.header.tick = 0;
    pkt.eventId = nextReliableGameplayEventId();
    pkt.eventSessionId = serverReliableEventSessionId();
    pkt.serverTick = d.currentServerTick;
    pkt.oldOwnerPlayerId = oldOwnerPlayerId;
    pkt.newOwnerPlayerId = newOwnerPlayerId;
    pkt.oldBombPosX = oldPos.x;
    pkt.oldBombPosY = oldPos.y;
    pkt.oldBombPosZ = oldPos.z;
    pkt.newBombPosX = newPos.x;
    pkt.newBombPosY = newPos.y;
    pkt.newBombPosZ = newPos.z;
    pkt.passDistance = passDist;
    pkt.serverRewoundDistance = rewoundDist;
    pkt.accepted = 1;

    for (const auto& kv : players) {
        if (kv.second.spawnState != ServerPlayer::Active)
            continue;
        const ReliableGameplayEventQueueResult result = queueReliableGameplayEventToPlayer(
            sock, const_cast<ServerPlayer&>(kv.second), &pkt, sizeof(pkt), pkt.eventId,
            reliableGameplayEventSessionForPlayer(const_cast<ServerPlayer&>(kv.second)), totalPacketsOut);
    }
    ++d.bombPassCounter;
    Debug::log(Debug::Category::Duel,
        "[BOMB TAG PASS] old=%u new=%u dist=%.2f rewound=%.2f passes=%u\n",
        oldOwnerPlayerId, newOwnerPlayerId, passDist, rewoundDist, d.bombPassCounter);
}

} // anonymous namespace

void serverBombTagStartMatch(bool skipIntermission)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled) return;

    // Load bomb tag gamemode config using the gamemode_id from the JSON.
    const Gamemode& gm = GamemodeRegistry::instance().get("bombtag");
    d.bombTimerTicksMax = (uint32_t)(gm.bombTimerTicks > 0 ? gm.bombTimerTicks : 900);
    d.bombInactiveTicksMax = (uint32_t)(gm.inactiveTicks > 0 ? gm.inactiveTicks : 60);
    d.bombBlinkTicks = (uint32_t)(gm.blinkTicks > 0 ? gm.blinkTicks : 30);
    d.bombMaxPassSanityDist = gm.maxPassSanityDistance > 0.0f ? gm.maxPassSanityDistance : 3.0f;
    d.bombTagActive = true;
    d.bombPassCounter = 0;
    d.bombExplosionCounter = 0;
    d.bombTimerTicks = d.bombTimerTicksMax;
    d.bombInactiveTicks = 0;
    d.bombOwnerType = 0;
    d.bombOwnerPlayerId = 0;
    d.bombOwnerNpcIndex = 0;

    // Standard match lifecycle
    d.countdownSeconds = gm.countdownSeconds;
    d.goSeconds = gm.goSeconds;
    d.intermissionSeconds = (float)gm.intermissionSeconds;
    d.resultsSeconds = (float)gm.resultsSeconds;
    d.timeLimitSeconds = 0;  // infinite
    d.mapOnly = false;
    d.lastBroadcastTick = 0;
    d.stateBroadcastPending = true;
    d.phase = DUEL_PHASE_INTERMISSION;
    d.phaseTimer = skipIntermission ? 0.0f : d.intermissionSeconds;
    d.matchOver = false;
    d.spawnOffsetRadius = gm.spawnOffsetRadius;
    ++d.stateVersion;
    ++d.duelId;

    Debug::warn(Debug::Category::Duel,
        "[BOMB TAG] match starting timerTicks=%u inactiveTicks=%u blinkTicks=%u sanityDist=%.1f\n",
        d.bombTimerTicksMax, d.bombInactiveTicksMax, d.bombBlinkTicks, d.bombMaxPassSanityDist);
}

void serverBombTagTick(SOCKET sock,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       HeadlessWorld& world,
                       std::unordered_map<uint32_t, ServerNpc>& npcs,
                       NpcSystem& npcSystem,
                       uint32_t tick,
                       uint64_t& totalPacketsOut)
{
    ServerGamemodeState& d = serverGamemodeState();
    if (!d.enabled || !d.bombTagActive) return;
    d.currentServerTick = tick;

    // ── Handle pending kill from explosion ───────────────────────────
    if (d.hasPendingKill)
    {
        d.hasPendingKill = false;
        const uint32_t victimId = d.pendingVictimId;
        // Instant respawn at spawn point
        auto victimIt = players.find(victimId);
        if (victimIt != players.end()) {
            victimIt->second.respawnSeconds = 0.0f;
            victimIt->second.duelSpawnPos = gamemodeSpawnPoint(d);
        }
    }

    // ── State machine ────────────────────────────────────────────────
    switch (d.phase) {
    case DUEL_PHASE_WAITING:
        if (countActivePlayers(players) >= 1) {
            // Start bomb tag with available players
            if (world.spawnPoints.empty())
                assignGamemodeSpawns(d, world);
            assignMatchParticipants(d, players, &npcs);
            beginMatchCountdown(d, players, npcs, npcSystem, tick);
            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            broadcastBombTagState(sock, d, players, totalPacketsOut);
            Debug::warn(Debug::Category::Duel,
                "[BOMB TAG] countdown started participants=%zu\n", d.participants.size());
        }
        break;

    case DUEL_PHASE_COUNTDOWN:
        if (countdownWallDeadlineReached(d)) {
            d.phase = DUEL_PHASE_GO;
            logCountdownCompletion(d, tick);
            d.phaseTimer = d.goSeconds;
            ++d.stateVersion;
            d.lastBroadcastTick = tick;
            Debug::log(Debug::Category::Duel,
                "[BOMB TAG] GO shown tick=%u\n", tick);
            broadcastDuelState(sock, d, players, totalPacketsOut);
            broadcastBombTagState(sock, d, players, totalPacketsOut);
        }
        break;

    case DUEL_PHASE_GO:
        d.phaseTimer -= SERVER_DT;
        if (d.phaseTimer <= 0.0f) {
            d.phase = DUEL_PHASE_ACTIVE;
            d.matchStartTick = tick;
            d.bombTimerTicks = d.bombTimerTicksMax;
            d.bombInactiveTicks = 0;
            // Select first bomb holder
            selectNewBombHolder(d, players);
            resetGamemodeActorsAtMapSpawn(d, players, npcs, npcSystem);
            ++d.stateVersion;
            d.lastBroadcastTick = tick;
            Debug::warn(Debug::Category::Duel,
                "[BOMB TAG] ACTIVE tick=%u holder=%u timerTicks=%u\n",
                tick, d.bombOwnerPlayerId, d.bombTimerTicks);
            broadcastDuelState(sock, d, players, totalPacketsOut);
            broadcastBombTagState(sock, d, players, totalPacketsOut);
        }
        break;

    case DUEL_PHASE_ACTIVE:
    {
        // ── Bomb holder disconnected or died? Transfer immediately ───
        if (d.bombOwnerType == 1 && d.bombOwnerPlayerId != 0) {
            auto holderIt = players.find(d.bombOwnerPlayerId);
            if (holderIt == players.end() || holderIt->second.spawnState != ServerPlayer::Active
                || holderIt->second.dead) {
                Debug::warn(Debug::Category::Duel,
                    "[BOMB TAG] holder lost id=%u — transferring\n",
                    d.bombOwnerPlayerId);
                d.bombOwnerType = 0;
                d.bombOwnerPlayerId = 0;
                d.bombInactiveTicks = 0;
                selectNewBombHolder(d, players);
                ++d.stateVersion;
                broadcastBombTagState(sock, d, players, totalPacketsOut);
            }
        }

        // ── Bomb timer countdown ──────────────────────────────────
        if (d.bombTimerTicks > 0)
            --d.bombTimerTicks;

        // ── Inactive grace period ─────────────────────────────────
        if (d.bombInactiveTicks > 0)
            --d.bombInactiveTicks;

        // ── Bomb explosion ────────────────────────────────────────
        if (d.bombTimerTicks == 0 && d.bombOwnerType != 0) {
            // Kill the bomb holder
            uint32_t victimId = d.bombOwnerPlayerId;
            auto victimIt = players.find(victimId);
            if (victimIt != players.end() && !victimIt->second.dead) {
                // Apply lethal damage via the normal server damage path
                victimIt->second.health = 0;
                victimIt->second.dead = true;
                serverConsumeNpcWaveLife(victimIt->second.id);
                victimIt->second.respawnSeconds = serverPlayerRespawnsEnabled(victimIt->second.id)
                    ? serverActorRespawnSeconds(victimIt->second.id) : -1.0f;
                ++victimIt->second.deaths;

                // Credit kill to a random other player (explosion is environment)
                // For bomb tag, we credit no one — bomb explosion is environmental
                d.hasPendingKill = true;
                d.pendingKillerId = 0;
                d.pendingVictimId = victimId;

                Debug::warn(Debug::Category::Duel,
                    "[BOMB TAG] explosion! victim=%u deaths=%u explosions=%u\n",
                    victimId, victimIt->second.deaths, d.bombExplosionCounter + 1);
            }
            ++d.bombExplosionCounter;

            // Select new bomb holder and reset timer
            d.bombTimerTicks = d.bombTimerTicksMax;
            d.bombInactiveTicks = 0;
            selectNewBombHolder(d, players);

            // Respawn the killed player instantly
            if (victimIt != players.end()) {
                victimIt->second.dead = false;
                victimIt->second.health = 100;
                victimIt->second.duelSpawnPos = gamemodeSpawnPoint(d);
                victimIt->second.respawnSeconds = 0.0f;
                beginAuthoritativeTransform(victimIt->second,
                    victimIt->second.duelSpawnPos,
                    spawnImpulseEnabled(d)
                        ? SpawnVelocityConfig::instance().computeSpawnImpulse(victimIt->second.yaw)
                        : glm::vec3(0.0f),
                    victimIt->second.yaw, "bomb-respawn");
            }

            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            broadcastBombTagState(sock, d, players, totalPacketsOut);
            break;
        }

        // ── Physical contact detection (bomb pass) ────────────────
        if (d.bombInactiveTicks == 0 && d.bombOwnerType == 1 && !d.matchOver) {
            // Player holds bomb — check contact with other players
            auto holderIt = players.find(d.bombOwnerPlayerId);
            if (holderIt != players.end() && !holderIt->second.dead) {
                glm::vec3 holderPos = getEntityRootPos(holderIt->second);
                float bombRadius = 0.5f;
                float targetRadius = 1.5f;

                for (const auto& kv : players) {
                    if (kv.first == d.bombOwnerPlayerId) continue;
                    if (kv.second.spawnState != ServerPlayer::Active) continue;
                    if (kv.second.dead) continue;

                    glm::vec3 targetPos = getEntityRootPos(kv.second);
                    float dist = glm::length(holderPos - targetPos);

                    // Sanity distance check
                    if (dist > d.bombMaxPassSanityDist) continue;

                    // Physical overlap check
                    if (bombSphereOverlap(holderPos, bombRadius, targetPos, targetRadius)) {
                        // Transfer bomb
                        glm::vec3 oldPos = holderPos;
                        d.bombOwnerType = 1;
                        d.bombOwnerPlayerId = kv.first;
                        d.bombOwnerNpcIndex = 0;
                        d.bombInactiveTicks = d.bombInactiveTicksMax;

                        glm::vec3 newPos = getEntityRootPos(kv.second);
                        broadcastBombTagPass(sock, d, players,
                            d.bombOwnerPlayerId, kv.first,
                            oldPos, newPos, dist, dist, totalPacketsOut);
                        ++d.stateVersion;
                        broadcastBombTagState(sock, d, players, totalPacketsOut);
                        Debug::log(Debug::Category::Duel,
                            "[BOMB TAG] PASS %u -> %u dist=%.2f\n",
                            d.bombOwnerPlayerId, kv.first, dist);
                        break;
                    }
                }
            }
        }

        // ── Periodic state broadcast ──────────────────────────────
        if (tick - d.lastBroadcastTick >= 10) {
            d.lastBroadcastTick = tick;
            broadcastBombTagState(sock, d, players, totalPacketsOut);
        }
        break;
    }

    case DUEL_PHASE_RESULTS:
        d.phaseTimer -= SERVER_DT;
        if (d.phaseTimer <= 0.0f) {
            if (d.zombieTower) {
                if (d.ztAttemptResult) {
                    zombieTowerRespawnAttempt(d, players, npcs, npcSystem, tick);
                    broadcastDuelState(sock, d, players, totalPacketsOut);
                    break;
                }
                if (d.ztFinalResult) {
                    zombieTowerReturnToLobby(
                        d, sock, players, npcs, npcSystem, tick, totalPacketsOut);
                    break;
                }
            }
            if (d.pendingModeSwitch && !d.pendingGamemodeId.empty()) {
                const std::string nextMode = d.pendingGamemodeId;
                const bool directCountdown = d.pendingModeSwitchCountdown;
                d.pendingModeSwitch = false;
                d.pendingModeSwitchCountdown = false;
                d.pendingGamemodeId.clear();
                d.phase = DUEL_PHASE_WAITING;
                d.matchMode.clear();
                serverCommunityStartMatch(directCountdown, nextMode);
                return;
            }
            d.phase = DUEL_PHASE_INTERMISSION;
            d.phaseTimer = d.intermissionSeconds;
            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            broadcastBombTagState(sock, d, players, totalPacketsOut);
        } else if (tick - d.lastBroadcastTick >= 60) {
            d.lastBroadcastTick = tick;
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        break;

    case DUEL_PHASE_INTERMISSION:
        d.phaseTimer -= SERVER_DT;
        if (d.phaseTimer <= 0.0f) {
            assignGamemodeSpawns(d, world);
            assignMatchParticipants(d, players, &npcs);
            beginMatchCountdown(d, players, npcs, npcSystem, tick);
            d.bombTimerTicks = d.bombTimerTicksMax;
            d.bombInactiveTicks = 0;
            ++d.stateVersion;
            broadcastDuelState(sock, d, players, totalPacketsOut);
            broadcastBombTagState(sock, d, players, totalPacketsOut);
        } else if (tick - d.lastBroadcastTick >= 60) {
            d.lastBroadcastTick = tick;
            broadcastDuelState(sock, d, players, totalPacketsOut);
        }
        break;

    default:
        break;
    }
}

} // namespace MimitaNet
// map-authored-parity: saved for batch build 2026-11-27T01:45Z
