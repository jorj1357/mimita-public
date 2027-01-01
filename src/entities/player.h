// 07 21 2026, 16 30
/* purpose
* Declares Player runtime state, rendering data, and gameplay presentation fields.
* Groups legacy movement, combat, avatar, weapon, and collision data consumed by engine systems.
* Provides Player methods for reset, render, animation, and state synchronization.
* Does NOT implement movement physics, collision solving, networking transport, or weapon fire.
* Does NOT own shared movement formulas, packet serialization, or asset-management rules.
* Does NOT replace subsystem-owned APIs for combat, audio, replay, or UI.
*/

#pragma once
#include <atomic>
#include <array>
#include <cstdint>
#include <memory>
#include <glm/glm.hpp>
#include <glm/mat4x4.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <vector>

struct AvatarInstance;
struct AvatarAnimationSet;
struct AvatarRig;
struct ActorChatState;
struct ActorBodyState;
struct ActorFinalPoseState;
struct Capsule;
struct CosmeticSlot;
struct Mesh;
struct PendingPlayerModel;
struct PhysicalBodyPart;
struct PlayerGeometryState;
struct PlayerMovementState;
struct PlayerProceduralConfig;
struct PlayerVipState;
struct PlayerWeaponCollisionState;
struct PlayerWeaponRuntimeState;
struct WeaponCollisionRuntimeDebug;
enum class ActorBodyPart : uint8_t;
namespace MimitaVip { struct VipAppearance; struct VipStyleDetail; }

// Clears the shared immutable player-GLB parse cache. Immutable parsed model
// data (skeleton, colliders, part meshes) is cached per resolved path so
// creating many remote-player replicas reuses parsed assets instead of
// re-reading and re-parsing the GLB. Call only when models may have changed
// on disk (e.g. asset reload); never on normal replica create/destroy.
void clearPlayerModelCache();



struct ReplayBodyPartState;

// Opaque value handle for the cold per-actor chat state. Player copies deep-copy
// the chat state; accesses go through implicit conversion to ActorChatState&.
class PlayerChatState {
public:
    PlayerChatState() = default;
    ~PlayerChatState();
    PlayerChatState(const PlayerChatState& other);
    PlayerChatState& operator=(const PlayerChatState& other);
    PlayerChatState(PlayerChatState&& other) noexcept;
    PlayerChatState& operator=(PlayerChatState&& other) noexcept;

    ActorChatState& get();
    const ActorChatState& get() const;
    ActorChatState* operator->();
    const ActorChatState* operator->() const;

private:
    std::unique_ptr<ActorChatState> mImpl;
    ActorChatState& ensure();
    const ActorChatState& peek() const;
};

// Opaque value handle for weapon-collision debug/configuration data. Player
// copies deep-copy the payload; consumers use operator-> / operator*.
class PlayerWeaponCollisionDebug {
public:
    PlayerWeaponCollisionDebug() = default;
    ~PlayerWeaponCollisionDebug();
    PlayerWeaponCollisionDebug(const PlayerWeaponCollisionDebug& other);
    PlayerWeaponCollisionDebug& operator=(const PlayerWeaponCollisionDebug& other);
    PlayerWeaponCollisionDebug(PlayerWeaponCollisionDebug&& other) noexcept;
    PlayerWeaponCollisionDebug& operator=(PlayerWeaponCollisionDebug&& other) noexcept;

    WeaponCollisionRuntimeDebug* operator->();
    const WeaponCollisionRuntimeDebug* operator->() const;
    WeaponCollisionRuntimeDebug& operator*();
    const WeaponCollisionRuntimeDebug& operator*() const;
    void reset();

private:
    std::unique_ptr<WeaponCollisionRuntimeDebug> mImpl;
    WeaponCollisionRuntimeDebug& ensure();
    const WeaponCollisionRuntimeDebug& peek() const;
};

// Opaque value handle for the hot final-pose containment state.
class PlayerFinalPoseState {
public:
    PlayerFinalPoseState() = default;
    ~PlayerFinalPoseState();
    PlayerFinalPoseState(const PlayerFinalPoseState& other);
    PlayerFinalPoseState& operator=(const PlayerFinalPoseState& other);
    PlayerFinalPoseState(PlayerFinalPoseState&& other) noexcept;
    PlayerFinalPoseState& operator=(PlayerFinalPoseState&& other) noexcept;

