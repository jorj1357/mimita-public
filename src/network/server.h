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
#include "network/game-transport.h"
#include "network/disagreement-rate-limit.h"
#include "network/ice/ice-agent.h"
#include "network/movement-validation-types.h"
#include "network/simulation-constants.h"
#include "entities/avatar-rig.h"
#include "entities/actor-body.h"
#include "combat/weapon-execution.h"
#include "combat/attack-timeline.h"
#include "combat/weapon-quick-hit.h"
#include "combat/weapon-spyknife.h"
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

namespace MimitaNet {

struct ListenServerState;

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

// Simulation rate shared with client via simulation-constants.h
constexpr float SERVER_TICK_RATE = static_cast<float>(GAMEPLAY_SIMULATION_HZ);
constexpr float SERVER_DT = GAMEPLAY_FIXED_DT;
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

struct ServerSpawnPoint
{
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    // Node name from the map GLB (e.g. "spawnpoint.CT"). Used to separate
    // team spawn groups; empty when the node name is unknown.
    std::string tag;
};

// Hash for ivec3 keys used in HeadlessWorld spatial grid
struct HeadlessIVec3Hash {
    size_t operator()(const glm::ivec3& v) const {
        return std::hash<int>()(v.x) ^ std::hash<int>()(v.y) ^ std::hash<int>()(v.z);
    }
};

// Second-level sub-grid inside each chunk (mirrors client CollisionSubGrid)
struct HeadlessSubGrid
{
    float subSize = 0.0f;
    std::unordered_map<glm::ivec3, std::vector<int>, HeadlessIVec3Hash> cells;
};

struct HeadlessGLBObject
{
    std::string id;
    std::string name;
    int nodeIndex = -1;
    uint32_t solidId = 0;
    glm::vec3 basePosition{0.0f};
    glm::vec3 position{0.0f};
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
    std::string materialName;
    size_t triangleFirst = 0;
    size_t triangleCount = 0;
};

struct HeadlessWorld
{
    // Flat authored connected-world tiles share one horizontal support plane.
    // The server resolves it in its fixed movement tick without retaining an
    // unbounded set of generated triangles.
    bool connectedFlatGround = false;
    float connectedFlatGroundZ = 0.0f;
    std::vector<CollisionTriangle> triangles;
    std::vector<uint32_t> solidIds;
    std::vector<uint32_t> destructionBaselineSolidIds;
    std::unordered_map<int, uint32_t> activeDestructibleNodes;
    std::unordered_set<int> rejectedDestructibleNodes;
    uint32_t lastDestructionMatchId = 0;
    uint64_t lastNpcDestructionRevision = 0;
    std::vector<HeadlessGLBObject> glbObjects;
    uint32_t nextSolidId = 1;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
    std::vector<ServerSpawnPoint> spawnPoints;
    // Authored spawnpoint entities are appended after the GLB spawn list. Keep
    // the base count so a rebuild removes only the previously appended entries.
    size_t authoredSpawnPointBaseCount = 0;
    bool authoredSpawnPointsApplied = false;

    // Uniform spatial grid for accelerating projectile-triangle queries
    float collisionChunkSize = 6.0f;
    std::unordered_map<glm::ivec3, std::vector<int>, HeadlessIVec3Hash> collisionChunks;
    std::vector<int> collisionLargeTriangles;

    // Second-level sub-grid inside each chunk (mirrors client collisionSubGrids)
    std::unordered_map<glm::ivec3, HeadlessSubGrid, HeadlessIVec3Hash> collisionSubGrids;

