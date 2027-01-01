// 07 21 2026, 16 30
/* purpose
* Implements core Player construction, reset, layer sync, audio/VFX triggers, and damage handling.
* Keeps runtime Player data synchronized with legacy movement capsule and render state.
* Owns Player presentation side effects that consume one-tick gameplay flags.
* Does NOT implement shared movement formulas, collision sweeps, packet transport, or weapon fire.
* Does NOT own avatar loading, procedural animation internals, or replay serialization.
* Does NOT replace subsystem-owned physics, audio, combat, or effects APIs.
*/
// Owner spec: docs/specs/movement/movement.md#R-MOVE-CROUCH-ANCHOR-01

#include "config.h"
#include "entities/player-dimensions.h"
#include "physics/movement/movement-legacy-tuning.h"
#include <nlohmann/json.hpp>
#include "player.h"
#include "entities/luau-animation-authoring.h"
#include "entities/player-geometry.h"
#include "physics/movement/player-movement-state.h"
#include "combat/player-weapon-collision-state.h"
#include "combat/player-weapon-runtime.h"
#include "game/resident-state-module.h"
#include "combat/weapon-runtime.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <unordered_map>
#include <vector>

#include "audio/audio.h"
#include "avatar/character-registry.h"
#include "camera.h"
#include "config/camera-config.h"
#include "debug/structured-log.h"
#include "config/player-settings.h"
#include "debug/debug-log.h"
#include "effects/effect-part.h"
#include "effects/hit-effects.h"
#include "entities/animation-gait.h"
#include "entities/animation-tick-rate.h"
#include "entities/player-avatar-animations.h"
#include "entities/avatar-rig.h"
#include "avatar/avatar-cosmetic-types.h"
#include "combat/weapon-collision-debug.h"
#include "entities/actor-body.h"
#include "gui/hud/chat-state.h"
#include "physics/movement/actor-final-pose-state.h"
#include "physics/movement/crouch-capsule.h"
#include "vip/vip-appearance.h"


// =====================================================
// Player
// =====================================================

static const char* PLAYER_GLB_PATH = "assets/entity/player/default/mimita-char-no-animations-v4.glb";
static const char* DEFAULT_CHARACTER = "DefaultGuy";

glm::quat yawRotation(float yawDegrees)
{
    return glm::angleAxis(glm::radians(yawDegrees), glm::vec3(0.0f, 0.0f, 1.0f));
}

glm::mat4 transformMatrix(const glm::vec3& position, const glm::quat& rotation)
{
    return glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(rotation);
}

namespace {
const ActorChatState& emptyActorChatState()
{
    static const ActorChatState empty;
    return empty;
}

const WeaponCollisionRuntimeDebug& emptyWeaponCollisionDebug()
{
    static const WeaponCollisionRuntimeDebug empty{};
    return empty;
}

const AvatarRig& emptyAvatarRig()
{
    static const AvatarRig empty;
    return empty;
}
}

struct PlayerVipState
{
    MimitaVip::VipAppearance appearance;
    MimitaVip::VipStyleDetail detail;
};

namespace {
const ActorFinalPoseState& emptyActorFinalPoseState()
{
    static const ActorFinalPoseState empty{};
    return empty;
}

const ActorBodyState& emptyActorBodyState()
{
    static const ActorBodyState empty;
    return empty;
}

const PlayerVipState& emptyPlayerVipState()
{
    static const PlayerVipState empty{};
    return empty;
}
}

PlayerFinalPoseState::~PlayerFinalPoseState() = default;
PlayerFinalPoseState::PlayerFinalPoseState(const PlayerFinalPoseState& other)
    : mImpl(other.mImpl ? std::make_unique<ActorFinalPoseState>(*other.mImpl) : nullptr) {}
PlayerFinalPoseState& PlayerFinalPoseState::operator=(const PlayerFinalPoseState& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<ActorFinalPoseState>(*other.mImpl) : nullptr;
    return *this;
}
PlayerFinalPoseState::PlayerFinalPoseState(PlayerFinalPoseState&& other) noexcept = default;
PlayerFinalPoseState& PlayerFinalPoseState::operator=(PlayerFinalPoseState&& other) noexcept = default;
ActorFinalPoseState& PlayerFinalPoseState::ensure()
{
    if (!mImpl) mImpl = std::make_unique<ActorFinalPoseState>();
    return *mImpl;
}
const ActorFinalPoseState& PlayerFinalPoseState::peek() const
{
    return mImpl ? *mImpl : emptyActorFinalPoseState();
}
ActorFinalPoseState* PlayerFinalPoseState::operator->() { return &ensure(); }
const ActorFinalPoseState* PlayerFinalPoseState::operator->() const { return &peek(); }
ActorFinalPoseState& PlayerFinalPoseState::operator*() { return ensure(); }
const ActorFinalPoseState& PlayerFinalPoseState::operator*() const { return peek(); }
void PlayerFinalPoseState::reset() { mImpl.reset(); }

PlayerBodyState::PlayerBodyState()
    : mImpl(std::make_unique<ActorBodyState>()) {}
PlayerBodyState::~PlayerBodyState() = default;
PlayerBodyState::PlayerBodyState(const PlayerBodyState& other)
    : mImpl(other.mImpl ? std::make_unique<ActorBodyState>(*other.mImpl) : nullptr) {}
PlayerBodyState& PlayerBodyState::operator=(const PlayerBodyState& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<ActorBodyState>(*other.mImpl) : nullptr;
    return *this;
}
PlayerBodyState::PlayerBodyState(PlayerBodyState&& other) noexcept = default;
PlayerBodyState& PlayerBodyState::operator=(PlayerBodyState&& other) noexcept = default;
ActorBodyState& PlayerBodyState::ensure()
{
    if (!mImpl) mImpl = std::make_unique<ActorBodyState>();
    return *mImpl;
}
const ActorBodyState& PlayerBodyState::peek() const
{
    return mImpl ? *mImpl : emptyActorBodyState();
}
ActorBodyState* PlayerBodyState::operator->() { return &ensure(); }
const ActorBodyState* PlayerBodyState::operator->() const { return &peek(); }
ActorBodyState& PlayerBodyState::operator*() { return ensure(); }
const ActorBodyState& PlayerBodyState::operator*() const { return peek(); }
void PlayerBodyState::reset() { mImpl.reset(); }

PlayerVipStateHandle::~PlayerVipStateHandle() = default;
PlayerVipStateHandle::PlayerVipStateHandle(const PlayerVipStateHandle& other)
    : mImpl(other.mImpl ? std::make_unique<PlayerVipState>(*other.mImpl) : nullptr) {}