    ActorFinalPoseState* operator->();
    const ActorFinalPoseState* operator->() const;
    ActorFinalPoseState& operator*();
    const ActorFinalPoseState& operator*() const;
    void reset();

private:
    std::unique_ptr<ActorFinalPoseState> mImpl;
    ActorFinalPoseState& ensure();
    const ActorFinalPoseState& peek() const;
};

// Opaque value handle for the six-part actor body state.
class PlayerBodyState {
public:
    PlayerBodyState();
    ~PlayerBodyState();
    PlayerBodyState(const PlayerBodyState& other);
    PlayerBodyState& operator=(const PlayerBodyState& other);
    PlayerBodyState(PlayerBodyState&& other) noexcept;
    PlayerBodyState& operator=(PlayerBodyState&& other) noexcept;

    ActorBodyState* operator->();
    const ActorBodyState* operator->() const;
    ActorBodyState& operator*();
    const ActorBodyState& operator*() const;
    void reset();

private:
    std::unique_ptr<ActorBodyState> mImpl;
    ActorBodyState& ensure();
    const ActorBodyState& peek() const;
};

// Opaque value handle for the per-player VIP appearance/style payload.
class PlayerVipStateHandle {
public:
    PlayerVipStateHandle() = default;
    ~PlayerVipStateHandle();
    PlayerVipStateHandle(const PlayerVipStateHandle& other);
    PlayerVipStateHandle& operator=(const PlayerVipStateHandle& other);
    PlayerVipStateHandle(PlayerVipStateHandle&& other) noexcept;
    PlayerVipStateHandle& operator=(PlayerVipStateHandle&& other) noexcept;

    PlayerVipState& ensure();
    const PlayerVipState& peek() const;

private:
    std::unique_ptr<PlayerVipState> mImpl;
};

// Opaque deep-copy handles for the geometry, weapon-collision, and weapon
// runtime state moved out of Player. Definitions live in player-geometry.h,
// player-weapon-collision-state.h and player-weapon-runtime.h so those heavy
// types are included only by their actual readers.
class PlayerGeometryHandle {
public:
    PlayerGeometryHandle();
    ~PlayerGeometryHandle();
    PlayerGeometryHandle(const PlayerGeometryHandle& other);
    PlayerGeometryHandle& operator=(const PlayerGeometryHandle& other);
    PlayerGeometryHandle(PlayerGeometryHandle&& other) noexcept;
    PlayerGeometryHandle& operator=(PlayerGeometryHandle&& other) noexcept;

    PlayerGeometryState& get();
    const PlayerGeometryState& get() const;

private:
    std::unique_ptr<PlayerGeometryState> mImpl;
};

class PlayerWeaponCollisionHandle {
public:
    PlayerWeaponCollisionHandle();
    ~PlayerWeaponCollisionHandle();
    PlayerWeaponCollisionHandle(const PlayerWeaponCollisionHandle& other);
    PlayerWeaponCollisionHandle& operator=(const PlayerWeaponCollisionHandle& other);
    PlayerWeaponCollisionHandle(PlayerWeaponCollisionHandle&& other) noexcept;
    PlayerWeaponCollisionHandle& operator=(PlayerWeaponCollisionHandle&& other) noexcept;

    PlayerWeaponCollisionState& get();
    const PlayerWeaponCollisionState& get() const;

private:
    std::unique_ptr<PlayerWeaponCollisionState> mImpl;
};

class PlayerWeaponRuntimeHandle {
public:
    PlayerWeaponRuntimeHandle();
    ~PlayerWeaponRuntimeHandle();
    PlayerWeaponRuntimeHandle(const PlayerWeaponRuntimeHandle& other);
    PlayerWeaponRuntimeHandle& operator=(const PlayerWeaponRuntimeHandle& other);
    PlayerWeaponRuntimeHandle(PlayerWeaponRuntimeHandle&& other) noexcept;
    PlayerWeaponRuntimeHandle& operator=(PlayerWeaponRuntimeHandle&& other) noexcept;

    PlayerWeaponRuntimeState& get();
    const PlayerWeaponRuntimeState& get() const;

private:
    std::unique_ptr<PlayerWeaponRuntimeState> mImpl;
};

// Opaque value handle for the contiguous per-player movement contact, air
// debug, and sprint state. Definition lives in physics/movement/player-movement-state.h.
class PlayerMovementHandle {
public:
    PlayerMovementHandle();
    ~PlayerMovementHandle();
    PlayerMovementHandle(const PlayerMovementHandle& other);
    PlayerMovementHandle& operator=(const PlayerMovementHandle& other);
    PlayerMovementHandle(PlayerMovementHandle&& other) noexcept;
    PlayerMovementHandle& operator=(PlayerMovementHandle&& other) noexcept;

