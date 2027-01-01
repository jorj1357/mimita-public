// 08 31 2026, 17 14
/* purpose
* Declares multiplayer client context, packets, prediction state, and public network helpers.
* Owns pending request bookkeeping shared by packet send, receive, and focused tests.
* Provides small inline reconciliation helpers for projectile fire result lifecycle state.
* Does NOT implement transport polling, rendering, audio, or server authority.
* Does NOT define movement math or client transform validation.
* Does NOT own weapon data, projectile physics constants, or map loading.
*/

#pragma once
#include "physics/spring-state.h"

#include "vip/vip-appearance.h"
#include "network/net_common.h"
#include "network/schema/packet-common.h"
#include "network/schema/packet-combat.h"
#include "network/schema/packet-input.h"
#include "network/schema/packet-physical.h"
#include "network/schema/packet-player.h"
#include "network/schema/packet-snapshot.h"
#include "network/projectile-terminal-dedupe.h"
#include "network/remote-entity-lifecycle.h"
#include "network/connection-state.h"
#include "entities/player.h"
#include "ragdoll/ragdoll-replication.h"

#include <string>
#include <deque>
#include <array>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include "combat/weapon-swordsword.h"
#include "network/game-transport.h"

namespace MimitaNet {
struct AvatarManifestChunkPacket;
struct AvatarAssetChunkPacket;
struct ChatPacket;
struct RpgShopResultPacket;
struct VehicleSpawnEventPacket;
struct VehicleDespawnEventPacket;
struct VehicleStatePacket;
struct VehiclePosePacket;
struct BoostPadStatePacket;
struct VehicleSeatEventPacket;
}


struct World;

namespace MimitaNet {

struct RemoteAvatarAsset
{
    std::string logicalName;
    std::string hashHex;
    uint32_t size = 0;
};

struct RemoteAvatarManifest
{
    uint32_t sourcePlayerId = 0;
    std::string manifestHash;
    std::string avatarName;
    std::string avatarJson;
    std::vector<RemoteAvatarAsset> assets;
    std::vector<std::vector<uint8_t>> manifestChunks;
    uint16_t expectedManifestChunks = 0;
    bool parsed = false;
    bool requestsSent = false;
    uint64_t lastRequestMs = 0;
    bool applied = false;
};

struct IncomingAvatarAsset
{
    uint32_t sourcePlayerId = 0;
    uint32_t requestId = 0;
    std::string hashHex;
    std::string logicalName;
    uint32_t totalBytes = 0;
    uint16_t expectedChunks = 0;
    std::vector<std::vector<uint8_t>> chunks;
};

// Debug toggle for remote-player interpolation state (terminal: netinterp debug).
extern bool gNetInterpDebug;

// ── Connection state machine ──────────────────────────────────────────
// Honest client-side connection health. `WeakConnection` means game packets
// are stale but the session is still usable (input still flows). `Reconnecting`
// means reconnect attempts are running inside the grace window. The terminal
// states (ReconnectFailed / HostClosed / Kicked / ServerCrashed) describe why
// the session ended. UI derives "what the player should believe" from these.
// (enum + connectionStateName live in connection-state.h)

// ── Server disagreement event (for client-side visual effects) ────────
struct DisagreementEvent
{
    uint64_t timeMs = 0;
    DisagreementReason reason = DISAGREEMENT_NONE;
    uint32_t eventId = 0;
    uint32_t relatedSerial = 0;
    uint32_t sourcePlayerId = 0;
    uint32_t targetPlayerId = 0;
    glm::vec3 position{0.0f};
    glm::vec3 correction{0.0f};
    std::string description;
    bool descriptionIsFinalLabel = false;
    float lifetime = 3.0f;
};

struct PlayerInfo
{
    std::string name;
    uint32_t id = 0;
    int pingMs = 0;
    MimitaVip::VipAppearance vipAppearance;
    MimitaVip::VipStyleDetail vipStyleDetail;
    uint32_t vipStyleEpoch = 0;
};

struct SnapshotTransform
{
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    float yaw = 0.0f;
    int health = 100;
    // Melee percent meter (0 outside SSBM).
    float percent = 0.0f;
    float meleeShieldFraction = 0.0f;
    bool onGround = false;
    int equippedSlot = 0;
    uint8_t weaponState = 0;
    glm::vec3 aimDirection{1.0f, 0.0f, 0.0f};
    uint16_t equippedWeaponDefNetworkId = 0;
    uint8_t weaponActionIndex = 255;
    uint32_t weaponActionStartTick = 0;
    int pingMs = 0;
    uint32_t serverTick = 0;
    uint64_t receivedMs = 0;
    uint16_t stateFlags = 0;
    float sizeScale = 1.0f;
    uint32_t networkEntityId = 0;
    uint16_t transformEpoch = 0;
    uint16_t dashSerial = 0;
    uint16_t groundJumpSerial = 0;
    uint16_t airJumpSerial = 0;
    uint16_t downDashSerial = 0;
    uint16_t directionChangeSerial = 0;
    uint16_t equipSerial = 0;
    uint16_t freezeSerial = 0;
    uint32_t spawnGeneration = 0;
    MimitaVip::VipAppearance vipAppearance;
    bool godballActive = false;
    glm::vec3 godballPosition{0.0f};
    glm::vec3 godballVelocity{0.0f};
    // R-LADDER-01: replicated authored-ladder identity/attachment state.
    uint32_t ladderIdHash = 0;
    uint8_t ladderSerial = 0;
    uint8_t ladderState = 0;
    bool ladderAttached() const { return (ladderState & 1u) != 0u; }
    uint8_t ladderDetachReason() const
    {
        return static_cast<uint8_t>((ladderState >> 1) & 7u);
    }
};

struct NetworkShotEvent
{
    uint32_t shotSerial = 0;
    uint64_t clientTimeMs = 0;
    uint64_t receivedMs = 0;
    uint32_t eventServerTick = 0;
    uint32_t visualServerTick = 0;
    uint32_t shooterPlayerId = 0;
    uint32_t targetPlayerId = 0;
    int damage = 0;
    int targetHealth = 0;
    float power = 0.0f;
    uint16_t effectFlags = 0;
    uint16_t targetTransformEpoch = 0;
    uint8_t weapon = NETWORK_WEAPON_NONE;
    uint8_t impactType = SHOT_IMPACT_NONE;
    bool killed = false;
    bool damageConfirmed = false;
    glm::vec3 origin{0.0f};
    glm::vec3 hit{0.0f};
    glm::vec3 direction{0.0f};
    glm::vec3 normal{0.0f};
    glm::vec3 knockback{0.0f};
    glm::vec3 beamEnd{0.0f}; // origin + dir * max range (tracer continue-through)
};

struct NetworkProjectile
{
    struct TrailSample
    {
        glm::vec3 position{0.0f};
        uint32_t tick = 0;
    };

    uint32_t projectileId = 0;
    uint32_t ownerPlayerId = 0;
    uint32_t fireSerial = 0;
    uint8_t weaponType = NETWORK_WEAPON_NONE;
    uint16_t weaponDefNetworkId = 0;

