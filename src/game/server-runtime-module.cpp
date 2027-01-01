// 2026-11-14
// Whole-game DLL server behavior entry points.
//
// The resident server loop keeps sockets, ICE, and scheduling. Every gameplay
// step below runs inside the replaceable generation, so editing player, NPC,
// combat, publish, or gamemode behavior no longer requires an EXE rebuild.

#include "world/world.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include "network/server-listen-state.h"
#include "network/simulation-constants.h"
#include "game/server-runtime.h"
#include "perf/vehicle-ai-tick-profiler.h"

#include "game/entity-domain-bridge-module.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

#include <nlohmann/json.hpp>

#include "combat/area-effect.h"
#include "config/collision-config.h"
#include "devtools/scenario-server-playback.h"
#include "devtools/scenario-server-recorder.h"
#include "network/network-weapons.h"
#include "network/server-gamemode.h"
#include "network/server-infinite-collision.h"
#include "network/server.h"
#include "debug/structured-log.h"
#include "luau/luau-script-host.h"
#include "npc/npc.h"
#include "procedural/procedural-world.h"

namespace MimitaNet {
void tickRpgProfileSyncOutbox(
    SOCKET sock, std::unordered_map<uint32_t, ServerPlayer>& players,
    uint64_t& totalPacketsOut, uint32_t tick);
}

namespace mimita::game {
namespace {

using Players = std::unordered_map<std::uint32_t, MimitaNet::ServerPlayer>;
using Npcs = std::unordered_map<std::uint32_t, MimitaNet::ServerNpc>;
using Projectiles = std::unordered_map<std::uint32_t, MimitaNet::ServerProjectile>;
using AliveIds = std::unordered_set<std::uint32_t>;

using Clock = std::chrono::steady_clock;

std::uint64_t microsecondsSince(Clock::time_point start) {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(
            Clock::now() - start).count());
}

struct BreakdownMetric {
    double sumMs = 0.0;
    double maxMs = 0.0;
    uint32_t count = 0;
    std::array<double, 128> samples{};
    void addUs(double us) {
        const double ms = us / 1000.0;
        sumMs += ms;
        if (ms > maxMs) maxMs = ms;
        if (count < samples.size()) samples[count] = ms;
        ++count;
    }
    void addValue(double value) {
        sumMs += value;
        if (value > maxMs) maxMs = value;
        if (count < samples.size()) samples[count] = value;
        ++count;
    }
    double avg() const { return count ? sumMs / count : 0.0; }
    double p95() const {
        if (!count) return 0.0;
        const size_t n = std::min<size_t>(count, samples.size());
        std::array<double, 128> copy{};
        for (size_t i = 0; i < n; ++i) copy[i] = samples[i];
        std::sort(copy.begin(), copy.begin() + n);
        const size_t idx = std::min(n - 1,
            static_cast<size_t>(std::ceil(0.95 * static_cast<double>(n))) - 1);
        return copy[idx];
    }
    void addSummary(nlohmann::json& out, const char* name) const {
        out[std::string(name) + "_avg_ms"] = avg();
        out[std::string(name) + "_p95_ms"] = p95();
        out[std::string(name) + "_max_ms"] = maxMs;
    }
};

struct TickBreakdownSample {
    double playersUs = 0.0;
    double worldTotalUs = 0.0;
    double worldInfiniteUs = 0.0;
    double worldRecorderUs = 0.0;
    double worldProjectilesUs = 0.0;
    double worldPhysicalContactUs = 0.0;
    double worldImpactsUs = 0.0;
    double publishUs = 0.0;
    double vehicleTickUs = 0.0;
    double snapshotUs = 0.0;
    double physicalReplicationUs = 0.0;
    double vehicleReplicationUs = 0.0;
    double disagreementUs = 0.0;
    double reliableEventsUs = 0.0;
    double gamemodeUs = 0.0;
};

struct ServerTickBreakdownWindow {
    uint32_t ticks = 0;
    uint32_t firstTick = 0;
    uint32_t lastTick = 0;
    BreakdownMetric totalMeasured, players, worldTotal, worldLua, worldOther;
    BreakdownMetric publish, vehicleTick, snapshotBuildSend, networkReplication,
        publishOther, gamemode;
    BreakdownMetric vehiclePhysics, rocketArenaStep, rocketInfiniteBoost,
        rocketGetState, rocketSetControls, rocketGetDiagnostics,
        vehiclePrepare, vehicleStepSync, vehiclePostSync,
        nativeConfigQuery, wheelRaycast, traceJson, presentation,
        physicsAdvance, physicsEntityLoop;
    BreakdownMetric luaExecution, observationNative, inferenceSchedule,
        hudCommit, logging, loggingEvents;
    double maxRssMb = 0.0;
    double maxPrivateMb = 0.0;
    double maxWorkingSetMb = 0.0;
    double maxPageFaults = 0.0;
    double firstPrivateBytes = -1.0;