    PlayerMovementState& get() { return mImpl ? *mImpl : ensure(); }
    const PlayerMovementState& get() const
    {
        return mImpl ? static_cast<const PlayerMovementState&>(*mImpl) : emptyState();
    }

private:
    std::unique_ptr<PlayerMovementState> mImpl;
    PlayerMovementState& ensure();
    const PlayerMovementState& emptyState() const;
};

// ---------------- Player ----------------
//
// Player is pure data + presentation.
// 
// Owns:
// - state (pos, vel, flags)
// - audio triggers
// - rendering
//
// Does NOT own:
// - gravity
// - movement
// - jumping
// - collisions
//

struct OBB {
    glm::vec3 center;
    glm::vec3 halfSize;
    glm::mat4 orientation;
};

extern PlayerProceduralConfig gPlayerProcedural;

// Poll config/player-procedural.json for changes.
void updatePlayerProceduralHotReload(float dt);
bool reloadPlayerProceduralConfig();

// -------- State Groups (prevents duplicate state variables) --------
struct GroundState {
    bool onGround = false;
    bool stableOnGround = true;
    bool wasOnGround = false;
    bool hasWorldContact = false;
    bool realWorldContactThisFrame = false;
    float groundLostTimer = 0.0f;
    float airborneTimer = 0.0f;
    float landingAirborneDuration = 0.0f;
    float landingImpactSpeed = 0.0f;
    float landingCooldown = 0.0f;
    float worldContactLostTimer = 0.0f;
    bool didLand = false;
};

struct JumpState {
    int airJumpsLeft = 1;
    bool jumpHeldPrev = false;
    bool airJumpLocked = false;
    bool airJumpArmed = false;
    float jumpIntentTimer = 0.0f;
    float coyoteTimer = 0.0f;
    bool didGroundJump = false;
    bool didAirJump = false;
    float jumpSoundTimer = 0.0f;
    // Hold-scaled jump charge survives fixed ticks. Without these fields the
    // local Player conversion rebuilt MovementState with the charge inactive
    // every tick, so held Space only ever produced the minimum jump.
    bool holdJumpActive = false;
    int holdJumpTicksHeld = 0;
    float holdJumpBaseVelocity = 0.0f;
};

struct DashState {
    bool dashAvailable = true;
    bool downDashAvailable = true;
    bool dashHeldPrev = false;
    bool moveHeldPrev = false;
    int dashMovementTicks = 0;
    int lastDashQuality = 0;
    bool didDash = false;
    bool didDownDash = false;
    float frictionOverride = 1.0f;
    bool tickPerfectDash = false;
    float dashGraceTimer = 0.0f;
    bool momentumProtectionActive = false;
    bool momentumProtectionUsedCameraForwardFallback = false;
    glm::vec2 momentumProtectedMoveAxes{0.0f};
    uint32_t movementInputGeneration = 0;
};

struct FreezeState {
    bool freezeAvailable = true;
    bool freezeHeldPrev = false;
    bool freezeActive = false;
    float freezeTimer = 0.0f;
    bool freezeHoldSoundPlayed = false;
    bool didFreeze = false;
};

struct CollisionState {
    int stuckFrames = 0;
    float bounceCooldown = 0.0f;
    bool hasWeaponCollisionCapsule = false;

    // Contacts that already produced a bounce this tick, keyed by actor part and
    // world triangle. This is how the actor-triangle solver dedupes duplicate
    // contacts without muting a valid same-tick impact via a global cooldown.
    static constexpr int kMaxRespondedContacts = 16;
    struct RespondedContact {
        const void* label = nullptr;
        int worldTriangle = -1;
    };
    RespondedContact respondedContacts[kMaxRespondedContacts];
    int respondedContactCount = 0;
    uint64_t respondedContactTick = ~0ull;

    // Body/weapon contacts may report several triangles for one physical
    // impact. They can all still depenetrate and project, but only one of
    // them may transfer a bounce impulse to the player root per fixed tick.
    uint64_t rootBounceAppliedTick = ~0ull;

    bool alreadyRespondedToContact(const void* label, int worldTriangle,
                                   uint64_t tick) const {
        if (respondedContactTick != tick)
            return false;
        for (int i = 0; i < respondedContactCount; ++i)
            if (respondedContacts[i].worldTriangle == worldTriangle &&
                respondedContacts[i].label == label)
                return true;
        return false;
    }

