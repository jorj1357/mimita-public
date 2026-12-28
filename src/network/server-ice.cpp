// 07 21 2026, 17 10
/* purpose
* Owns dedicated-server ICE listener setup and ICE transport packet dispatch.
* Routes ICE game packets into the same server handlers as UDP networking.
* Maintains pending ICE peer state while the main server tick keeps authority.
* Does NOT implement movement validation, packet schemas, or gameplay simulation.
* Does NOT own coordinator persistence, renderer state, or client prediction.
* Does NOT bypass server ownership checks for ICE-originated packets.
*/

#include "network/server.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include "network/server-listen-state.h"
#include "utils/thread-name.h"
#include "host/abi/game-server-abi.h"
#include "host/host-runtime.h"
#include "host/host-session-identity.h"
#include "host/net-core-primitive.h"
#include "network/server-gamemode.h"
#include "network/game-transport.h"
#include "network/ice-transport.h"
#include "network/ice/ice-config.h"
#include "network/coordinator-client.h"
#include "network/schema/packet-header.h"
#include "debug/structured-log.h"

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <utility>

namespace MimitaNet {

std::vector<std::unique_ptr<PendingIcePeer>> gPendingIcePeers;

namespace {

TransportConnectionId residentAllocateIceConnectionId() {
    mimita::host::ServerConnectionIdV1 id{};
    if (mimita::host::HostRuntime::instance().serverPolicyAllocateIceConnectionId(
            &id)) {
        return {static_cast<TransportKind>(id.kind), id.value};
    }
    return {TransportKind::Ice, 0};
}

sockaddr_in residentLegacyEndpoint(TransportConnectionId id) {
    mimita::host::ServerConnectionIdV1 request{};
    request.kind = static_cast<std::uint32_t>(id.kind);
    request.value = id.value;
    std::uint32_t address = 0;
    std::uint16_t port = 0;
    if (mimita::host::HostRuntime::instance().serverPolicyLegacyEndpoint(
            &request, &address, &port)) {
        sockaddr_in endpoint{};
        endpoint.sin_family = AF_INET;
        endpoint.sin_addr.s_addr = address;
        endpoint.sin_port = port;
        return endpoint;
    }
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    return endpoint;
}

IceConfiguration loadIceConfigForTurnCredentials(const TurnCredentials& credentials)
{
    if (credentials.disabled)
    {
        IceConfiguration config = loadIceConfig();
        disableIceTurn(config);
        return config;
    }
    if (credentials.ok && !credentials.credential.empty())
        return loadIceConfigWithTurn(credentials.host, credentials.port,
                                     credentials.username, credentials.credential);
    return loadIceConfig();
}

struct CoordinatorPollResult
{
    IceHostPendingRequest pending;
    uint64_t startedAtMs = 0;
    uint64_t completedAtMs = 0;
    size_t playerCount = 0;
};

// The coordinator HTTP request is allowed to block, but the authoritative
// server loop is not.  Only the request itself runs here.  The main server
// thread consumes the result and remains the sole owner of ICE peer state.
class CoordinatorPollWorker
{
public:
    void submit(const std::string& roomCode, const std::string& sessionId,
                size_t playerCount, uint64_t startedAtMs)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (thread_.joinable() && (requestPending_ || resultReady_))
            return;
        if (!thread_.joinable())
        {
            stop_ = false;
            thread_ = std::thread(&CoordinatorPollWorker::run, this);
        }
        roomCode_ = roomCode;
        sessionId_ = sessionId;
        playerCount_ = playerCount;
        startedAtMs_ = startedAtMs;
        requestPending_ = true;
        cv_.notify_one();
    }

    bool take(CoordinatorPollResult& result)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!resultReady_)
            return false;
        result = std::move(result_);
        resultReady_ = false;
        return true;
    }

    void shutdown()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!thread_.joinable())
                return;
            stop_ = true;
            cv_.notify_one();
        }
        thread_.join();
        std::lock_guard<std::mutex> lock(mutex_);
        requestPending_ = false;
        resultReady_ = false;
        stop_ = false;
    }