    // Pristine GLB triangles and object ranges captured before decimation,
    // static union, and face removal. Authored GLB overrides must be applied to
    // these stable ranges first; the resulting world is then finalized.
    bool rawBaseValid = false;
    std::vector<CollisionTriangle> rawTriangles;
    std::vector<uint32_t> rawSolidIds;
    std::vector<HeadlessGLBObject> rawGlbObjects;
    std::vector<ServerSpawnPoint> rawSpawnPoints;
    glm::vec3 rawBoundsMin{0.0f};
    glm::vec3 rawBoundsMax{0.0f};
    uint32_t rawNextSolidId = 1;
};

struct ServerInput
{
    glm::vec2 wish{0.0f};
    glm::vec3 camForward{1.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float lookPitch = 0.0f;
    bool jumpHeld = false;
    bool dashPressed = false;
    bool downDashPressed = false;
    bool attackPressed = false;
    bool freezeHeld = false;
    bool sprintHeld = false;
    // Melee: Q held shield and E grab held intent, carried in stateFlags bits
    // that are otherwise free (see NetworkPlayerStateFlags).
    bool shieldHeld = false;
    bool grabHeld = false;
    bool crouchHeld = false;
    bool reviveHeld = false;
    // Held objective interaction input (F). Distinct presses are counted by
    // interactSerial in ServerPlayer for repeated-tap objectives.
    bool interactHeld = false;
    bool flyUp = false;
    bool flyDown = false;
    bool flyFast = false;
    uint32_t tick = 0;
};

enum class TransportKind : uint8_t
{
    Udp,
    Ice,
    Relay
};

struct TransportConnectionId
{
    TransportKind kind = TransportKind::Udp;
    uint64_t value = 0;

    bool operator==(const TransportConnectionId& other) const
    {
        return kind == other.kind && value == other.value;
    }
};

// Opaque resident transport handle. Game policy may store and pass it, but
// must never dereference it or keep a host object pointer across a swap.
using ServerTransportHandle = std::uint64_t;
inline constexpr ServerTransportHandle kNoServerTransport = 0;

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

struct PositionHistoryEntry
{
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    float yaw = 0.0f;
    uint32_t tick = 0;
};

struct ServerPlayer
{
    uint32_t id = 0;
    std::string name;
    std::string avatarName;
    // Avatar JSON is forwarded as chunked metadata. PNG/JPEG bytes are stored
    // by their SHA-256 so a receiver can request only cache misses.
    std::unordered_map<std::string, std::vector<std::vector<uint8_t>>> avatarManifestChunks;
    std::unordered_map<std::string, std::vector<AvatarAssetChunkPacket>> avatarAssetChunks;
    // Website users.id for a registered player. Guests remain zero.
    uint32_t accountId = 0;
    std::string progressionTicket; // Backend-issued verified room admission; never log.
    int vipAccountId = 0;
    std::string accountRole;
    MimitaVip::VipAppearance vipAppearance;
    MimitaVip::VipStyleDetail vipStyleDetail;
    uint32_t vipStyleEpoch = 0;
    sockaddr_in addr{};
    TransportConnectionId connectionId{};
    bool hasConnectionId = false;
    // True for the FIRST player to join — the server host. Only the host may
    // issue server-authoritative commands (healthall / setspawn / npc_delete_all).
    bool isHost = false;
    // Server-session admin-command access. The host starts enabled; another
    // player may gain access only through a host grant. State is never saved.
    bool adminCommandsEnabled = false;
    bool adminCommandsGranted = false;
    bool adminCommandsInitialized = false;
    bool flyEnabled = false;
    float flySpeedMultiplier = 1.0f;
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    float yaw = 0.0f;
    // Server-authoritative vehicle seat. 0 = on foot.
    uint32_t seatedVehicleId = 0;
    int8_t seatedSeat = -1;
    // Last seat state replicated to this player. Auto-seat happens in the
    // server tick without a socket, so replication sends the enter event.
    uint32_t lastReplicatedSeatVehicleId = 0;
    int8_t lastReplicatedSeat = -1;
    uint32_t lastVehicleSeatRequestSerial = 0;
    uint32_t lastLoggedVehicleSeatRequestSerial = 0;
    int health = 100;
    // Authoritative six-part body state. Part damage is applied alongside the
    // ordinary health pool by the shared actor damage sink.
    ActorBodyState body;
    // Role-resolved life maximum (includes any healthall override at spawn).
    // Used by kill-heal and damage clamping so role health is not overwritten.
    int maxHealth = 100;
    // Self-only developer health override, reapplied by authoritative respawn.
    bool healthOverrideEnabled = false;
    int healthOverrideValue = 100;
    // Effective weapon/loadout set for this life (role weapon_set or the
    // gamemode's community set). 0 = unrestricted/legacy.
    int weaponSetId = 0;
    // Role movement preset resolved for this life; empty = legacy/global.
    std::string movementProfileId;
    // Actor preset that owns this life's collision profile. Resolved at spawn
    // from the same role/preset identity used by movement and behavior.
    std::string actorPresetId;
    // Sweep start for the shared actor-pair collision tick.
    glm::vec3 actorCollisionPreviousPos{0.0f};
    bool hasActorCollisionPreviousPos = false;
    // Actor-pair support is separate from physical-entity support.
    uint64_t actorCollisionSupportKey = 0;
    glm::vec3 actorCollisionSupportVelocity{0.0f};
    bool actorCollisionChanged = false;
    // Remains set until a subsequent client movement report is accepted, so a
    // snapshot can reliably tell the owning client to apply a correction.
    bool positionCorrectionPending = false;
    // Per-avatar movement capability resolved from the avatar rig (e.g. mode
    // "roll" drives the force-based physical body). Re-resolved whenever the
    // avatar identity changes, not only at spawn.
    AvatarMovementCap movementCap;
    std::string movementCapAvatar;
    bool onGround = false;
    bool dashAvailable = true;
    bool attackQueued = false;
    bool dead = false;
    // Zombie Tower downed state. A downed human is not dead yet: the team can
    // revive the actor by holding the revive input nearby.
    bool downed = false;
    float downedHealth = 0.0f;
    float reviveProgress = 0.0f;
    uint32_t ztSpawnResendTick = 0;
    float respawnSeconds = 0.0f;
    // Duel mode: fixed team spawn this player returns to on every respawn.
    // Empty/unset (hasDuelSpawnPos=false) = normal random safe spawn.
    glm::vec3 duelSpawnPos{0.0f};
    bool hasDuelSpawnPos = false;
    uint64_t lastHeardMs = 0;
    bool clientStateUpdated = false;