    void emit(uint32_t tick) {
        nlohmann::json out = nlohmann::json::object();
        out["ticks"] = ticks;
        out["first_tick"] = firstTick;
        out["last_tick"] = lastTick;
        totalMeasured.addSummary(out, "total_measured");
        players.addSummary(out, "players");
        worldTotal.addSummary(out, "world_total");
        worldLua.addSummary(out, "world_lua");
        worldOther.addSummary(out, "world_other");
        publish.addSummary(out, "publish_total");
        vehicleTick.addSummary(out, "publish_vehicle_tick");
        snapshotBuildSend.addSummary(out, "publish_snapshot_build_send");
        networkReplication.addSummary(out, "publish_network_replication");
        publishOther.addSummary(out, "publish_other");
        gamemode.addSummary(out, "gamemode");
        vehiclePhysics.addSummary(out, "vehicle_physics");
        rocketArenaStep.addSummary(out, "rocketgpu_arena_step");
        rocketInfiniteBoost.addSummary(out, "rocketgpu_infinite_boost");
        rocketGetState.addSummary(out, "rocketgpu_get_state");
        rocketSetControls.addSummary(out, "rocketgpu_set_controls");
        rocketGetDiagnostics.addSummary(out, "rocketgpu_get_diagnostics");
        vehiclePrepare.addSummary(out, "vehicle_prepare");
        vehicleStepSync.addSummary(out, "vehicle_step_sync");
        vehiclePostSync.addSummary(out, "vehicle_post_sync");
        nativeConfigQuery.addSummary(out, "native_config_query");
        wheelRaycast.addSummary(out, "wheel_raycast");
        traceJson.addSummary(out, "trace_json_build");
        presentation.addSummary(out, "presentation");
        physicsAdvance.addSummary(out, "physics_advance_kinematics");
        physicsEntityLoop.addSummary(out, "physics_entity_loop");
        luaExecution.addSummary(out, "lua_execution");
        observationNative.addSummary(out, "observation_native");
        inferenceSchedule.addSummary(out, "inference_schedule");
        hudCommit.addSummary(out, "hud_commit");
        logging.addSummary(out, "structured_logging");
        loggingEvents.addSummary(out, "structured_logging_events");
        out["memory_rss_max_mb"] = maxRssMb;
        out["memory_private_max_mb"] = maxPrivateMb;
        out["memory_working_set_max_mb"] = maxWorkingSetMb;
        out["memory_page_faults_max"] = maxPageFaults;
        out["memory_private_alloc_delta_mb"] = firstPrivateBytes >= 0.0
            ? maxPrivateMb - firstPrivateBytes : 0.0;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "performance.server-tick-breakdown", "server",
            "sampled authoritative server tick component breakdown",
            tick, out, __FILE__, __LINE__, __func__);
        *this = ServerTickBreakdownWindow{};
    }
};

static TickBreakdownSample gTickBreakdown;
static ServerTickBreakdownWindow gTickBreakdownWindow;

void recordTickBreakdown(uint32_t tick) {
    const auto& pc = MimitaPerf::counters();
    const double worldLuaUs = pc.luaExecutionUs;
    const double worldAccounted = gTickBreakdown.worldInfiniteUs +
        gTickBreakdown.worldRecorderUs + gTickBreakdown.worldProjectilesUs +
        gTickBreakdown.worldPhysicalContactUs +
        gTickBreakdown.worldImpactsUs + worldLuaUs;
    const double worldOtherUs =
        std::max(0.0, gTickBreakdown.worldTotalUs - worldAccounted);
    const double networkReplicationUs = gTickBreakdown.physicalReplicationUs +
        gTickBreakdown.vehicleReplicationUs +
        gTickBreakdown.disagreementUs + gTickBreakdown.reliableEventsUs;
    const double publishOtherUs = std::max(0.0, gTickBreakdown.publishUs -
        gTickBreakdown.vehicleTickUs - gTickBreakdown.snapshotUs -
        networkReplicationUs);
    const double totalMeasuredUs = gTickBreakdown.playersUs +
        gTickBreakdown.worldTotalUs + gTickBreakdown.publishUs +
        gTickBreakdown.gamemodeUs;

    auto& w = gTickBreakdownWindow;
    if (w.ticks == 0) w.firstTick = tick;
    w.lastTick = tick;
    ++w.ticks;
    w.totalMeasured.addUs(totalMeasuredUs);
    w.players.addUs(gTickBreakdown.playersUs);
    w.worldTotal.addUs(gTickBreakdown.worldTotalUs);
    w.worldLua.addUs(worldLuaUs);
    w.worldOther.addUs(worldOtherUs);
    w.publish.addUs(gTickBreakdown.publishUs);
    w.vehicleTick.addUs(gTickBreakdown.vehicleTickUs);
    w.snapshotBuildSend.addUs(gTickBreakdown.snapshotUs);
    w.networkReplication.addUs(networkReplicationUs);
    w.publishOther.addUs(publishOtherUs);
    w.gamemode.addUs(gTickBreakdown.gamemodeUs);
    w.vehiclePhysics.addUs(pc.vehicleUpdateUs);
    w.rocketArenaStep.addUs(pc.rocketArenaStepUs);
    w.rocketInfiniteBoost.addUs(pc.rocketInfiniteBoostUs);
    w.rocketGetState.addUs(pc.rocketGetStateUs);
    w.rocketSetControls.addUs(pc.rocketSetControlsUs);
    w.rocketGetDiagnostics.addUs(pc.rocketGetDiagnosticsUs);
    w.vehiclePrepare.addUs(pc.vehiclePrepareUs);
    w.vehicleStepSync.addUs(pc.vehicleStepAndSyncUs);
    w.vehiclePostSync.addUs(pc.vehiclePostSyncUs);
    w.nativeConfigQuery.addUs(pc.nativeConfigQueryUs);
    w.wheelRaycast.addUs(pc.wheelRaycastUs);
    w.traceJson.addUs(pc.traceJsonUs);
    w.presentation.addUs(pc.presentationUs);
    w.physicsAdvance.addUs(pc.physicsAdvanceUs);
    w.physicsEntityLoop.addUs(pc.physicsEntityLoopUs);
    w.luaExecution.addUs(pc.luaExecutionUs);
    w.observationNative.addUs(pc.observationNativeUs);
    w.inferenceSchedule.addUs(pc.inferenceScheduleUs);
    w.hudCommit.addUs(pc.hudCommitUs);
    w.logging.addUs(pc.loggingUs);
    w.loggingEvents.addValue(static_cast<double>(pc.loggingEvents));
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX mem{};
    if (GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),
            sizeof(mem))) {
        const double rssMb = static_cast<double>(mem.WorkingSetSize) /
            (1024.0 * 1024.0);
        const double privateMb = static_cast<double>(mem.PrivateUsage) /
            (1024.0 * 1024.0);
        w.maxRssMb = std::max(w.maxRssMb, rssMb);
        w.maxPrivateMb = std::max(w.maxPrivateMb, privateMb);
        w.maxWorkingSetMb = std::max(w.maxWorkingSetMb, rssMb);
        w.maxPageFaults = std::max(w.maxPageFaults,
            static_cast<double>(mem.PageFaultCount));
        if (w.firstPrivateBytes < 0.0) w.firstPrivateBytes = privateMb;
    }