    void markRespondedToContact(const void* label, int worldTriangle,
                                uint64_t tick) {
        if (respondedContactTick != tick) {
            respondedContactTick = tick;
            respondedContactCount = 0;
        }
        if (respondedContactCount < kMaxRespondedContacts) {
            respondedContacts[respondedContactCount].label = label;
            respondedContacts[respondedContactCount].worldTriangle = worldTriangle;
            ++respondedContactCount;
        }
    }

    // Moving-support carry: the physical entity the actor is currently standing
    // on (0 = static world) and that entity's surface velocity. Used to carry the
    // actor and to inherit velocity when support ends (e.g. jumping off a crate).
    uint32_t supportEntityId = 0;
    glm::vec3 supportVelocity{0.0f};

    // Actor-pair support is separate from physical-entity support so the two
    // id spaces cannot alias. Key = (ActorPairKind << 32) | actor id.
    uint64_t supportActorKey = 0;
    glm::vec3 supportActorVelocity{0.0f};

    // Bounded progress-stall diagnostic. Input can be held while the actor
    // makes no horizontal progress on connected geometry. Keep this state on
    // the collision owner so the solver can emit one correlated event instead
    // of logging every contact on every tick.
    int progressStallTicks = 0;
    uint64_t progressStallLastTick = ~0ull;
    uint64_t progressStallStartTick = 0;
    uint64_t progressStallLastLogTick = 0;
    glm::vec3 progressStallAnchor{0.0f};
    uint64_t speedCollapseLastLogTick = 0;
    bool speedCollapseEpisodeActive = false;

    // Diagnostics: track values that should never grow unbounded
    int diagPrevCandidates = 0;
    int diagCandidateGrowthFrames = 0;
    int diagPrevContacts = 0;
    int diagContactGrowthFrames = 0;
    int diagPrevBodySpheres = 0;
    int diagBodySphereGrowthFrames = 0;
};

struct GroundReturnState {
    bool available = true;
    int charges = 0;
    float rechargeTimer = 0.0f;
};

namespace mimita::game::render { class ShaderProgram; }