    // ── Disconnect grace state (server keeps the slot alive) ──────────
    // True once the player has been silent longer than the stale threshold.
    // Their body freezes in place, they take no damage, and their slot stays
    // in the players map until the full grace window elapses so reconnect can
    // restore them. Cleared on any authenticated packet or reconnect.
    bool connectionStale = false;
    // Wall-clock ms when the player first became stale (for the grace window).
    uint64_t disconnectedSinceMs = 0;
    // Whether the server already broadcast the disconnect notice for this
    // episode, so it is sent exactly once (not every tick).
    bool connectionStateNotified = false;
    int equippedSlot = 0;
    // Authoritative stable identity of the equipped item for this life. The
    // native slot above is a derived, non-unique presentation/replication value
    // and must never authorize equip or attack on its own. Preserved and
    // reapplied across respawn when the item is still owned and allowed.
    std::string equippedWeaponId;
    uint8_t weaponState = 0;
    int pingMs = 0;
    uint32_t lastShotSerial = 0;
    uint32_t lastProjectileFireSerial = 0;
    uint32_t lastChatRequestId = 0;
    ChatMessageEventPacket cachedChatEvent{};
    bool hasCachedChatEvent = false;
    double chatRateTokens = 0.0;
    uint64_t chatRateLastUpdateTick = 0;

    // ── Idempotent projectile fire result cache ───────────────────────
    // When the client retries a fire request, the server must respond with
    // the same result instead of rejecting the duplicate.
    static constexpr uint8_t MAX_CACHED_FIRE_RESULTS = 32;
    struct CachedFireResult {
        uint32_t fireSerial = 0;
        bool accepted = false;
        uint32_t projectileId = 0;
        uint8_t weapon = NETWORK_WEAPON_NONE;
        uint8_t reason = 0;
        float cooldownRemaining = 0.0f;
        bool valid = false;
    };
    CachedFireResult cachedFireResults[MAX_CACHED_FIRE_RESULTS] = {};
    uint8_t nextCachedFireResultSlot = 0;
    float projectileFireCooldown = 0.0f;
    uint64_t nextProjectileFireTick = 0; // tick-based cooldown for projectiles

