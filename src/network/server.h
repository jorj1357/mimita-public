// 08 31 2026, 17 14
/* purpose
* Declares authoritative server state, constants, and subsystem entry points.
* Shares fixed 60 Hz server interfaces with network, projectile, NPC, and player code.
* Exposes lightweight diagnostics required by server tick stability reporting.
* Does NOT implement packet transport, rendering, or gameplay simulation bodies.
* Does NOT define local-only gameplay paths or client prediction behavior.
* Does NOT own weapon definitions, website APIs, or asset loading policy.
*/

#pragma once

#include "physics/collision-primitives.h"
#include "network/net_common.h"
#include "network/actor-lifecycle.h"
#include "network/schema/packet-avatar.h"
#include "network/schema/packet-chat.h"
#include "network/schema/packet-combat.h"
#include "network/schema/packet-common.h"
#include "network/server-transport-types.h"
#include "network/disagreement-rate-limit.h"
#include "network/ice/ice-agent.h"
#include "network/movement-validation-types.h"
#include "physics/movement/movement-types.h"
#include "entities/avatar-rig.h"
#include "entities/actor-body.h"
#include "combat/weapon-physical-contact.h"
#include "combat/attack-timeline.h"
#include "combat/weapon-quick-hit-state.h"
#include "combat/weapon-spyknife-state.h"
#include "vip/vip-appearance.h"
#include "ragdoll/ragdoll-replication.h"

#include <memory>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <limits>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

// Forward declarations so the server can hold a real client NpcSystem/World/
// Player for authoritative NPC simulation without pulling those headers in.
class NpcSystem;
class Npc;
struct World;
struct Player;
struct NavigationAgentProfile;
class RecastNavMeshCandidate;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

namespace MimitaNet {
struct SnapshotEntity;
}


struct StaticUnionStats;
struct RpgProfileState;
struct WeaponDefinition;