    // Authoritative/server state (directly from packets, NOT for rendering)
    glm::vec3 position{0.0f};
    glm::vec3 previousPosition{0.0f};
    glm::vec3 velocity{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 angularVelocity{0.0f};
    float age = 0.0f;
    float lifetime = 0.0f;
    float radius = 0.0f;
    float gravity = 0.0f;
    float drag = 0.0f;
    float restitution = 0.0f;
    float friction = 0.0f;
    float armingDistance = 0.0f;
    float armingTime = 0.0f;
    float minBounceSpeed = 0.0f;
    float angularDrag = 0.0f;
    float distanceTraveled = 0.0f;
    float smokeAccumulator = 0.0f;
    float trailSampleAccumulator = 0.0f;
    std::deque<TrailSample> trailHistory;
    int bounceCount = 0;
    int maxBounceCount = 0;
    // Remaining surfaces this projectile may cut through before it stops. 1 is
    // the single-surface default; higher bores a tunnel.
    int penetrationsRemaining = 1;
    bool predicted = false;
    bool exploded = false;
    bool worldTouched = false;
    bool explodeOnPlayerImpact = true;
    bool explodeOnWorldImpact = false;
    bool explodeOnLifetime = true;

    // Interpolation state (for smooth visual rendering)
    glm::vec3 renderPosition{0.0f};
    glm::vec3 renderVelocity{0.0f};
    glm::quat renderRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 renderAngularVelocity{0.0f};

    uint32_t prevStateTick = 0;
    glm::vec3 prevStatePos{0.0f};
    glm::vec3 prevStateVel{0.0f};
    glm::quat prevStateRot{1.0f, 0.0f, 0.0f, 0.0f};

    uint32_t targetStateTick = 0;
    glm::vec3 targetStatePos{0.0f};
    glm::vec3 targetStateVel{0.0f};
    glm::quat targetStateRot{1.0f, 0.0f, 0.0f, 0.0f};

    uint32_t latestAcceptedTick = 0;
    uint64_t lastTargetReceivedMs = 0;
    bool hasTargetState = false;

    // Time-based interpolation state (for smooth remote projectile rendering)
    double renderTick = 0.0;
    bool renderFilterSeeded = false;
    SpringState renderSpring;
    glm::vec3 renderSpringTargetVel{0.0f};
};

struct EntityInterpolationState
{
    // Ordered snapshot history for time-based interpolation. Sorted by
    // serverTick; new snapshots insert in order (out-of-order allowed),
    // same-tick snapshots replace, and the newest entry mirrors `target`.
    std::deque<SnapshotTransform> buffer;

    // Missing-from-snapshot grace tracking. An entity absent from one
    // (or a few) snapshots is retained; removal requires repeated absence
    // across newer complete snapshots over a grace period. Counters reset
    // whenever the entity is seen again.
    MissingEntityTracker missingTracker;

    // Newest snapshot (== buffer.back() when buffer non-empty). Kept for the
    // legacy two-snapshot fallback path and for state/event VFX sourcing.
    SnapshotTransform previous;
    SnapshotTransform target;
    bool hasPrevious = false;
    bool hasTarget = false;
    bool renderRegistered = false;
    // Last render-time snapshot actually written to the rendered replica.
    // Kept for the respawn hard-snap and for the shot/effect timeline gate.
    bool hasRendered = false;
    SnapshotTransform lastRender;
    // Per-entity render clock in server-tick units, stored here for debug and
    // `netstats`. It mirrors `estimatedServerNow - adaptiveDelay` computed by
    // the continuous wall-clock clock in buildReceiveTimeRender (no clamping).
    double renderTick = 0.0;
    double previousRenderTick = 0.0;
    double renderTickDelta = 0.0;
    uint32_t sampleOlderTick = 0;
    uint32_t sampleNewerTick = 0;
    double sampleAlpha = 0.0;
    double previousSampleAlpha = 0.0;
    double sampleAlphaDelta = 0.0;
    bool holding = false;
    bool renderSampleJumped = false;
    bool snappedOrCorrected = false;
    double adaptiveDelaySeconds = 0.0;
    double estimatedArrivalJitterMs = 0.0;
    // Smoothed fraction of recent snapshots that arrived with a tick gap wider
    // than adaptiveSnapshotBuffer.lossGapTicks. Drives loss-based buffer growth.
    double recentLossFraction = 0.0;
    // Whether the current frame's render tick exceeded the newest buffered
    // snapshot (extrapolating). `wasExtrapolating` is the previous frame's
    // value, used to smoothly converge when data resumes (no snap-back).
    bool extrapolating = false;
    bool wasExtrapolating = false;
    uint32_t hardSnapCount = 0;
    // Frames where the linear anti-snap glide gate clamped the rendered body's
    // movement (linear_glide_max_units_per_second). 0 = never glided = no snap
    // events at all. Diagnostic via netstats.
    uint32_t glideSnapCount = 0;
    uint32_t bufferUnderrunCount = 0;
    uint32_t holdCount = 0;
    uint32_t renderJumpCount = 0;
    uint64_t lastInterpolationDebugLogMs = 0;
    glm::vec3 lastFinalRenderPosition{0.0f};
    glm::vec3 lastRawInterpolatedPosition{0.0f};
    float lastFinalRenderDelta = 0.0f;
    float lastFinalRenderVerticalDelta = 0.0f;
    float lastFinalRenderVerticalVelocity = 0.0f;
    bool hasFinalRenderPosition = false;
    int pendingPredictedDamage = 0;
    int predictedHealthCap = -1;
    uint64_t predictedHealthUpdatedMs = 0;
    // Newest server-authoritative health state. Health is not prediction data;
    // it may not regress when an older interpolated snapshot is rendered.
    uint32_t authoritativeHealthTick = 0;
    int authoritativeHealth = -1;
    uint32_t predictedHealthRollbackCount = 0;
    uint32_t predictedHealthConfirmCount = 0;
    // Always-on spring for render_filter == "spring". Reset on respawn so the
    // new life does not inherit the old corpse's filter state.
    SpringState renderSpring;
    // True once the render filter state has been seeded to a real first render
    // position (fresh entity or respawn), so spring/hybrid/ease never start
    // from the origin. Reset on respawn alongside renderSpring.
    bool renderFilterSeeded = false;
    // Low-passed feed-forward velocity for the hybrid spring (smoothed with
    // hybrid_feed_forward_smoothing so snapshot-boundary velocity slope changes
    // don't inject jitter). Reset on respawn.
    glm::vec3 renderSpringTargetVel{0.0f};
    uint64_t lastSnapshotArrivalMs = 0;
    uint32_t lastRenderedServerTick = 0;
    uint32_t lastAnimationServerTick = 0;
    // R-LADDER-01: last ladder state presented for this remote actor.
    bool ladderStateObserved = false;
    bool lastLadderAttached = false;
    uint32_t lastLadderIdHash = 0;
    uint8_t lastLadderSerial = 0;
    uint8_t lastLadderDetachReason = 0;
    uint32_t staleSnapshotCount = 0;
    uint32_t duplicateSnapshotCount = 0;
    uint32_t outOfOrderSnapshotCount = 0;
    uint32_t networkEntityId = 0;
    uint16_t lastTransformEpoch = 0;
    uint32_t lastServerTick = 0;
    uint32_t lastSpawnGeneration = 0;
    uint32_t lastSnapshotTransformEpoch = 0;
    std::string displayName;
};

struct MultiplayerContext
{
    bool active = false;
    ::World* activeWorld = nullptr; // current mpTick map for replicated cuts
    SOCKET sock = INVALID_SOCKET;
    std::unique_ptr<IGameTransport> transport;
    sockaddr_in serverAddr{};
    uint32_t localPlayerId = 0;
    uint32_t tick = 0;
    // Server-accepted shop transaction and join profile seeding.
    uint32_t nextShopRequestId = 1;
    bool rpgProfilePublished = false;
    uint64_t lastRpgProfilePublishMs = 0;
    uint64_t lastHelloMs = 0;
    uint64_t lastSnapshotTick = 0;
    uint64_t lastSnapshotReceivedMs = 0;
    uint64_t connectStartMs = 0;
    std::string joinRequestId;
    std::string joinNoticeId;
    std::string joinSource;
    uint64_t joinActivatedMs = 0;
    uint64_t joinRequestedMs = 0;
    uint64_t joinAcceptedMs = 0;
    uint64_t mapReadySentMs = 0;
    uint64_t spawnAppliedMs = 0;
    uint64_t spawnAppliedSnapshotBaseline = 0;
    bool playableEmitted = false;
    uint64_t packetsSent = 0;
    uint64_t packetsReceived = 0;
    uint64_t snapshotsReceived = 0;
    uint64_t snapshotsMissed = 0;
    uint64_t lastSnapshotDiagnosticsMs = 0;
    uint64_t lastSnapshotDiagnosticArrivalMs = 0;
    // Depleted arena boost pads, seconds remaining. Zero = collectible.
    float boostPadRemainingSeconds[64] = {};
    uint32_t boostPadStateSerial = 0;