    // ── Authoritative per-player per-weapon runtime ─────────────────────
    // Queued fire: an attack request that arrives before the wall-clock
    // cadence is legal is kept here and fired on the first legal tick. Depth
    // and age are bounded by the weapons spec (4 pending, 250 ms).
    static constexpr uint8_t MAX_QUEUED_ATTACKS = 4;
    struct QueuedAttack {
        AttackRequestPacket request{};
        uint64_t enqueueServerTick = 0;
        uint64_t enqueueMs = 0;
        bool reservedAmmo = false;
    };
    struct ServerWeaponRuntime {
        int magazineAmmo = 0;
        int reserveAmmo = 0;
        uint64_t nextAllowedFireTick = 0;
        bool reloading = false;
        uint64_t reloadCompleteTick = 0;
        uint32_t stateRevision = 0;
        bool initialized = false;
        // Wall-clock cadence owner. lastFireMs is the time the previous shot
        // was committed (or the virtual due time when draining a queue), so a
        // slow server tick cannot stretch the weapon's rounds per second.
        uint64_t lastFireMs = 0;
        uint32_t cadenceMs = 0;
        QueuedAttack queuedAttacks[MAX_QUEUED_ATTACKS];
        uint8_t queuedAttackCount = 0;
    };

    // ── Shot-funnel accounting (1 Hz player.combat.window) ─────────────
    // Counters are accumulated by the attack owner and flushed once per
    // second; they are never logged per shot beyond the terminal record.
    struct CombatWindow {
        uint32_t received = 0;
        uint32_t queued = 0;
        uint32_t fired = 0;
        uint32_t rejected = 0;
        uint32_t expired = 0;
        uint32_t hitShots = 0;
        uint32_t queueDepthMax = 0;
        uint32_t oldestWaitMsMax = 0;
        double damageDealt = 0.0;
        double damageTaken = 0.0;
        std::array<uint32_t, 16> rejectedByReason{};
        uint64_t windowStartMs = 0;
    };
    CombatWindow combatWindow;
    // Set only while the tick drains this exact queued request, so the shared
    // attack handler can distinguish a scheduled release from a fresh packet.
    uint32_t scheduledReleaseRequestId = 0;
    uint64_t scheduledReleaseMs = 0;
    uint64_t scheduledReleaseEnqueueTick = 0;
    std::unordered_map<std::string, ServerWeaponRuntime> weaponRuntimes;
    uint32_t spawnGeneration = 0;
    std::vector<std::string> ownedWeaponIds;
    bool justRespawned = false;  // set by simulatePlayer when respawn timer fires
    WeaponExecution::PhysicalContactShape lastPhysicalWeaponShape;
    bool hasLastPhysicalWeaponShape = false;
    uint16_t lastPhysicalWeaponDefNetworkId = 0;
    uint32_t nextPhysicalContactSerial = 1;
    std::unordered_map<uint32_t, WeaponExecution::PhysicalContactEpisode> physicalContactEpisodes;

    // ── Spawn handshake lifecycle ───────────────────────────────────
    enum SpawnState : uint8_t {
        AwaitingMapReady,   // after JoinAccept, waiting for PACKET_CLIENT_MAP_READY
        AwaitingSpawnAck,   // spawn sent, waiting for position acknowledgement
        Active              // normal gameplay
    };
    SpawnState spawnState = AwaitingMapReady;
    uint16_t lastDashSerial = 0;
    uint16_t lastEquipSerial = 0;
    uint16_t lastRespawnSerial = 0;
    uint8_t lastInteractSerial = 0;
    uint8_t pendingInteractTaps = 0;
    bool instantRespawnRequested = false;
    uint16_t inputStateFlags = 0;
    float dashCooldownTimer = 0.0f;
    float sizeScale = 1.0f;
    float godballX = 0.0f, godballY = 0.0f, godballZ = 0.0f;
    float godballVx = 0.0f, godballVy = 0.0f, godballVz = 0.0f;
    bool godballActive = false;
    // Presentation serials (replicated from client, pass through unchanged)
    uint16_t lastPresentationDashSerial = 0;
    uint16_t lastPresentationGroundJumpSerial = 0;
    uint16_t lastPresentationAirJumpSerial = 0;
    uint16_t lastPresentationDownDashSerial = 0;
    uint16_t lastPresentationDirectionChangeSerial = 0;
    uint16_t lastPresentationFreezeSerial = 0;
    ServerInput input;
    ServerTransportHandle transportHandle = kNoServerTransport;
    std::string iceSessionId;
    QuickHitState quickHitState;
    SpyKnifeState spyKnifeState;
    AttackTimeline physicalAttackTimeline;
    bool physicalAttackIsLunge = false;