namespace MimitaNet {

struct ListenServerState;
struct ServerPlayer;
struct ServerNpc;
struct ServerNpcBodyPartSample;
struct ServerPlayerBodyPartTemplate;
struct HeadlessWorld;

// Server-authoritative vehicle lifecycle state shared by the dedicated and
// listen-server tick paths. The vehicle bodies themselves live in VehicleSystem.
struct ServerVehicleState
{
    std::string mapId;
    uint64_t mapRevision = 0;
    uint64_t vehicleHash = 0;
    bool mapInitialized = false;
    std::unordered_map<uint32_t, std::unordered_set<uint32_t>> knownVehicles;
    // Vehicle Arena NPC car driver ids and the vehicle each drives. NPCs use
    // the same VehicleInput surface as human drivers.
    std::unordered_set<uint32_t> npcDriverIds;
    uint32_t npcVehicleId = 0;
    // Optional second bot (probe mode MIMITA_ARENA_BOT_VS_BOT): a bot on the
    // other team so two NPCs can play each other without a human.
    uint32_t npcVehicleId2 = 0;
    // Vehicle that last touched the ball, for "who scored".
    uint32_t lastBallTouchVehicleId = 0;
    // Save detection: the ball's previous velocity and last known toucher, so
    // a contact that turns a ball away from its own goal is identifiable.
    glm::vec3 arenaPrevBallVelocity{0.0f};
    uint32_t arenaPrevBallToucher = 0;
    // Vehicle Arena scoring and pad ownership. Goal detection is edge-triggered
    // so one crossing scores once; pad timers are server-authoritative.
    std::string arenaGoalInside;
    uint64_t arenaLastGoalTick = 0;
    std::vector<uint32_t> boostPadReadyTick;
};

// Bookkeeping for destructible physical-entity replication. Defined near
// ListenServerState; declared early because post-tick helpers above that
// definition take it by reference.
struct PhysicalEntityReplicationState;

constexpr float PLAYER_RADIUS = 0.65f;
constexpr float PLAYER_HEIGHT = 3.5f;

// Hit-rewind lookback: how many ticks before the attacker's fire-time snapshot
// the server validates hits. In direct mode the attacker renders the newest
// snapshot, so 0 is the exact "what you saw" tick — the mathematical minimum.
constexpr uint32_t REWIND_INTERP_DELAY_TICKS = 0;

// Backstop for the authoritative-transform-ack gate: after this long with no
// matching-lifecycle movement report the ack is cleared so a respawned player
// can never stay frozen at the spawn point under sustained packet loss. The
// lifecycle (spawn generation + transform epoch) checks in movement validation
// still reject every stale-life report.
constexpr uint32_t kAuthoritativeTransformAckTimeoutMs = 1500;

// Host-only server-authoritative game overrides (set via terminal commands on
// the host: healthall / setspawn_set / setspawn). The server applies them to
// spawns and kill-heals. Non-host clients never see these commands.
struct ServerGameOverrides
{
    int maxHpOverride = 0;            // 0 = default 100
    bool spawnOverrideEnabled = false;
    glm::vec3 spawnOverridePosition{0.0f};
};
ServerGameOverrides& serverGameOverrides();
// Display name advertised by the launcher. It is informational only; host
// authority is assigned to the first accepted player session by stable ID.
extern std::string gServerHostPlayerName;
// Stable server-session owner. Names can change between launcher/auth/join
// paths, so they must never decide host authority.
extern uint32_t gServerHostPlayerId;
uint32_t serverHostPlayerId();
void setServerHostPlayerId(uint32_t playerId);
// True when this process is the server host: dedicated (--server) or running a
// listen server. Terminal commands gate on this.
bool isServerHost();
// Returns the host-set spawn position when the override is enabled, else the
// map's default fallback. Applied to every player/NPC spawn on the server.
inline glm::vec3 effectiveServerSpawn(const glm::vec3& fallback)
{
    const ServerGameOverrides& o = serverGameOverrides();
    return o.spawnOverrideEnabled ? o.spawnOverridePosition : fallback;
}
// Authoritative max HP for spawns + kill-heals (healthall override or 100).
inline int serverMaxHp()
{
    const ServerGameOverrides& o = serverGameOverrides();
    return o.maxHpOverride > 0 ? o.maxHpOverride : 100;
}


// Hash for ivec3 keys used in HeadlessWorld spatial grid


struct TransportReceiveEvent
{
    TransportConnectionId connectionId{};
    sockaddr_in remoteEndpoint{};
    const uint8_t* payload = nullptr;
    int payloadBytes = 0;
    uint64_t receivedAtMs = 0;
    TransportKind transportKind = TransportKind::Udp;
};

struct PendingServerTransport
{
    TransportConnectionId connectionId{};
    sockaddr_in diagnosticEndpoint{};
    uint64_t connectedAtMs = 0;
    ServerTransportHandle transport = kNoServerTransport;
};

struct ServerPacketStats
{
    uint64_t recvAttempts = 0;
    uint64_t recvWouldBlock = 0;
    uint64_t recvErrors = 0;
    uint64_t malformedPackets = 0;
    uint64_t protocolMismatches = 0;
    uint64_t unknownPacketTypes = 0;
    uint64_t helloPackets = 0;
    uint64_t joinPackets = 0;
    uint64_t reconnectPackets = 0;
    uint64_t inputPackets = 0;
};

struct ServerPacketProcessResult
{
    bool decoded = false;
    bool handled = false;
    bool transportConsumed = false;
    uint32_t playerId = 0;
};

enum class ReliableGameplayEventQueueResult : uint8_t
{
    Queued,
    ConnectionUnavailable,
    BacklogSaturated
};


// Shared actor lifecycle adapter for the authoritative NPC body. The NPC
// simulation keeps its existing type during the ECS migration, but all new
// lives must pass through the shared spawn finalization boundary.
void finalizeServerNpcSpawn(Npc& npc, ActorSpawnReason reason);

// Shared damage vocabulary. Players and NPCs are different actor kinds, but
// damage must describe an actor hurting another actor rather than selecting a
// player-only or NPC-only subsystem.
enum class ServerDamageSource : uint8_t
{
    Hitscan,
    Melee,
    PhysicalContact,
    RocketExplosion,
    GrenadeExplosion,
    Environment
};

enum class ServerActorKind : uint8_t { Player = ENTITY_PLAYER, Npc = ENTITY_NPC };

struct ServerActorRef
{
    uint32_t id = 0;
    ServerActorKind kind = ServerActorKind::Player;
    ServerPlayer* player = nullptr;
    ServerNpc* npc = nullptr;
};

struct ServerActorDamageRequest
{
    ServerActorRef attacker;
    ServerActorRef victim;
    int damage = 0;
    glm::vec3 knockback{0.0f};
    ServerDamageSource source = ServerDamageSource::Hitscan;
    ActorBodyPart bodyPart = ActorBodyPart::Unknown;
    glm::vec3 hitPoint{0.0f};
    std::string weaponId;
    std::string weaponDisplayName;
    uint32_t eventId = 0;
    uint64_t correlationId = 0;
    uint32_t mapEpoch = 0;
    uint32_t serverTick = 0;
    // Tool/runtime attribution (AimTools and other generic tool owners).
    std::string damageId;
    std::string toolId;
    std::string actionId;
};

struct ServerDamageResult
{
    bool applied = false;
    bool killed = false;
    int healthBefore = 0;
    int healthAfter = 0;
    int damageApplied = 0;
    ActorBodyPart bodyPart = ActorBodyPart::Unknown;
    uint8_t partHealthBefore = 0;
    uint8_t partHealthAfter = 0;
    bool partDestroyed = false;
    std::string rejectionReason;
    uint32_t eventId = 0;
    uint64_t correlationId = 0;
};

struct ServerPhysicalContactResult {
    ServerActorDamageRequest request;
    ServerDamageResult result;
    glm::vec3 hit{0};
    float force = 0;
    bool presentImpact = false;
};

struct ServerProjectile
{
    uint32_t id = 0;
    uint32_t ownerPlayerId = 0;
    uint32_t ownerNpcId = 0;       // NPC that fired this projectile (0 = player-fired)
    uint32_t fireSerial = 0;
    uint8_t weaponType = NETWORK_WEAPON_NONE;
    // Dynamic weapon definition. The legacy weaponType remains the projectile
    // family (grenade launcher) for compatibility; this preserves the actual
    // throwable identity such as frag/smoke/fire/darkbang.
    uint16_t weaponDefNetworkId = 0;
    glm::vec3 position{0.0f};
    glm::vec3 previousPosition{0.0f};
    glm::vec3 velocity{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 angularVelocity{0.0f};
    float age = 0.0f;
    float lifetime = 0.0f;
    float radius = 0.0f;
    float splashRadius = 0.0f;
    float splashDamage = 0.0f;
    // Negative keeps legacy exponential falloff; non-negative is edge damage.
    float splashEdgeDamage = -1.0f;
    float splashExponent = 2.0f;
    float knockbackStrength = 0.0f;
    float selfKnockbackMultiplier = 1.0f;
    float selfDamageMultiplier = 1.0f;
    float gravity = 0.0f;
    float drag = 0.0f;
    float restitution = 0.0f;
    float friction = 0.0f;
    float armingDistance = 0.0f;
    float armingTime = 0.0f;
    float minBounceSpeed = 0.0f;
    float angularDrag = 0.0f;
    float distanceTraveled = 0.0f;
    float stateAccumulator = 0.0f;
    int bounceCount = 0;
    int maxBounceCount = 0;
    // Remaining surfaces this projectile may cut through before it stops. 1 is
    // the single-surface default; higher bores a tunnel.
    int penetrationsRemaining = 1;
    bool exploded = false;
    bool worldTouched = false;
    bool explodeOnPlayerImpact = true;
    bool explodeOnWorldImpact = false;
    // R-UPGRADE-HOMING-01: owner owns aim-steered homing rockets. The server
    // steers this projectile toward the owner's latest camera forward.
    bool homing = false;
    float homingTurnRateDeg = 240.0f;
    bool explodeOnLifetime = true;
    bool splashLineOfSight = true;
    uint32_t spawnTick = 0;
    // Server tick represented by the shooter's rendered world when this
    // projectile was fired.  `simulationTick` advances from this historical
    // launch tick to the live server tick so delayed requests replay against
    // the same target timeline the shooter saw.
    uint32_t fireViewTick = 0;
    uint32_t simulationTick = 0;
};

struct ServerProjectilePerfStats
{
    uint64_t projectileSimUs = 0;
    uint64_t triangleQueryCount = 0;
    uint64_t triangleCandidateTotal = 0;
    uint32_t triangleCandidateMax = 0;
    uint64_t playerCapsuleCandidateTotal = 0;
    uint32_t playerCapsuleCandidateMax = 0;
    uint64_t correctionPackets = 0;
    uint64_t correctionBytes = 0;
    uint32_t activeProjectiles = 0;
    uint32_t movingProjectiles = 0;
    uint32_t sleepingProjectiles = 0;
};

struct ServerProjectileAttackResult
{
    bool accepted = false;
    uint8_t reason = 0;
    uint32_t projectileId = 0;
    int32_t magazineAmmo = -1;
    int32_t reserveAmmo = -1;
    uint64_t nextAllowedFireTick = 0;
    uint32_t stateRevision = 0;
};

ServerProjectilePerfStats consumeServerProjectilePerfStats();

// Timestamp
const char* serverTimestamp();

// Address comparison
bool sameAddress(const sockaddr_in& a, const sockaddr_in& b);

// Name utilities
void copyName(char (&dst)[MAX_NAME_BYTES], const std::string& name);
std::string uniquePlayerName(
    const std::unordered_map<uint32_t, ServerPlayer>& players,
    const std::string& requested,
    uint32_t ownId);

// World loading
bool loadHeadlessWorld(const char* path, HeadlessWorld& world);

// Rebuilds the HeadlessWorld collision broadphase (chunks + sub-grids) from its
// current triangle list. Shared by map load and procedural room appends.
void buildHeadlessCollisionChunks(HeadlessWorld& world);
// Run authored/LOD finalization on the current triangle list: decimation,
// static solid union, face removal, bounds, and broadphase construction.
void finalizeHeadlessWorldCollision(HeadlessWorld& world,
                                    ::StaticUnionStats* unionStats = nullptr,
                                    ::StaticUnionStats* removalStats = nullptr);
void flushServerWorldImpacts(HeadlessWorld& world, World& npcWorld,
                             const std::string& mapId, uint32_t tick);
void submitExplosionWorldImpacts(const HeadlessWorld& world,
                                 const glm::vec3& center, float radius,
                                 float energyJ, float sourceMassKg,
                                 float sourceRadiusM, float penetrationM,
                                 uint32_t sourceEntityId, uint32_t tick);
void clearServerWorldDestruction(HeadlessWorld& world);
void clearDeferredServerWorldImpacts(HeadlessWorld& world);
void resetServerWorldDestruction(HeadlessWorld& world, World& npcWorld,
                                 uint32_t tick);

// Appends a transformed copy of a template's collision triangles to an existing
// HeadlessWorld and rebuilds its broadphase and bounds. Used by the server to
// place procedural room instances so player/projectile collision matches the
// client's appended World geometry.
void appendHeadlessWorldInstance(HeadlessWorld& target,
                                 const HeadlessWorld& templateWorld,
                                 const glm::mat4& transform,
                                 bool rebuildCollision = true);

// Removes appended triangles by truncating to baseTriangleCount and rebuilding
// the broadphase and bounds.
void truncateHeadlessWorld(HeadlessWorld& target, size_t baseTriangleCount);

// Broadphase: gather candidate triangle indices intersecting an AABB
// Uses HeadlessWorld's uniform spatial grid. Shared by player and projectile collision.
void gatherHeadlessTrianglesForAABB(
    const HeadlessWorld& world,
    const AABB& queryBounds,
    float expansion,
    std::vector<int>& out);

// Geometry
glm::vec3 closestPointTriangle(glm::vec3 p, glm::vec3 a, glm::vec3 b, glm::vec3 c);

// Collision
void resolveWorldCollision(ServerPlayer& p, const HeadlessWorld& world);

// Player simulation
void resetPlayerForSpawn(ServerPlayer& player, bool isInitialSpawn);
void completeAuthoritativeSpawn(SOCKET sock, ServerPlayer& player, bool isInitialSpawn);
// Picks and validates the authoritative spawn for a player. Prefers authored
// spawn points where the capsule fits and can stand, then derives a validated
// standing position by probing collision geometry (maps with no authored spawn
// points), then a validated default. Respects the host spawn override. Returns
// false when no safe position exists; the caller must not place the actor and
// must surface the refusal instead of using a stale/out-of-world coordinate.
bool serverPickSafeSpawn(const HeadlessWorld* world, uint32_t playerId,
                         glm::vec3& outPos, float& outYaw, size_t* outIndex = nullptr);
bool serverSpawnSafetySelfTest(std::string& report);
void tickWeaponRuntimes(std::unordered_map<uint32_t, ServerPlayer>& players, uint32_t currentTick);
void handleSpawnAck(SOCKET sock, const char* buffer, int bytes,
                     std::unordered_map<uint32_t, ServerPlayer>& players,
                     uint32_t tick);
void handleReloadRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                          std::unordered_map<uint32_t, ServerPlayer>& players,
                          uint32_t tick, uint64_t& totalPacketsOut);
void simulatePlayer(ServerPlayer& p, const HeadlessWorld& world);
void pushPositionHistory(ServerPlayer& p, uint32_t tick);
bool getPositionAtTick(const ServerPlayer& p, uint32_t targetTick, glm::vec3& outPos);
bool getPlayerPoseAtTick(const ServerPlayer& p, uint32_t targetTick,
                         glm::vec3& outPos, float& outYaw);
// Replicated limb pose nearest (or bracketing) the rewind tick. Returns false
// when the player has no active replicated pose, so callers fall back to the
// static body template.
bool getPlayerRagdollPoseAtTick(const ServerPlayer& p, uint32_t targetTick,
                                RagdollReplicationPose& out);
// Begin a new broadcast-smoothing segment toward the just-accepted report.
void beginServerBroadcastInterp(ServerPlayer& player, uint32_t serverTick);
// Advance the broadcast-smoothing segment by one server tick.
void updateServerBroadcastInterp(ServerPlayer& player, uint32_t serverTick);
// Map an attack's fire-time snapshot tick into a server rewind tick.
uint32_t estimateServerRewindTick(const ServerPlayer& attacker,
                                  uint32_t clientSimulationTick,
                                  uint32_t serverTick);
SnapshotEntity makePlayerEntity(const ServerPlayer& player);

// NPC simulation
SnapshotEntity makeNpcEntity(const ServerNpc& npc);
// Hit-rewind lag compensation for NPCs (mirrors the player posHistory path).
void pushNpcPositionHistory(ServerNpc& npc, uint32_t tick);
bool getNpcPositionAtTick(const ServerNpc& npc, uint32_t targetTick, glm::vec3& outPos);
bool getNpcPoseAtTick(const ServerNpc& npc, uint32_t targetTick,
                      glm::vec3& outPos, float& outYaw);
// Returns the body-part AABBs the NPC rendered at a past broadcast tick, so the
// authoritative re-trace validates exactly what the attacker saw (no capsule).
bool getNpcBodyPartsAtTick(const ServerNpc& npc, uint32_t targetTick,
                           const ServerNpcBodyPartSample** outParts,
                           uint8_t* outPartCount);
// Standard player body-part template (default pose, yaw 0 offsets) used to
// reconstruct PLAYER and NPC hitboxes at the rewound pose. Loaded headlessly
// from the default player GLB (server-body-template.cpp) — no invisible capsule.
extern std::vector<ServerPlayerBodyPartTemplate> gServerBodyTemplate;
bool loadServerBodyTemplateFromGlb(const char* path,
                                   std::vector<ServerPlayerBodyPartTemplate>& out);
const std::vector<ServerPlayerBodyPartTemplate>* standardPlayerBodyTemplate();

// Build a CPU-only client World (collision only — no GPU upload) for the real
// NpcSystem to simulate against, derived from the headless collision world.
void buildNpcWorldCollision(World& npcWorld, const HeadlessWorld& hw,
                            bool allowRecastPrewarm = true);

// Worker-safe candidate build. Never touches PhysicalEntitySystem,
// BehaviorProfileRegistry, serverInfiniteCollisionReset, or the Recast
// singleton. The caller supplies destructible surface triangles captured on
// the owning thread and receives an unpublished navmesh candidate.
bool buildNpcWorldCollisionDetached(
    World& npcWorld, const HeadlessWorld& hw,
    const std::vector<CollisionTriangle>& destructibleSurfaceTriangles,
    bool buildRecast, const NavigationAgentProfile& recastProfile,
    RecastNavMeshCandidate* navOut);

// Server-side NPC simulation that reuses the real client NpcSystem so online
// NPCs behave exactly like the local ones (movement, aim, firing). The
// existing ServerNpc map is kept as the snapshot/broadcast representation and
// is rebuilt from the simulated NPCs every tick.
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
                        uint64_t& totalPacketsOut);

