#pragma once

#include "network/server.h"
#include "network/server-headless-world.h"
#include "network/server-player.h"
#include "network/server-npc.h"

namespace MimitaNet {

struct HostedRoomSession
{
    bool active = false;
    std::string roomCode;
    std::string hostToken;
    std::string joinToken;
    uint64_t serverProcessId = 0;
    std::string serverEndpoint;
    std::string iceHostSessionId;
    std::string coordinatorRoomType; // "normal" or "ice"
    uint64_t createdAtMs = 0;
    uint64_t lastHeartbeatMs = 0;
};

inline HostedRoomSession& hostedRoomSession()
{
    static HostedRoomSession session;
    return session;
}

// ─── Server Launch Settings (shared by UI, process launch, headless) ──────

struct ServerLaunchSettings
{
    std::string serverName = "MiMITA Server";
    std::string mapName = "funworldv3";
    std::string gameMode = "sandbox";
    uint32_t maxPlayers = 999;
    bool passwordProtected = false;
    std::string password;
    bool startupNpcsEnabled = true;
    uint32_t startupNpcCount = 3;
    uint16_t port = DEFAULT_PORT;
    std::string serverCode;
    bool externalProcessLaunched = false;
    bool startLocalServer = false;
    std::string turnPassword;
    std::string hostPlayerName;
    bool duelMode = false;
    std::string gamemodeId = "duel";
    int weaponSetId = 1;
    bool weaponSetExplicit = false;
    bool autoMapRotation = true;
    uint32_t mapRotationMinutes = 15;
    bool discordNotification = true;

    // Resolved state (set during startup, not from UI)
    std::string resolvedMapPath;
};

// Server-side bookkeeping for destructible physical-entity replication.
// Edges are detected by comparing the authoritative entity list against what
// each client was already told: spawn on first sight, cut events when the
// geometry revision grows, despawn when the entity disappears.
struct PhysicalEntityReplicationState
{
    // playerId -> (networkId -> number of cuts already sent to that client).
    // Spawns are replayed to players who join after the entity existed, so the
    // Payload cart is visible to the first client regardless of join order.
    std::unordered_map<uint32_t,
        std::unordered_map<uint32_t, uint32_t>> playerKnownCuts;
};

// ─── Listen Server (host runs server in same process) ──────────────────────

struct ListenServerState
{
    // Out-of-line destructor: the unique_ptr members hold incomplete types in
    // headers, and the state object outlives its defining TU in some binaries.
    ~ListenServerState();

    bool active = false;
    SOCKET sock = INVALID_SOCKET;
    std::uint64_t netSession = 0;
    std::unordered_map<uint32_t, ServerPlayer> players;
    std::unordered_map<uint32_t, ServerNpc> npcs;
    std::unordered_map<uint32_t, ServerProjectile> projectiles;
    HeadlessWorld world;
    uint32_t nextPlayerId = 1;
    uint32_t nextEntityId = 1000;
    uint32_t nextProjectileId = 1;
    uint32_t tick = 0;
    uint64_t lastLog = 0;
    uint64_t totalPacketsIn = 0;
    uint64_t totalPacketsOut = 0;
    uint64_t startTimeMs = 0;
    uint16_t port = DEFAULT_PORT;
    std::string serverCode;
    std::string joinToken;
    std::string serverName = "MiMITA Server";
    std::string hostPlayerName;
    std::string mapName = "funworldv3";
    std::string gameMode = "sandbox";
    uint32_t maxPlayers = 999;
    int weaponSetId = 1;
    bool weaponSetExplicit = false;
    bool autoMapRotation = true;
    uint32_t mapRotationMinutes = 15;
    bool discordNotification = true;
    uint64_t nextMapRotationMs = 0;
    bool mapRotationAnnounced = false;
    bool passwordProtected = false;
    std::string password;
    // ── Background thread for 60 Hz independent server timing ──────
    std::atomic<bool> serverRunning{false};
    std::thread serverThread;

    // ── Legacy timing (kept for compatibility) ─────────────────────
    float accumulator = 0.0f;
    uint64_t lastHeartbeatMs = 0;
    std::string publicIp;
    std::string hostSessionId;
    DisagreementRetransmitState disagreementRetransmit;
    PhysicalEntityReplicationState physicalEntityReplication;
    ServerVehicleState vehicleState;

    // ── Real NPC simulation (reuses the client NpcSystem) ─────────
    std::unique_ptr<NpcSystem> npcSystem;
    std::unique_ptr<World> npcWorld;
    void* mirrorPlayer = nullptr;
    std::unordered_set<uint32_t> npcIdsAlive;

    // ── ICE server support ─────────────────────────────────────────────
    std::unique_ptr<class IceAgent> iceListenerAgent;
    std::string iceSessionId;
    uint64_t lastIceCoordinatorPollMs = 0;
    // Pending ICE transports: agents created for new clients but not yet
    // associated with a player (waiting for first Hello packet).
    std::vector<PendingServerTransport> pendingIceTransports;
};

bool startListenServer(ListenServerState& state, uint16_t port,
    const std::string& publicIp = "", const std::string& hostSessionId = "",
    const ServerLaunchSettings* settings = nullptr);
void stopListenServer(ListenServerState& state);
void tickListenServer(ListenServerState& state, float dt);
// ── Non-blocking ICE peer handshake state ────────────────────────────
struct PendingIcePeer {
    std::string requestId;
    std::string clientSessionId;
    std::string clientIceDescription;
    std::unique_ptr<class IceAgent> agent;
    enum class State { Idle, Gathering, WaitingAnswer, Connecting, Connected, Failed };
    State state = State::Idle;
    uint64_t startedAtMs = 0;
    uint64_t lastEventMs = 0;
    int failCount = 0;
};

extern std::vector<std::unique_ptr<PendingIcePeer>> gPendingIcePeers;

bool initServerIceListener(ListenServerState& state);
void publishServerIceListener(const ListenServerState& state);
void shutdownIceCoordinatorPoller();
void tickIceCoordinator(ListenServerState& state, size_t playerCount);
void tickIcePeers(const std::string& serverCode, const std::string& iceSessionId,
                  std::vector<PendingServerTransport>& pendingIceTransports);
bool waitForAgentState(class IceAgent& agent, IceAgentState target, int timeoutMs);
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
                             ServerPacketStats* stats = nullptr,
                             DisagreementRetransmitState* retransmitState = nullptr,
                             NpcSystem* npcSystem = nullptr);

} // namespace MimitaNet