PlayerVipStateHandle& PlayerVipStateHandle::operator=(const PlayerVipStateHandle& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<PlayerVipState>(*other.mImpl) : nullptr;
    return *this;
}
PlayerVipStateHandle::PlayerVipStateHandle(PlayerVipStateHandle&& other) noexcept = default;
PlayerVipStateHandle& PlayerVipStateHandle::operator=(PlayerVipStateHandle&& other) noexcept = default;
PlayerVipState& PlayerVipStateHandle::ensure()
{
    if (!mImpl) mImpl = std::make_unique<PlayerVipState>();
    return *mImpl;
}
const PlayerVipState& PlayerVipStateHandle::peek() const
{
    return mImpl ? *mImpl : emptyPlayerVipState();
}

MimitaVip::VipAppearance& Player::vipAppearance()
{
    return m_vip.ensure().appearance;
}
const MimitaVip::VipAppearance& Player::vipAppearance() const
{
    return m_vip.peek().appearance;
}
MimitaVip::VipStyleDetail& Player::vipStyleDetail()
{
    return m_vip.ensure().detail;
}
const MimitaVip::VipStyleDetail& Player::vipStyleDetail() const
{
    return m_vip.peek().detail;
}

PlayerChatState::~PlayerChatState() = default;
PlayerChatState::PlayerChatState(const PlayerChatState& other)
    : mImpl(other.mImpl ? std::make_unique<ActorChatState>(*other.mImpl) : nullptr) {}
PlayerChatState& PlayerChatState::operator=(const PlayerChatState& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<ActorChatState>(*other.mImpl) : nullptr;
    return *this;
}
PlayerChatState::PlayerChatState(PlayerChatState&& other) noexcept = default;
PlayerChatState& PlayerChatState::operator=(PlayerChatState&& other) noexcept = default;
ActorChatState& PlayerChatState::ensure()
{
    if (!mImpl) mImpl = std::make_unique<ActorChatState>();
    return *mImpl;
}
const ActorChatState& PlayerChatState::peek() const
{
    return mImpl ? *mImpl : emptyActorChatState();
}
ActorChatState& PlayerChatState::get() { return ensure(); }
const ActorChatState& PlayerChatState::get() const { return peek(); }
ActorChatState* PlayerChatState::operator->() { return &ensure(); }
const ActorChatState* PlayerChatState::operator->() const { return &peek(); }

PlayerWeaponCollisionDebug::~PlayerWeaponCollisionDebug() = default;
PlayerWeaponCollisionDebug::PlayerWeaponCollisionDebug(const PlayerWeaponCollisionDebug& other)
    : mImpl(other.mImpl ? std::make_unique<WeaponCollisionRuntimeDebug>(*other.mImpl) : nullptr) {}
PlayerWeaponCollisionDebug& PlayerWeaponCollisionDebug::operator=(const PlayerWeaponCollisionDebug& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<WeaponCollisionRuntimeDebug>(*other.mImpl) : nullptr;
    return *this;
}
PlayerWeaponCollisionDebug::PlayerWeaponCollisionDebug(PlayerWeaponCollisionDebug&& other) noexcept = default;
PlayerWeaponCollisionDebug& PlayerWeaponCollisionDebug::operator=(PlayerWeaponCollisionDebug&& other) noexcept = default;
WeaponCollisionRuntimeDebug& PlayerWeaponCollisionDebug::ensure()
{
    if (!mImpl) mImpl = std::make_unique<WeaponCollisionRuntimeDebug>();
    return *mImpl;
}
const WeaponCollisionRuntimeDebug& PlayerWeaponCollisionDebug::peek() const
{
    return mImpl ? *mImpl : emptyWeaponCollisionDebug();
}
WeaponCollisionRuntimeDebug* PlayerWeaponCollisionDebug::operator->() { return &ensure(); }
const WeaponCollisionRuntimeDebug* PlayerWeaponCollisionDebug::operator->() const { return &peek(); }
WeaponCollisionRuntimeDebug& PlayerWeaponCollisionDebug::operator*() { return ensure(); }
const WeaponCollisionRuntimeDebug& PlayerWeaponCollisionDebug::operator*() const { return peek(); }
void PlayerWeaponCollisionDebug::reset() { mImpl.reset(); }

const AvatarRig& Player::avatarRig() const
{
    return mAvatarRig ? *mAvatarRig : emptyAvatarRig();
}

void Player::setAvatarRig(const AvatarRig& rig)
{
    mAvatarRig = std::make_shared<const AvatarRig>(rig);
}

void Player::clearAvatarRig()
{
    mAvatarRig.reset();
}

const std::vector<CosmeticSlot>& Player::getCosmetics() const
{
    static const std::vector<CosmeticSlot> empty;
    return mCosmetics ? *mCosmetics : empty;
}

void Player::setCosmetics(const std::vector<CosmeticSlot>& c)
{
    mCosmetics = std::make_shared<const std::vector<CosmeticSlot>>(c);
}

void Player::clearCosmetics()
{
    mCosmetics.reset();
}

PlayerGeometryHandle::PlayerGeometryHandle()
    : mImpl(std::make_unique<PlayerGeometryState>()) {}
PlayerGeometryHandle::~PlayerGeometryHandle() = default;
PlayerGeometryHandle::PlayerGeometryHandle(const PlayerGeometryHandle& other)
    : mImpl(other.mImpl ? std::make_unique<PlayerGeometryState>(*other.mImpl) : nullptr) {}
PlayerGeometryHandle& PlayerGeometryHandle::operator=(const PlayerGeometryHandle& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<PlayerGeometryState>(*other.mImpl) : nullptr;
    return *this;
}
PlayerGeometryHandle::PlayerGeometryHandle(PlayerGeometryHandle&& other) noexcept = default;
PlayerGeometryHandle& PlayerGeometryHandle::operator=(PlayerGeometryHandle&& other) noexcept = default;
PlayerGeometryState& PlayerGeometryHandle::get()
{
    if (!mImpl) mImpl = std::make_unique<PlayerGeometryState>();
    return *mImpl;
}
const PlayerGeometryState& PlayerGeometryHandle::get() const
{
    static const PlayerGeometryState empty;
    return mImpl ? *mImpl : empty;
}

PlayerWeaponCollisionHandle::PlayerWeaponCollisionHandle()
    : mImpl(std::make_unique<PlayerWeaponCollisionState>()) {}
PlayerWeaponCollisionHandle::~PlayerWeaponCollisionHandle() = default;
PlayerWeaponCollisionHandle::PlayerWeaponCollisionHandle(const PlayerWeaponCollisionHandle& other)
    : mImpl(other.mImpl ? std::make_unique<PlayerWeaponCollisionState>(*other.mImpl) : nullptr) {}
PlayerWeaponCollisionHandle& PlayerWeaponCollisionHandle::operator=(const PlayerWeaponCollisionHandle& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<PlayerWeaponCollisionState>(*other.mImpl) : nullptr;
    return *this;
}
PlayerWeaponCollisionHandle::PlayerWeaponCollisionHandle(PlayerWeaponCollisionHandle&& other) noexcept = default;
PlayerWeaponCollisionHandle& PlayerWeaponCollisionHandle::operator=(PlayerWeaponCollisionHandle&& other) noexcept = default;
PlayerWeaponCollisionState& PlayerWeaponCollisionHandle::get()
{
    if (!mImpl) mImpl = std::make_unique<PlayerWeaponCollisionState>();
    return *mImpl;
}
const PlayerWeaponCollisionState& PlayerWeaponCollisionHandle::get() const
{
    static const PlayerWeaponCollisionState empty;
    return mImpl ? *mImpl : empty;
}