#endif
    if (w.ticks >= 60) {
        const uint32_t emitTick = tick;
        w.emit(emitTick);
    }
}

Players& playersOf(mimita::host::ServerFrameV1& frame) {
    return *static_cast<Players*>(frame.players);
}

Npcs& npcsOf(mimita::host::ServerFrameV1& frame) {
    return *static_cast<Npcs*>(frame.npcs);
}

Projectiles& projectilesOf(mimita::host::ServerFrameV1& frame) {
    return *static_cast<Projectiles*>(frame.projectiles);
}

NpcSystem& npcSystemOf(mimita::host::ServerFrameV1& frame) {
    return *static_cast<NpcSystem*>(frame.npcSystem);
}

MimitaNet::HeadlessWorld& worldOf(mimita::host::ServerFrameV1& frame) {
    return *static_cast<MimitaNet::HeadlessWorld*>(frame.world);
}

World& npcWorldOf(mimita::host::ServerFrameV1& frame) {
    return *static_cast<World*>(frame.npcWorld);
}

Player& mirrorOf(mimita::host::ServerFrameV1& frame) {
    return *static_cast<Player*>(frame.mirrorPlayer);
}

AliveIds& aliveIdsOf(mimita::host::ServerFrameV1& frame) {
    return *static_cast<AliveIds*>(frame.npcIdsAlive);
}

SOCKET socketOf(mimita::host::ServerFrameV1& frame) {
    return static_cast<SOCKET>(frame.socket);
}

std::uint64_t& packetsOutOf(mimita::host::ServerFrameV1& frame) {
    return *frame.totalPacketsOut;
}

}  // namespace