    // Presentation-only gravity-gun hold state (server -> clients).
    std::array<HoldStateEntry, MAX_HOLD_STATE_ENTRIES> holdStates{};
    uint16_t holdCount = 0;
    uint32_t holdTick = 0;

    // Remote-player interpolation clock: advances at the fixed 60 tick/s rate
    // using wall-clock frame time, so rendering is time-based, not packet-based.
    double interpolationRenderTick = 0.0;
    bool interpolationClockStarted = false;
    uint64_t interpolationClockLastUpdateMs = 0;
    uint64_t interpolationFrameNumber = 0;
    uint32_t interpolationReanchorCount = 0;
    double lastInterpolationClockStepMs = 0.0;
    double lastInterpolationReanchorMagnitudeMs = 0.0;
    std::string lastInterpolationReanchorReason;
    std::unordered_map<uint32_t, Player> remotePlayers;
    std::unordered_map<uint32_t, Player> remoteNpcs;
    std::unordered_map<uint32_t, EntityInterpolationState> remotePlayerInterpolation;
    std::unordered_map<uint32_t, EntityInterpolationState> remoteNpcInterpolation;
    std::unordered_map<uint32_t, PlayerInfo> playerRegistry;
    // Remote limb/ragdoll pose streams, keyed by owner player id. Sampled and
    // applied to the replica skeleton (render + client hitboxes).
    std::unordered_map<uint32_t, RagdollReplicationState> remoteRagdoll;
    uint64_t lastRagdollSentMs = 0;

    // ── Remote avatar manifest/cache state ──────────────────────────
    // The manifest is tiny metadata. Image bytes are kept by SHA-256 and
    // requested only after a remote player is visible and the local cache
    // does not already contain that exact file.
    bool avatarNetworkPublished = false;
    std::string avatarNetworkManifestHash;
    // Avatar name the current manifest publication describes. When the local
    // avatar changes the manifest is republished so the server can re-resolve
    // the movement capability (spec 7.1: resolve at avatar change on both sides).
    std::string avatarNetworkName;
    std::vector<std::vector<uint8_t>> avatarNetworkUploadQueue;
    size_t avatarNetworkUploadIndex = 0;
    std::unordered_map<std::string, RemoteAvatarManifest> remoteAvatarManifests;
    std::unordered_map<std::string, IncomingAvatarAsset> incomingAvatarAssets;
    uint32_t nextAvatarAssetRequestId = 1;

    // Style events that arrived before the owning player's first snapshot.
    // Applied when the registry entry is created/refreshed.
    std::unordered_map<uint32_t, MimitaVip::VipStyleDetail> pendingVipStyles;
    glm::vec3 localServerPosition{0.0f};
    glm::vec3 localServerVelocity{0.0f};
    float localServerYaw = 0.0f;
    bool localServerOnGround = false;
    bool localServerLadderAttached = false;
    uint32_t localServerLadderIdHash = 0;
    uint8_t localServerLadderSerial = 0;
    uint8_t localServerLadderDetachReason = 0;
    uint16_t localServerEpoch = 0;
    uint16_t lastAppliedEpoch = 0;
    bool hasLocalServerPosition = false;
    bool localPlayerReconciled = false;
    uint64_t lastLocalCorrectionLogMs = 0;
    glm::vec3 pendingTeleportPosition{0.0f};
    uint64_t pendingTeleportSentMs = 0;
    bool awaitingTeleportAck = false;
    // Procedural highest-room teleport is server-targeted, so the client does
    // not know the destination when the command is sent.  Freeze outgoing
    // movement reports until a newer authoritative epoch arrives and is
    // applied locally; otherwise old predicted positions can trigger a
    // server correction before the teleport snapshot reaches this client.
    uint16_t proceduralTeleportStartEpoch = 0;
    uint64_t proceduralTeleportSentMs = 0;
    bool proceduralTeleportPending = false;
    bool awaitingExplodeDeath = false;
    // Life identity when the explode request was sent. The server can respawn
    // within the same tick it processes the request, so a health<=0 snapshot
    // may never arrive; a generation change is the authoritative ack.
    uint32_t explodeRequestStartSpawnGeneration = 0;
    bool flyEnabled = false;
    float flySpeedMultiplier = 1.0f;
    uint64_t explodeRequestLastSendMs = 0;
    bool teleportResync = false;
    // Set when a snapshot tick gap indicates a blackout/reconnect. The local
    // player reconcile uses it to snap back to the server's authoritative
    // position even for a Medium correction, so a drifted local prediction
    // self-corrects instead of sticking until the next death.
    bool postGapResync = false;
    uint64_t postGapResyncDeadlineMs = 0;
    int localServerHealth = 100;
    uint8_t localServerPartHealth[6] = {100, 100, 100, 100, 100, 100};
    int lastSeenServerHealth = 100;
    // Authoritative Melee meters from the local actor's own snapshot.
    float localServerMeleePercent = 0.0f;
    float localServerMeleeShield = 0.0f;
    uint16_t localServerStateFlags = 0;
    // A movement-correction event can arrive before its snapshot. Keep its
    // authoritative destination until the fixed-tick reconciler applies it.
    bool hasPendingServerPositionCorrection = false;
    glm::vec3 pendingServerPositionCorrection{0.0f};
    // Highest accepted Melee impulse event already applied locally. Reliable
    // events are ordered; this is a second guard against duplicate delivery.
    uint32_t lastAppliedMeleeImpulseEventId = 0;

    // Predicted kill-heal: killing restores the shooter to full HP. The heal is
    // applied instantly on a predicted kill, then reconciled on the server
    // confirm (confirmed -> heal sticks) or rolled back (disagreement -> restore
    // the pre-heal HP in the same tick the disagreement effect spawns).
    bool predictedKillHealPending = false;
    uint32_t predictedKillHealTargetEntityId = 0;
    bool predictedKillHealTargetIsNpc = false;
    int predictedKillHealBeforeHp = 0;