PlayerWeaponRuntimeHandle::PlayerWeaponRuntimeHandle()
    : mImpl(std::make_unique<PlayerWeaponRuntimeState>()) {}
PlayerWeaponRuntimeHandle::~PlayerWeaponRuntimeHandle() = default;
PlayerWeaponRuntimeHandle::PlayerWeaponRuntimeHandle(const PlayerWeaponRuntimeHandle& other)
    : mImpl(other.mImpl ? std::make_unique<PlayerWeaponRuntimeState>(*other.mImpl) : nullptr) {}
PlayerWeaponRuntimeHandle& PlayerWeaponRuntimeHandle::operator=(const PlayerWeaponRuntimeHandle& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<PlayerWeaponRuntimeState>(*other.mImpl) : nullptr;
    return *this;
}
PlayerWeaponRuntimeHandle::PlayerWeaponRuntimeHandle(PlayerWeaponRuntimeHandle&& other) noexcept = default;
PlayerWeaponRuntimeHandle& PlayerWeaponRuntimeHandle::operator=(PlayerWeaponRuntimeHandle&& other) noexcept = default;
PlayerWeaponRuntimeState& PlayerWeaponRuntimeHandle::get()
{
    if (!mImpl) mImpl = std::make_unique<PlayerWeaponRuntimeState>();
    return *mImpl;
}
const PlayerWeaponRuntimeState& PlayerWeaponRuntimeHandle::get() const
{
    static const PlayerWeaponRuntimeState empty;
    return mImpl ? *mImpl : empty;
}

PlayerMovementHandle::PlayerMovementHandle()
    : mImpl(std::make_unique<PlayerMovementState>()) {}
PlayerMovementHandle::~PlayerMovementHandle() = default;
PlayerMovementHandle::PlayerMovementHandle(const PlayerMovementHandle& other)
    : mImpl(other.mImpl ? std::make_unique<PlayerMovementState>(*other.mImpl) : nullptr) {}
PlayerMovementHandle& PlayerMovementHandle::operator=(const PlayerMovementHandle& other)
{
    if (this != &other)
        mImpl = other.mImpl ? std::make_unique<PlayerMovementState>(*other.mImpl) : nullptr;
    return *this;
}
PlayerMovementHandle::PlayerMovementHandle(PlayerMovementHandle&& other) noexcept = default;
PlayerMovementHandle& PlayerMovementHandle::operator=(PlayerMovementHandle&& other) noexcept = default;
PlayerMovementState& PlayerMovementHandle::ensure()
{
    if (!mImpl) mImpl = std::make_unique<PlayerMovementState>();
    return *mImpl;
}
const PlayerMovementState& PlayerMovementHandle::emptyState() const
{
    static const PlayerMovementState empty;
    return empty;
}

PlayerGeometryState& Player::geometry() { return geometryState.get(); }
const PlayerGeometryState& Player::geometry() const { return geometryState.get(); }
PlayerWeaponCollisionState& Player::weaponCollisionState() { return mWeaponCollision.get(); }
const PlayerWeaponCollisionState& Player::weaponCollisionState() const { return mWeaponCollision.get(); }
PlayerWeaponRuntimeState& Player::weaponRuntimeState() { return mWeaponRuntime.get(); }
const PlayerWeaponRuntimeState& Player::weaponRuntimeState() const { return mWeaponRuntime.get(); }

Player::Player()
    : Player(false)
{
}

Player::Player(bool loadRenderModel)
{
    if (loadRenderModel)
    {
        std::string charName = GetPlayerSettings().characterName;
        if (charName.empty())
            charName = DEFAULT_CHARACTER;
        if (!loadCharacter(charName))
            loadModel(PLAYER_GLB_PATH);
    }
    reset();
}

void Player::reset()
{
    // pos = {0,0,50};
    // debug test
    // pos = {1,5,2};
    // debug test 2 for the ctf map
    // pos = {1,5,30};
    pos = {1,5,60};
    vel = {0,0,0};
    externalImpulse = {0,0,0};
    ground.onGround = false;
    currentHp = maxHp;
    dead = false;
    seatedVehicleId = 0;
    proceduralFrozen = false;
    respawnTimer = 0.0f;
    spawnFlashTimer = 0.0f;
    killedBy.clear();
    respawnPosition = pos;
    movementSimulationTick = 0;
    movementState().movementContacts.clear();
    movementState().movementContactHistory.clear();
    lastValidWorldCollisionPosition = pos;
    hasLastValidWorldCollisionPosition = false;
    finalPose.reset();

    jump.jumpHeldPrev = false;
    dash.moveHeldPrev = false;
    dash.dashHeldPrev = false;
    dash.momentumProtectionActive = false;
    dash.momentumProtectionUsedCameraForwardFallback = false;
    dash.momentumProtectedMoveAxes = glm::vec2(0.0f);
    dash.movementInputGeneration = 0;
    jump.jumpIntentTimer = 0.0f;
    jump.coyoteTimer = 0.0f;
    jump.airJumpsLeft = 1;
    groundReturn.charges = GROUND_RETURN_MAX_CHARGES;

    freeze.freezeTimer = 0.0f;
    freeze.freezeActive = false;
    freeze.freezeAvailable = true;
    freeze.freezeHeldPrev = false;
    freeze.freezeHoldSoundPlayed = false;

    previousProceduralVelocity = glm::vec3(0.0f);
    proceduralTime = 0.0f;
    animStateTime = 0.0f;
    currentAnimName = "idle";
    clearNpcAssignedAnimationClip(*this);
    dashPoseTimer = -1.0f;
    forceDashPose = false;
    freezePoseTimer = -1.0f;
    freezePoseActive = false;
    equippedWeaponId.clear();
    collision.hasWeaponCollisionCapsule = false;
    weaponCollisionState().weaponCollisionCapsule = Capsule{};
    weaponCollisionState().weaponModelTransform = glm::mat4(1.0f);
    weaponRecoilArmRotation = glm::vec3(0.0f);
    weaponRecoilArmRecoveryRate = 5.0f;
    weaponAimDownSights = false;
    weaponCollisionState().weaponCollisionName.clear();
    weaponCollisionDebug.reset();

    for (BodyPart& part : geometry().bodyParts)
    {
        part.pose = ProceduralPose{};
        part.translationSpring = SpringState{};
        part.rotationSpring = SpringState{};
    }

    for (PhysicalBodyPart& part : geometry().physicalBody.parts)
    {
        part.pose = ProceduralPose{};
        part.perfectPose = ProceduralPose{};
        part.translationSpring = SpringState{};
        part.rotationSpring = SpringState{};
    }

    resetAllWeaponRuntimesForSpawn(*this, "Player::reset");
    syncLegacyStateToLayers();
    updateModelWorldTransforms();
}