int serverRuntimeProcessPacket(void* rawFrame, const void* rawEvent,
                               mimita::host::ServerPacketResultV1* out) {
    if (!rawFrame || !rawEvent || !out) {
        return 0;
    }
    auto& frame = *static_cast<mimita::host::ServerFrameV1*>(rawFrame);
    const auto& event = *static_cast<const MimitaNet::TransportReceiveEvent*>(rawEvent);
    const auto result = MimitaNet::processServerPacket(
        socketOf(frame), event, playersOf(frame), npcsOf(frame),
        projectilesOf(frame), *frame.nextPlayerId, *frame.nextEntityId,
        *frame.nextProjectileId, worldOf(frame), frame.tick,
        *frame.totalPacketsIn, packetsOutOf(frame),
        static_cast<MimitaNet::ServerPacketStats*>(frame.transportStats),
        static_cast<MimitaNet::DisagreementRetransmitState*>(
            frame.disagreementRetransmit),
        static_cast<MimitaNet::ServerPlayer*>(frame.authenticatedPlayer),
        static_cast<MimitaNet::ServerTransportHandle*>(frame.claimedTransport),
        static_cast<std::vector<std::uint32_t>*>(frame.pendingRemovals),
        frame.npcSystem ? &npcSystemOf(frame) : nullptr);
    out->handled = result.handled ? 1u : 0u;
    out->transportConsumed = result.transportConsumed ? 1u : 0u;
    out->playerId = result.playerId;
    // Per-handler hotness proof (verbose, off by default). The resident loop
    // owns the aggregate `game.transport.path` record.
    if (event.payload && event.payloadBytes >=
                             static_cast<int>(sizeof(MimitaNet::PacketHeader)) &&
        StructuredLogger::instance().shouldLog(StructuredCategory::Network,
                                               StructuredLevel::Verbose)) {
        const auto* header = reinterpret_cast<const MimitaNet::PacketHeader*>(
            event.payload);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Verbose,
            "game.server.handler", "server",
            "inbound packet handler ran in the generation", frame.tick,
            nlohmann::json{
                {"type", static_cast<std::uint32_t>(header->type)},
                {"handled", result.handled},
                {"player", result.playerId},
                {"path", "dll"}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    return out->handled ? 1 : 0;
}

namespace {

void validatePlayerDomains(Players& players, Npcs& npcs, std::uint32_t tick) {
    if ((tick % 300) != 0) {
        return;
    }
    std::size_t checked = 0;
    std::size_t mismatches = 0;
    for (const auto& entry : players) {
        const MimitaNet::ServerPlayer& player = entry.second;
        const auto handle = mimita::host::makeEntityHandle(
            mimita::host::EntityKind::Player, player.id);
        mimita::host::state::player_core::Record core{};
        mimita::host::state::player_session::Record session{};
        mimita::host::state::player_chat::Record chat{};
        mimita::host::state::player_vip::Record vip{};
        mimita::host::state::player_combat::Record combat{};
        mimita::host::state::player_movement::Record movement{};
        if (!mimita::game::readDomain(mimita::host::DomainId::PlayerCore, handle, &core) ||
            !mimita::game::readDomain(mimita::host::DomainId::PlayerSession, handle, &session) ||
            !mimita::game::readDomain(mimita::host::DomainId::PlayerChat, handle, &chat) ||
            !mimita::game::readDomain(mimita::host::DomainId::PlayerVip, handle, &vip) ||
            !mimita::game::readDomain(mimita::host::DomainId::PlayerCombat, handle, &combat) ||
            !mimita::game::readDomain(mimita::host::DomainId::PlayerMovement, handle, &movement)) {
            ++mismatches;
            continue;
        }
        ++checked;
        const bool coreOk =
            core.id == player.id &&
            core.health == player.health &&
            core.max_health == player.maxHealth &&
            core.position[0] == player.pos.x &&
            core.position[1] == player.pos.y &&
            core.position[2] == player.pos.z;
        const bool sessionOk =
            session.spawn_generation == player.spawnGeneration &&
            session.last_heard_ms == player.lastHeardMs;
        const bool chatOk =
            chat.chat_rate_tokens == player.chatRateTokens &&
            chat.last_request_id == player.lastChatRequestId;
        const bool vipOk =
            vip.account_id == player.accountId &&
            vip.vip_account_id == player.vipAccountId;
        const bool combatOk =
            combat.equipped_slot == player.equippedSlot &&
            combat.last_shot_serial == player.lastShotSerial;
        const bool movementOk =
            movement.on_ground == player.onGround &&
            movement.dash_available == player.dashAvailable;
        if (!coreOk || !sessionOk || !chatOk || !vipOk || !combatOk ||
            !movementOk) {
            ++mismatches;
        }
    }
    for (const auto& entry : npcs) {
        const MimitaNet::ServerNpc& npc = entry.second;
        const auto handle = mimita::host::makeEntityHandle(
            mimita::host::EntityKind::Npc, npc.entityId);
        mimita::host::state::npc_core::Record core{};
        mimita::host::state::npc_combat::Record combat{};
        if (!mimita::game::readDomain(mimita::host::DomainId::NpcCore, handle, &core) ||
            !mimita::game::readDomain(mimita::host::DomainId::NpcCombat, handle, &combat)) {
            ++mismatches;
            continue;
        }
        ++checked;
        const bool coreOk =
            core.id == npc.entityId &&
            core.health == npc.health &&
            core.transform_epoch == npc.transformEpoch;
        const bool combatOk =
            combat.attack_timer == npc.lastAttackTime &&
            combat.ai_state == static_cast<std::uint8_t>(npc.aiState);
        if (!coreOk || !combatOk) {
            ++mismatches;
        }
    }
    ::StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "game.state.domain-parity", "server",
        "all resident state domains parity check", tick,
        {{"players", checked}, {"mismatches", mismatches}},
        __FILE__, __LINE__, __func__);
}

}  // namespace

static void syncArcadeCollision() {
    const auto& state = MimitaNet::serverGamemodeState();
    const Gamemode& mode = GamemodeRegistry::instance().get(state.matchMode);
    CollisionConfig::instance().setArcadeCollision(mode.features.arcadeCollision);
}

namespace {

struct SpawnAckWait {
    uint32_t generation = 0;
    uint32_t firstTick = 0;
    uint8_t retries = 0;
};

std::unordered_map<uint32_t, SpawnAckWait> gSpawnAckWait;

// A spawn activation must never depend on one possibly-lost reliable ACK.
// Re-publish after the timeout, then force Active as the safety net so a
// player can never be permanently locked out of a life.
void tickSpawnAckRecovery(
    std::unordered_map<uint32_t, MimitaNet::ServerPlayer>& players,
    uint32_t tick) {
    constexpr uint32_t kTimeoutTicks = 120;
    for (auto& entry : players) {
        MimitaNet::ServerPlayer& player = entry.second;
        if (player.spawnState != MimitaNet::ServerPlayer::AwaitingSpawnAck ||
            player.dead || player.connectionStale) {
            gSpawnAckWait.erase(player.id);
            continue;
        }
        SpawnAckWait& wait = gSpawnAckWait[player.id];
        if (wait.generation != player.spawnGeneration) {
            wait.generation = player.spawnGeneration;
            wait.firstTick = tick;
            wait.retries = 0;
            continue;
        }
        if (tick < wait.firstTick + kTimeoutTicks) {
            continue;
        }
        // Do not re-publish another spawn from the players phase: that path
        // crashed the server after the ack was lost (access violation in the
        // actor/policy lifecycle). The client already reconciles the new life
        // from the snapshot, so activate it directly. This is the bounded
        // safety net that prevents a permanent spawn lockout.
        player.spawnState = MimitaNet::ServerPlayer::Active;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "server.spawn.ack_timeout.forced", std::to_string(player.id),
            "spawn activation not acknowledged; forcing Active", tick,
            nlohmann::json{{"actor", player.id},
                           {"spawn_generation", player.spawnGeneration},
                           {"waited_ticks", tick - wait.firstTick},
                           {"timeout_ticks", kTimeoutTicks}});
        gSpawnAckWait.erase(player.id);
    }
}

}  // namespace