private:
    void run()
    {
        mimita::threads::ThreadNameGuard threadName("ice-coordinator-poll");
        for (;;)
        {
            std::string roomCode;
            std::string sessionId;
            size_t playerCount = 0;
            uint64_t startedAtMs = 0;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return stop_ || requestPending_; });
                if (stop_)
                    return;
                roomCode = roomCode_;
                sessionId = sessionId_;
                playerCount = playerCount_;
                startedAtMs = startedAtMs_;
                requestPending_ = false;
            }

            IceHostPendingRequest pending =
                coordinatorIceHostPoll(roomCode, sessionId, (int)playerCount);
            const uint64_t completedAtMs = nowMs();

            std::lock_guard<std::mutex> lock(mutex_);
            if (stop_)
                return;
            result_.pending = std::move(pending);
            result_.startedAtMs = startedAtMs;
            result_.completedAtMs = completedAtMs;
            result_.playerCount = playerCount;
            resultReady_ = true;
        }
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::thread thread_;
    bool stop_ = false;
    bool requestPending_ = false;
    bool resultReady_ = false;
    std::string roomCode_;
    std::string sessionId_;
    size_t playerCount_ = 0;
    uint64_t startedAtMs_ = 0;
    CoordinatorPollResult result_;
};

CoordinatorPollWorker gCoordinatorPollWorker;

} // namespace

void shutdownIceCoordinatorPoller()
{
    gCoordinatorPollWorker.shutdown();
}

// ── Hot policy decisions ─────────────────────────────────────────────
// The game generation owns timeout/admission/expiry policy. The resident pump
// applies bounded outputs and keeps the libjuice/socket mechanism.
static mimita::host::ServerIcePolicyV1 icePolicyDecision(
    std::uint32_t stage, std::uint32_t state = 0,
    std::uint64_t elapsedMs = 0, std::uint32_t pendingPeers = 0,
    std::uint32_t playerCount = 0, std::uint64_t netSession = 0)
{
    mimita::host::ServerIcePolicyV1 policy{};
    policy.version = mimita::host::kGameServerPolicyAbiVersion;
    policy.structSize = sizeof(policy);
    policy.stage = stage;
    policy.state = state;
    policy.elapsedMs = elapsedMs;
    policy.pendingPeers = pendingPeers;
    policy.playerCount = playerCount;
    policy.netSession = netSession;
    if (!mimita::host::HostRuntime::instance().serverPolicyIceDecide(&policy))
    {
        // No resident fallback policy. The server must refuse ICE policy work
        // when the hot server policy export is unavailable.
        policy.acceptPeer = 0;
        policy.expirePeer = 0;
        policy.maxPacketsPerPoll = 0;
    }
    return policy;
}

// ── Wait for agent state (blocking, for startup only) ────────────────

bool waitForAgentState(IceAgent& agent, IceAgentState target, int timeoutMs)
{
    int waited = 0;
    while (waited < timeoutMs)
    {
        agent.tick();
        std::vector<IceEvent> evs;
        agent.pollEvents(evs);
        auto s = agent.state();
        if (s == target || s == IceAgentState::Completed || s == IceAgentState::Connected)
            return true;
        if (s == IceAgentState::Failed)
            return false;
        Sleep(50);
        waited += 50;
    }
    return false;
}

// ── Non-blocking agent tick ──────────────────────────────────────────
// Ticks the agent once, returns current state. Never blocks.
static IceAgentState tickAgentOnce(IceAgent& agent)
{
    agent.tick();
    std::vector<IceEvent> evs;
    agent.pollEvents(evs);
    return agent.state();
}

// ── Initialize ICE listener ──────────────────────────────────────────