void Player::syncLegacyStateToLayers()
{
    geometry().origin.position = pos;
    geometry().origin.rotation = modelRootRotationActive ? modelRootRotation : yawRotation(yaw);

    geometry().movementCapsule.position = geometry().origin.position;
    geometry().movementCapsule.rotation = geometry().origin.rotation;
    geometry().movementCapsule.velocity = vel;
    geometry().movementCapsule.radius = PLAYER_RADIUS;
    geometry().movementCapsule.height = PLAYER_HEIGHT;
}

void Player::applyAvatarMovementCap(const AvatarRig& newRig)
{
    setAvatarRig(newRig);
    const AvatarRig& rig = avatarRig();
    const bool roll = rig.present && rig.movement.mode == "roll";

    avatarRootOffsetZ = roll ? rig.movement.rootOffsetZ : 0.0f;

    if (rig.present && rig.movement.radius > 0.0f)
        geometry().movementCapsule.radius = rig.movement.radius;
    else
        geometry().movementCapsule.radius = PLAYER_RADIUS;
    if (rig.present && rig.movement.height > 0.0f)
        geometry().movementCapsule.height = rig.movement.height;
    else
        geometry().movementCapsule.height = PLAYER_HEIGHT;

    rollLowFriction = roll;
    rollBounceScale = roll ? glm::clamp(rig.movement.restitution, 0.0f, 2.0f) : 1.0f;

    // Resolved-capability evidence (spec 7.1/Slice 2): one record per avatar
    // bind so spawn/respawn/avatar-switch resolution is observable without a
    // per-frame trace.
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "griever.capability.resolved", avatarName(), "avatar movement capability resolved",
        (uint32_t)movementSimulationTick,
        {{"avatar", avatarName()},
         {"mode", rig.movement.mode},
         {"present", rig.present},
         {"force", rig.movement.force},
         {"mass", rig.movement.mass},
         {"gravity_scale", rig.movement.gravityScale},
         {"restitution", rig.movement.restitution},
         {"radius", geometry().movementCapsule.radius},
         {"height", geometry().movementCapsule.height},
         {"root_offset_z", avatarRootOffsetZ},
         {"spawn_generation", (uint32_t)spawnGeneration}},
        __FILE__, __LINE__, __FUNCTION__);

    if (!roll) {
        // Humanoid (or any non-roll) avatars must never inherit the ball's
        // free 3D rotation: reset to yaw-only so limbs rotate normally.
        modelRootRotationActive = false;
        modelRootRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    }
}

void Player::syncLayersToLegacyState()
{
    pos = geometry().origin.position;
    vel = geometry().movementCapsule.velocity;
}