// Broadcast an NpcDamageEventPacket to every connected player. Used by all
// server-side NPC damage sources (hitscan, projectiles, npc_damage command)
// so clients can present hit feedback and deaths through one path.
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
    uint8_t attackerEntityType = ENTITY_PLAYER,
    float contactForce = -1.0f,
    uint8_t bodyPart = 0,
    bool punchThrough = false);

// Raycast
bool serverRayTriangle(const glm::vec3& origin, const glm::vec3& direction,
                       const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
                       float& outDist);
bool serverRaycastWorld(const glm::vec3& origin, const glm::vec3& direction,
                         float maxDist, const HeadlessWorld& world,
                         glm::vec3& outHitPos, glm::vec3& outNormal,
                         uint32_t* outPhysicalEntityId = nullptr,
                         uint32_t* outWorldSolidId = nullptr);
// Resolves a map triangle index to its stable imported solid id, including the
// authored baseline after that solid has been hidden by activation.
uint32_t serverWorldSolidIdAtTriangle(const HeadlessWorld& world, size_t index);
// Swept-sphere world trace for thick-beam hitscan (same contract as
// serverRaycastWorld but the beam has `radius` so walls block it correctly).
bool serverSweptSphereWorld(const glm::vec3& origin, const glm::vec3& direction,
                            float maxDist, float radius, const HeadlessWorld& world,
                            float& outHitDist, glm::vec3& outNormal);