    // ── Melee action state (Captain Falcon move set) ───────────────────
    // One active Melee action per fighter. The shared move-set data
    // (config/weapons.json components.melee.actions) owns phase ticks,
    // limb-attached hitboxes, percent, knockback, impulses, and audio; this
    // struct only tracks the instance.
    bool meleeActionActive = false;
    std::string meleeActionId;
    // Retained after the action timeline ends so a late client contact claim
    // can still resolve the exact authored action damage/rev profile.
    std::string lastMeleeActionId;
    std::string meleeActionMovementState;
    uint32_t meleeActionStartTick = 0;
    uint32_t meleeNextAllowedTick = 0;
    int meleePhaseTick = 0;
    // Client physical-contact claims already applied, keyed by
    // (targetId << 32) | serverTick. The authoritative fallback scan uses this
    // to avoid applying the same contact twice.
    std::unordered_set<uint64_t> meleeClaimedTargetTicks;
    std::deque<uint64_t> meleeClaimedTargetTickOrder;
    // Captured camera-horizontal-forward at action start (never re-aimed).
    glm::vec3 meleeActionForward{1.0f, 0.0f, 0.0f};
    float meleeActionYaw = 0.0f; // actor model yaw captured at action start
    uint32_t meleeActionSerial = 0;
    // Previous active-tick hitbox center, for a swept test between ticks.
    glm::vec3 meleeLastHitboxCenter{0.0f};
    // One hit per target per action instance.
    std::unordered_set<uint32_t> meleeHitTargets;
    // Melee percent meter (replaces ordinary health for this mode); reset on
    // respawn. Only Melee reads/writes it.
    float meleePercent = 0.0f;

    // ── Melee shield (Q held) ──────────────────────────────────────────
    // Durability 0..50; the remaining fraction before a hit scales that hit's
    // percent and knockback by (1 - remainingFraction). Broken shields recover
    // 0->full over a fixed tick count before reuse.
    bool meleeShieldBroken = false;
    float meleeShieldDurability = 50.0f;
    // ── Melee grab ─────────────────────────────────────────────────────
    uint32_t meleeGrabVictimId = 0;
    int meleeGrabPullTicksLeft = 0;
    uint32_t meleeGrabImmuneUntilTick = 0;
    std::deque<PositionHistoryEntry> posHistory;

    // ── Replicated limb / ragdoll pose (owner-authoritative) ───────────
    // Recent poses keyed by the owner's simulation tick, for hit validation
    // rewind. When no active pose exists, validation falls back to the static
    // body template.
    struct RagdollPoseSample {
        RagdollReplicationPose pose;
        uint32_t tick = 0;
    };
    std::deque<RagdollPoseSample> ragdollHistory;
    bool hasRagdollPose = false;

    // ── Per-tick rate limits ───────────────────────────────────────
    uint32_t shotsThisTick = 0;
    uint32_t attackPktsThisTick = 0;
    static constexpr uint32_t MAX_SHOTS_PER_TICK = 8;
    static constexpr uint32_t MAX_ATTACK_PKTS_PER_TICK = 16;
    // ── Migration: auth + reconnect ───────────────────────────────────
    std::string joinToken;
    std::string reconnectToken;
    std::string previousReconnectToken;
    uint64_t previousReconnectTokenValidUntilMs = 0;
    bool joinTokenValidated = false;
    bool spawned = false;
    int kills = 0;
    int deaths = 0;
    int matchTeam = -1;  // -1 = no team (FFA), 0 = red, 1 = blue
    // NPC damage tracking: when an NPC damages this player, record the NPC's ID
    // and the tick so that if the player dies shortly after, the kill can be
    // attributed to the NPC instead of self-damage.
    uint32_t lastNpcDamageSourceId = 0;
    uint32_t lastNpcDamageTick = 0;
    uint16_t transformEpoch = 0;