int serverRuntimeSimulatePlayers(void* rawFrame) {
    if (!rawFrame) {
        return 0;
    }
    MimitaPerf::reset();
    gTickBreakdown = TickBreakdownSample{};
    syncArcadeCollision();
    auto& frame = *static_cast<mimita::host::ServerFrameV1*>(rawFrame);
    const auto start = Clock::now();
    auto& players = playersOf(frame);
    auto& npcs = npcsOf(frame);
    const SOCKET sock = socketOf(frame);

    MimitaNet::handleClientTimeout(players, sock, frame.tick,
                                   packetsOutOf(frame));
    // Attack packet counters are reset at the end of publish so the world
    // script phase (Luau on_attack callbacks) still observes this tick's
    // accepted AttackRequest count.
    for (auto& entry : players) {
        if (entry.second.connectionStale) {
            continue;
        }
        MimitaNet::simulatePlayer(entry.second, worldOf(frame));
        MimitaNet::updateServerBroadcastInterp(entry.second, frame.tick);
        if (entry.second.justRespawned) {
            entry.second.justRespawned = false;
            MimitaNet::completeAuthoritativeSpawn(sock, entry.second, false);
        }
    }
    MimitaNet::tickWeaponRuntimes(players, frame.tick);
    tickSpawnAckRecovery(players, frame.tick);
    MimitaNet::checkVoidDeath(players, npcs);
    validatePlayerDomains(players, npcs, frame.tick);
    frame.simulate_players_us = microsecondsSince(start);
    gTickBreakdown.playersUs =
        static_cast<double>(frame.simulate_players_us);
    return 1;
}

