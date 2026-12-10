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
#include <unordered_map>
#include "map/map-mesh-types.h"
#include "physics/physics-types.h"
#include "gui/hud/chat-bubble.h"
#include "entities/avatar-rig.h"
#include "entities/actor-body.h"

#include "avatar/avatar.h"
#include "combat/weapon-collision-config.h"
#include "combat/weapon-types.h"
#include "physics/movement/actor-final-pose.h"
#include "physics/movement/movement-types.h"
#include "tinygltf/tiny_gltf.h"
#include "vip/vip-appearance.h"

// Clears the shared immutable player-GLB parse cache. Immutable parsed model
// data (skeleton, colliders, part meshes) is cached per resolved path so
// creating many remote-player replicas reuses parsed assets instead of
// re-reading and re-parsing the GLB. Call only when models may have changed
// on disk (e.g. asset reload); never on normal replica create/destroy.
void clearPlayerModelCache();



struct ReplayBodyPartState;

struct WeaponColliderDebugSphere {
    enum class SourceType {
        JsonSphere,
        CapsuleSample,
        GeneratedProbe
    };

    std::string name;
    glm::vec3 currentCenter;
    glm::vec3 previousCenter;
    glm::vec3 sweepDelta;  // currentCenter - previousCenter, for collision solver
    float radius = 0.0f;
    bool collidesWithWorld = true;
    SourceType sourceType = SourceType::JsonSphere;
};

struct WeaponColliderDebugCapsule {
    glm::vec3 currentStart;
    glm::vec3 currentEnd;
    glm::vec3 previousStart;
    glm::vec3 previousEnd;
    float radius = 0.0f;
    bool enabled = false;
};

struct WeaponColliderDebugBox {
    std::string name;
    glm::vec3 center{0.0f};
    glm::vec3 halfSize{0.0f};
    glm::vec3 scale{1.0f};
    glm::vec3 rotationDegrees{0.0f};
    bool enabled = false;
};

struct WeaponCollisionRuntimeDebug {
    std::vector<WeaponColliderDebugSphere> spheres;
    WeaponColliderDebugCapsule capsule;                  // primary capsule (backward compat)
    std::vector<WeaponColliderDebugCapsule> capsules;    // all capsules from JSON config
    std::vector<WeaponColliderDebugBox> boxes;            // all boxes from JSON config
    std::string weaponId;
    bool valid = false;
    bool visibleFromConfig = false;  // from weaponcollisions.json "visible" field
    bool fromJsonConfig = false; // true when JSON config drives this data
    bool capsuleMode = false;    // true = smooth capsule collision (default), false = JSON spheres
    bool usesJsonMesh = false;   // true = weaponColliderMesh is generated from weaponcollisions.json
    float collisionSkin = 0.04f; // per-weapon skin from config, defaults to 0.04
    // Weapon collision response mode from weaponcollisions.json.
    WeaponBounceMode bounceMode = WeaponBounceMode::InheritActor;
    // Used only when bounceMode == WeaponBounceMode::Custom.
    float playerBounce = 0.0f;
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

struct PlayerOrigin {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
};

struct MovementCapsule {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 velocity{0.0f};
    float radius = 0.0f;
    float height = 0.0f;
};

struct PerfectPoseSkeleton {
    std::vector<TransformNode> nodes;
    std::vector<glm::mat4> restLocalTransforms;
};

// Strip a Blender ".NNN" duplicate suffix (for example "torso.184",
// "leftLeg.001", "plrOrigin.091") so body parts are identified by base name.
std::string playerBodyPartBaseName(const std::string& name);

struct PhysicalBodyPart {
    std::string name;
    int nodeIndex = -1;
    Collider collider;
    ProceduralPose pose;
    ProceduralPose perfectPose;
    SpringState translationSpring;
    SpringState rotationSpring;
    glm::mat4 worldTransform{1.0f};
    glm::mat4 previousWorldTransform{1.0f};
    bool hasPreviousWorldTransform = false;
    // Procedural nested damage layers. Index 0 is the visible skin (the
    // original part mesh); 1 is meat and 2 is bone. Built at model-load time by
    // shrinking the source mesh toward the part center.
    std::array<Mesh, 3> layerMeshes{};
    // Recent local-space bullet tunnels used by the actor shader to punch
    // holes through the skin/meat/bone layers.
    static constexpr int kMaxDamageHoles = 4;
    std::array<glm::vec4, kMaxDamageHoles> damageHoles{}; // xyz local, w radius
    int damageHoleCount = 0;
    bool damageHoleThrough = false;
};

struct PhysicalBody {
    std::vector<PhysicalBodyPart> parts;
    std::vector<Mesh> partMeshes;
    // Additional animated body parts (rig extras, random-avatar meshes, and
    // monsters). They participate in world containment and hit validation when
    // they carry collision triangles.
    std::vector<PhysicalBodyPart> extraParts;
    std::vector<Mesh> extraPartMeshes;
};

struct PendingPlayerModel {
    std::atomic<bool> ready{false};
    std::string path;
    std::string resolvedPath;
    std::string renderModelKey;
    std::string glbDir;
    bool loadOk = false;
    std::string error;