    // Victim health synced to the shot visual: the local player's HP is NOT
    // dropped from snapshot health. Server-confirmed damage events queue a
    // pending change that is applied in the same frame the corresponding shot
    // visual plays (the attacker's body renders past the shot's server tick),
    // so the health bar never drops before the bullet/attacker are visible.
    struct PendingVictimHealth
    {
        int healthAfter = 0;
        bool killed = false;
        glm::vec3 knockback{0.0f};    // applied in the same frame as the HP drop
        uint64_t applyAtMs = 0;       // max-hold wall-clock fallback
        uint32_t shooterId = 0;       // attacker entity (for the visual gate)
        uint32_t eventServerTick = 0; // shot's server tick (lastServerTick)
        uint32_t spawnGeneration = 0; // life the damage belongs to
        uint64_t receivedMs = 0;
    };
    std::vector<PendingVictimHealth> pendingVictimHealth;
    std::string approvedLocalName;
    std::string serverAddress;
    std::string connectionStatus;
    bool connected = false;
    bool connectFailed = false;
    bool serverIdentityMismatch = false;
    bool showPlayerList = false;
    bool showDebugOverlay = false;
    std::vector<NetworkShotEvent> shotEvents;
    std::vector<NetworkShotEvent> pendingShotEvents;
    struct PendingPelletBlastEvent {
        PelletBlastEventPacket packet{};
        uint64_t receivedMs = 0;
    };
    std::vector<PendingPelletBlastEvent> pendingPelletBlastEvents;
    std::unordered_map<uint32_t, NetworkProjectile> networkProjectiles;
    ProjectileTerminalDedupe projectileTerminals;
    struct IncomingChatMessage
    {
        std::string senderName;
        std::string text;
    };
    std::vector<IncomingChatMessage> incomingChatMessages;
    struct PendingChatRequest
    {
        uint32_t requestId = 0;
        uint64_t firstSentMs = 0;
        uint64_t lastSentMs = 0;
        int attempts = 0;
        std::string message;
    };
    std::unordered_map<uint32_t, PendingChatRequest> pendingChatRequests;
    std::unordered_map<uint32_t, uint32_t> lastReceivedShotSerial;
    std::unordered_set<uint64_t> processedChatMessageIds;
    uint32_t nextLocalShotSerial = 1;
    uint32_t nextLocalProjectileFireSerial = 1;
    uint32_t nextActionRequestId = 1;  // monotonic, shared across all action types
    uint32_t latestServerTick = 0;
    // Newest server tick the monotonic render clock was anchored to. If the
    // server ever regresses its tick (map change / server restart), the clock
    // domain is invalid and must be reset instead of pinned by monotonicity.
    uint32_t lastClockAnchorServerTick = 0;
    uint64_t lastInputSentMs = 0;
    uint64_t lastPingSentMs = 0;
    int localPingMs = 0;
    uint64_t lastHeardServerMs = 0;
    uint64_t lastDisconnectLogMs = 0;

    // ── Connection lifecycle ──────────────────────────────────────────
    ConnectionState connectionState = ConnectionState::Disconnected;
    std::string roomCode;
    std::string serverName;
    std::string joinToken;
    // Number of JoinRequest packets sent for the current join attempt. Used to
    // keep retry diagnostics bounded while still making retry activity visible.
    uint32_t joinRequestSends = 0;
    std::string vipJoinTicket;
    bool vipJoinTicketRequested = false;
    std::string serverPassword;
    bool wrongPassword = false;
    std::string reconnectToken;
    std::string requiredMapId;
    int reconnectAttempts = 0;
    uint64_t lastReconnectAttemptMs = 0;
    uint64_t reconnectBackoffMs = 1000;
    // A reconnect can lose the ICE transport entirely. While the replacement
    // ICE transport is being negotiated, preserve the old player slot identity
    // here so the new transport can continue with ReconnectRequest instead of
    // starting a fresh join.
    bool reconnectTransportPending = false;
    uint32_t reconnectTransportPlayerId = 0;
    std::string reconnectTransportToken;
    std::string reconnectTransportRoomCode;

    // ── Honest connection-health state (packet-freshness driven) ──────
    // Wall-clock deadline (nowMs()) after which the 60s reconnect grace ends
    // and the client gives up. 0 = not in a grace window.
    uint64_t reconnectGraceDeadlineMs = 0;
    // nowMs() when the connection was first judged lost (entered Reconnecting).
    uint64_t disconnectStartedMs = 0;
    // nowMs() when the last packet was SENT (for last-packet-tx-age debug).
    uint64_t lastPacketSentMs = 0;
    // Last ConnectionState we surfaced to the player (notification + UI),
    // so a state change fires exactly one notification per transition.
    ConnectionState lastNotifiedConnectionState = ConnectionState::Disconnected;
    // Per-remote-player disconnect state so observers can show red effects
    // and ticking "connection lost" labels. Cleared on teardown.
    std::unordered_map<uint32_t, RemoteConnectionState> remoteConnectionStates;

    // ── Session identity (monotonically increasing, never reset) ──────
    uint32_t connectionAttemptId = 0;
    std::string sessionId; // server-session identifier for reconnect-token policy

    // ── Migration: disagreement events from server ────────────────────
    std::vector<DisagreementEvent> disagreementEvents;
    std::unordered_set<uint32_t> processedDisagreementIds;
    std::deque<uint32_t> processedDisagreementOrder;
    uint32_t reliableEventSessionId = 0;
    // Last session mismatch already reported, so a rotated session cannot
    // spam one record per reliable packet.
    uint32_t lastReportedSessionMismatch = 0;
    std::unordered_set<uint64_t> processedReliableEventIds;
    std::deque<uint64_t> processedReliableEventOrder;
    std::unordered_set<uint64_t> presentedDamageEventIds;
    std::deque<uint64_t> presentedDamageEventOrder;
    std::unordered_set<uint64_t> processedPelletBlastSerials;

    // ── Migration: server process tracking ────────────────────────────
    bool serverProcessLaunched = false;
    uint64_t serverProcessLaunchMs = 0;
    uint16_t serverPort = 1357;

    // ── Transform epoch for spawn/resync detection ────────────────────
    uint32_t transformEpoch = 0;
    uint32_t lastKnownSpawnGeneration = 0;  // from server's PlayerRespawned
    uint32_t nextMovementSequence = 1;
    uint32_t nextInputCommandSequence = 1;  // spec: increasing inputCommandSequence per sent input
    bool gameplayActive = false;  // true after SpawnActivated received (not just transport connected)

    // ── Input redundancy (badconn loss resilience) ────────────────────
    // Last 3 sent input commands (newest last). Each InputPacket re-sends the
    // previous two so a lost input packet still delivers its movement command.
    std::vector<InputCommandRedundancySlot> recentInputCommands;

    // ── Prediction-accuracy counters (netstats) ───────────────────────
    // predictedHits: local trace claimed a hit on a remote player (instant).
    // confirmedHits: server's DamageConfirmedEvent for the local attacker.
    // rejectedHits: server rejected / never confirmed a predicted hit.
    uint64_t predictedHits = 0;
    uint64_t confirmedHits = 0;
    uint64_t rejectedHits = 0;
    uint64_t damagePredictionMatches = 0;
    uint64_t damagePredictionMismatches = 0;
    uint64_t damagePredictionSamples = 0;

    // ── Ghost: show authoritative server position ─────────────────────
    bool showServerGhost = false;
    // Debug-only: render raw authoritative server positions instead of the
    // interpolated/predicted client view. No gameplay effect.
    bool serverViewOnly = false;
    bool waitingForMapLoad = false;
    uint32_t mapLoadAttempts = 0;
    uint64_t lastMapLoadAttemptMs = 0;