const char* transportKindName(TransportKind kind);
TransportConnectionId makeUdpConnectionId(const sockaddr_in& endpoint);
TransportConnectionId allocateIceConnectionId();
sockaddr_in legacyEndpointForTransportConnection(TransportConnectionId id);
bool playerOwnsConnectionSource(const ServerPlayer& player,
                                const sockaddr_in* endpoint,
                                const TransportConnectionId* connectionId);

// Packet handlers
struct DisagreementRetransmitState;
void handleHello(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                 std::unordered_map<uint32_t, ServerPlayer>& players,
                 uint32_t& nextPlayerId, uint32_t tick, uint64_t& totalPacketsOut,
                 const HeadlessWorld* world = nullptr,
                 const TransportConnectionId* connectionId = nullptr,
                 ServerTransportHandle* claimedTransport = nullptr);
void handleInputPacket(const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       const HeadlessWorld& world,
                       uint32_t& nextEntityId,
                       std::unordered_map<uint32_t, ServerNpc>& npcs,
                       const sockaddr_in* from = nullptr,
                       uint32_t serverTick = 0,
                       const TransportConnectionId* connectionId = nullptr,
                       SOCKET sock = INVALID_SOCKET,
                       uint64_t* totalPacketsOut = nullptr,
                       DisagreementRetransmitState* retransmitState = nullptr);
