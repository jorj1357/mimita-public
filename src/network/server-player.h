#pragma once

#include "physics/collision-primitives.h"
#include "network/net_common.h"
#include "network/server-transport-types.h"
#include "network/actor-lifecycle.h"
#include "network/schema/packet-avatar.h"
#include "network/schema/packet-chat.h"
#include "network/schema/packet-combat.h"
#include "network/schema/packet-common.h"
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

} // namespace MimitaNet