    std::vector<TransformNode> nodes;
    std::vector<glm::mat4> restLocalTransforms;
    std::vector<Collider> bodyColliders;
    std::vector<BodyPart> bodyParts;
    std::vector<Mesh> bodyPartMeshes;
    PerfectPoseSkeleton perfectPose;
    PhysicalBody physicalBodyData;
    Mesh renderMeshData;

    std::vector<tinygltf::Image> images;
    int imageCount = 0;
    nlohmann::json bodypartOverrides;
    bool useModelTransforms = false;
    bool canonicalizePlayerModel = false;
    std::vector<std::pair<std::string, std::string>> rigExtraNodes;
};

struct AxisLock {
    bool x = true;
    bool y = true;
    bool z = true;
};

// Per-keyframe interpolation to the next keyframe.
enum class AnimInterp : uint8_t {
    Linear = 0, Smooth, EaseIn, EaseOut, EaseInOut, Step
};

struct AnimKeyframePart {
    glm::vec3 translation{0.0f};
    glm::vec3 rotation{0.0f};        // Euler degrees about the part pivot (derived)
    // Canonical runtime orientation (normalized). The loader converts version-2
    // Euler/quaternion fields and the legacy version-1 Euler array into this.
    glm::quat rotationQuat{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};           // multiplier on the part's mesh
};

struct AnimKeyframe {
    int tick = 0;
    AnimInterp interp = AnimInterp::Linear;
    std::unordered_map<std::string, AnimKeyframePart> parts;
};

struct AnimClip {
    int durationTicks = 60;
    bool loop = true;
    // AimBody offsets are layered over the authored pose unless a clip opts out.
    bool aimLayer = true;
    // -1 inherits config/animations/settings.json; 1 keeps authored translation;
    // 2 zeroes it while preserving rotation and scale.
    int rootTranslationMode = -1;
    float rootTranslationScale = 1.0f;
    float speedMultiplier = 1.0f;
    // -1 means use durationTicks. A positive value is the minimum number of
    // fixed ticks this clip owns the state before a lower/equal state may win.
    int lockTicks = -1;
    // "priority" (default), "must_finish", "lock_ticks", or "instant".
    std::string overrideMode = "priority";
    // Optional part whitelist. Empty means every part is owned by the clip.
    std::vector<std::string> partMask;
    bool speedScaleFromVelocity = true;
    bool speedBased = true;         // false = fixed tick rate, not velocity-scaled
    bool inputTriggered = false;    // true = state change on input, not velocity
    bool tickBasedReturnToIdle = false; // true = play return_to_idle clip before idle
    int priority = 0;               // higher interrupts lower
    int blendInTicks = 0;           // blend from previous pose over N ticks
    int blendOutTicks = 0;          // reserved: blend toward next pose over N ticks
    // Melee phase timeline. `phaseTicks` are engine/playback boundaries;
    // `phaseSourceTicks` are the corresponding authored keyframe boundaries.
    // Clips without these markers keep their existing direct-tick behavior.
    std::array<int, 4> phaseTicks{{0, 0, 0, 0}};
    std::array<int, 4> phaseSourceTicks{{0, 0, 0, 0}};
    bool hasMeleePhaseTimeline = false;
    std::vector<AnimKeyframe> keyframes;
};

// ── Per-avatar animation set (animations.json + includes) ──────────
struct AvatarStateMap {
    std::string def = "idle";
    std::string walk = "walk";
    std::string fly = "fly";
    std::string crawl = "crawl";
    std::string swim = "swim";
    // Optional per-state clips; empty means "not provided" and the legacy
    // locomotion/default selection is used for that state.
    std::string run;      // fast grounded locomotion
    std::string jump;     // airborne and rising
    std::string fall;     // airborne and falling
    std::string land;     // brief landing pose
    std::string crouch;   // grounded crouch
    std::string crouchWalk; // grounded crouched locomotion
    std::string crouchIn; // transition into crouch
    std::string crouchOut;// transition out of crouch
    std::string dash;     // authored dash pose
    std::string downDash; // authored down-dash pose
    std::string freeze;   // authored freeze pose
    std::string knockback;// authored knockback pose
    std::string respawn;  // brief spawn pose
    std::string attack;   // empty = off
    std::string equip;    // tool equip clip
    std::string hurt;     // generic hurt fallback
    std::string hurtSmall;
    std::string hurtNormal;
    std::string hurtLarge;
    std::string death;    // generic death fallback
    std::string deathSmall;
};

struct AvatarAnimationSet {
    bool valid = false;
    // Opt-in authored base-pose policy (avatar.json `animation_profile.poseComposition`).
    // Other procedural pose layers are suppressed; AimBody remains layered
    // unless the selected clip sets aimLayer to false.
    bool authoredOnly = false;
    // Opt-in NPC playback: advance one authored clip tick per simulation tick
    // and ignore velocity/multiplier playback scaling. Player actors ignore it.
    bool npcTickLocked = false;
    std::unordered_map<std::string, AnimClip> clips;
    AvatarStateMap states;
};

struct WeaponPoseConfig {
    bool useWeaponPose = true;
    AnimKeyframePart leftArm;
    AnimKeyframePart rightArm;
};

struct LayeredAnimConfig {
    std::unordered_map<std::string, AnimClip> animations;
    AnimKeyframePart reloadOverlay;
};

// Generic pose overlay config — used by dashPose, freezePose, etc.
// Each body part has rotation (Euler degrees) + translation (meters).
struct PoseOverlayConfig {
    glm::vec3 torsoRotation{0.0f};
    glm::vec3 torsoTranslation{0.0f};
    glm::vec3 headRotation{0.0f};
    glm::vec3 headTranslation{0.0f};
    glm::vec3 leftArmRotation{0.0f};
    glm::vec3 leftArmTranslation{0.0f};
    glm::vec3 rightArmRotation{0.0f};
    glm::vec3 rightArmTranslation{0.0f};
    glm::vec3 leftLegRotation{0.0f};
    glm::vec3 leftLegTranslation{0.0f};
    glm::vec3 rightLegRotation{0.0f};
    glm::vec3 rightLegTranslation{0.0f};
    float blendInTime = 0.08f;
    float blendOutTime = 0.12f;
    bool snapIn = false;
};

struct DashPoseConfig : PoseOverlayConfig {
    DashPoseConfig() {
        torsoRotation = {10.0f, 0.0f, 0.0f};
        torsoTranslation = {0.1f, 0.0f, 0.0f};
        headRotation = {5.0f, 0.0f, 0.0f};
        headTranslation = {0.05f, 0.0f, 0.0f};
        leftArmRotation = {0.0f, 0.0f, 160.0f};
        rightArmRotation = {0.0f, 0.0f, -160.0f};
        leftLegRotation = {0.0f, 0.0f, -30.0f};
        rightLegRotation = {0.0f, 0.0f, 50.0f};
        blendInTime = 0.08f;
        blendOutTime = 0.12f;
    }
};

struct FreezePoseConfig : PoseOverlayConfig {
    FreezePoseConfig() {
        torsoRotation = {18.0f, 0.0f, -10.0f};
        torsoTranslation = {0.15f, -0.05f, 0.0f};
        headRotation = {-10.0f, 0.0f, -8.0f};
        headTranslation = {0.1f, -0.05f, 0.0f};
        leftArmRotation = {-20.0f, 20.0f, 85.0f};
        leftArmTranslation = {0.18f, 0.05f, 0.0f};
        rightArmRotation = {10.0f, -15.0f, -55.0f};
        rightArmTranslation = {0.12f, -0.05f, 0.0f};
        leftLegRotation = {12.0f, 0.0f, -10.0f};
        rightLegRotation = {12.0f, 0.0f, 10.0f};
        blendInTime = 0.03f;
        blendOutTime = 0.05f;
        snapIn = true;
    }
};

struct PlayerProceduralConfig
{
    float weaponSwayAmount = 0.15f;
    float weaponSwaySpeed = 8.0f;
    float torsoAimYawStrength = 0.6f;
    float torsoAimPitchStrength = 0.3f;
    float armAimYawStrength = 0.25f;
    float armAimPitchStrength = 0.45f;
    float armSwingAmount = 75.0f;
    float legSwingAmount = 65.0f;
    float torsoLeanAmount = -20.0f;
    float headCounterAmount = 12.0f;
    float bobHeight = 0.12f;
    float walkFrequency = 6.5f;
    float walkFrequencyMultiplier = 6.0f;
    float idleSwayAmount = 0.05f;
    float idleSwaySpeed = 3.0f;
    float idleArmRotationDeg = 3.0f;
    float idleLegRotationDeg = 3.0f;
    float idleTorsoRotationDeg = 1.0f;
    float idleHeadRotationDeg = 0.5f;
    float idleArmSpeed = 2.0f;
    float idleLegSpeed = 1.8f;
    float idleTorsoSpeed = 1.5f;
    float idleHeadSpeed = 1.0f;
    float idleBreathingAmount = 0.02f;
    float idleBreathingSpeed = 1.0f;
    float idleDebugStrength = 1.0f;
    LayeredAnimConfig layers;
    std::unordered_map<std::string, WeaponPoseConfig> weaponPoses;
    std::unordered_map<std::string, AxisLock> axisLocks;
    DashPoseConfig dashPose;
    FreezePoseConfig freezePose;
    int walkStartTickOnEnter = 7;
    int animationStateTransitionFrames = 1;
};

extern PlayerProceduralConfig gPlayerProcedural;

// Poll config/player-procedural.json for changes.
// Call each frame from main loop to ensure hot reload works regardless of physics state.
// Uses wall-clock 250ms throttle internally.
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
    MimitaVip::VipAppearance vipAppearance;
    MimitaVip::VipStyleDetail vipStyleDetail;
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
    MovementContactSet movementContacts;
    MovementContactHistory movementContactHistory;
    // -------- Core State --------
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    glm::vec3 externalImpulse{0.0f};
    // Source-mode impulse shaping (synced with MovementState).
    float externalImpulseCarryTimer = 0.0f;
    float externalImpulseMagnitude = 0.0f;
    // Per-tick air-strafe projection debug (synced from the movement kernel).
    MovementAirDebug airDebug;
    glm::vec2 inputWishMove{0.0f};