void Player::updateModelWorldTransforms()
{
    syncLegacyStateToLayers();

    // Save previous transforms for limb sweep collision and render-time pose
    // interpolation. Capture once per fixed tick so repeated render calls do not
    // overwrite the previous authoritative pose.
    const bool capturePrevious =
        lastWorldTransformCaptureTick != movementSimulationTick;
    if (capturePrevious) {
        for (PhysicalBodyPart& part : geometry().physicalBody.parts)
            part.previousWorldTransform = part.worldTransform;
        for (PhysicalBodyPart& part : geometry().physicalBody.extraParts)
            part.previousWorldTransform = part.worldTransform;
        lastWorldTransformCaptureTick = movementSimulationTick;
    }

    glm::mat4 rootWorld = transformMatrix(geometry().movementCapsule.position, geometry().movementCapsule.rotation);
    if (avatarRootOffsetZ != 0.0f)
        rootWorld = rootWorld *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, avatarRootOffsetZ));

    // Procedural gait ground offset (2026-11-29): lower (or raise) the render
    // rig so the rigid legs can reach the floor and keep a stance drop for the
    // stride. The movement capsule is untouched; hit capsules follow the
    // rendered pose because they are built from these part transforms.
    const bool luauOwnsRoot = LuauAnim::ownsRootPresentation(*this);
    const float gaitRootOffsetZ = luauOwnsRoot ? 0.0f : AnimGait::renderRootOffsetZ(*this);
    if (gaitRootOffsetZ != 0.0f)
        rootWorld = rootWorld *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, gaitRootOffsetZ));

    // Death animation is a legacy animation contributor; full Luau ownership
    // owns the presentation root and must not be overwritten by deathAnim.
    if (deathAnim.active && !luauOwnsRoot) {
        float progress = std::min(1.0f, (float)deathAnim.tick / (float)std::max(deathAnim.totalTicks, 1));
        glm::vec3 euler = glm::mix(deathAnim.startRotation, deathAnim.endRotation, progress);
        glm::quat extraRot(glm::radians(euler));
        rootWorld = transformMatrix(deathAnim.frozenPosition, geometry().movementCapsule.rotation * extraRot);
    }

    for (int i = 0; i < (int)geometry().perfectPoseSkeleton.nodes.size(); ++i)
    {
        TransformNode& poseNode = geometry().perfectPoseSkeleton.nodes[i];

        // Walk the parent chain using local transforms so nodes are placed
        // correctly even when a child appears BEFORE its parent in the array
        // (Blender exports put the root "plrOrigin" empty after its body-part
        // children). The old array-order loop read a stale parent worldTransform.
        glm::mat4 localToRoot = poseNode.localTransform;
        int p = poseNode.parent;
        int guard = 0;
        while (p >= 0 && p < (int)geometry().perfectPoseSkeleton.nodes.size() && guard++ < 64)
        {
            localToRoot = geometry().perfectPoseSkeleton.nodes[p].localTransform * localToRoot;
            p = geometry().perfectPoseSkeleton.nodes[p].parent;
        }
        poseNode.worldTransform = rootWorld * localToRoot;

        if (i < (int)geometry().nodes.size())
        {
            geometry().nodes[i].localTransform = poseNode.localTransform;
            geometry().nodes[i].worldTransform = poseNode.worldTransform;
        }
    }

    for (PhysicalBodyPart& part : geometry().physicalBody.parts)
    {
        if (part.nodeIndex >= 0 && part.nodeIndex < (int)geometry().perfectPoseSkeleton.nodes.size())
            part.worldTransform = geometry().perfectPoseSkeleton.nodes[part.nodeIndex].worldTransform;
        if (!part.hasPreviousWorldTransform) {
            part.previousWorldTransform = part.worldTransform;
            part.hasPreviousWorldTransform = true;
        }
    }
    for (PhysicalBodyPart& part : geometry().physicalBody.extraParts)
    {
        if (part.nodeIndex >= 0 && part.nodeIndex < (int)geometry().perfectPoseSkeleton.nodes.size())
            part.worldTransform = geometry().perfectPoseSkeleton.nodes[part.nodeIndex].worldTransform;
        if (!part.hasPreviousWorldTransform) {
            part.previousWorldTransform = part.worldTransform;
            part.hasPreviousWorldTransform = true;
        }
    }

    // Animation pose-step diagnostics (issue-7c963343e9bf,
    // task animation-pose-diagnostics). One sampler per actor, reading only the
    // authoritative fixed-tick pose that render interpolation consumes. It never
    // writes a pose, tick, transform, or interpolation input.
    // Only the first world-transform update after the pose tick advanced has a
    // previous-pose/current-root pair on the same tick basis; later render calls
    // reuse the same previous pose and would otherwise measure root movement
    // between render frames as a limb snap.
    if (!capturePrevious)
        return;
    {
        struct PoseStepDiagState {
            std::uint64_t lastCheckMs = 0;
            std::uint64_t lastSnapMs = 0;
            std::uint64_t lastStaleMs = 0;
            std::uint32_t snapCount = 0;
            std::uint32_t staleCount = 0;
            std::uint32_t lastRootTick = 0;
            bool hasRootPos = false;
            glm::vec3 lastRootPos{0.0f};
            std::vector<glm::mat4> prevLocalTransforms;
            std::vector<unsigned char> hasPrevLocalTransform;
            std::uint32_t poseSamples = 0;
            std::uint32_t lastSpawnGeneration = 0;
            bool hasSpawnGeneration = false;
        };
        static std::unordered_map<const Player*, PoseStepDiagState> sPoseStepStates;
        if (sPoseStepStates.size() > 256)
            sPoseStepStates.clear();
        PoseStepDiagState& diag = sPoseStepStates[this];
        // Provisional movement-metric scale shared with src/npc/npc.cpp: two
        // world units per metre. Recorded in each sample so a later calibration
        // change is visible in the evidence instead of silently re-scaling it.
        constexpr float kWorldUnitsPerMeter = 2.0f;
        const std::uint64_t nowPoseMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        float maxStep = 0.0f;
        const char* maxPart = "none";
        int maxNodeIndex = -1;
        std::uint32_t partCount = 0;
        std::uint32_t staleParts = 0;
        // R-ANIM diagnostics: measure only the change of each node's local
        // transform between pose samples. The current parent world cancels root
        // translation/rotation and parent motion, so turning or teleporting the
        // actor cannot be attributed to a limb snap.
        const auto& skeleton = geometry().perfectPoseSkeleton;
        const std::size_t nodeCount = skeleton.nodes.size();
        if (!diag.hasSpawnGeneration ||
            diag.lastSpawnGeneration != spawnGeneration) {
            diag.hasSpawnGeneration = true;
            diag.lastSpawnGeneration = spawnGeneration;
            diag.poseSamples = 0;
            diag.prevLocalTransforms.clear();
            diag.hasPrevLocalTransform.clear();
        }
        if (diag.prevLocalTransforms.size() != nodeCount) {
            diag.prevLocalTransforms.assign(nodeCount, glm::mat4(1.0f));
            diag.hasPrevLocalTransform.assign(nodeCount, 0);
        }
        const glm::vec3 rootPos = geometry().movementCapsule.position;
        const std::uint32_t rootTick =
            static_cast<std::uint32_t>(movementSimulationTick);
        glm::vec3 rootDelta(0.0f);
        if (diag.hasRootPos && diag.lastRootTick != rootTick)
            rootDelta = rootPos - diag.lastRootPos;
        diag.lastRootPos = rootPos;
        diag.lastRootTick = rootTick;
        diag.hasRootPos = true;
        auto scanParts = [&](const std::vector<PhysicalBodyPart>& list) {
            for (const PhysicalBodyPart& part : list) {
                if (part.nodeIndex < 0)
                    continue;
                ++partCount;
                const std::size_t index = static_cast<std::size_t>(part.nodeIndex);
                if (index >= nodeCount || !diag.hasPrevLocalTransform[index]) {
                    ++staleParts;
                    continue;
                }
                const TransformNode& node = skeleton.nodes[index];
                const glm::mat4 parentWorld =
                    node.parent >= 0 &&
                    node.parent < static_cast<int>(nodeCount)
                    ? skeleton.nodes[static_cast<std::size_t>(node.parent)].worldTransform
                    : rootWorld;
                const glm::mat4 rest =
                    index < skeleton.restLocalTransforms.size()
                    ? skeleton.restLocalTransforms[index] : glm::mat4(1.0f);
                // prevLocalTransforms stores rest^-1 * local (pose delta), so a
                // model/rig reload that changes rest cancels here instead of
                // appearing as a joint snap.
                const glm::vec3 prevPos = glm::vec3(
                    parentWorld * rest * diag.prevLocalTransforms[index][3]);
                const glm::vec3 curPos = glm::vec3(part.worldTransform[3]);
                const float step = glm::length(curPos - prevPos);
                if (std::isfinite(step) && step > maxStep) {
                    maxStep = step;
                    maxPart = part.name.c_str();
                    maxNodeIndex = part.nodeIndex;
                }
            }
        };
        scanParts(geometry().physicalBody.parts);
        scanParts(geometry().physicalBody.extraParts);
        for (std::size_t i = 0; i < nodeCount; ++i) {
            const glm::mat4 rest =
                i < skeleton.restLocalTransforms.size()
                ? skeleton.restLocalTransforms[i] : glm::mat4(1.0f);
            diag.prevLocalTransforms[i] =
                glm::inverse(rest) * skeleton.nodes[i].localTransform;
            diag.hasPrevLocalTransform[i] = 1;
        }
        const float planarSpeedMps = glm::length(glm::vec2(vel.x, vel.y)) /
            kWorldUnitsPerMeter;
        const float tickSeconds = AnimTick::simTicksToSeconds(1.0f);
        const float tickMs = tickSeconds * 1000.0f;
        const float maxStepM = maxStep / kWorldUnitsPerMeter;
        const bool luauOwnedPose = LuauAnim::ownsFullPose(*this);
        // Authored per-tick limb motion is legitimate; the threshold still
        // separates it from a joint discontinuity while accounting for the
        // larger angular range of a scripted pose.
        const float stepFloorM = luauOwnedPose ? 0.10f : 0.05f;
        const float budgetM = std::max(
            stepFloorM, planarSpeedMps * tickSeconds * 2.0f);
        // A part whose previous transform is unset, or an actor placed after its
        // first pose was captured, yields a step of the whole world-position
        // magnitude. That is a stale previous pose, not a visible snap: classify
        // it so the snap detector stays a real jitter signal.
        const float plausibleM = std::max(2.0f, planarSpeedMps * tickSeconds * 20.0f);
        const bool previousSuspect = partCount > 0 && maxStepM > plausibleM;
        // Lever/implied-rotation discriminator: a long lever amplifies a small
        // joint rotation, so the same metric means something different for a
        // shoulder joint and a distal limb node.
        float leverM = 0.0f;
        float impliedRotationDeg = 0.0f;
        const char* parentNodeName = "none";
        if (maxNodeIndex >= 0 &&
            maxNodeIndex < static_cast<int>(geometry().perfectPoseSkeleton.nodes.size())) {
            const TransformNode& node = geometry().perfectPoseSkeleton.nodes[maxNodeIndex];
            const int parentIndex = node.parent;
            if (parentIndex >= 0 &&
                parentIndex < static_cast<int>(geometry().perfectPoseSkeleton.nodes.size())) {
                parentNodeName =
                    geometry().perfectPoseSkeleton.nodes[parentIndex].name.c_str();
                const glm::vec3 nodePos(node.worldTransform[3]);
                const glm::vec3 parentPos(
                    geometry().perfectPoseSkeleton.nodes[parentIndex].worldTransform[3]);
                leverM = glm::length(nodePos - parentPos) / kWorldUnitsPerMeter;
                if (leverM > 1e-4f) {
                    const float half = std::min(
                        1.0f, maxStepM / (2.0f * leverM));
                    impliedRotationDeg =
                        glm::degrees(2.0f * std::asin(half));
                }
            }
        }
        // The first two samples seed a newly loaded/respawned actor from rest to
        // its first authored pose; classify that as spawn presentation, not a
        // gameplay limb snap.
        const bool spawnSeed = diag.poseSamples < 2;
        if (diag.poseSamples < 1000000) ++diag.poseSamples;
        const bool overBudget = partCount > 0 && !previousSuspect &&
            !spawnSeed && maxStepM > budgetM;
        const bool replica = remotePresentationReplica || movementSimulationTick == 0;
        const char* actorClass = isNpcActor
            ? (replica ? "npc_replica" : "npc_local")
            : (replica ? "remote_human"
                       : (dead ? "local_dead" : "local_player"));
        if (nowPoseMs - diag.lastCheckMs >= 1000) {
            diag.lastCheckMs = nowPoseMs;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.pose.step.check", username,
                "per-tick pose displacement against the actor movement budget",
                static_cast<std::uint32_t>(movementSimulationTick),
                {{"actor", username},
                 {"actor_class", actorClass},
                 {"pose_tick", static_cast<std::uint32_t>(movementSimulationTick)},
                 {"max_step_m", maxStepM},
                 {"root_step_m", glm::length(rootDelta) / kWorldUnitsPerMeter},
                 {"budget_m", budgetM},
                 {"plausible_m", plausibleM},
                 {"frame_ms", tickMs},
                 {"speed_mps", planarSpeedMps},
                 {"units_per_meter", kWorldUnitsPerMeter},
                 {"part", maxPart},
                 {"node_index", maxNodeIndex},
                 {"parent_node", parentNodeName},
                 {"lever_m", leverM},
                 {"implied_rotation_deg", impliedRotationDeg},
                 {"parts", partCount},
                 {"stale_parts", staleParts},
                 {"previous_suspect", previousSuspect},
                 {"spawn_seed", spawnSeed},
                 {"luau_owned", luauOwnedPose},
                 {"owner_mode", luauOwnedPose ? "luau_full" : "legacy"},
                 {"sample_domain", "fixed_tick"},
                 {"overflow", overBudget}});
        }
        if (previousSuspect && nowPoseMs - diag.lastStaleMs >= 1000) {
            diag.lastStaleMs = nowPoseMs;
            ++diag.staleCount;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.pose.previous_stale", username,
                "previous pose does not track the actor; step is whole-world magnitude",
                static_cast<std::uint32_t>(movementSimulationTick),
                {{"actor", username},
                 {"actor_class", actorClass},
                 {"pose_tick", static_cast<std::uint32_t>(movementSimulationTick)},
                 {"part", maxPart},
                 {"step_m", maxStepM},
                 {"root_step_m", glm::length(rootDelta) / kWorldUnitsPerMeter},
                 {"plausible_m", plausibleM},
                 {"budget_m", budgetM},
                 {"reason", "previous_pose_unset_or_frozen"},
                 {"stale_count", diag.staleCount}});
        }
        if (overBudget && nowPoseMs - diag.lastSnapMs >= 1000) {
            diag.lastSnapMs = nowPoseMs;
            ++diag.snapCount;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.pose.snap", username,
                "pose part step exceeded the movement budget",
                static_cast<std::uint32_t>(movementSimulationTick),
                {{"actor", username},
                 {"actor_class", actorClass},
                 {"pose_tick", static_cast<std::uint32_t>(movementSimulationTick)},
                 {"part", maxPart},
                 {"node_index", maxNodeIndex},
                 {"parent_node", parentNodeName},
                 {"lever_m", leverM},
                 {"implied_rotation_deg", impliedRotationDeg},
                 {"step_m", maxStepM},
                 {"budget_m", budgetM},
                 {"speed_mps", planarSpeedMps},
                 {"frame_ms", tickMs},
                 {"units_per_meter", kWorldUnitsPerMeter},
                 {"luau_owned", luauOwnedPose},
                 {"owner_mode", luauOwnedPose ? "luau_full" : "legacy"},
                 {"reason", "step_over_budget"},
                 {"snap_count", diag.snapCount}});
        }
        if (staleParts > 0 && nowPoseMs - diag.lastStaleMs >= 1000) {
            diag.lastStaleMs = nowPoseMs;
            ++diag.staleCount;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.pose.previous_stale", username,
                "pose parts have no previous transform to interpolate from",
                static_cast<std::uint32_t>(movementSimulationTick),
                {{"actor", username},
                 {"actor_class", actorClass},
                 {"pose_tick", static_cast<std::uint32_t>(movementSimulationTick)},
                 {"missing_previous_parts", staleParts},
                 {"parts", partCount},
                 {"stale_count", diag.staleCount}});
        }
    }
}