bool initServerIceListener(ListenServerState& state)
{
    printf("[SERVER ICE] initializing ICE listener\n");
    const auto listenerPolicy = icePolicyDecision(
        mimita::host::kIcePolicyListenerConfig, 0, 0, 0, 0,
        state.netSession);
    const int gatherTimeoutMs = static_cast<int>(listenerPolicy.gatherTimeoutMs);
    const std::string startupCorrelationId =
        std::to_string(GetCurrentProcessId());
    auto logStartupStage = [&](const char* stage, uint64_t startedAtMs,
                               bool ok, const char* detail) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.server-ice-startup.stage", startupCorrelationId,
            detail, 0,
            nlohmann::json{{"stage", stage},
                           {"duration_ms", nowMs() - startedAtMs},
                           {"ok", ok},
                           {"map", state.mapName},
                           {"mode", state.gameMode},
                           {"server_pid", GetCurrentProcessId()}},
            __FILE__, __LINE__, __func__);
    };

    // Request TURN credentials from coordinator
    const uint64_t turnRequestStartedMs = nowMs();
    TurnCredentials turnCreds = coordinatorRequestTurnCredentials();
    logStartupStage("turn_credentials", turnRequestStartedMs,
                    turnCreds.ok || turnCreds.disabled,
                    turnCreds.disabled ? "coordinator direct-only policy" :
                        "TURN credential request completed");
    IceConfiguration iceConfig = loadIceConfigForTurnCredentials(turnCreds);
    if (iceConfig.turn.password.empty())
        printf("[SERVER ICE] WARNING: no TURN credentials; direct connections only\n");

    auto agent = std::make_unique<IceAgent>();
    if (!agent->initialize(iceConfig))
    {
        printf("[SERVER ICE] FATAL: agent init failed\n");
        return false;
    }
    const uint64_t gatherStartedMs = nowMs();
    if (!agent->gatherCandidates())
    {
        printf("[SERVER ICE] FATAL: gather failed\n");
        logStartupStage("candidate_gather", gatherStartedMs, false,
                        "ICE candidate gathering could not start");
        return false;
    }

    // Non-blocking gather loop (up to 15s, but returns immediately for tick loop)
    {
        int waited = 0;
        while (waited < gatherTimeoutMs)
        {
            auto s = tickAgentOnce(*agent);
            if (s == IceAgentState::GatheringComplete || s == IceAgentState::Connected || s == IceAgentState::Completed)
                break;
            if (s == IceAgentState::Failed) {
                printf("[SERVER ICE] FATAL: gather failed\n");
                logStartupStage("candidate_gather", gatherStartedMs, false,
                                "ICE candidate gathering failed");
                return false;
            }
            Sleep(50);
            waited += 50;
        }
        if (waited >= gatherTimeoutMs) {
            printf("[SERVER ICE] FATAL: gather timeout\n");
            logStartupStage("candidate_gather", gatherStartedMs, false,
                            "ICE candidate gathering timed out");
            return false;
        }
    }
    logStartupStage("candidate_gather", gatherStartedMs, true,
                    "ICE candidates gathered");

    state.iceSessionId = "host_" + std::to_string(GetCurrentProcessId())
        + "_" + std::to_string(nowMs());

    IceHostMetadata metadata;
    metadata.serverName = state.serverName.empty() ? "MiMITA Server" : state.serverName;
    metadata.map = state.mapName.empty() ? "funworldv3" : state.mapName;
    metadata.gamemode = state.gameMode.empty() ? "sandbox" : state.gameMode;
    metadata.maxPlayers = (int)state.maxPlayers;
    metadata.passwordProtected = state.passwordProtected;
    metadata.discordNotification = state.discordNotification;
    metadata.hostPlayerName = state.hostPlayerName;
    metadata.port = state.port;
    metadata.protocolVersion = (int)PROTOCOL_VERSION;
    metadata.contentSchema = "packet-registry-v1";

    const uint64_t roomRegistrationStartedMs = nowMs();
    auto hostResult = coordinatorIceHost(state.iceSessionId, agent->localSdp(), metadata);
    logStartupStage("coordinator_room_registration", roomRegistrationStartedMs,
                    hostResult.ok, "coordinator room registration completed");
    if (!hostResult.ok)
    {
        printf("[SERVER ICE] FATAL: coordinatorIceHost failed\n");
        return false;
    }

    state.serverCode = hostResult.roomCode;
    state.joinToken = hostResult.joinToken;
    state.iceListenerAgent = std::move(agent);
    mimita::host::registerIceAgent(state.iceSessionId,
                                   state.iceListenerAgent.get());
    state.lastIceCoordinatorPollMs = nowMs();

    printf("[SERVER ICE] listener registered: code=%s session=%s\n",
           hostResult.roomCode.c_str(), state.iceSessionId.c_str());
    return true;
}