void handleDisconnect(SOCKET sock, std::unordered_map<uint32_t, ServerPlayer>& players,
                      const char* buffer, uint32_t tick,
                      uint64_t& totalPacketsOut,
                      std::vector<uint32_t>* pendingRemovals = nullptr);
void handleSpawnNpcRequest(const char* buffer, int bytes,
                           std::unordered_map<uint32_t, ServerPlayer>& players,
                           uint32_t& nextEntityId,
                           std::unordered_map<uint32_t, ServerNpc>& npcs);
void handleTeleportRequest(const char* buffer, int bytes,
                           std::unordered_map<uint32_t, ServerPlayer>& players,
                           const HeadlessWorld& world);
void handleExplodeRequest(const char* buffer, int bytes,
                          std::unordered_map<uint32_t, ServerPlayer>& players);
// ── Disagreement retransmission (defined before use in shot/send helpers) ─
constexpr int DISAGREEMENT_RETRANSMIT_MAX = 8;
constexpr int DISAGREEMENT_RETRANSMIT_TICKS = 4;

struct PendingDisagreement
{
    DisagreementPacket packet;
    uint8_t retransmitsLeft = 0;
    bool active = false;
};

struct DisagreementRetransmitState
{
    PendingDisagreement events[DISAGREEMENT_RETRANSMIT_MAX];
    uint32_t nextEventId = 1;
    // Global server-wide rate limit for disagreement broadcasts.
    DisagreementRateLimitState rateLimit;
};

void handleShotRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       const HeadlessWorld& world,
                       uint32_t tick, uint64_t& totalPacketsOut,
                       DisagreementRetransmitState* retransmitState = nullptr);
void handleAttackRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         std::unordered_map<uint32_t, ServerNpc>& npcs,
                         std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                         uint32_t& nextProjectileId,
                         const HeadlessWorld& world,
                         uint32_t tick, uint64_t& totalPacketsOut,
                         DisagreementRetransmitState* retransmitState = nullptr);
// Fire due queued attacks once per server tick. Called from the world phase so
// projectiles, NPC mirrors, and the world are all available to the shared
// attack handler.
void drainAttackQueues(SOCKET sock,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       std::unordered_map<uint32_t, ServerNpc>& npcs,
                       std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                       uint32_t& nextProjectileId,
                       const HeadlessWorld& world,
                       uint32_t tick, uint64_t& totalPacketsOut,
                       DisagreementRetransmitState* retransmitState);
// Flush the 1 Hz per-player attack funnel window.
void emitCombatWindows(std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint32_t tick);
ServerProjectileAttackResult handleGenericProjectileAttack(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    std::unordered_map<uint32_t, ServerProjectile>& projectiles,
    uint32_t& nextProjectileId,
    ServerPlayer& shooter,
    const WeaponDefinition& definition,
    uint32_t requestId,
    const glm::vec3& origin,
    const glm::vec3& direction,
    uint32_t clientSimulationTick,
    uint32_t tick,
    uint64_t& totalPacketsOut);
void tickServerProjectiles(SOCKET sock,
                           std::unordered_map<uint32_t, ServerPlayer>& players,
                           std::unordered_map<uint32_t, ServerNpc>& npcs,
                           std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                           const HeadlessWorld& world,
                           float dt, uint32_t tick, uint64_t& totalPacketsOut);
// Removes NPC-fired projectiles as soon as their owner is dead or missing and
// sends the terminal event to clients so a dead NPC cannot keep attacking.
void cancelDeadNpcProjectiles(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    const std::unordered_map<uint32_t, ServerNpc>& npcs,
    std::unordered_map<uint32_t, ServerProjectile>& projectiles,
    uint32_t tick,
    uint64_t& totalPacketsOut);
void tickServerPhysicalContactWeapons(SOCKET sock,
                                      std::unordered_map<uint32_t, ServerPlayer>& players,
                                      std::unordered_map<uint32_t, ServerNpc>& npcs,
                                      const HeadlessWorld& world,
                                      float dt, uint32_t tick,
                                      uint64_t& totalPacketsOut);
void tickServerAnimatedPhysicalContactWeapons(SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs, uint32_t tick, uint64_t& totalPacketsOut,
    std::vector<ServerPhysicalContactResult>* localResults = nullptr,
    const HeadlessWorld* world = nullptr);
void tickServerWeaponAnimationActions(std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs, uint32_t tick);