    // ── Authoritative authored-map config reassembly ──────────────────
    // Chunks arrive as reliable events. The completed JSON is applied on the
    // next safe frame boundary so collision/geometry rebuilds never run inside
    // the packet receive budget.
    struct PendingMapConfigSnapshot
    {
        std::string mapId;
        uint64_t configRevision = 0;
        uint32_t geometryRevision = 0;
        uint64_t geometrySignature = 0;
        uint64_t contentHash = 0;
        std::string json;
    };
    struct MapConfigSnapshotAssembly
    {
        bool active = false;
        std::string mapId;
        uint64_t configRevision = 0;
        uint32_t geometryRevision = 0;
        uint64_t geometrySignature = 0;
        uint64_t contentHash = 0;
        uint32_t totalBytes = 0;
        uint32_t receivedBytes = 0;
        uint64_t startedMs = 0;
        std::vector<uint8_t> bytes;
    };
    MapConfigSnapshotAssembly mapConfigSnapshotAssembly;
    std::optional<PendingMapConfigSnapshot> pendingMapConfigSnapshot;
    // Authored entity spawns whose shape needs the remote map config
    // (Boolean/profile) before local triangles can be reconstructed. Retried
    // after the authoritative config snapshot applies.
    std::vector<PhysicalEntitySpawnEventPacket> pendingAuthoredEntitySpawns;
    uint32_t appliedGeometryRevision = 0;
    uint64_t appliedGeometrySignature = 0;
    uint64_t appliedMapConfigHash = 0;
    uint64_t geometryTransitionStartMs = 0;

    // ── Remote sword state for visual reconstruction ──────────────────
    std::unordered_map<uint32_t, SwordswordState> remoteSwordStates;

    // ── ClientMapReady tracking ───────────────────────────────────────
    bool clientMapReadySent = false;
    uint64_t lastClientMapReadySendMs = 0;

    // ── Local event serials for remote replication ────────────────────
    // Persistent monotonic counters. Never reset to 0.
    // Incremented when the corresponding gameplay event flag is set.
    uint16_t nextLocalDashSerial = 0;
    uint16_t nextLocalGroundJumpSerial = 0;
    uint16_t nextLocalAirJumpSerial = 0;
    uint16_t nextLocalDownDashSerial = 0;
    uint16_t nextLocalFreezeSerial = 0;
    uint16_t nextLocalMovementDirectionSerial = 0;
    uint16_t nextLocalEquipSerial = 0;
    uint8_t nextLocalInteractSerial = 0;
    bool lastSentInteractHeld = false;
    // ── Respawn lifecycle ─────────────────────────────────────────────
    uint16_t nextLocalRespawnSerial = 1;   // permanently monotonic, never reset to 0
    uint16_t pendingRespawnSerial = 0;     // 0 = no pending request
    uint16_t pendingRespawnStartEpoch = 0;
    uint64_t pendingRespawnStartedMs = 0;
    uint64_t pendingRespawnLastSendLogMs = 0;

    struct PendingKnockback
    {
        glm::vec3 impulse{0.0f};
        uint32_t targetSpawnGeneration = 0;
        uint16_t targetTransformEpoch = 0;
        std::string source;
    };
    std::vector<PendingKnockback> pendingKnockbacks;
    std::string clientMapReadySentForMap;
    uint32_t clientMapReadySentForPlayerId = 0;

    // ── Snapshot lifecycle tracking for stale-state rejection ─────────
    uint32_t latestLocalSnapshotTick = 0;
    uint32_t latestAliveSnapshotTick = 0;
    // Newest complete authoritative snapshot tick whose entity membership
    // (creation/destruction/removal/player-list) was applied. A snapshot
    // with tick < latestAppliedMembershipTick must never create, destroy,
    // remove, or revive remote entities; it may only feed interpolation.
    uint32_t latestAppliedMembershipTick = 0;

    // ── Pending projectile fire requests (retransmission) ────────────
    struct PendingFireRequest {
        uint32_t fireSerial = 0;
        uint8_t weapon = NETWORK_WEAPON_NONE;
        glm::vec3 origin{0.0f};
        glm::vec3 direction{0.0f};
        uint64_t firstSentMs = 0;
        uint64_t lastSentMs = 0;
        int attempts = 0;
        bool acknowledged = false;
    };
    std::unordered_map<uint32_t, PendingFireRequest> pendingFireRequests;

    // ── Generic pending attack requests (retransmission) ──────────────
    struct PendingAttackRequest {
        uint32_t requestId = 0;
        uint32_t spawnGeneration = 0;
        uint16_t weaponDefNetworkId = 0;
        int16_t equippedSlot = 0;
        uint32_t clientSimulationTick = 0;
        uint16_t basedOnInputSequence = 0;
        glm::vec3 aimOrigin{0.0f};
        glm::vec3 aimDirection{0.0f};
        glm::vec3 predictedMuzzle{0.0f};
        uint32_t deterministicSeed = 0;
        uint8_t attackVariant = 0;
        uint16_t movesetRevision = 0;
        uint32_t movesetHash = 0;
        uint32_t claimedTargetId = 0;
        glm::vec3 claimedHit{0.0f};
        uint8_t claimedBodyPart = 0;
        uint8_t claimedHitCount = 0;
        ClaimedHitPacket claimedHits[MAX_CLAIMED_HIT_TARGETS];
        uint64_t firstSentMs = 0;
        uint64_t lastSentMs = 0;
        int attempts = 0;
        bool accepted = false;
        bool rejected = false;
    };
    std::unordered_map<uint32_t, PendingAttackRequest> pendingAttackRequests;

    // ── Pending reload requests (retransmission like attacks) ─────────
    struct PendingReloadRequest {
        uint32_t requestId = 0;
        uint32_t spawnGeneration = 0;
        uint16_t weaponDefNetworkId = 0;
        int32_t magazineAmmo = -1;
        int32_t reserveAmmo = -1;
        uint64_t firstSentMs = 0;
        uint64_t lastSentMs = 0;
        int attempts = 0;
    };
    std::unordered_map<uint32_t, PendingReloadRequest> pendingReloadRequests;

    // ── Pending reload result (queued outside mpTick for player-scoped processing) ──
    std::vector<ReloadResultPacket> pendingReloadResults;

    // ── Pending attack result (queued outside mpTick for player-scoped weapon reconciliation) ──
    std::vector<AttackResultPacket> pendingAttackResults;

    // ── Pending hit claims (client-local "server disagree" detection) ──
    // Records every hitscan shot where the client's local trace claimed a hit
    // on a remote player, so a mismatch with the server's authoritative trace
    // (rejection, different target, or a miss) can spawn a disagreement effect.
    struct PendingHitClaim {
        uint32_t requestId = 0;
        uint32_t claimedTargetId = 0;
        glm::vec3 claimedHit{0.0f};
        int predictedDamage = 0;
        uint8_t predictedPelletHits = 0;
        uint8_t claimedHitCount = 0;
        ClaimedHitPacket claimedHits[MAX_CLAIMED_HIT_TARGETS];
        uint64_t sentMs = 0;
        bool confirmed = false;
        bool resolved = false;
    };
    std::unordered_map<uint32_t, PendingHitClaim> pendingHitClaims;

    // ── Predicted remote-NPC hit timestamps ─────────────────────────────
    // npcEntityId -> nowMs() of the most recent locally-predicted hit. Used by
    // mpProcessNpcDamageEventPacket to suppress the server-confirm hitmarker/
    // killfeed that the local shooter already predicted (avoiding duplicates).
    std::unordered_map<uint32_t, uint64_t> predictedNpcHitMs;

    // npcEntityId -> predicted damage amount. Used by mpProcessNpcDamageEventPacket
    // to detect damage mismatches and spawn disagreement effects.
    std::unordered_map<uint32_t, int> predictedNpcDamage;


    // ── Pending authoritative spawn (queued outside mpTick for player-scoped weapon reconciliation) ──
    // Stores the most recent PlayerRespawnedPacket until weapon runtimes are reconciled
    // and SpawnAck is sent in engineTickNet where Player is in scope.
    // Cleared after processing or when the spawn handshake completes.
    std::optional<PlayerRespawnedPacket> pendingAuthoritativeSpawn;
    int communityWeaponSetId = 0;