void publishServerIceListener(const ListenServerState& state)
{
    if (state.serverCode.empty())
        return;

    mimita::host::ServerSessionPolicyV1 sessionPolicy{};
    sessionPolicy.version = mimita::host::kGameServerPolicyAbiVersion;
    sessionPolicy.structSize = sizeof(sessionPolicy);
    sessionPolicy.passwordProtected = state.passwordProtected ? 1u : 0u;
    sessionPolicy.maxPlayers = state.maxPlayers;
    if (!mimita::host::HostRuntime::instance().serverPolicySessionDecide(
            &sessionPolicy) || !sessionPolicy.publishRoom) {
        return;
    }

    hostedRoomSession().active = true;
    hostedRoomSession().roomCode = state.serverCode;
    hostedRoomSession().iceHostSessionId = state.iceSessionId;
    hostedRoomSession().hostToken = state.joinToken;
    hostedRoomSession().joinToken = state.joinToken;
    hostedRoomSession().serverProcessId = (uint64_t)GetCurrentProcessId();
    hostedRoomSession().coordinatorRoomType = "ice";
    hostedRoomSession().createdAtMs = nowMs();
    mimita::host::setSessionCoordinatorCode(state.serverCode);
    mimita::host::setSessionCoordinatorJoinToken(state.joinToken);
    mimita::host::setSessionPasswordState(state.passwordProtected,
                                          state.password);
}

// ── Poll coordinator for new requests + advance existing peers ───────

void tickIceCoordinator(ListenServerState& state, size_t playerCount)
{
    static uint64_t s_lastDebugLog = 0;
    static uint64_t s_lastEntryLog = 0;
    uint64_t nowDbg = nowMs();
    const auto coordinatorPolicy = icePolicyDecision(
        mimita::host::kIcePolicyCoordinatorPoll, 0, 0,
        static_cast<std::uint32_t>(gPendingIcePeers.size()),
        static_cast<std::uint32_t>(playerCount), state.netSession);

    // Unconditional heartbeat — proves function is reached at runtime
    if (nowDbg - s_lastEntryLog >= 10000) {
        printf("[TICK ICE ENTERED] agent=%d serverCode=%s\n",
               (int)(state.iceListenerAgent != nullptr), state.serverCode.c_str());
        fflush(stdout);
        s_lastEntryLog = nowDbg;
    }

    if (!state.iceListenerAgent)
    {
        if (nowDbg - s_lastDebugLog >= 5000) {
            printf("[ICE COORD DEBUG] no listener agent; serverCode=%s\n", state.serverCode.c_str());
            fflush(stdout);
            s_lastDebugLog = nowDbg;
        }
        return;
    }

    // First consume a completed HTTP request.  This is deliberately done on
    // the server thread so no ICE peer/container state crosses threads.
    CoordinatorPollResult completed;
    if (gCoordinatorPollWorker.take(completed))
    {
        const uint64_t coordinatorDurationMs =
            completed.completedAtMs - completed.startedAtMs;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.coordinator-ice-poll", "server",
            "coordinator ICE host poll completed off authoritative loop", 0,
            {{"duration_ms", coordinatorDurationMs},
             {"has_request", completed.pending.hasRequest},
             {"players", completed.playerCount},
             {"room_code", state.serverCode},
             {"background", true}},
            __FILE__, __LINE__, __FUNCTION__);

        auto pending = std::move(completed.pending);
        if (pending.hasRequest && !coordinatorPolicy.acceptPeer)
        {
            printf("[ICE HOST REQUEST] req=%s REJECTED: pending-peer admission policy\n",
                   pending.requestId.substr(0, 12).c_str());
            coordinatorIceRequestComplete(state.serverCode, pending.requestId);
            return;
        }
        if (pending.hasRequest)
        {
            // Validate SDP before creating agent
            if (pending.clientIceDescription.find("a=ice-ufrag:") == std::string::npos ||
                pending.clientIceDescription.find("a=ice-pwd:") == std::string::npos)
            {
                printf("[ICE HOST REQUEST] req=%s REJECTED: invalid SDP (missing ufrag/pwd)\n",
                       pending.requestId.substr(0, 12).c_str());
                return;
            }

            // Create per-client peer agent.  This remains on the server thread
            // because IceAgent and gPendingIcePeers are main-thread-owned.
            auto peer = std::make_unique<PendingIcePeer>();
            peer->requestId = pending.requestId;
            peer->clientSessionId = pending.clientSessionId;
            peer->clientIceDescription = pending.clientIceDescription;
            peer->startedAtMs = nowDbg;
            peer->lastEventMs = nowDbg;

            printf("[ICE HOST REQUEST] req=%s client=%s creating peer agent...\n",
                   pending.requestId.substr(0, 12).c_str(),
                   pending.clientSessionId.substr(0, 12).c_str());

            // Get TURN credentials for peer agent.  This is a join-only path;
            // the recurring host poll above is the normal-game stall source.
            TurnCredentials turnCreds = coordinatorRequestTurnCredentials();
            IceConfiguration iceConfig = loadIceConfigForTurnCredentials(turnCreds);

            auto clientAgent = std::make_unique<IceAgent>();
            if (!clientAgent->initialize(iceConfig))
            {
                printf("[ICE HOST REQUEST] peer agent init failed\n");
                return;
            }
            if (!clientAgent->gatherCandidates())
            {
                printf("[ICE HOST REQUEST] peer agent gather failed\n");
                return;
            }
            peer->agent = std::move(clientAgent);
            peer->state = PendingIcePeer::State::Gathering;
            gPendingIcePeers.push_back(std::move(peer));
        }
    }

    const uint64_t pollIntervalMs = coordinatorPolicy.pollIntervalMs;
    if (nowDbg - state.lastIceCoordinatorPollMs < pollIntervalMs)
        return;
    state.lastIceCoordinatorPollMs = nowDbg;

    // Queue the potentially slow HTTP poll and return immediately.  The
    // result is consumed at the top of a later server-loop iteration.
    gCoordinatorPollWorker.submit(state.serverCode, state.iceSessionId,
                                  playerCount, nowDbg);
    return;
}