// ── Melee action runtime (Captain Falcon move set) ────────────────────
// Advances every active Melee action, sweeps its limb-attached hitbox during
// active ticks, and applies percent/knockback/impulses. Server-authoritative
// first slice; client prediction/referee is added later.
void tickServerMeleeActions(SOCKET sock,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            std::unordered_map<uint32_t, ServerNpc>& npcs,
                            uint32_t tick, uint64_t& totalPacketsOut);
// Starts a named action for the attacker using the move set on its equipped
// definition. Returns false when the attacker has no Melee move set or the
// action id is unknown.
bool serverMeleeStartAction(ServerPlayer& attacker, const std::string& actionId,
                            uint32_t tick);
void serverMeleeCancelAction(ServerPlayer& attacker, uint32_t tick,
                             const char* reason);
void serverWriteWeaponActionSnapshot(const std::string& definitionId, bool active,
    const std::string& actionId, uint32_t startTick, SnapshotEntity& out);
// Melee percent meter accessors (0 in non-Melee contexts).
float serverMeleePercentFor(const ServerPlayer& player);
void serverMeleeResetForSpawn(ServerPlayer& player);
void serverMeleeResetNpcForSpawn(uint32_t npcId);
void serverMeleeResetNpcForSpawn(ServerNpc& npc);
bool serverSendToPlayer(SOCKET sock, const ServerPlayer& player,
                         const void* data, size_t size);
void handlePelletBlastRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                               std::unordered_map<uint32_t, ServerPlayer>& players,
                               const HeadlessWorld& world,
                               uint32_t tick, uint64_t& totalPacketsOut,
                                                               DisagreementRetransmitState* retransmitState = nullptr);
void handleGodballState(SOCKET sock,
                        std::unordered_map<uint32_t, ServerPlayer>& players,
                        char* buffer, int bytes);
void handleRagdollState(SOCKET sock,
                        std::unordered_map<uint32_t, ServerPlayer>& players,
                        char* buffer, int bytes);
void handleGodballHitClaim(SOCKET sock,
                           std::unordered_map<uint32_t, ServerPlayer>& players,
                           std::unordered_map<uint32_t, ServerNpc>& npcs,
                           const HeadlessWorld& world,
                           char* buffer, int bytes,
                           uint32_t tick, uint64_t& totalPacketsOut);
void handleSpyKnifeHitClaim(SOCKET sock,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            std::unordered_map<uint32_t, ServerNpc>& npcs,
                            const HeadlessWorld& world,
                            char* buffer, int bytes,
                            uint32_t tick, uint64_t& totalPacketsOut);
void handleChatMessage(SOCKET sock, const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint32_t tick, uint64_t& totalPacketsOut);
void handleChatRequestV2(SOCKET sock, const char* buffer, int bytes,
                          std::unordered_map<uint32_t, ServerPlayer>& players,
                          uint32_t tick, uint64_t& totalPacketsOut);
void handleChatTypingStateRequest(SOCKET sock, const char* buffer, int bytes,
                                   std::unordered_map<uint32_t, ServerPlayer>& players,
                                   uint32_t tick, uint64_t& totalPacketsOut);
void broadcastServerChatMessage(SOCKET sock,
                                 std::unordered_map<uint32_t, ServerPlayer>& players,
                                 uint32_t tick, uint64_t& totalPacketsOut,
                                 const char* message);
void handlePing(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                uint32_t tick, const ServerPlayer* authenticatedPlayer = nullptr);
void handleNpcDamageRequest(SOCKET sock, const char* buffer, int bytes,
                            const sockaddr_in& from,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            std::unordered_map<uint32_t, ServerNpc>& npcs,
                            uint32_t tick, uint64_t& totalPacketsOut);
// Server-accepted RPG shop purchase (one transaction per player+request id).
void handleShopRequest(SOCKET sock, const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint32_t tick, uint64_t& totalPacketsOut);
// Session-only RPG drop/pickup. One copy moves between the session profile and
// one physical world entity; pickup is server range-checked.
// R-LUAU-ITEM-01: the same owner serves script-placed world items and
// explicit pickup (interact/click); Ex reports the world instance id.
bool serverRpgDropItem(uint32_t playerId, const std::string& itemId,
                       const glm::vec3& position, uint32_t tick, SOCKET sock,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint64_t& totalPacketsOut);
bool serverRpgDropItemEx(uint32_t playerId, const std::string& itemId,
                         const glm::vec3& position, uint32_t tick, SOCKET sock,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         uint64_t& totalPacketsOut,
                         uint32_t& instanceIdOut);
uint32_t serverRpgSpawnWorldItem(const std::string& itemId,
                                 const glm::vec3& position,
                                 const glm::vec3& velocity,
                                 uint64_t lifetimeMs, uint32_t tick);
bool serverRpgRemoveWorldItem(uint32_t instanceId, uint32_t tick);
bool serverRpgPickupWorldItem(uint32_t playerId, uint32_t instanceId,
                              uint32_t tick,
                              std::unordered_map<uint32_t, ServerPlayer>& players,
                              std::string& reason, std::string& itemIdOut);
void serverRpgDropsTick(SOCKET sock,
                        std::unordered_map<uint32_t, ServerPlayer>& players,
                        uint32_t tick, uint64_t& totalPacketsOut);
void serverRpgDropsResetWorld(const std::string& worldId);

// Queue one complete accepted-session-profile revision to a session member.
// The shop transaction uses the same owner as the join seed upload.
void queueRpgProfileRevisionToPlayer(uint32_t targetPlayerId,
                                     uint32_t ownerPlayerId,
                                     const RpgProfileState& profile,
                                     uint32_t tick, uint64_t now);
void handleServerCommand(SOCKET sock, const sockaddr_in& from,
                         const char* buffer, int bytes,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         std::unordered_map<uint32_t, ServerNpc>& npcs,
                         std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                         uint32_t tick, uint64_t& totalPacketsOut,
                         NpcSystem* npcSystem = nullptr);