class Player {
public:
    std::string username = "admin";
    // Set for NPC bodies and NPC replicas. Player actors stay false so an
    // avatar profile can opt only its NPC users into tick-locked playback.
    bool isNpcActor = false;
    // Server weapon-contact proxies reuse a CPU-only Player pose for collision
    // geometry; they are not rendered actors and do not participate in the
    // creator-authored procedural animation policy.
    bool collisionPoseOnly = false;
    MimitaVip::VipAppearance& vipAppearance();
    const MimitaVip::VipAppearance& vipAppearance() const;
    MimitaVip::VipStyleDetail& vipStyleDetail();
    const MimitaVip::VipStyleDetail& vipStyleDetail() const;
    int currentHp = 100;
    int maxHp = 100;
    // Melee damage meter (percent). SSBM mode displays this instead of the
    // healthbar; it is not ordinary health. Reset to 0 on respawn.
    float percent = 0.0f;
    // Replicated Melee shield presentation state. The authoritative durability
    // stays on the server; clients only receive the remaining fraction.
    bool meleeShieldActive = false;
    float meleeShieldFraction = 1.0f;
    bool inventoryOpen = false;
    // Open RPG panel tab: 0 = shop, 1 = inventory.
    int rpgPanelTab = 0;
    int equippedSlot = 0;
    bool hasValidWeapon = false;
    uint8_t networkWeaponState = 0;
    float networkShootEffectTimer = 0.0f;
    uint16_t networkLastDashSerial = 0;
    uint16_t networkLastGroundJumpSerial = 0;
    uint16_t networkLastAirJumpSerial = 0;
    uint16_t networkLastDownDashSerial = 0;
    uint16_t networkLastDirectionChangeSerial = 0;
    uint16_t networkLastFreezeSerial = 0;
    uint16_t networkLastEquipSerial = 0;
    uint32_t networkMeleeAudioStartTick = 0;
    std::string networkMeleeAudioDefinitionId;
    uint32_t networkMeleeAudioLastElapsed = 0;
    uint8_t networkMeleeAudioActionIndex = 255;
    bool networkMeleeAudioInitialized = false;
    uint16_t networkStateFlags = 0;
    int revolverCylinder = 6;
    int revolverReserve = 1337;
    bool dead = false;
    // Occupied vehicle entity id (0 = not seated). Actor-vs-vehicle contacts and
    // player pushes are skipped for this entity so the seated player cannot
    // fight the chassis or eject themselves.
    uint32_t seatedVehicleId = 0;
    // Possession mode: while seated the actor body is the car, so its own
    // render pass is skipped. Set by the seated branch from the gamemode.
    bool hideBodyWhileSeated = false;
    bool netPredictedDead = false;  // local client prediction; server confirm clears/rolls back
    // Animation state inputs for optional per-state clips (crouch/jump/fall/land).
    bool crouching = false;
    bool animPrevCrouching = false;
    float landAnimTimer = 0.0f;
    float respawnAnimTimer = 0.0f;
    float dashAnimTimer = 0.0f;
    float downDashAnimTimer = 0.0f;
    float knockbackAnimTimer = 0.0f;
    float crouchAnimTimer = 0.0f;
    float equipAnimTimer = 0.0f;
    bool crouchAnimInto = false;
    // Pending hurt presentation selected from actual damage. 0 none, 1 small,
    // 2 normal, 3 large. Consumed by the animation state machine.
    int pendingHurtTier = 0;
    float authoredDeathTimer = 0.0f;
    bool authoredDeathActive = false;
    float animPrevPercent = 0.0f;
    int animPrevHp = -1;
    bool animPrevDead = false;
    // Set when a reliable kill event already presented the death (anim + red
    // ellipsoid) for this life, so the snapshot health transition does not
    // play a second death. Cleared on respawn.
    bool networkDeathPresented = false;
    bool proceduralFrozen = false;
    bool ragdollModeActive = false;
    // While ragdolled the model root must be the physical torso (full 3-axis
    // orientation), not the yaw-only movement capsule. Ragdoll mode owns this.
    bool modelRootRotationActive = false;
    glm::quat modelRootRotation{1.0f, 0.0f, 0.0f, 0.0f};
    float respawnTimer = 0.0f;
    float spawnFlashTimer = 0.0f;
    float darkbangTimer = 0.0f;
    float darkbangIntensity = 0.0f;
    glm::vec3 respawnPosition{1.0f, 5.0f, 60.0f};
    std::string killedBy;
    std::string killedByWeapon;
    std::string lastDamagedBy;
    bool voidDeathTriggered = false;
    float sizeScale = 1.0f;  // player size multiplier
    int matchTeam = -1;  // -1 = no team (FFA), 0 = red, 1 = blue
    uint32_t spawnGeneration = 0;
    bool remotePresentationReplica = false;
    uint16_t networkTransformEpoch = 0;
    uint64_t movementSimulationTick = 0;
    // Sweep start for the shared actor-pair collision tick. Updated once before
    // normal movement so fast actors cannot tunnel through another actor.
    glm::vec3 actorCollisionPreviousPos{0.0f};
    bool hasActorCollisionPreviousPos = false;
    // Last root position the actor-triangle world solver finished with no
    // unresolved penetration. Used only as a bounded fallback if recovery
    // leaves the actor embedded after its fixed correction iterations.
    glm::vec3 lastValidWorldCollisionPosition{0.0f};
    bool hasLastValidWorldCollisionPosition = false;
    uint64_t bodySparkTick = 0;
    // -------- Core State --------
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    glm::vec3 externalImpulse{0.0f};
    // Source-mode impulse shaping (synced with MovementState).
    float externalImpulseCarryTimer = 0.0f;
    float externalImpulseMagnitude = 0.0f;
    glm::vec2 inputWishMove{0.0f};

    float yaw = 0.0f;
    float aimBodyPitch = 0.0f;

    // -------- Grouped State --------
    GroundState ground;
    JumpState jump;
    DashState dash;
    FreezeState freeze;
    CollisionState collision;
    PlayerFinalPoseState finalPose;
    GroundReturnState groundReturn;

    // -------- Godball replication (set from network) --------
    glm::vec3 godballPosition{0.0f};
    glm::vec3 godballVelocity{0.0f};
    bool godballActive = false;

    // -------- Body/weapon collision push (debug) --------
    glm::vec3 debugBodyCollisionPush{0.0f};
    glm::vec3 debugWeaponCollisionPush{0.0f};

    float footstepTimer = 0.0f;

    // -------- Weapon / Aiming --------
    glm::vec3 aimDirection{0.0f, 1.0f, 0.0f};  // Camera forward for aiming
    glm::vec3 aimPosition{0.0f};                // Camera position for aim origin
    bool hasAimData = false;
    float weaponSwayTime = 0.0f;