    float yaw = 0.0f;
    float aimBodyPitch = 0.0f;

    // -------- Grouped State --------
    GroundState ground;
    JumpState jump;
    DashState dash;
    FreezeState freeze;
    CollisionState collision;
    ActorFinalPoseState finalPose;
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
    Mesh renderMesh;
    bool modelLoaded = false;
    std::vector<TransformNode> nodes;
    std::vector<glm::mat4> restLocalTransforms;
    std::vector<Collider> bodyColliders;
    std::vector<BodyPart> bodyParts;
    std::vector<Mesh> bodyPartMeshes;
    PlayerOrigin origin;
    MovementCapsule movementCapsule;
    MovementSprintState sprint;
    PerfectPoseSkeleton perfectPoseSkeleton;
    PhysicalBody physicalBody;
    // Authoritative part health copied from snapshots; drives visible damage
    // layers and part removal in the renderer.
    ActorBodyState body;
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
    AvatarRig rig;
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



    // Full weapon local-to-arm transform including viewmodel config and animations.
    // Set during viewmodel update, used by physics to recompute colliders at the
    // correct position matching the rendered weapon.
    glm::mat4 weaponLocalToArm{1.0f};
    glm::mat4 weaponCollisionWorld{1.0f};  // Full weapon world transform for configurable colliders
    glm::vec3 weaponGripLocal{0.0f};
    glm::vec3 weaponMuzzleLocal{0.0f};
    float weaponRadiusLocal = 0.0f;