// ── Migration: join/reconnect packet handlers ────────────────────────
void handleJoinRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint32_t& nextPlayerId, uint32_t tick, uint64_t& totalPacketsOut,
                       const HeadlessWorld* world = nullptr,
                       const TransportConnectionId* connectionId = nullptr,
                       ServerTransportHandle* claimedTransport = nullptr);
void handleReconnectRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            uint32_t tick, uint64_t& totalPacketsOut,
                            const TransportConnectionId* connectionId = nullptr,
                            ServerTransportHandle* claimedTransport = nullptr);
void handleAvatarManifestPacket(SOCKET sock, const sockaddr_in& from,
                                const char* buffer, int bytes,
                                std::unordered_map<uint32_t, ServerPlayer>& players,
                                uint64_t& totalPacketsOut,
                                const TransportConnectionId* connectionId = nullptr);
void handleAvatarAssetRequestPacket(SOCKET sock, const sockaddr_in& from,
                                    const char* buffer, int bytes,
                                    std::unordered_map<uint32_t, ServerPlayer>& players,
                                    uint64_t& totalPacketsOut,
                                    const TransportConnectionId* connectionId = nullptr);
void handleAvatarAssetChunkPacket(SOCKET sock, const sockaddr_in& from,
                                  const char* buffer, int bytes,
                                  std::unordered_map<uint32_t, ServerPlayer>& players,
                                  uint64_t& totalPacketsOut,
                                  const TransportConnectionId* connectionId = nullptr);
void sendStoredAvatarManifestsToPlayer(
    SOCKET sock, ServerPlayer& receiver,
    const std::unordered_map<uint32_t, ServerPlayer>& players,
    uint64_t& totalPacketsOut);

ServerPacketProcessResult processServerPacket(
    SOCKET sock,
    const TransportReceiveEvent& event,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    std::unordered_map<uint32_t, ServerProjectile>& projectiles,
    uint32_t& nextPlayerId,
    uint32_t& nextEntityId,
    uint32_t& nextProjectileId,
    const HeadlessWorld& world,
    uint32_t tick,
    uint64_t& totalPacketsIn,
    uint64_t& totalPacketsOut,
    ServerPacketStats* stats = nullptr,
    DisagreementRetransmitState* retransmitState = nullptr,
    ServerPlayer* authenticatedPlayer = nullptr,
    ServerTransportHandle* claimedTransport = nullptr,
    std::vector<uint32_t>* pendingRemovals = nullptr,
    NpcSystem* npcSystem = nullptr);

// Generate a secure reconnect token
std::string generateReconnectToken();

// Coordinator state for join token validation
void setServerCoordinatorState(const std::string& code, const std::string& joinToken);
const std::string& getServerCoordinatorCode();
const std::string& getServerCoordinatorJoinToken();

// Password state for private servers
void setServerPasswordState(bool protectedFlag, const std::string& password);

// Server map identity
void setServerMapId(const std::string& mapId);
const std::string& getServerMapId();

// Live gamemode identity mirrored into the resident session state
void setServerMatchMode(const std::string& mode);
const std::string& getServerMatchMode();
void setServerCommunityMode(const std::string& mode);
const std::string& getServerCommunityMode();

// Authoritative transform helper
void beginAuthoritativeTransform(ServerPlayer& player,
    const glm::vec3& position, const glm::vec3& velocity, float yaw,
    const char* reason);

// Shared discontinuous movement handoff. Teleports use this owner so the
// server position, movement runtime, epoch, and optional protection window
// are reset together.
void beginAuthoritativeTeleport(ServerPlayer& player,
    const glm::vec3& position, float yaw, const char* reason,
    uint16_t invulnerabilityTicks = 0);

// Post-tick helpers
// Emits the single structured record for an authoritative player-session erase.
// Logger metadata supplies the process PID; server_pid is included for filtering.
void serverLogPlayerSessionRemoval(const ServerPlayer& player,
                                  const char* reason,
                                  uint64_t removalTimeMs,
                                  uint32_t tick,
                                  size_t playersBefore);
void handleClientTimeout(std::unordered_map<uint32_t, ServerPlayer>& players,
                         SOCKET sock, uint32_t tick, uint64_t& totalPacketsOut);
void checkVoidDeath(std::unordered_map<uint32_t, ServerPlayer>& players,
                    std::unordered_map<uint32_t, ServerNpc>& npcs);
void buildAndSendSnapshot(SOCKET sock,
                          const std::unordered_map<uint32_t, ServerPlayer>& players,
                          const std::unordered_map<uint32_t, ServerNpc>& npcs,
                          uint32_t tick, uint64_t& totalPacketsOut);

// Replicates destructible PhysicalEntity state to every client: a reliable
// spawn when an entity first appears, reliable cut events as its ordered cut
// history grows, an unreliable transform state broadcast every other tick, and
// a reliable despawn when it is removed. The authoritative simulation stays in
// PhysicalEntitySystem; this only mirrors it.
void serverReplicatePhysicalEntities(SOCKET sock,
                                     std::unordered_map<uint32_t, ServerPlayer>& players,
                                     uint32_t tick, uint64_t& totalPacketsOut,
                                     PhysicalEntityReplicationState& state);

// Applies one shared contact-damage pass for authored runtime parts: a moving
// server-simulated dynamic body against actors, and dynamic body against
// dynamic body through ImpactSystem. Rate-limited per pair; no per-frame scene
// scan. Actors and NPCs receive damage through applyActorDamage.
void tickServerBodyContactDamage(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    uint32_t tick,
    uint64_t& totalPacketsOut);