    // -------- Death animation --------
    struct DeathAnimState {
        bool active = false;
        int tick = 0;
        int totalTicks = 180;
        float startAlpha = 1.0f;
        float endAlpha = 0.0f;
        glm::vec3 startRotation{0.0f, 0.0f, 0.0f};
        glm::vec3 endRotation{-90.0f, 0.0f, 0.0f};
        glm::vec3 frozenPosition{0.0f};
    };
    DeathAnimState deathAnim;

    // -------- Rendering --------
    bool renderGhost = false; // rendered as transparent ghost (server_showghost)
    glm::vec3 meshScale  {1,1,1};
    glm::vec3 meshOffset {0,0,0};
    bool modelLoaded = false;
    // Geometry/model state is kept contiguous behind one deep-copy handle.
    // Include entities/player-geometry.h and use geometry().<field>.
    PlayerGeometryHandle geometryState;
    PlayerGeometryState& geometry();
    const PlayerGeometryState& geometry() const;
    PlayerMovementHandle movementStateHandle;
    PlayerMovementState& movementState() { return movementStateHandle.get(); }
    const PlayerMovementState& movementState() const { return movementStateHandle.get(); }
    // Authoritative part health copied from snapshots; drives visible damage
    // layers and part removal in the renderer.
    PlayerBodyState body;
    std::uint32_t lastWorldTransformCaptureTick = 0xFFFFFFFFu;
    glm::vec3 previousProceduralVelocity{0.0f};
    float proceduralTime = 0.0f;
    float previousMove01 = 0.0f;
    float animStateTime = 0.0f;
    std::string currentAnimName = "idle";
    // Weapon-specific action pose selected by the shared action snapshot.
    // The matching rotation is authored in config/animations.json.
    std::string weaponPoseActionState;
    std::string lastLoggedWeaponPoseKey;
    // Per-avatar animation set resolved from the avatar name (may be null ->
    // global config fallback). Owned by AvatarAnimationRegistry.
    const AvatarAnimationSet* animationSet = nullptr;
    // Per-avatar rig + movement capability (resolved with the animation set).
    // Stored as an immutable shared value; see avatarRig()/setAvatarRig().
    const AvatarRig& avatarRig() const;
    void setAvatarRig(const AvatarRig& rig);
    void clearAvatarRig();
    // Model-root Z offset (model frame) from the rig; 0 = none.
    float avatarRootOffsetZ = 0.0f;
    // Roll avatars use a frictionless contact response so a rolling ball keeps
    // its momentum instead of being decelerated by surface friction.
    bool rollLowFriction = false;
    // Bounce strength for roll contacts (from rig.movement.restitution).
    float rollBounceScale = 1.0f;

    // Apply an avatar rig's movement capability, resetting every roll-specific
    // value when the rig is absent or non-roll so a humanoid never inherits the
    // griever's offset, capsule size, or rolling model rotation.
    void applyAvatarMovementCap(const AvatarRig& rig);
    // One-shot state machine: while non-empty the named clip owns the pose.
    std::string lockedClip;
    float lockedClipTime = 0.0f;
    bool lockedClipLoop = false;
    // Melee phase sampling: when lockedClipPhaseTicks > 0 the locked clip is
    // evaluated at the phase-mapped sample rather than advancing by time, so
    // changing a phase length resamples the pose instead of desynchronizing.
    int lockedClipPhaseTick = 0;
    int lockedClipPhaseTicks = 0;
    // Exact clip-local tick driven by the fixed-tick action owner; -1 is time-driven.
    int lockedClipSampleTick = -1;
    // Placeholder procedural melee pose. Used only while a Melee action has
    // procedural pose data and no authored clip, so the right arm and attached
    // weapon move through windup/active/recovery without a clip asset.
    bool proceduralMeleePoseActive = false;
    glm::vec3 proceduralMeleeRightArmRotation{60.0f, 5.0f, 40.0f};
    glm::vec3 proceduralMeleeRightArmTranslation{0.0f};
    glm::vec3 proceduralMeleeTorsoRotation{0.0f};
    float hurtTimer = 0.0f;
    std::string mResolvedAnimAvatar;  // avatar name whose set is currently bound

    // Trigger a one-shot clip (attack/hurt/...) that owns the pose until done.
    // loop=true keeps it until cleared. Missing clips are ignored.
    void playOneShot(const std::string& clip, bool loop = false);
    // Play/advance a phase of a clip by normalized progress. The action owner
    // drives this each phase tick; the clip is held (not auto-cleared) until
    // clearOneShot or a replacement clip.
    void playOneShotPhase(const std::string& clip, int phaseTick, int phaseTicks);
    void playOneShotAtTick(const std::string& clip, int clipTick);
    void clearOneShot()
    {
        lockedClip.clear();
        lockedClipTime = 0.0f;
        lockedClipPhaseTick = 0;
        lockedClipPhaseTicks = 0;
        lockedClipSampleTick = -1;
        proceduralMeleePoseActive = false;
        weaponPoseActionState.clear();
    }