int serverRuntimeSimulateWorld(void* rawFrame) {
    if (!rawFrame) {
        return 0;
    }
    syncArcadeCollision();
    auto& frame = *static_cast<mimita::host::ServerFrameV1*>(rawFrame);
    const auto start = Clock::now();
    auto& players = playersOf(frame);
    auto& npcs = npcsOf(frame);
    auto& projectiles = projectilesOf(frame);
    auto& npcSystem = npcSystemOf(frame);
    auto& npcWorld = npcWorldOf(frame);
    const SOCKET sock = socketOf(frame);
    std::uint64_t& packetsOut = packetsOutOf(frame);

    // Bounded per-block timing. The resident tick reports the whole world
    // module as "npc_ms"; this split attributes the cost that is not inside
    // simulateSharedNpcs so the dominant owner can be fixed without guessing.
    struct WorldPhaseWindow {
        double infiniteMs = 0.0, npcSimMs = 0.0, posHistoryMs = 0.0;
        double recorderMs = 0.0, projectilesMs = 0.0, hazardMs = 0.0;
        double meleeMs = 0.0, physicalContactMs = 0.0, impactsMs = 0.0;
        double totalMs = 0.0;
        std::uint64_t ticks = 0;
    };
    static WorldPhaseWindow worldWindow;
    static Clock::time_point worldWindowLastEmit = Clock::now();
    auto mark = start;
    auto lap = [&mark]() {
        const auto now = Clock::now();
        const double ms = std::chrono::duration<double, std::milli>(
            now - mark).count();
        mark = now;
        return ms;
    };
    const auto begin = start;

    ScenarioServerPlayback::instance().tick(
        frame.tick, players, npcSystem);
    {
        std::vector<glm::vec3> anchors;
        anchors.reserve(players.size());
        for (const auto& entry : players) {
            if (!entry.second.connectionStale && !entry.second.dead) {
                anchors.push_back(entry.second.pos);
            }
        }
        for (const Npc& npc : npcSystem.all()) {
            if (!npc.body.dead) {
                anchors.push_back(npc.body.pos);
            }
        }
        serverInfiniteCollisionTick(
            anchors, npcWorld,
            GamemodeRegistry::instance()
                .get(MimitaNet::serverGamemodeState().matchMode)
                .worldStreaming.enabled);
    }
    { const double ms = lap(); worldWindow.infiniteMs += ms; gTickBreakdown.worldInfiniteUs += ms * 1000.0; }
    MimitaNet::simulateSharedNpcs(
        sock, players, npcs, npcSystem, worldOf(frame), npcWorld,
        mirrorOf(frame), aliveIdsOf(frame), projectiles,
        *frame.nextProjectileId, frame.tick, packetsOut);
    worldWindow.npcSimMs += lap();
    for (auto& entry : players) {
        if (!entry.second.connectionStale) {
            MimitaNet::pushPositionHistory(entry.second, frame.tick);
        }
    }
    worldWindow.posHistoryMs += lap();
    MimitaNet::drainAttackQueues(
        sock, players, npcs, projectiles, *frame.nextProjectileId,
        worldOf(frame), frame.tick, packetsOut,
        static_cast<MimitaNet::DisagreementRetransmitState*>(
            frame.disagreementRetransmit));
    ScenarioServerRecorder::instance().captureTick(
        players, npcs, npcSystem, projectiles, worldOf(frame), frame.tick);
    { const double ms = lap(); worldWindow.recorderMs += ms; gTickBreakdown.worldRecorderUs += ms * 1000.0; }
    MimitaNet::tickServerProjectiles(sock, players, npcs, projectiles,
                                     worldOf(frame), MimitaNet::SERVER_DT,
                                     frame.tick, packetsOut);
    { const double ms = lap(); worldWindow.projectilesMs += ms; gTickBreakdown.worldProjectilesUs += ms * 1000.0; }
    if ((frame.flags & mimita::host::kServerFrameHazardScratch) != 0) {
        std::vector<AreaEffect> hazards;
        for (const auto& entry : projectiles) {
            const MimitaNet::ServerProjectile& projectile = entry.second;
            if (projectile.exploded) {
                continue;
            }
            const std::string* id =
                MimitaNet::weaponIdForDefNetworkId(projectile.weaponDefNetworkId);
            if (!id || *id != "frag") {
                continue;
            }
            AreaEffect hazard;
            hazard.kind = AreaEffectKind::Danger;
            hazard.position = projectile.position;
            hazard.radius = projectile.splashRadius;
            hazard.height = 0.0f;
            hazard.durationTicks = 30;
            hazard.alive = true;
            hazards.push_back(hazard);
        }
        npcSystem.setProjectileHazards(hazards);
    }
    worldWindow.hazardMs += lap();
    MimitaNet::tickServerMeleeActions(sock, players, npcs, frame.tick,
                                      packetsOut);
    worldWindow.meleeMs += lap();
    MimitaNet::tickServerPhysicalContactWeapons(
        sock, players, npcs, worldOf(frame), MimitaNet::SERVER_DT, frame.tick,
        packetsOut);
    { const double ms = lap(); worldWindow.physicalContactMs += ms; gTickBreakdown.worldPhysicalContactUs += ms * 1000.0; }
    MimitaNet::flushServerWorldImpacts(
        worldOf(frame), npcWorld, MimitaNet::serverGamemodeState().mapId,
        frame.tick);
    { const double ms = lap(); worldWindow.impactsMs += ms; gTickBreakdown.worldImpactsUs += ms * 1000.0; }
    if (frame.procedural_mode && *frame.procedural_mode &&
        frame.procedural_start_queued && !*frame.procedural_start_queued &&
        !MimitaNet::serverGamemodeState().procedural.enabled &&
        !players.empty()) {
        if (MimitaProcedural::proceduralWorldConfig().modes.empty()) {
            MimitaProcedural::loadProceduralWorldConfig();
        }
        const auto* mode = MimitaProcedural::proceduralModeById(
            frame.procedural_mode);
        auto& gamemode = MimitaNet::serverGamemodeState();
        if (mode) {
            const auto firstPlayer = players.begin();
            gamemode.pendingProcedural.start = true;
            gamemode.pendingProcedural.modeId = frame.procedural_mode;
            gamemode.pendingProcedural.seed =
                frame.procedural_seed != 0
                    ? frame.procedural_seed
                    : MimitaProcedural::proceduralWorldConfig().defaultSeed;
            gamemode.pendingProcedural.requesterId = firstPlayer->first;
            std::printf("[PROCEDURAL AUTO START] mode=%s seed=%u requesterId=%u\n",
                        frame.procedural_mode,
                        gamemode.pendingProcedural.seed,
                        firstPlayer->first);
        } else {
            std::printf("[PROCEDURAL AUTO START] rejected unknown mode=%s\n",
                        frame.procedural_mode);
        }
        *frame.procedural_start_queued = 1;
    }
    worldWindow.totalMs += std::chrono::duration<double, std::milli>(
        Clock::now() - begin).count();
    ++worldWindow.ticks;
    {
        const auto now = Clock::now();
        if (now - worldWindowLastEmit >= std::chrono::seconds(1)) {
            const double seconds = std::chrono::duration<double>(
                now - worldWindowLastEmit).count();
            const double ticks = worldWindow.ticks
                ? static_cast<double>(worldWindow.ticks) : 1.0;
            // Prove the full living roster moved, not a sampled subset.
            static std::unordered_map<std::uint32_t, glm::vec3> lastMoverPositions;
            if (lastMoverPositions.size() > 256)
                lastMoverPositions.clear();
            std::uint64_t livingNpcs = 0, movedNpcs = 0;
            nlohmann::json stationary = nlohmann::json::array();
            for (const Npc& npc : npcSystem.all()) {
                if (npc.body.dead)
                    continue;
                ++livingNpcs;
                auto it = lastMoverPositions.find(npc.id);
                if (it != lastMoverPositions.end()) {
                    const glm::vec2 moved(npc.body.pos.x - it->second.x,
                                          npc.body.pos.y - it->second.y);
                    if (glm::length(moved) > 0.1f)
                        ++movedNpcs;
                    else
                        stationary.push_back(npc.id);
                }
                lastMoverPositions[npc.id] = npc.body.pos;
            }
            ::StructuredLogger::instance().writeEvent(
                StructuredCategory::Performance, StructuredLevel::Important,
                "server.world-phase-window", "server",
                "one-second server world-phase totals", frame.tick,
                {{"ticks", worldWindow.ticks},
                 {"seconds", seconds},
                 {"total_avg_ms", worldWindow.totalMs / ticks},
                 {"living_npcs", livingNpcs},
                 {"moved_npcs", movedNpcs},
                 {"stationary_npcs", std::move(stationary)},
                 {"infinite_collision_ms", worldWindow.infiniteMs},
                 {"npc_sim_ms", worldWindow.npcSimMs},
                 {"pos_history_ms", worldWindow.posHistoryMs},
                 {"recorder_ms", worldWindow.recorderMs},
                 {"projectiles_ms", worldWindow.projectilesMs},
                 {"hazard_ms", worldWindow.hazardMs},
                 {"melee_ms", worldWindow.meleeMs},
                 {"physical_contact_ms", worldWindow.physicalContactMs},
                 {"impacts_ms", worldWindow.impactsMs}},
                __FILE__, __LINE__, __func__);
            worldWindow = WorldPhaseWindow{};
            worldWindowLastEmit = now;
        }
    }
    // Authored runtime parts apply contact damage through the shared owners
    // before the script phase, so a script sees the post-contact state.
    MimitaNet::tickServerBodyContactDamage(sock, players, npcs, frame.tick,
                                           packetsOut);

    // Luau server script phase: runs after gameplay owners, before publish, so
    // accepted changes replicate in this tick's snapshot.
    LuauScriptHost::ServerTickContext scriptContext;
    scriptContext.players = &players;
    scriptContext.npcs = &npcs;
    scriptContext.npcSystem = &npcSystem;
    scriptContext.world = &worldOf(frame);
    scriptContext.npcWorld = &npcWorld;
    scriptContext.vehicleState = frame.vehicleState;
    scriptContext.nextEntityId = frame.nextEntityId;
    scriptContext.socket = static_cast<std::uintptr_t>(sock);
    scriptContext.packetsOut = &packetsOut;
    scriptContext.tick = frame.tick;
    {
    MimitaPerf::Scope luaScope(
        &MimitaPerf::counters().luaExecutionUs);
    LuauScriptHost::serverTick(scriptContext);
    }

    frame.simulate_world_us = microsecondsSince(start);
    gTickBreakdown.worldTotalUs =
        static_cast<double>(frame.simulate_world_us);
    return 1;
}