// Server-authoritative vehicles: map spawning, shared fixed-tick motion, seat
// requests, and replication. All are no-ops unless VehicleSystem is in server
// process mode.
void serverTickVehicles(ServerVehicleState& vehicleState,
                        std::unordered_map<uint32_t, ServerPlayer>& players,
                        World* npcWorld, uint32_t& nextEntityId, uint32_t tick);
void serverReplicateVehicles(SOCKET sock, ServerVehicleState& vehicleState,
                             std::unordered_map<uint32_t, ServerPlayer>& players,
                             uint32_t tick, uint64_t& totalPacketsOut);
void handleVehicleInputPacket(SOCKET sock, const char* buffer, int bytes,
                              std::unordered_map<uint32_t, ServerPlayer>& players,
                              const sockaddr_in* from,
                              const TransportConnectionId* connectionId,
                              uint32_t serverTick,
                              uint64_t& totalPacketsOut);
// Server-side va_car_reset: resets the player's seated car to their team kickoff.
void serverResetPlayerVehicleToKickoff(ServerPlayer& player, uint32_t tick);
void handleVehiclePosePacket(const char* buffer, int bytes,
                             std::unordered_map<uint32_t, ServerPlayer>& players,
                             const sockaddr_in* from,
                             const TransportConnectionId* connectionId,
                             uint32_t serverTick);
void handleVehicleSeatRequest(SOCKET sock, const char* buffer, int bytes,
                              std::unordered_map<uint32_t, ServerPlayer>& players,
                              const sockaddr_in* from,
                              const TransportConnectionId* connectionId,
                              uint32_t serverTick, uint64_t& totalPacketsOut);

void logSnapshotEntity(const SnapshotEntity& entity);

// Send a disagreement event to all connected players.
// If retransmitState is non-null, queues the packet for best-effort retransmission.
void sendDisagreementToAll(SOCKET sock,
                           const std::unordered_map<uint32_t, ServerPlayer>& players,
                           DisagreementReason reason,
                           uint32_t eventId,
                           uint32_t relatedSerial,
                           uint32_t sourcePlayerId,
                           uint32_t targetPlayerId,
                           glm::vec3 position,
                           glm::vec3 correction,
                           const char* description,
                           uint32_t tick,
                           uint64_t& totalPacketsOut,
                           DisagreementRetransmitState* retransmitState = nullptr);

void tickDisagreementRetransmit(SOCKET sock,
                                const std::unordered_map<uint32_t, ServerPlayer>& players,
                                DisagreementRetransmitState& state,
                                uint64_t& totalPacketsOut);

ServerDamageResult applyServerDamage(std::unordered_map<uint32_t, ServerPlayer>& players,
                                     ServerPlayer& target,
                                     uint32_t attackerPlayerId,
                                     int damage,
                                     const glm::vec3& knockback,
                                     ServerDamageSource source,
                                     ActorBodyPart bodyPart = ActorBodyPart::Unknown,
                                     const glm::vec3& hitPoint = glm::vec3(0.0f));

// Shared typed damage boundary for both player and NPC attackers/victims.
ServerDamageResult applyActorDamage(
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    const ServerActorDamageRequest& request);

// Phase-1 actor lookup used by the incremental damage migration. It returns
// exactly one typed actor and never guesses that an ID is a player.
ServerActorRef findServerActor(uint32_t actorId,
                               ServerActorKind actorKind,
                               std::unordered_map<uint32_t, ServerPlayer>& players,
                               std::unordered_map<uint32_t, ServerNpc>& npcs);
ReliableGameplayEventQueueResult queueServerDamageConfirmedEvent(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t tick,
    uint64_t& totalPacketsOut,
    uint32_t attackerPlayerId,
    const ServerPlayer& target,
    int damage,
    const ServerDamageResult& result,
    const glm::vec3& hit,
    const glm::vec3& normal,
    const glm::vec3& knockback,
    ServerDamageSource source,
    uint8_t weapon,
    uint32_t causeSerial = 0,
    uint32_t projectileId = 0,
    uint32_t attackerNpcId = 0,
    const std::string& weaponDefId = "",
    float contactForce = -1.0f);

// ─── HostedRoomSession — single canonical room for one host action ─────────

bool serverSendToPlayer(SOCKET sock, const ServerPlayer& player, const void* data, size_t size);
bool serverSendToEndpoint(SOCKET sock, const sockaddr_in& to, const void* data, size_t size);
uint32_t serverReliableEventSessionId();
uint32_t nextReliableGameplayEventId();
uint32_t reliableGameplayEventSessionForPlayer(ServerPlayer& player);
ReliableGameplayEventQueueResult queueReliableGameplayEventToAll(SOCKET sock,
                                                                 std::unordered_map<uint32_t, ServerPlayer>& players,
                                                                 const void* data,
                                                                 size_t size,
                                                                 uint32_t eventId,
                                                                 uint32_t eventSessionId,
                                                                 uint64_t& totalPacketsOut);
ReliableGameplayEventQueueResult queueReliableGameplayEventToPlayer(
    SOCKET sock,
    ServerPlayer& player,
    const void* data,
    size_t size,
    uint32_t eventId,
    uint32_t eventSessionId,
    uint64_t& totalPacketsOut);
void handleReliableEventAck(const char* buffer, int bytes,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            const sockaddr_in* from = nullptr,
                            const ServerPlayer* authenticatedPlayer = nullptr);
void tickReliableGameplayEvents(SOCKET sock,
                                std::unordered_map<uint32_t, ServerPlayer>& players,
                                uint64_t& totalPacketsOut);
void tickServerProgression(SOCKET sock, std::unordered_map<uint32_t, ServerPlayer>& players,
                           bool worldActive, uint64_t& totalPacketsOut);
void setReliableGameplayEventTestNowMs(uint64_t nowMsOverride);

} // namespace MimitaNet