// ── Tick all pending ICE peers (non-blocking) ────────────────────────

void tickIcePeers(const std::string& serverCode, const std::string& iceSessionId,
                  std::vector<PendingServerTransport>& pendingIceTransports)
{
    uint64_t now = nowMs();
    const auto gatherPolicy = icePolicyDecision(
        mimita::host::kIcePolicyPeerGather,
        static_cast<std::uint32_t>(PendingIcePeer::State::Gathering), 0,
        static_cast<std::uint32_t>(gPendingIcePeers.size()));
    const auto connectPolicy = icePolicyDecision(
        mimita::host::kIcePolicyPeerConnect,
        static_cast<std::uint32_t>(PendingIcePeer::State::Connecting), 0,
        static_cast<std::uint32_t>(gPendingIcePeers.size()));

    for (auto it = gPendingIcePeers.begin(); it != gPendingIcePeers.end(); )
    {
        PendingIcePeer& peer = **it;
        peer.lastEventMs = now;
        IceAgent* agent = peer.agent.get();
        if (!agent) { it = gPendingIcePeers.erase(it); continue; }

        IceAgentState agentState = tickAgentOnce(*agent);
        const bool gathering = peer.state == PendingIcePeer::State::Gathering;
        const auto& peerPolicy = gathering ? gatherPolicy : connectPolicy;
        const std::uint64_t peerElapsedMs =
            now >= peer.startedAtMs ? now - peer.startedAtMs : 0;

        if (agentState == IceAgentState::Failed) {
            printf("[ICE PEER FAIL] req=%s state=failed\n", peer.requestId.substr(0, 12).c_str());
            coordinatorIceRequestComplete(serverCode, peer.requestId);
            it = gPendingIcePeers.erase(it);
            continue;
        }

        if (peer.state == PendingIcePeer::State::Gathering)
        {
            if (agentState == IceAgentState::GatheringComplete ||
                agentState == IceAgentState::Connected ||
                agentState == IceAgentState::Completed)
            {
                printf("[ICE HOST GATHER] req=%s complete. Applying client SDP...\n",
                       peer.requestId.substr(0, 12).c_str());

                if (!agent->setRemoteDescription(peer.clientIceDescription))
                {
                    printf("[ICE HOST GATHER] setRemoteDescription FAILED\n");
                    coordinatorIceRequestComplete(serverCode, peer.requestId);
                    it = gPendingIcePeers.erase(it);
                    continue;
                }
                coordinatorIceHostAnswer(serverCode, iceSessionId,
                                         peer.requestId, agent->localSdp());
                peer.state = PendingIcePeer::State::Connecting;
            }
            else if (peerPolicy.expirePeer ||
                     peerElapsedMs > peerPolicy.gatherTimeoutMs)
            {
                printf("[ICE HOST GATHER] req=%s timed out (%ums)\n",
                       peer.requestId.substr(0, 12).c_str(),
                       peerPolicy.gatherTimeoutMs);
                coordinatorIceRequestComplete(serverCode, peer.requestId);
                it = gPendingIcePeers.erase(it);
                continue;
            }
        }
        else if (peer.state == PendingIcePeer::State::Connecting)
        {
            if (agentState == IceAgentState::Connected || agentState == IceAgentState::Completed)
            {
                printf("[ICE HOST CONNECT] req=%s connected!\n",
                       peer.requestId.substr(0, 12).c_str());
                agent->logSelectedPath();
                peer.state = PendingIcePeer::State::Connected;

                PendingServerTransport pending{};
                pending.connectionId = residentAllocateIceConnectionId();
                pending.diagnosticEndpoint =
                    residentLegacyEndpoint(pending.connectionId);
                pending.connectedAtMs = now;
                pending.transport = mimita::host::registerTransport(
                    std::make_unique<IceTransport>(std::move(peer.agent)));
                pendingIceTransports.push_back(std::move(pending));
                printf("[ICE PEER] transport pushed connection=%llu pending=%zu\n",
                       (unsigned long long)pendingIceTransports.back().connectionId.value,
                       pendingIceTransports.size());

                coordinatorIceRequestComplete(serverCode, peer.requestId);
                it = gPendingIcePeers.erase(it);
                continue;
            }
            else if (peerPolicy.expirePeer ||
                     peerElapsedMs > peerPolicy.connectTimeoutMs)
            {
                printf("[ICE HOST CONNECT] req=%s timed out (%ums)\n",
                       peer.requestId.substr(0, 12).c_str(),
                       peerPolicy.connectTimeoutMs);
                coordinatorIceRequestComplete(serverCode, peer.requestId);
                it = gPendingIcePeers.erase(it);
                continue;
            }
        }

        ++it;
    }
}