    // Short protection window granted by a procedural-room teleport. This is
    // server-owned and counted in fixed 60 Hz ticks; clients cannot extend it.
    uint16_t teleportInvulnerabilityTicks = 0;

    // ── Input command buffer for server-side movement simulation ──────
    // Spec: server stores received input commands and simulates movement
    // from them using the shared movement kernel.
    static constexpr uint8_t INPUT_COMMAND_BUFFER_SIZE = 32;
    struct InputCommandEntry {
        MovementCommand command;
        bool valid = false;
    };
    InputCommandEntry inputCommandBuffer[INPUT_COMMAND_BUFFER_SIZE] = {};
    uint8_t nextInputCommandSlot = 0;
    uint32_t lastInputCommandSequence = 0;
    uint32_t lastProcessedInputCommandSequence = 0;

    // ── Shared movement parity and Stage 3A report validation ─────────
    MovementState movement;
    MovementValidationCounters movementValidation;
    uint32_t lastMovementSequence = 0;
    bool hasMovementSequence = false;

    // ── Authoritative transform acknowledgement gate ──────────────────
    // When the server sets a discontinuous transform (spawn, respawn,
    // teleport, map change), it increments the epoch and marks this flag.
    // Until the client acknowledges by sending a matching epoch with a
    // position near the authoritative one, the server rejects client
    // position updates and keeps its own authoritative position.
    bool awaitingAuthoritativeTransformAck = false;
    glm::vec3 authoritativeTransformPosition{0.0f};
    uint16_t authoritativeTransformEpoch = 0;
    uint64_t authoritativeTransformAssignedMs = 0;

    // ── Last accepted client transform (for trajectory validation) ────
    // The last client-reported position/velocity that the server accepted.
    // Used to compute elapsed-time movement envelopes instead of comparing
    // against the server-simulated p.pos, which may diverge after packet
    // loss or rejection.
    glm::vec3 lastAcceptedClientPosition{0.0f};
    glm::vec3 lastAcceptedClientVelocity{0.0f};
    bool lastAcceptedClientOnGround = false;
    uint64_t lastAcceptedClientTransformMs = 0;
    bool hasAcceptedClientTransform = false;

    // ── Server broadcast interpolation (smoothing between accepted reports) ─
    // The server linearly moves the broadcast position from the previously
    // accepted report toward the newest accepted report over the client-tick
    // interval between them. This fills gaps so remote players move smoothly
    // even when reports arrive sparsely, at most one report behind the newest.
    // The same position is stored in posHistory so hit rewind validates
    // exactly what clients saw.
    glm::vec3 broadcastPosition{0.0f};
    glm::vec3 broadcastVelocity{0.0f};
    bool hasBroadcastTransform = false;

    // server_sim broadcast smoothing state: the broadcast position eases toward
    // the authoritative sim position (p.pos) each tick so the snapshot stream
    // is clean (removes per-tick collision resting jitter). Real movement
    // passes through with ~server_sim_smooth_ticks of easing (negligible).
    glm::vec3 simBroadcastPos{0.0f};
    bool hasSimBroadcastPos = false;

    glm::vec3 interpFromPos{0.0f};
    glm::vec3 interpToPos{0.0f};
    uint32_t interpToTick = 0;
    uint32_t interpDurationTicks = 2;
    uint32_t interpSegmentStartTick = 0;
    bool hasInterpSegment = false;