void Player::addPartDamageHole(ActorBodyPart part, const glm::vec3& worldPosition,
                               const glm::vec3& worldDirection, float radius,
                               bool punchThrough)
{
    const std::string partName = actorBodyPartName(part);
    if (partName.empty())
        return;
    for (PhysicalBodyPart& bodyPart : geometry().physicalBody.parts) {
        if (bodyPart.name != partName)
            continue;
        const glm::mat4 inverseWorld = glm::inverse(bodyPart.worldTransform);
        const glm::vec3 localPosition =
            glm::vec3(inverseWorld * glm::vec4(worldPosition, 1.0f));
        const glm::vec3 localDirection = glm::normalize(
            glm::vec3(inverseWorld * glm::vec4(worldDirection, 0.0f)));
        const float scale = glm::length(glm::vec3(bodyPart.worldTransform[0]));
        const float localRadius = radius / std::max(0.001f, scale);
        if (bodyPart.damageHoleCount < PhysicalBodyPart::kMaxDamageHoles) {
            bodyPart.damageHoles[bodyPart.damageHoleCount++] =
                glm::vec4(localPosition, localRadius);
        } else {
            for (int i = 1; i < PhysicalBodyPart::kMaxDamageHoles; ++i)
                bodyPart.damageHoles[i - 1] = bodyPart.damageHoles[i];
            bodyPart.damageHoles[PhysicalBodyPart::kMaxDamageHoles - 1] =
                glm::vec4(localPosition, localRadius);
        }
        // The shader treats the hole origin + radius as a tunnel along the
        // local shot direction. Keep the direction in the same packed array
        // through a parallel field so existing serialization is unaffected.
        bodyPart.damageHoleThrough = bodyPart.damageHoleThrough || punchThrough;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "bloodtest.body.hole", username.empty() ? "local" : username,
            "local body damage hole applied", 0,
            nlohmann::json{{"actor", username.empty() ? "local" : username},
                           {"part", partName},
                           {"radius_m", localRadius},
                           {"hole_count", bodyPart.damageHoleCount},
                           {"through", bodyPart.damageHoleThrough}});
        // Store the direction in the high bits of the radius slot's unused
        // neighbor is not possible; the renderer reconstructs a sphere/ray
        // from the impact normal when direction is needed. The hit point and
        // radius are sufficient for a readable localized hole.
        (void)localDirection;
        return;
    }
}