// ── Poll all connected players' ICE transports ───────────────────────

void tickServerIceTransports(SOCKET sock,
                             std::unordered_map<uint32_t, ServerPlayer>& players,
                             std::unordered_map<uint32_t, ServerNpc>& npcs,
                             std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                             uint32_t& nextEntityId,
                             uint32_t& nextProjectileId,
                             uint32_t& nextPlayerId,
                             std::vector<PendingServerTransport>& pendingIceTransports,
                             const HeadlessWorld& world,
                             uint32_t tick,
                             uint64_t& totalPacketsIn,
                             uint64_t& totalPacketsOut,
                             ServerPacketStats* stats,
                             DisagreementRetransmitState* retransmitState,
                             NpcSystem* npcSystem)
{
    // 1. Poll existing players' ICE transports
    // Deferred erasure: handleDisconnect pushes to this vector instead of
    // erasing from the map during iteration, avoiding iterator invalidation.
    std::vector<uint32_t> pendingRemovals;

    auto processIcePacket = [&](const TransportReceiveEvent& event,
                                ServerPlayer* authenticated,
                                ServerTransportHandle* claimed,
                                std::vector<uint32_t>* removals) {
        ServerPacketProcessResult result{};
        const bool handledByDll =
            mimita::host::HostRuntime::instance().serverApiAvailable() &&
            [&] {
                mimita::host::ServerFrameV1 frame{};
                frame.tick = tick;
                frame.players = &players;
                frame.npcs = &npcs;
                frame.projectiles = &projectiles;
                frame.npcSystem = npcSystem;
                frame.world = const_cast<HeadlessWorld*>(&world);
                frame.transportStats = stats;
                frame.disagreementRetransmit = retransmitState;
                frame.authenticatedPlayer = authenticated;
                frame.claimedTransport = claimed;
                frame.pendingRemovals = removals;
                frame.nextPlayerId = &nextPlayerId;
                frame.nextEntityId = &nextEntityId;
                frame.nextProjectileId = &nextProjectileId;
                frame.totalPacketsIn = &totalPacketsIn;
                frame.totalPacketsOut = &totalPacketsOut;
                frame.socket = static_cast<std::uintptr_t>(sock);
                mimita::host::ServerPacketResultV1 out{};
                const bool handled =
                    mimita::host::HostRuntime::instance().serverProcessPacket(
                        &frame, &event, &out);
                result.handled = out.handled != 0;
                result.transportConsumed = out.transportConsumed != 0;
                result.playerId = out.playerId;
                return handled;
            }();
        (void)handledByDll;
        // Hot authority only. ICE packets use the same DLL packet handler;
        // never fall back to a resident duplicate.
        return result;
    };

    const auto drainPolicy = icePolicyDecision(
        mimita::host::kIcePolicyTransportDrain, 0, 0,
        static_cast<std::uint32_t>(pendingIceTransports.size()),
        static_cast<std::uint32_t>(players.size()));
    const size_t kMaxPacketsPerPoll =
        static_cast<size_t>(drainPolicy.maxPacketsPerPoll);

    std::vector<uint32_t> playerIds;
    playerIds.reserve(players.size());
    for (const auto& kv : players)
        playerIds.push_back(kv.first);

    for (uint32_t playerId : playerIds)
    {
        auto pit = players.find(playerId);
        if (pit == players.end())
            continue;
        ServerPlayer& player = pit->second;
        if (player.transportHandle == kNoServerTransport)
            continue;
        if (!player.hasConnectionId)
        {
            player.connectionId = residentAllocateIceConnectionId();
            player.hasConnectionId = true;
            player.addr = residentLegacyEndpoint(player.connectionId);
        }

        std::vector<ReceivedPacket> pkts;
        {
            uint64_t pollStart = nowMs();
            mimita::host::pollTransport(player.transportHandle, pkts);
            uint64_t pollUs = nowMs() - pollStart;
            if (pollUs > 5)
            {
                static uint64_t lastIcePollLogMs = 0;
                uint64_t nowIcePoll = nowMs();
                if (nowIcePoll - lastIcePollLogMs >= 1000)
                {
                    lastIcePollLogMs = nowIcePoll;
                    printf("[ICE POLL] playerId=%u pollUs=%llu pkts=%zu\n",
                           player.id, (unsigned long long)pollUs, pkts.size());
                }
            }
        }

        // Limit processed packets per poll to prevent flooding from
        // a single transport (e.g. stale ICE packets after disconnect). The
        // bound is a hot policy decision (hoisted above the player loop).
        size_t packetsProcessed = 0;
        for (const ReceivedPacket& rp : pkts)
        {
            if (packetsProcessed >= kMaxPacketsPerPoll)
            {
                static uint64_t lastDropLog = 0;
                uint64_t nowDrop = nowMs();
                if (nowDrop - lastDropLog >= 1000)
                {
                    printf("[ICE DROP] playerId=%u dropped=%zu total=%zu\n",
                           playerId, pkts.size() - kMaxPacketsPerPoll, pkts.size());
                    lastDropLog = nowDrop;
                }
                break;
            }
            // Packet handlers may add or defer-remove players, invalidating the
            // references captured above. Re-resolve before every packet.
            pit = players.find(playerId);
            if (pit == players.end())
                break;
            ServerPlayer& current = pit->second;
            if (current.transportHandle == kNoServerTransport)
                break;
            TransportReceiveEvent event{};
            event.connectionId = current.connectionId;
            event.remoteEndpoint = current.addr;
            event.payload = rp.bytes.data();
            event.payloadBytes = (int)rp.bytes.size();
            event.receivedAtMs = rp.receivedAtMs;
            event.transportKind = TransportKind::Ice;
            processIcePacket(event, &current, nullptr, &pendingRemovals);
            ++packetsProcessed;
            if (std::find(pendingRemovals.begin(), pendingRemovals.end(),
                          playerId) != pendingRemovals.end())
                break;
        }

        // Empty poll results are normal transport work, not diagnostics.
        // Keep packet-level diagnostics behind the networking debug category.
    }

    // Deferred erasure: remove players that disconnected via ICE transport.
    // The transport was already closed in handleDisconnect; erasing the
    // ServerPlayer here frees the IGameTransport wrapper safely, after the
    // iteration over the map has completed.
    for (uint32_t id : pendingRemovals)
    {
        auto it = players.find(id);
        if (it != players.end())
        {
            const ServerPlayer& removed = it->second;
            const std::uint64_t removalTimeMs = nowMs();
            const std::uint64_t silentMs =
                removalTimeMs >= removed.lastHeardMs
                    ? removalTimeMs - removed.lastHeardMs : 0;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.server.player.removed", std::to_string(removed.id),
                "client_explicit_disconnect", tick,
                nlohmann::json{
                    {"player_id", removed.id},
                    {"removal_reason", "client_explicit_disconnect"},
                    {"last_heard_ms", removed.lastHeardMs},
                    {"silent_ms", silentMs},
                    {"connection_stale", removed.connectionStale},
                    {"disconnect_notice_sent", removed.connectionStateNotified},
                    {"reconnect_token_retained", !removed.reconnectToken.empty()},
                    {"players_before", players.size()},
                    {"players_after", players.size() > 0 ? players.size() - 1 : 0},
                    {"server_pid", GetCurrentProcessId()}},
                __FILE__, __LINE__, __FUNCTION__);
            printf("[DEFERRED REMOVE] removing id=%u — players left: %zu\n",
                   id, players.size() - 1);
            if (removed.transportHandle != kNoServerTransport)
                mimita::host::closeTransport(removed.transportHandle);
            mimita::host::HostRuntime::instance().serverPolicyClearActorPreset(id);
            players.erase(it);
        }
    }
    if (!pendingRemovals.empty())
        fflush(stdout);

    // 2. Process pending ICE transports (unregistered clients)
    for (auto it = pendingIceTransports.begin(); it != pendingIceTransports.end(); )
    {
        PendingServerTransport& pending = *it;
        if (pending.transport == kNoServerTransport)
        {
            it = pendingIceTransports.erase(it);
            continue;
        }

        std::vector<ReceivedPacket> pkts;
        mimita::host::pollTransport(pending.transport, pkts);

        bool processed = false;
        for (const ReceivedPacket& rp : pkts)
        {
            TransportReceiveEvent event{};
            event.connectionId = pending.connectionId;
            event.remoteEndpoint = pending.diagnosticEndpoint;
            event.payload = rp.bytes.data();
            event.payloadBytes = (int)rp.bytes.size();
            event.receivedAtMs = rp.receivedAtMs;
            event.transportKind = TransportKind::Ice;
            ServerPacketProcessResult result =
                processIcePacket(event, nullptr, &pending.transport, nullptr);
            processed = result.transportConsumed;
            if (processed)
                break;
        }

        if (processed)
            it = pendingIceTransports.erase(it);
        else
            ++it;
    }
}

// ── Send data to a specific player ───────────────────────────────────

bool serverSendToPlayer(SOCKET sock, const ServerPlayer& player,
                         const void* data, size_t size)
{
    if (player.transportHandle != kNoServerTransport &&
        mimita::host::sendTransport(player.transportHandle, data, size))
        return true;
    if (sock == INVALID_SOCKET) return false;
    int sent = sendto(sock, (const char*)data, (int)size, 0,
                      (sockaddr*)&player.addr, sizeof(player.addr));
    return sent != SOCKET_ERROR;
}

bool serverSendToEndpoint(SOCKET sock, const sockaddr_in& to,
                          const void* data, size_t size)
{
    if (sock == INVALID_SOCKET || !data || size == 0) return false;
    int sent = sendto(sock, (const char*)data, (int)size, 0,
                      (const sockaddr*)&to, sizeof(to));
    return sent != SOCKET_ERROR;
}

} // namespace MimitaNet