    // ── Server receive-time broadcast smoothing ──────────────────────────
    // Buffers every accepted client report keyed by server acceptance time
    // (nowMs at acceptance). Each server tick the broadcast position is
    // rendered at `now - serverBroadcastDelay` by lerping between the two
    // samples whose acceptance times bracket that instant — the same
    // receive-time technique the client uses. This spreads bursty accepted
    // reports (badconn jitter/loss/reorder) into a smooth broadcast stream
    // so every client sees steady motion regardless of report cadence.
    // NOTE: interpolation is keyed by clientTick (the client's 60Hz movement
    // tick), not by wall-clock arrival, so reordered/bursty arrivals produce
    // uniform motion instead of the arrival-cluster "flash-then-hold" snap.
    struct BroadcastSample
    {
        uint64_t acceptedMs = 0;
        uint32_t clientTick = 0;
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
    };
    std::deque<BroadcastSample> broadcastSamples;
    bool broadcastSamplesSeeded = false;
    uint32_t broadcastSamplesSpawnGeneration = 0;
    uint16_t broadcastSamplesEpoch = 0;

    // Server tick at which the newest accepted client report was applied.
    // Paired with movementValidation.lastAcceptedClientTick it maps client
    // ticks into the server tick domain for hit-rewind fallback.
    uint32_t lastAcceptedServerTick = 0;