    // ── SpawnAck retry (reliable respawn handshake) ───────────────────
    // The client re-sends its one-shot SpawnAck until the server's
    // SpawnActivated confirms receipt, so a dropped ack under packet loss can
    // never leave the server frozen in AwaitingSpawnAck (player stuck at the
    // spawn point on other clients' screens). Cleared by SpawnActivated.
    uint32_t pendingSpawnAckGeneration = 0;   // 0 = no ack in flight
    uint32_t pendingSpawnAckEpoch = 0;
    uint64_t pendingSpawnAckLastSendMs = 0;

    // ── Fixed client gameplay clock (60 Hz, independent of render frames) ──
    // This clock is the only step source for local projectile prediction. The
    // render loop may run at any FPS, but collision and damage prediction do
    // not change with that FPS.
    double clientSimulationAccumulator = 0.0;
    uint32_t clientSimulationTick = 0;
    uint32_t clientSimulationStepsThisUpdate = 0;

    // ── Predicted projectile IDs (locally simulated, suppress server interpolation) ──
    std::unordered_set<uint32_t> predictedProjectileIds;
    // fireSerial -> predicted explosion position for client-side projectile
    // explosion prediction. Used to reconcile against the server's explode event.
    std::unordered_map<uint32_t, glm::vec3> predictedExplosions;

    // ── Predicted self-knockback (fireSerial -> impulse) ────────────────
    // The local owner's client applies its own knockback instantly when its
    // predicted rocket/grenade explodes. The authoritative explode event
    // supersedes it (skip the pendingKnockback add for that fireSerial) so the
    // shooter never gets knocked twice by their own blast.
    std::unordered_map<uint32_t, glm::vec3> predictedSelfKnockbacks;

    // ── Snapshot chunk reassembly buffers ─────────────────────────────
    struct SnapshotChunkBuffer {
        std::unordered_map<uint16_t, SnapshotChunkPacket> chunks;
        uint64_t lastReceiveMs = 0;
    };
    std::unordered_map<uint32_t, SnapshotChunkBuffer> snapshotChunkBuffers;

    // ── Rejected projectile fire requests (for ammo refund) ──────────
    struct FireRejection {
        uint32_t fireSerial = 0;
        uint8_t weapon = 0;
        uint8_t reason = 0;
        float cooldownRemaining = 0.0f;
    };
    std::vector<FireRejection> fireRejections;
    // Tracks processed fireSerials to prevent double-refund across frames
    std::unordered_set<uint32_t> processedRefundSerials;