    // -------- Construction --------
    Player();
    explicit Player(bool loadRenderModel);
    void reset();
    bool loadModel(const char* path);
    // CPU-only: builds the skeleton and per-part collision triangles with no GL
    // call, no GPU upload, and no render mesh. Used by NPC, headless-server, and
    // replay actors so every actor, not just the local player, has real body
    // triangles for the actor-triangle collision owner. Returns true when at
    // least one body part with triangles was loaded.
    bool loadModelColliders(const char* path);
    void applyReplayPose(
        const glm::vec3& rootPosition,
        float rootYaw,
        const ReplayBodyPartState* parts,
        uint8_t partCount);
    void renderCurrentPose(mimita::game::render::ShaderProgram& shader,
                           const glm::mat4& view,
                           const glm::mat4& proj,
                           bool whiteOverride = false,
                           bool hideHead = false,
                           bool outlinePass = false,
                           float outlineThickness = 0.0f,
                           const glm::vec4& outlineColor = glm::vec4(1.0f),
                           const glm::vec3& playerTint = glm::vec3(1.0f)) const;
    void syncLegacyStateToLayers();
    void syncLayersToLegacyState();
    void updateModelWorldTransforms();
    void addPartDamageHole(ActorBodyPart part, const glm::vec3& worldPosition,
                           const glm::vec3& worldDirection, float radius,
                           bool punchThrough);
    void updateProceduralAnimation(float dt, const glm::vec3& camForward = glm::vec3(0,1,0), const glm::vec3& camPos = glm::vec3(0), bool movementPressed = false);
    void updateProceduralAnimationLegacy(float dt, const glm::vec3& camForward = glm::vec3(0,1,0), const glm::vec3& camPos = glm::vec3(0), bool movementPressed = false);

    // True when this actor must use the exclusive authored-pose policy: Melee
    // mode with the Captain Falcon profile. When true, only the profile's
    // animations.json clips determine the visible rig pose; aimbody/ragdoll and
    // procedural/weapon layers are suppressed.
    bool usesMeleeAuthoredPose() const;

    // -------- Queries --------
    Capsule getCapsule() const;
    OBB     getOBB() const;

    // -------- Character Loading --------
    bool loadCharacter(const std::string& characterName);
    const std::string& characterName() const { return mCharacterName; }
    const std::string& avatarName() const { return mAvatarName; }
    void setAvatarName(const std::string& name) { mAvatarName = name; }
    // Stable identity for the immutable body-part geometry shared by actors
    // using the same model/avatar. Render upload caches key on this so one
    // actor's part upload is reused by every replica instead of re-uploading
    // each actor's private mesh copy every frame.
    const std::string& renderModelKey() const { return mRenderModelKey; }
    // Upload identity for the vertex buffers. The model path alone is not
    // enough: avatar atlas application rewrites UVs in place, so raw GLB UVs
    // and atlas UVs must never share one VBO/VAO.
    std::string renderUploadKey() const
    {
        std::string key = mRenderModelKey;
        key += avatarAtlasUvs ? "|atlas" : "|raw";
        return key;
    }
    void markAvatarAtlasUvsApplied() { avatarAtlasUvs = true; }
    void setRenderModelKeyFromPath(const std::string& resolvedPath)
    {
        // Key by immutable model geometry only. Per-actor avatar names and
        // outfit textures must not split the shared body-part upload cache.
        mRenderModelKey = resolvedPath;
    }
    void ensureCharacterLoaded();
    bool mLazyLoadRequested = false;
    void requestModelLoad(const std::string& filepath);
    void finalizeModelIfReady();
    std::shared_ptr<PendingPlayerModel> mPendingModel;

    // -------- Systems --------
    void updateAudio(float dt);
    void render(mimita::game::render::ShaderProgram& shader,
                const glm::mat4& view,
                const glm::mat4& proj,
                bool hideHead = false,
                const glm::vec3& playerTint = glm::vec3(1.0f)) const;
    void renderDepth(mimita::game::render::ShaderProgram& shadowShader,
                     const glm::mat4& lightViewProj) const;