    // ── Reliable unordered gameplay events ───────────────────────────
    uint32_t reliableEventSessionId = 0;
    struct PendingReliableEvent
    {
        uint32_t eventId = 0;
        uint32_t eventSessionId = 0;
        uint8_t packetType = 0;
        uint64_t createdMs = 0;
        uint64_t lastSendMs = 0;
        uint8_t attempts = 0;
        std::vector<char> bytes;
    };
    std::deque<PendingReliableEvent> pendingReliableEvents;
};

enum class ReliableGameplayEventQueueResult : uint8_t
{
    Queued,
    ConnectionUnavailable,
    BacklogSaturated
};

enum class ServerNpcState {
    Chase,
    Strafe,
    Retreat,
    Orbit
};

struct ServerNpcBodyPartSample {
    float cx = 0.0f, cy = 0.0f, cz = 0.0f; // world AABB center
    float hx = 0.0f, hy = 0.0f, hz = 0.0f; // half extents
    uint8_t bodyPart = 0; // WeaponExecution::HitBodyPart (0=torso 1=head 2=leg)
    uint8_t actorPart = 0xFF; // ActorBodyPart (six-part identity)
    uint8_t pad[2] = {};
};

// Standard player body-part template (world-space offset from the body root at
// yaw 0, default pose) captured from the first loaded NPC body. The server uses
// it to reconstruct PLAYER body-part hitboxes at the rewound pose — so player
// hits are validated against real body parts, never an invisible capsule.
struct ServerPlayerBodyPartTemplate {
    std::string name;
    glm::vec3 offset{0.0f};
    glm::vec3 half{0.0f};
    glm::mat4 restTransform{1.0f}; // node transform relative to the model root
    uint8_t bodyPart = 0; // WeaponExecution::HitBodyPart
    uint8_t actorPart = 0xFF; // ActorBodyPart (six-part identity)
    uint8_t pad[2] = {};
};

struct ServerNpcPositionSample {
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    float yaw = 0.0f;
    uint32_t tick = 0;
    // The NPC's rendered body-part AABBs at this tick, matching the client's
    // collideBeam hitboxes so the server re-trace (and hit rewind) validate
    // against exactly what attackers saw — no invisible capsule.
    std::array<ServerNpcBodyPartSample, 16> parts{};
    uint8_t partCount = 0;
    uint8_t pad3[3] = {};
};

struct ServerNpc
{
    uint32_t entityId = 0;
    std::string name;
    std::string avatarName;
    // R-ANIM-EDITOR-CLIP-01: index into the authoritative map npc_presets for
    // this NPC's template binding (255 = none). Replicated so clients resolve
    // the assigned animation clip through the same map config.
    uint8_t npcPresetIndex = 255;
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    glm::vec3 aim{1.0f, 0.0f, 0.0f};  // planar facing (n.currentFacing) replicated so clients orient the NPC muzzle like players
    float yaw = 0.0f;
    float sizeScale = 1.0f;
    // Lifecycle counter mirrored from the simulated Npc body so the snapshot
    // can carry it to clients (they hard-snap the body + reset death state on
    // a change). Starts at 1, bumped once per respawn, never 0.
    uint16_t transformEpoch = 1;
    int health = 100;
    ActorBodyState body;
    int matchTeam = -1;
    bool onGround = false;
    float phase = 0.0f;
    float difficulty = 1.0f;
    float lastAttackTime = 0.0f;
    float strafeDir = 1.0f;
    float stateTimer = 0.0f;
    float orbitAngle = 0.0f;
    ServerNpcState aiState = ServerNpcState::Chase;
    glm::vec3 knockbackImpulse{0.0f};
    // ── Melee NPC action state (Captain Falcon move set) ──────────────
    // Mirrors the ServerPlayer Melee fields so an NPC fighter uses the same
    // move-set actions, percent, and knockback as a player.
    bool meleeActionActive = false;
    std::string meleeActionId;
    // Retained after the action timeline ends so a late client contact claim
    // can still resolve the exact authored action damage/rev profile.
    std::string lastMeleeActionId;
    std::string meleeActionMovementState;
    uint32_t meleeActionStartTick = 0;
    glm::vec3 meleeActionForward{1.0f, 0.0f, 0.0f};
    float meleeActionYaw = 0.0f;
    std::unordered_set<uint32_t> meleeHitTargets;
    float meleePercent = 0.0f;
    uint32_t meleeNextAttackTick = 0;
    // Replicated weapon presentation: which slot the NPC holds and its
    // runtime state (firing / reloading / empty), mirroring player snapshots.
    int16_t equippedSlot = 0;
    std::string equippedWeaponId;
    uint8_t weaponState = 0;
    // Client-side presentation events. The dedicated server never plays
    // audio; these serials tell clients which one-shot movement sounds to
    // present at the NPC's replicated world position.
    uint16_t dashSerial = 0;
    uint16_t groundJumpSerial = 0;
    uint16_t airJumpSerial = 0;
    uint16_t downDashSerial = 0;
    uint16_t freezeSerial = 0;
    // Per-tick broadcast position history for hit-rewind validation. The
    // client fires at the NPC pose it actually saw (the newest snapshot),
    // so the server validates the trace against the matching historical pose
    // instead of the NPC's current position. Mirrors ServerPlayer::posHistory.
    std::deque<ServerNpcPositionSample> posHistory;
    // Last authoritative weapon capsule sampled by the physical-contact pass.
    // Scenario v2 capture reads this so playback can compare the exact contact
    // shape the server used without re-deriving it.
    WeaponExecution::PhysicalContactShape lastPhysicalWeaponShape;
    bool hasLastPhysicalWeaponShape = false;
    // Scenario replay proxy state mirrored from the real Npc so the normal
    // contact pass can consume the recorded authoritative pose/shape.
    bool replayControlled = false;
    uint32_t replayTrackId = 0;
    bool hasReplayWeaponShape = false;
    glm::vec3 replayBladePreviousA{0.0f};
    glm::vec3 replayBladePreviousB{0.0f};
    glm::vec3 replayBladeCurrentA{0.0f};
    glm::vec3 replayBladeCurrentB{0.0f};
    float replayBladeRadius = 0.0f;
    // Current-tick body-part AABBs computed during rebuild so pushNpcPositionHistory
    // can snapshot them into the history for hit rewind.
    std::array<ServerNpcBodyPartSample, 16> bodyParts{};
    uint8_t bodyPartCount = 0;
    // 10 seconds of broadcast history at 60 Hz so hit rewind always has the
    // exact pose the shooter rendered, even across long lag/blackout windows.
    static constexpr size_t MAX_POS_HISTORY = 600;
    // ── Procedural world membership ─────────────────────────────────
    // 0 = ordinary NPC (sandbox/gamemode). >= 1 = encounter NPC owned by the
    // procedural world's room with this number. Procedural encounters never
    // respawn and are removed together by procedural_world_stop.
    uint32_t proceduralRoomNumber = 0;
    // Authored map-entity owner for monster-zone NPCs; empty for ordinary NPCs.
    std::string spawnZoneId;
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
};

struct ServerDamageResult
{
    bool applied = false;
    bool killed = false;
    int healthBefore = 0;
    int healthAfter = 0;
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