int serverRuntimePublish(void* rawFrame) {
    if (!rawFrame) {
        return 0;
    }
    auto& frame = *static_cast<mimita::host::ServerFrameV1*>(rawFrame);
    const auto start = Clock::now();
    auto& players = playersOf(frame);
    auto& npcs = npcsOf(frame);
    auto& npcWorld = npcWorldOf(frame);
    const SOCKET sock = socketOf(frame);
    std::uint64_t& packetsOut = packetsOutOf(frame);
    auto& vehicleState = *static_cast<MimitaNet::ServerVehicleState*>(
        frame.vehicleState);

    std::uint64_t vehicleTickUs = 0;
    std::uint64_t snapshotBuildSendUs = 0;
    std::uint64_t physicalReplicationUs = 0;
    std::uint64_t vehicleReplicationUs = 0;
    std::uint64_t disagreementRetryUs = 0;
    std::uint64_t reliableEventsUs = 0;
    auto phaseStart = Clock::now();
    MimitaNet::serverTickVehicles(vehicleState, players, &npcWorld,
                                  *frame.nextEntityId, frame.tick);
    vehicleTickUs = microsecondsSince(phaseStart);
    phaseStart = Clock::now();
    MimitaNet::buildAndSendSnapshot(sock, players, npcs, frame.tick,
                                    packetsOut);
    snapshotBuildSendUs = microsecondsSince(phaseStart);
    // R-ITEM-DROP-01: session-only RPG drops move one copy between the profile
    // and a physical world entity, then replicate through the existing owner.
    MimitaNet::serverRpgDropsTick(sock, players, frame.tick, packetsOut);
    // R-LUAU-PROMPT-01 / R-LUAU-REMOTE-01: broadcast Luau snapshot changes
    // the script host marked dirty during this tick's script phase.
    MimitaNet::serverTickLuauSnapshots(sock, players, frame.tick,
                                       packetsOut);
    phaseStart = Clock::now();
    MimitaNet::serverReplicatePhysicalEntities(
        sock, players, frame.tick, packetsOut,
        *static_cast<MimitaNet::PhysicalEntityReplicationState*>(
            frame.physicalEntityReplication));
    physicalReplicationUs = microsecondsSince(phaseStart);
    phaseStart = Clock::now();
    MimitaNet::serverReplicateVehicles(sock, vehicleState, players, frame.tick,
                                       packetsOut);
    vehicleReplicationUs = microsecondsSince(phaseStart);
    phaseStart = Clock::now();
    MimitaNet::tickDisagreementRetransmit(
        sock, players,
        *static_cast<MimitaNet::DisagreementRetransmitState*>(
            frame.disagreementRetransmit),
        packetsOut);
    disagreementRetryUs = microsecondsSince(phaseStart);
    phaseStart = Clock::now();
    MimitaNet::tickRpgProfileSyncOutbox(sock, players, packetsOut, frame.tick);
    MimitaNet::tickReliableGameplayEvents(sock, players, packetsOut);
    reliableEventsUs = microsecondsSince(phaseStart);
    if (frame.set_spawn_override) {
        const auto& overrides = MimitaNet::serverGameOverrides();
        frame.set_spawn_override(
            frame.spawn_override_context,
            overrides.spawnOverrideEnabled ? 1 : 0,
            overrides.spawnOverridePosition.x,
            overrides.spawnOverridePosition.y,
            overrides.spawnOverridePosition.z);
    }
    for (auto& entry : players) {
        entry.second.shotsThisTick = 0;
        entry.second.attackPktsThisTick = 0;
    }
    frame.publish_us = microsecondsSince(start);
    gTickBreakdown.publishUs = static_cast<double>(frame.publish_us);
    gTickBreakdown.vehicleTickUs = static_cast<double>(vehicleTickUs);
    gTickBreakdown.snapshotUs = static_cast<double>(snapshotBuildSendUs);
    gTickBreakdown.physicalReplicationUs =
        static_cast<double>(physicalReplicationUs);
    gTickBreakdown.vehicleReplicationUs =
        static_cast<double>(vehicleReplicationUs);
    gTickBreakdown.disagreementUs =
        static_cast<double>(disagreementRetryUs);
    gTickBreakdown.reliableEventsUs =
        static_cast<double>(reliableEventsUs);
    static Clock::time_point lastSlowPublishDiagnostic{};
    const auto finishedAt = Clock::now();
    if (frame.publish_us >= 100000 &&
        (lastSlowPublishDiagnostic == Clock::time_point{} ||
         finishedAt - lastSlowPublishDiagnostic >= std::chrono::seconds(1))) {
        lastSlowPublishDiagnostic = finishedAt;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "performance.server-publish-breakdown", "server-publish",
            "slow server publish phase split by owner operation", frame.tick,
            nlohmann::json{{"publish_us", frame.publish_us},
                           {"vehicle_tick_us", vehicleTickUs},
                           {"snapshot_build_send_us", snapshotBuildSendUs},
                           {"physical_replication_us", physicalReplicationUs},
                           {"vehicle_replication_us", vehicleReplicationUs},
                           {"disagreement_retry_us", disagreementRetryUs},
                           {"reliable_events_us", reliableEventsUs},
                           {"players", players.size()},
                           {"npcs", npcs.size()}},
            __FILE__, __LINE__, __func__);
    }
    return 1;
}