    // -------- Weapon geometry / runtime --------
    PlayerWeaponCollisionHandle mWeaponCollision;
    PlayerWeaponRuntimeHandle mWeaponRuntime;
    PlayerWeaponCollisionState& weaponCollisionState();
    const PlayerWeaponCollisionState& weaponCollisionState() const;
    PlayerWeaponRuntimeState& weaponRuntimeState();
    const PlayerWeaponRuntimeState& weaponRuntimeState() const;

    // -------- Weapon system --------
    std::string equippedWeaponId;
    std::string mCharacterName = "DefaultGuy";
    std::string mAvatarName;
    std::string mRenderModelKey;
    std::shared_ptr<const AvatarRig> mAvatarRig;
    bool avatarAtlasUvs = false;
    bool avatarAtlasFinalizeAttempted = false;
    struct AvatarInstance* avatarInstance = nullptr;

    // Previous frame body sample positions for limb sweep collisions
    std::vector<glm::vec3> previousBodySamplePositions;

    // Additive local-player weapon recoil consumed by the fixed-tick aim-body
    // solver. This is presentation state, not damage authority.
    glm::vec3 weaponRecoilArmRotation{0.0f};
    float weaponRecoilArmRecoveryRate = 5.0f;
    bool weaponAimDownSights = false;

    // Runtime debug data populated by collision solver, consumed by debug visuals
    PlayerWeaponCollisionDebug weaponCollisionDebug;

    // -------- Combat --------
    void takeDamage(int damage, const glm::vec3& knockbackDir = glm::vec3(0),
                    float knockbackForce = 0.0f,
                    const glm::vec3& damageOrigin = glm::vec3(0.0f));
    void applyHitFlinch(int damage, const glm::vec3& damageOrigin,
                        const glm::vec3& incomingDirection);

    // -------- Chat Bubble State --------
    PlayerChatState chatState;

    // -------- Typing Indicator State --------
    bool isTyping = false;
    uint64_t typingStartedMs = 0;

    // -------- Pose overlay state (dash, freeze, etc.) --------
    float dashPoseTimer = -1.0f;
    bool forceDashPose = false;
    float freezePoseTimer = -1.0f;
    bool freezePoseActive = false;

    // -------- Per-part color tints (from avatar.json colors) --------
    std::vector<glm::vec3> outfitPartColors;

    PlayerVipStateHandle m_vip;

    // -------- Cosmetics (loaded GLB attachments) --------
    // Immutable shared vector: Player copies share until setCosmetics replaces it.
    std::shared_ptr<const std::vector<CosmeticSlot>> mCosmetics;
    const std::vector<CosmeticSlot>& getCosmetics() const;
    void setCosmetics(const std::vector<CosmeticSlot>& c);
    void clearCosmetics();
};

// Bounded animation state-selection diagnostics. Off by default; the terminal
// command anim_priority_debug toggles it for live priority investigations.
void setAnimationPriorityDebug(bool enabled);
bool animationPriorityDebug();

// Render-pose interpolation shared by the per-part and combined body paths.
// The combined path must use the same previous/current/alpha pose as the
// outline and per-part paths or the body and outline visibly split.
glm::mat4 playerRenderPartTransform(const Player& player,
                                    const PhysicalBodyPart& part);
bool combinedBodyInterpolate();
void setCombinedBodyInterpolate(bool enabled);

// ── Body socket hierarchy and rig editor (2026-11-27) ─────────────
// Convert the flat authored root rig (plrOrigin with sibling parts) into a
// socket hierarchy where the torso owns the head, arms and legs. Preserves
// every part's rest world transform, then applies per-avatar sockets from
// config/rig-sockets.json on top. Idempotent per model load.
void applyAvatarBodyRig(Player& player, const std::string& modelPath);

bool playerRigEditorActive();
const std::string& playerRigEditorSelected();
void playerRigEditorToggle(Player& player);
void playerRigEditorSelect(Player& player, const std::string& part);
void playerRigEditorNudge(Player& player, const glm::vec3& delta);
void playerRigEditorRotate(Player& player, const glm::vec3& eulerDeg);
bool playerRigEditorSave(Player& player);
void playerRigEditorReset(Player& player);
void playerRigEditorPrint(const Player& player);

// Upload mesh to shared body-part VAO for ragdoll rendering
void uploadBodyPartMesh(const Mesh& mesh);
std::size_t playerModelUploadCacheCount();

// Build a 4x4 transform from position + rotation quaternion
glm::mat4 transformMatrix(const glm::vec3& position, const glm::quat& rotation);