Capsule Player::getCapsule() const
{
    Capsule c;
    float s = std::max(sizeScale, 0.001f);
    c.r = (geometry().movementCapsule.radius > 0.0f ? geometry().movementCapsule.radius : PLAYER_RADIUS) * s;

    float standHeight = (geometry().movementCapsule.height > 0.0f ? geometry().movementCapsule.height : PLAYER_HEIGHT) * s;
    const float crouchScale = crouching
        ? std::clamp(animationRuntimeSettings().crouchHeightScale, 0.1f, 1.0f)
        : 1.0f;
    glm::vec3 center = geometry().movementCapsule.position;
    if (glm::length(center - pos) > 0.0001f)
        center = pos;
    const int anchorMode = crouching
        ? animationRuntimeSettings().crouchHitboxAnchorMode : 1;
    return makeCrouchAnchoredCapsule(
        center, standHeight, c.r, crouchScale, anchorMode);
}

OBB Player::getOBB() const
{
    OBB b;
    float s = std::max(sizeScale, 0.001f);
    const float crouchScale = crouching
        ? std::clamp(animationRuntimeSettings().crouchHeightScale, 0.1f, 1.0f)
        : 1.0f;
    const float baseHeight = geometry().movementCapsule.height > 0.0f
        ? geometry().movementCapsule.height : PLAYER_HEIGHT;
    const float standHeight = baseHeight * s;
    const float crouchedHeight = standHeight * crouchScale;
    const int anchorMode = crouching
        ? animationRuntimeSettings().crouchHitboxAnchorMode : 1;
    b.center = pos;
    b.center.z += crouchCapsuleCenterOffset(
        standHeight, crouchedHeight, anchorMode);
    b.halfSize = glm::vec3(PLAYER_WIDTH,PLAYER_DEPTH,baseHeight * crouchScale) * 0.5f * s;
    b.orientation = glm::rotate(glm::mat4(1.0f),
                                glm::radians(-yaw),
                                glm::vec3(0,0,1));
    return b;
}

void Player::updateAudio(float dt)
{
    // Jump sound debounce: prevent frame-after-frame spam during wall climb.
    // Only play if enough time has passed since the last jump sound.
    jump.jumpSoundTimer = std::max(0.0f, jump.jumpSoundTimer - dt);

    if (jump.didGroundJump) {
        if (jump.jumpSoundTimer <= 0.0f) {
            playWorldSound("entity/player/jump", pos, 1.0f, 1.0f, 28.0f);
            jump.jumpSoundTimer = 0.08f;
        }
        glm::vec3 jumpDir = glm::length(inputWishMove) > 0.001f
            ? glm::normalize(glm::vec3(inputWishMove.x, inputWishMove.y, 0.0f))
            : glm::vec3(0.0f, 0.0f, 0.0f);
        glm::vec3 groundJumpPos = pos;
        groundJumpPos.z -= 0.5f;
        HitEffects::spawnGroundJumpBurst(groundJumpPos, jumpDir);
    }

    if (jump.didAirJump) {
        if (jump.jumpSoundTimer <= 0.0f) {
            playAirJumpSound();
            jump.jumpSoundTimer = 0.08f;
        }
        glm::vec3 jumpDir = glm::length(inputWishMove) > 0.001f
            ? glm::normalize(glm::vec3(inputWishMove.x, inputWishMove.y, 0.0f))
            : glm::vec3(0.0f, 0.0f, 0.0f);
        glm::vec3 airJumpPos = pos;
        airJumpPos.z -= 1.0f;
        HitEffects::spawnAirJumpBurst(airJumpPos, jumpDir);
    }

    if (dash.didDash) {
        printf("[DASH EFFECT] spawning burst\n");
        bool perfect = (dash.lastDashQuality == 0);
        playWorldSound("entity/player/dash", pos, perfect ? 1.3f : 1.0f, perfect ? 1.2f : 1.0f, 36.0f);
        glm::vec3 dashDir = glm::length(vel) > 0.001f ? glm::normalize(vel) : glm::vec3(0,1,0);
        HitEffects::spawnMovementDashBurst(pos, dashDir, glm::length(vel));
        if (dash.tickPerfectDash)
            playWorldSound("entity/player/dash", pos, 1.0f, 0.25f, 36.0f);
        dash.lastDashQuality = 0;
    }

    if (freeze.didFreeze) {
        playWorldSound("entity/player/freezebegin", pos, 1.0f, 1.0f, 30.0f);
        glm::vec3 freezePos = pos;
        freezePos.z -= 0.3f;
        EffectPartSystem::instance().spawnFreeze(freezePos, freeze.freezeTimer);
    }

    if (freeze.freezeActive) {
        EffectPartSystem::instance().spawnFreezeTrail(pos);
    }

    if (dash.didDownDash) {
        glm::vec3 downDashPos = pos;
        downDashPos.z -= 0.3f;
        EffectPartSystem::instance().spawnDownDash(downDashPos);
    }

    // Landing: sound + directional VFX
    if (ground.didLand) {
        playWorldSound("entity/player/land", pos, 1.0f, 1.0f, 32.0f);
        glm::vec3 landDir = glm::length(inputWishMove) > 0.001f
            ? glm::normalize(glm::vec3(inputWishMove.x, inputWishMove.y, 0.0f))
            : glm::vec3(0.0f, 0.0f, 0.0f);
        glm::vec3 landPos = pos;
        landPos.z -= 0.3f;
        HitEffects::spawnLandingBurst(landPos, landDir, glm::length(glm::vec2(vel.x, vel.y)));
    }

    // Walk VFX: directional ground spheres offset opposite travel direction
    glm::vec2 xy = glm::vec2(vel.x,vel.y);
    float speed = glm::length(xy);
    if (ground.stableOnGround && speed > 0.5f) {
        footstepTimer -= dt;
        if (footstepTimer <= 0.0f) {
            Capsule cap = getCapsule();
            glm::vec3 footPos = cap.a;
            footPos.z -= cap.r;
            const uint32_t actorId = static_cast<uint32_t>(
                std::hash<std::string>{}(username) & 0xffffffffu);
            playSurfaceFootstep(actorId,
                                isNpcActor ? "npc" : "local_player",
                                footPos, sizeScale, collision.supportEntityId);
            EffectPartSystem::instance().spawnFootstep(footPos, sizeScale);
            // Walk burst: opposite direction of travel
            glm::vec3 walkDir = glm::length(inputWishMove) > 0.001f
                ? glm::normalize(glm::vec3(inputWishMove.x, inputWishMove.y, 0.0f))
                : glm::vec3(0.0f, 0.0f, 0.0f);
            HitEffects::spawnWalkBurst(pos, -walkDir, speed);
            footstepTimer = 0.35f;
        }
    } else {
        footstepTimer = 0.0f;
    }

    jump.didGroundJump = jump.didAirJump = dash.didDash = dash.didDownDash = ground.didLand = freeze.didFreeze = false;
}