int serverRuntimeGamemode(void* rawFrame) {
    if (!rawFrame) {
        return 0;
    }
    auto& frame = *static_cast<mimita::host::ServerFrameV1*>(rawFrame);
    const auto start = Clock::now();
    auto& players = playersOf(frame);
    auto& npcs = npcsOf(frame);
    auto& npcWorld = npcWorldOf(frame);
    const SOCKET sock = socketOf(frame);
    std::uint64_t& packetsOut = packetsOutOf(frame);

    MimitaNet::serverGamemodeTick(
        sock, players, worldOf(frame), npcWorld, npcs, npcSystemOf(frame),
        aliveIdsOf(frame), frame.tick, packetsOut);
    const std::string& destructionMode =
        MimitaNet::serverGamemodeState().matchMode;
    const Gamemode& destructionGamemode =
        GamemodeRegistry::instance().get(destructionMode);
    const std::string& resetPolicy =
        destructionGamemode.features.destructibleWorldReset;
    const bool resetsWorldDestruction =
        resetPolicy == "match" || resetPolicy == "round" ||
        (resetPolicy.empty() &&
         (destructionMode == "tdm" || destructionMode == "juggernaut" ||
          destructionMode == "jugger_horde"));
    if (resetsWorldDestruction &&
        worldOf(frame).lastDestructionMatchId !=
            MimitaNet::serverGamemodeState().duelId) {
        MimitaNet::resetServerWorldDestruction(worldOf(frame), npcWorld,
                                               frame.tick);
        worldOf(frame).lastDestructionMatchId =
            MimitaNet::serverGamemodeState().duelId;
    }
    MimitaNet::tickServerProgression(sock, players, true, packetsOut);
    frame.gamemode_us = microsecondsSince(start);
    gTickBreakdown.gamemodeUs = static_cast<double>(frame.gamemode_us);
    recordTickBreakdown(frame.tick);
    return 1;
}

}  // namespace mimita::game