    // -------- Weapon system --------
    std::string equippedWeaponId;
    std::string mCharacterName = "DefaultGuy";
    std::string mAvatarName;
    std::string mRenderModelKey;
    bool avatarAtlasUvs = false;
    bool avatarAtlasFinalizeAttempted = false;
    struct AvatarInstance* avatarInstance = nullptr;
    std::unordered_map<std::string, WeaponRuntime> weaponRuntimes;

    // Previous frame body sample positions for limb sweep collisions
    std::vector<glm::vec3> previousBodySamplePositions;

    // Weapon collision mesh: the weapon render mesh's triangles in the same
    // model-local space as the rendered mesh, so the collider and the renderer
    // share geometry. previousWeaponModelTransform is the sweep start for the
    // actor-triangle solver (committed once per tick by the collision owner).
    std::vector<CollisionTriangle> weaponColliderMesh;
    std::string weaponColliderMeshPath;
    glm::mat4 previousWeaponModelTransform{1.0f};
    Capsule weaponCollisionCapsule{};
    std::vector<Capsule> weaponCollisionCapsules;
    Capsule prevWeaponCollisionCapsule{}; // previous frame for sweep delta computation
    std::string weaponCollisionName;
    glm::mat4 weaponModelTransform{1.0f}; // full world-space weapon model transform (3 axes)
    // Additive local-player weapon recoil consumed by the fixed-tick aim-body
    // solver. This is presentation state, not damage authority.
    glm::vec3 weaponRecoilArmRotation{0.0f};
    float weaponRecoilArmRecoveryRate = 5.0f;
    bool weaponAimDownSights = false;

    // Runtime debug data populated by collision solver, consumed by debug visuals
    WeaponCollisionRuntimeDebug weaponCollisionDebug;

    // -------- Combat --------
    void takeDamage(int damage, const glm::vec3& knockbackDir = glm::vec3(0),
                    float knockbackForce = 0.0f,
                    const glm::vec3& damageOrigin = glm::vec3(0.0f));
    void applyHitFlinch(int damage, const glm::vec3& damageOrigin,
                        const glm::vec3& incomingDirection);

    // -------- Chat Bubble State --------
    ActorChatState chatState;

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

    // -------- Cosmetics (loaded GLB attachments) --------
    std::vector<CosmeticSlot> mCosmetics;
    const std::vector<CosmeticSlot>& getCosmetics() const { return mCosmetics; }
    void setCosmetics(const std::vector<CosmeticSlot>& c) { mCosmetics = c; }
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