    // ── Room code for HUD display ─────────────────────────────────────
    // Set on host register or client join, cleared on disconnect/leave.
    std::string currentRoomCode;
};

struct ProjectileFireResultApplyOutcome
{
    bool accepted = false;
    bool clearedGenericPending = false;
    bool clearedProjectilePending = false;
    bool queuedRejection = false;
    bool duplicateOrStaleRejection = false;
};

inline ProjectileFireResultApplyOutcome mpApplyProjectileFireResultToPending(
    MultiplayerContext& ctx,
    const ProjectileFireResultPacket& event)
{
    ProjectileFireResultApplyOutcome outcome;
    outcome.accepted = event.accepted != 0;

    auto genIt = ctx.pendingAttackRequests.find(event.fireSerial);
    if (genIt != ctx.pendingAttackRequests.end())
    {
        ctx.pendingAttackRequests.erase(genIt);
        outcome.clearedGenericPending = true;
    }

    auto fireIt = ctx.pendingFireRequests.find(event.fireSerial);
    if (outcome.accepted)
    {
        if (fireIt != ctx.pendingFireRequests.end())
        {
            ctx.pendingFireRequests.erase(fireIt);
            outcome.clearedProjectilePending = true;
        }
        return outcome;
    }

    if (fireIt == ctx.pendingFireRequests.end())
    {
        outcome.duplicateOrStaleRejection =
            ctx.processedRefundSerials.count(event.fireSerial) != 0;
        return outcome;
    }

    if (ctx.processedRefundSerials.count(event.fireSerial) == 0)
    {
        MultiplayerContext::FireRejection fr;
        fr.fireSerial = event.fireSerial;
        fr.weapon = event.weapon;
        fr.reason = event.reason;
        fr.cooldownRemaining = event.cooldownRemaining;
        ctx.fireRejections.push_back(fr);
        ctx.processedRefundSerials.insert(event.fireSerial);
        outcome.queuedRejection = true;
    }
    else
    {
        outcome.duplicateOrStaleRejection = true;
    }

    ctx.pendingFireRequests.erase(fireIt);
    outcome.clearedProjectilePending = true;
    return outcome;
}

struct MpInput
{
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 externalImpulse{0.0f};
    float yaw = 0.0f;
    float lookPitch = 0.0f;
    glm::vec3 camForward{1.0f, 0.0f, 0.0f};
    float wishX = 0.0f;
    float wishY = 0.0f;
    uint64_t movementSimulationTick = 0;
    bool onGround = false;
    bool stableOnGround = false;
    bool hasWorldContact = false;
    bool realWorldContactThisFrame = false;
    bool airJumpArmed = false;
    bool airJumpLocked = false;
    bool dashAvailable = true;
    bool dashMomentumProtectionActive = false;
    bool downDashAvailable = true;
    bool freezeActive = false;
    bool freezeAvailable = true;
    bool groundReturnAvailable = true;
    bool jumpHeld = false;
    bool dashPressed = false;
    bool downDashPressed = false;
    bool attackPressed = false;
    // Normalized secondary/aim held action (published to the input packet
    // movement flag INPUT_MOVEMENT_FLAG_SECONDARY_HELD).
    bool secondaryHeld = false;
    bool freezeHeld = false;
    bool sprintHeld = false;
    // Melee: held shield (Q) and grab (E) intent, replicated in stateFlags.
    bool shieldHeld = false;
    bool grabHeld = false;
    bool crouchHeld = false;
    bool interactHeld = false;
    bool flyUp = false;
    bool flyDown = false;
    bool flyFast = false;
    int equippedSlot = 0;
    uint8_t weaponState = 0;
    float sizeScale = 1.0f;
    glm::vec3 godballPosition{0.0f};
    glm::vec3 godballVelocity{0.0f};
    bool godballActive = false;
};

// ── Connection lifecycle — central session management ─────────────────
enum class DisconnectPolicy : uint8_t {
    Leave,               // explicit leave — clear all
    Timeout,             // unintentional — preserve reconnectToken
    NewConnection,       // new room/server — clear all
    Rejected,            // server/coordinator rejected — clear all
    AuthFailure,         // token/auth failure — clear all
    ConnectionFailure,   // transport failure — clear all
    ServerStopped        // local server stopped — clear all
};
const char* disconnectPolicyName(DisconnectPolicy policy);
void teardownPreviousSession(MultiplayerContext& ctx, DisconnectPolicy policy);
// Clear actors/projectiles/ragdolls that belong to the previous world while
// preserving the connection, local player identity, and chat/session state.
// Use when the authoritative map changes or a join loads a different map.
void mpClearRemoteWorldState(MultiplayerContext& ctx, const char* reason);
// Apply a completed authoritative map-config snapshot to the client world at
// the next safe frame boundary. Deferred until the active world path matches
// the snapshot's map id. Returns true when a config was actually applied.
bool mpApplyPendingMapConfig(MultiplayerContext& ctx, ::World& world,
                             const std::string& activeMapPath);
bool mpInit(MultiplayerContext& ctx, const std::string& address, const std::string& playerName);
void mpShutdown(MultiplayerContext& ctx);
void mpTick(MultiplayerContext& ctx, const std::string& playerName, float dt, const MpInput* input, ::World& world);
void mpReconcileLocalPlayer(MultiplayerContext& ctx, Player& player, float dt);
void applyAuthoritativeSpawn(MultiplayerContext& ctx, const PlayerRespawnedPacket* spawn);

// ── Migration: disagreement packet processing ─────────────────────────
void mpProcessDisagreementPacket(MultiplayerContext& ctx, const DisagreementPacket* packet);

// ── Migration: reconnect helpers ──────────────────────────────────────
void mpStartReconnect(MultiplayerContext& ctx);
void mpTickReconnect(MultiplayerContext& ctx);
// Drives the honest connection-health state machine (packet-freshness based).
// Called once per mpTick; applies state transitions, starts/stops reconnect,
// tears down on give-up, and surfaces red notifications on state changes.
void mpUpdateConnectionHealth(MultiplayerContext& ctx);
// Surface a red notification + honest connectionStatus for a state transition
// (used by the health machine and by the Welcome/JoinAccept/ReconnectAccept
// packet handlers). No-op when the state did not actually change.
void mpNotifyConnectionStateChange(MultiplayerContext& ctx,
                                   ConnectionState before, ConnectionState next);
// Current honest connection-status text derived from state + packet freshness
// (replaces the transport-level "Connected via ICE" lie in persistent UI).
std::string mpConnectionHealthText(const MultiplayerContext& ctx);
// Bounded connection-stage evidence. One event per stage transition; the
// caller is responsible for not calling this from a polling loop.
void mpLogConnectStage(const MultiplayerContext& ctx,
                       const char* stage, const char* result,
                       uint64_t elapsedMs = 0, uint64_t timeoutMs = 0,
                       const std::string& errorCode = std::string(),
                       const std::string& reason = std::string());
// Same event for the async ICE worker, which must not touch MultiplayerContext.
void mpLogConnectStageForRoom(const std::string& roomCode,
                              const std::string& transport,
                              const std::string& serverAddress,
                              uint32_t attempt, uint32_t maxAttempts,
                              const char* stage, const char* result,
                              uint64_t elapsedMs, uint64_t timeoutMs,
                              const std::string& errorCode,
                              const std::string& reason);
void mpRequestNpcSpawn(MultiplayerContext& ctx, const glm::vec3& position, float difficulty = 1.0f);
void mpRequestTeleport(MultiplayerContext& ctx, const glm::vec3& position);
void mpRequestExplode(MultiplayerContext& ctx);
void mpSendNpcDamageRequest(MultiplayerContext& ctx, uint32_t npcEntityId, int damage,
    const glm::vec3& origin, const glm::vec3& hit, const glm::vec3& direction,
    const glm::vec3& normal, const glm::vec3& knockback, uint16_t effectFlags, uint8_t weapon);
uint32_t mpSendAttackRequest(MultiplayerContext& ctx,
    uint16_t weaponDefNetworkId,
    int16_t equippedSlot,
    const glm::vec3& aimOrigin,
    const glm::vec3& aimDirection,
    const glm::vec3& predictedMuzzle,
    uint8_t attackVariant = 0,
    uint32_t claimedTargetId = 0,
    const glm::vec3& claimedHit = glm::vec3(0.0f),
    uint8_t claimedBodyPart = 0,
    uint16_t movesetRevision = 0,
    uint32_t movesetHash = 0,
    const ClaimedHitPacket* claimedHits = nullptr,
    uint8_t claimedHitCount = 0);
void mpSendServerCommand(MultiplayerContext& ctx, const std::string& command);
uint32_t mpSendShotEvent(
    MultiplayerContext& ctx,
    uint32_t targetPlayerId,
    int damage,
    float power,
    uint16_t effectFlags,
    uint8_t weapon,
    uint8_t impactType,
    const glm::vec3& origin,
    const glm::vec3& hit,
    const glm::vec3& direction,
    const glm::vec3& normal,
    const glm::vec3& knockbackImpulse = glm::vec3(0.0f));
uint32_t mpPredictProjectileAttack(
    MultiplayerContext& ctx,
    uint32_t requestId,
    uint16_t weaponDefNetworkId,
    const glm::vec3& origin,
    const glm::vec3& direction);
void mpCancelPredictedProjectileAttack(MultiplayerContext& ctx,
                                       uint32_t requestId);
// ── Async ICE connect (background thread; never blocks the main thread) ──
// Status of an in-flight ICE connect job. On success, `transport` is the
// finished ICE transport and must be installed into ctx via
// mpInstallIceConnectSuccess. The worker never touches ctx directly.
struct IceConnectStatus
{
    bool active = false;      // job still running
    bool done = false;        // job finished (success or failure)
    bool success = false;
    bool cancelled = false;
    ConnectionState state = ConnectionState::Disconnected;
    std::string message;
    std::string roomCode;
    std::string serverAddress;
    std::string joinToken;
    std::unique_ptr<IGameTransport> transport;
};
bool mpIceConnectStart(MultiplayerContext& ctx, const std::string& roomCode,
                       const std::string& playerName);
// Rebuild a lost ICE transport for an established session, then resume with
// the existing reconnect token so the server restores the same player slot.
bool mpIceReconnectStart(MultiplayerContext& ctx, const std::string& playerName);
IceConnectStatus mpIceConnectPoll();
bool mpIceConnectActive();
void mpIceConnectCancel();
void mpInstallIceConnectSuccess(MultiplayerContext& ctx, IceConnectStatus& status);
bool mpSendPacket(MultiplayerContext& ctx, const void* data, int bytes);
void mpAvatarNetworkTick(MultiplayerContext& ctx);
void mpProcessAvatarManifestPacket(MultiplayerContext& ctx,
                                   const AvatarManifestChunkPacket& packet,
                                   int bytes);
void mpProcessAvatarAssetChunkPacket(MultiplayerContext& ctx,
                                     const AvatarAssetChunkPacket& packet,
                                     int bytes);
void mpResetAvatarNetwork(MultiplayerContext& ctx);

// Returns the server tick the client is currently rendering remote entities at.
// In interpolation mode (direct_render=false) this is the delayed buffer clock,
// so attack/melee requests carry the exact tick the shooter saw and the server's
// hit-rewind lands on the rendered body (see=hit). In direct-render mode the
// rendered position IS the newest snapshot, so fallbackNewestTick is returned.
uint32_t mpFireRenderTick(const MultiplayerContext& ctx, uint32_t fallbackNewestTick);
uint32_t mpFireRenderTickForTarget(const MultiplayerContext& ctx, uint32_t targetId,
                                   uint32_t fallbackNewestTick);

// Returns the render-bias delta (rendered replica position minus newest
// authoritative snapshot position) for a remote shooter, so muzzle/tracer shot
// visuals can be re-based onto the body the client actually renders. Zero when
// the shooter is local/unknown or interpolation is inactive (direct render).
glm::vec3 mpRemoteShooterRenderDelta(const MultiplayerContext& ctx, uint32_t shooterId);
glm::vec3 mpRemoteShooterMuzzle(const MultiplayerContext& ctx, uint32_t shooterId,
                                const glm::vec3& fallbackMuzzle);

// Called from mpTick (defined in multiplayer-shots.cpp)
void mpProcessShotEventPacket(MultiplayerContext& ctx, const ShotEventPacket* event);
// Server-accepted RPG shop transaction.
// `requestIdOverride` exists for the idempotency regression: a replayed id
// must return the stored decision and never charge twice.
bool mpRequestShopPurchase(MultiplayerContext& ctx, const std::string& offerId,
                           uint32_t requestIdOverride = 0);
void mpProcessShopResultPacket(MultiplayerContext& ctx,
                               const RpgShopResultPacket* packet);
void mpProcessNpcDamageEventPacket(MultiplayerContext& ctx, const NpcDamageEventPacket* event);
void mpProcessProjectileSpawnEventPacket(MultiplayerContext& ctx, const ProjectileSpawnEventPacket* event);
void mpProcessProjectileStateEventPacket(MultiplayerContext& ctx, const ProjectileStateEventPacket* event);
void mpProcessProjectileExplodeEventPacket(MultiplayerContext& ctx, const ProjectileExplodeEventPacket* event);
void mpProcessProjectileDespawnEventPacket(MultiplayerContext& ctx, const ProjectileDespawnEventPacket* event);
void mpProcessProjectileFireResultPacket(MultiplayerContext& ctx, const ProjectileFireResultPacket* event);
void mpProcessAttackResultPacket(MultiplayerContext& ctx, const AttackResultPacket* event);
void mpProcessMeleeHitEventPacket(MultiplayerContext& ctx, const MeleeHitEventPacket* event);
struct ConfirmedDamagePresentationSink;
void mpProcessDamageConfirmedEventPacket(MultiplayerContext& ctx,
                                         const DamageConfirmedEventPacket* event,
                                         const ConfirmedDamagePresentationSink* sink = nullptr);
// Called from mpTick: times out unresolved hit claims so a client-local
// "server disagree: HIT REJECTED" effect spawns when the server's trace missed.
void mpSweepHitClaims(MultiplayerContext& ctx);
void mpUpdateRemoteSwordStates(MultiplayerContext& ctx, float dt);
void mpSendPelletBlastRequest(MultiplayerContext& ctx, uint8_t weapon, const glm::vec3& origin, const glm::vec3& baseDirection, uint32_t spreadSeed);
void mpProcessPelletBlastEventPacket(MultiplayerContext& ctx, const PelletBlastEventPacket* event);

// Destructible physical-entity replication (multiplayer-physical-entities.cpp)
void mpFlushPendingAuthoredEntitySpawns(MultiplayerContext& ctx);
void mpProcessPhysicalEntitySpawnEventPacket(MultiplayerContext& ctx,
                                             const PhysicalEntitySpawnEventPacket* event);
void mpProcessPhysicalEntityDespawnEventPacket(MultiplayerContext& ctx,
                                               const PhysicalEntityDespawnEventPacket* event);
void mpProcessPhysicalEntityStatePacket(MultiplayerContext& ctx,
                                        const PhysicalEntityStatePacket* event);
void mpProcessEntityCutEventPacket(MultiplayerContext& ctx,
                                   const PhysicalEntityCutEventPacket* event);

// Server-authoritative vehicle replication (vehicle-networking.cpp)
void mpProcessVehicleSpawnEventPacket(MultiplayerContext& ctx,
                                      const VehicleSpawnEventPacket* event);
void mpProcessVehicleDespawnEventPacket(MultiplayerContext& ctx,
                                        const VehicleDespawnEventPacket* event);
void mpProcessVehicleStatePacket(MultiplayerContext& ctx,
                                 const VehicleStatePacket* event);
void mpProcessVehiclePosePacket(MultiplayerContext& ctx,
                                const VehiclePosePacket* event);
void mpProcessBoostPadStatePacket(MultiplayerContext& ctx,
                                  const BoostPadStatePacket* event);
void mpProcessVehicleSeatEventPacket(MultiplayerContext& ctx,
                                     const VehicleSeatEventPacket* event);
void mpSendVehicleInput(MultiplayerContext& ctx, uint32_t currentMs);
void mpReleaseTimelineEvents(MultiplayerContext& ctx);
void mpUpdateNetworkProjectiles(MultiplayerContext& ctx, float dt, const class World& world);
void mpRenderNetworkProjectiles(const MultiplayerContext& ctx, const Camera& camera);
// True when a live client grenade-smoke volume crosses the segment between two
// world-space points. Used by world-space HUD presentation that should respect
// smoke occlusion.
bool mpClientSmokeBlocksSegment(const glm::vec3& from, const glm::vec3& to);

// Called from mpTick (defined in multiplayer-chat.cpp)
void mpProcessChatPacket(MultiplayerContext& ctx, const ChatPacket* chat);

// Interpolation helpers (defined in multiplayer-interpolation.cpp)
bool pushInterpolationTarget(EntityInterpolationState& interpolation, const SnapshotEntity& entity, uint32_t serverTick);
void updateRenderedReplica(Player& player, EntityInterpolationState& interpolation,
                           double renderTick, float dt, bool spawnDeathEffects);
void mpUpdateRemoteEntities(MultiplayerContext& ctx, float dt);
bool mpApplyPredictedDamage(MultiplayerContext& ctx, uint32_t entityId, int damage, bool npc);
void mpConfirmPredictedDamage(MultiplayerContext& ctx, uint32_t entityId, int healthAfter, bool killed, bool npc);
void mpRollbackPredictedDamage(MultiplayerContext& ctx, uint32_t entityId, bool npc, const char* reason);
void mpApplyPredictedKillHeal(MultiplayerContext& ctx, uint32_t entityId, bool npc);
void mpConfirmPredictedKillHeal(MultiplayerContext& ctx, uint32_t entityId);
void mpRollbackPredictedKillHeal(MultiplayerContext& ctx, uint32_t entityId);
bool mpAcceptReliableEventOnce(MultiplayerContext& ctx, uint32_t eventId, uint32_t eventSessionId);
// Adopt the server's current reliable-event session for an authoritative
// session-control packet (spawn/respawn). Clears stale dedupe state so the
// packet is accepted and ACKed instead of being silently dropped after a
// server/session change.
void mpAdoptReliableSession(MultiplayerContext& ctx, uint32_t eventSessionId);
void mpDrainPendingVictimHealth(MultiplayerContext& ctx, Player& player);
// True when the shooter's rendered replica has passed the shot's server tick
// (or the event-timeline max hold elapsed) — the gate shot visuals already use.
bool mpVisualTimelineReady(const MultiplayerContext& ctx, uint32_t shooterId,
                           uint32_t visualServerTick, uint64_t receivedMs);

// Debug flags for damage/hit/net diagnostics (extern, set from terminal commands)
extern bool gNetDamageDebug;
extern bool gNetHitDebug;

// ── Local gameplay readiness (single lifecycle owner) ─────────────────
// Plain decision + lifecycle identity live in one pure header so live gameplay
// and the standalone test share the exact same rule.
uint64_t mpLocalLifecycleId(const MultiplayerContext& ctx);

// True when the local player may run gameplay simulation (movement, gravity,
// collision, aimbody/ragdoll). It requires the authoritative spawn transform to
// be installed, but deliberately does NOT wait for the SpawnActivated round
// trip, so instant respawn stays responsive. Returns true when the client is not
// networked (single-player/replay) so those paths are unaffected.
bool mpLocalGameplaySimulationReady(const MultiplayerContext& ctx,
                                    const Player& player);

// Install the complete authoritative local transform (position, velocity, yaw,
// ground, external impulse) for the current epoch. Single owner shared by the
// per-frame reconcile and the pending-authoritative-spawn application.
void mpApplyAuthoritativeTransform(MultiplayerContext& ctx, Player& player);

} // namespace MimitaNet