void Player::takeDamage(int damage, const glm::vec3& knockbackDir, float knockbackForce,
                        const glm::vec3& damageOrigin)
{
    printf("[APPLY DAMAGE] target=%s hpBefore=%d damage=%d\n",
           username.c_str(), currentHp, damage);

    if (damage <= 0) {
        printf("[APPLY DAMAGE] damage <= 0, abort\n");
        return;
    }
    
    int oldHp = currentHp;
    currentHp = std::max(0, currentHp - damage);
    int actualDamage = oldHp - currentHp;
    
    if (actualDamage <= 0) {
        printf("[APPLY DAMAGE] no actual damage (already dead?)\n");
        return;
    }

    printf("[APPLY DAMAGE] hpAfter=%d actualDamage=%d\n", currentHp, actualDamage);

    {
        const AnimationRuntimeSettings& anim = animationRuntimeSettings();
        int tier = 3;
        if (anim.hurtTierMode == 1) {
            const float pct = 100.0f * (float)actualDamage /
                (float)std::max(1, maxHp);
            tier = pct <= anim.hurtPercentSmallMax ? 1
                 : pct <= anim.hurtPercentNormalMax ? 2 : 3;
        } else {
            tier = actualDamage <= anim.hurtFixedSmallMax ? 1
                 : actualDamage <= anim.hurtFixedNormalMax ? 2 : 3;
        }
        pendingHurtTier = std::max(pendingHurtTier, tier);
    }

    applyHitFlinch(actualDamage, damageOrigin, glm::normalize(
        glm::length(knockbackDir) > 0.001f ? knockbackDir : glm::vec3(0.0f, 0.0f, 1.0f)));
    if (this == mimita::game::playerPtr())
        EffectPartSystem::instance().spawnClientBloodFeedback(actualDamage, knockbackForce);

    // Direct and network-confirmed damage share the same camera presentation owner.
    
    // Play hurt sound with volume/pitch based on damage
    float severity = std::clamp((float)actualDamage / 100.0f, 0.0f, 1.0f);
    float vol, pit;
    computeImpactAudio(1.2f, 0.0f, severity, vol, pit);
    playWorldSound("player_hurt", pos, vol, pit, 60.0f);
    Debug::log(Debug::Category::Audio, "[HIT AUDIO] event=player_hurt damage=%d severity=%.2f pitch=%.2f volume=%.2f\n",
               actualDamage, severity, pit, vol);
    
    // Apply knockback to external velocity (cleared on movement input)
    if (knockbackForce > 0.0f && glm::length(knockbackDir) > 0.001f) {
        externalImpulse += glm::normalize(knockbackDir) * knockbackForce;
        externalImpulse.z += knockbackForce * 0.2f; // Slight upward knockback
        if (knockbackForce >= 10.0f)
            knockbackAnimTimer = std::max(knockbackAnimTimer, 0.35f);
    }
    
    // Spawn blood effect at player position
    {
        HitEvent ev;
        ev.position = pos;
        ev.normal = glm::vec3(0, 0, 1);
        ev.direction = glm::length(knockbackDir) > 0.001f ? glm::normalize(knockbackDir) : glm::vec3(0, 0, 1);
        ev.hitEntity = true;
        ev.damage = actualDamage;
        ev.attacker = "world";
        ev.victim = username;
        ev.weaponSource = "player_take_damage";
        HitEffects::onHit(ev);
    }
    
    if (DebugConfig::DEBUG_COMMANDS) {
        Debug::log(Debug::Category::General, "[PLAYER HURT] damage=%d hp=%d/%d severity=%.2f\n",
                   actualDamage, currentHp, maxHp, severity);
    }
}

void Player::applyHitFlinch(int damage, const glm::vec3& damageOrigin,
                            const glm::vec3& incomingDirection)
{
    (void)damageOrigin;
    if (this != mimita::game::playerPtr() || !mimita::game::cameraPtr() || damage <= 0 ||
        !CamConfig::instance().hitFlinchEnabled())
        return;

    const auto& flinch = CamConfig::instance().data();
    const float damageT = std::clamp(
        static_cast<float>(damage) / flinch.hitFlinchDamageAtHigh, 0.0f, 1.0f);
    const float strength = flinch.hitFlinchLow +
        (flinch.hitFlinchHigh - flinch.hitFlinchLow) * damageT;
    const glm::vec3 incoming = glm::length(incomingDirection) > 0.001f
        ? glm::normalize(incomingDirection) : -mimita::game::cameraPtr()->front;
    const float lateral = glm::dot(incoming, mimita::game::cameraPtr()->right);
    const float vertical = glm::dot(incoming, mimita::game::cameraPtr()->up);
    const float pitchSign = std::abs(vertical) > 0.35f
        ? vertical : 0.35f;
    const float pitch = pitchSign * std::abs(flinch.hitFlinchPitch) * strength;
    const float yaw = lateral * std::abs(flinch.hitFlinchYaw) * strength;
    mimita::game::cameraPtr()->addPunch(pitch, yaw);
    Debug::log(Debug::Category::General,
        "[HIT FLINCH] damage=%d incoming=(%.2f %.2f %.2f) lateral=%.2f vertical=%.2f pitch=%.2f yaw=%.2f\n",
        damage, incoming.x, incoming.y, incoming.z, lateral, vertical, pitch, yaw);
    if (StructuredLogger::instance().shouldLog(
            StructuredCategory::Camera, StructuredLevel::Important)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Camera, StructuredLevel::Important,
            "presentation.hit_flinch", "local-player", "damage-applied", 0,
            nlohmann::json{{"damage", damage}, {"incoming_x", incoming.x},
                           {"incoming_y", incoming.y}, {"incoming_z", incoming.z},
                           {"pitch", pitch}, {"yaw", yaw}});
    }
}
